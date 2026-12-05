-- =====================================================================
-- BlueBerry TV: cloud sync (Up Next library + recently watched)
--
-- Run this ONCE in the SQL editor of the SAME Supabase project that holds
-- BlueBerry ID / BlueBerry Music (bzlbyagjpblzgeiixyud). It only adds new
-- tv_* objects; nothing of the music backend is touched. Safe to run again.
--
-- How it works (same idea as the music app's recents):
--   * tv_state keeps two counters per user: library_version, recents_version.
--   * EVERY change bumps its counter and stamps the changed row with the new number.
--   * A device sends the version it has; the server returns ONLY rows newer than that.
--   * Realtime watches the tv_state row, so open devices hear about a bump instantly.
--   * Everything is stored as ids + numbers only (TMDB id, season/episode, seconds):
--     titles and posters are looked up from TMDB by the app.
-- Limits: 300 titles in the library, 100 titles in recently watched.
-- =====================================================================

-- ---------------------------------------------------------------------
-- 1. Tables
-- ---------------------------------------------------------------------

create table if not exists public.tv_state (
  user_id          uuid primary key references auth.users (id) on delete cascade,
  library_version  bigint not null default 0,
  recents_version  bigint not null default 0,
  library_floor    bigint not null default 0,   -- removal markers up to this version were forgotten: older devices reload fully
  recents_floor    bigint not null default 0,   -- raised when watch history is cleared: older devices reload fully
  updated_at       timestamptz not null default now()
);

create table if not exists public.tv_library (
  user_id     uuid    not null references auth.users (id) on delete cascade,
  media_type  text    not null check (media_type in ('movie', 'tv')),
  tmdb_id     integer not null check (tmdb_id > 0),
  removed     boolean not null default false,   -- removal marker, so other devices learn about the removal
  version     bigint  not null,
  added_at    timestamptz not null default now(),
  updated_at  timestamptz not null default now(),
  primary key (user_id, media_type, tmdb_id)
);
create index if not exists tv_library_user_version on public.tv_library (user_id, version desc);

create table if not exists public.tv_recents (
  user_id     uuid     not null references auth.users (id) on delete cascade,
  media_type  text     not null check (media_type in ('movie', 'tv')),
  tmdb_id     integer  not null check (tmdb_id > 0),
  season      integer,
  episode     integer,
  position    integer  not null default 0,      -- seconds watched
  duration    integer  not null default 0,      -- seconds total
  version     bigint   not null,
  updated_at  timestamptz not null default now(),
  primary key (user_id, media_type, tmdb_id)    -- one row per title: its latest episode
);
create index if not exists tv_recents_user_version on public.tv_recents (user_id, version desc);

alter table public.tv_state   enable row level security;
alter table public.tv_library enable row level security;
alter table public.tv_recents enable row level security;
revoke all on public.tv_state, public.tv_library, public.tv_recents from anon, authenticated;

-- ---------------------------------------------------------------------
-- 2. Internal helpers (not callable from the app)
-- ---------------------------------------------------------------------

-- one writer at a time per user, so versions never collide
create or replace function public._tv_lock(p_uid uuid)
returns void
language sql
security definer
set search_path = public
as $$
  select pg_advisory_xact_lock(hashtextextended('b747.tv:' || p_uid::text, 0));
$$;

create or replace function public._tv_next_library(p_uid uuid)
returns bigint
language plpgsql
security definer
set search_path = public
as $$
declare
  v bigint;
begin
  insert into public.tv_state (user_id, library_version) values (p_uid, 1)
  on conflict (user_id) do update
    set library_version = public.tv_state.library_version + 1, updated_at = now()
  returning library_version into v;
  return v;
end;
$$;

create or replace function public._tv_next_recents(p_uid uuid)
returns bigint
language plpgsql
security definer
set search_path = public
as $$
declare
  v bigint;
begin
  insert into public.tv_state (user_id, recents_version) values (p_uid, 1)
  on conflict (user_id) do update
    set recents_version = public.tv_state.recents_version + 1, updated_at = now()
  returning recents_version into v;
  return v;
end;
$$;

-- forget removal markers older than 30 days (or beyond the newest 300) and
-- remember how far we forgot, so a device that was offline longer reloads fully
create or replace function public._tv_trim_library(p_uid uuid)
returns void
language plpgsql
security definer
set search_path = public
as $$
declare
  v_max bigint;
begin
  with ranked as (
    select l.media_type, l.tmdb_id, l.version, l.updated_at,
           row_number() over (order by l.version desc) as rn
      from public.tv_library l
     where l.user_id = p_uid and l.removed
  ),
  doomed as (
    select * from ranked
     where rn > 300 or updated_at < now() - interval '30 days'
  ),
  del as (
    delete from public.tv_library t
     using doomed d
     where t.user_id = p_uid and t.media_type = d.media_type and t.tmdb_id = d.tmdb_id
    returning d.version
  )
  select max(version) into v_max from del;

  if v_max is not null then
    update public.tv_state
       set library_floor = greatest(library_floor, v_max)
     where user_id = p_uid;
  end if;
end;
$$;

-- keep only the newest 100 titles in recently watched ("remove one, put one")
create or replace function public._tv_trim_recents(p_uid uuid)
returns void
language sql
security definer
set search_path = public
as $$
  delete from public.tv_recents r
   where r.user_id = p_uid
     and (r.media_type, r.tmdb_id) not in (
       select i.media_type, i.tmdb_id
         from public.tv_recents i
        where i.user_id = p_uid
        order by i.version desc
        limit 100
     );
$$;

-- ---------------------------------------------------------------------
-- 3. Library (Up Next), max 300 titles
-- ---------------------------------------------------------------------

-- p_since = the library version the device has. Only newer changes come back.
-- p_since = 0 returns the whole library (without removal markers).
-- reset = true means "replace what you have with this list".
create or replace function public.get_tv_library(p_since bigint default 0)
returns jsonb
language plpgsql
security definer
set search_path = public
as $$
declare
  v_uid   uuid := auth.uid();
  v_ver   bigint;
  v_floor bigint;
  v_since bigint := greatest(coalesce(p_since, 0), 0);
  v_reset boolean := false;
  v_items jsonb;
begin
  if v_uid is null then
    return jsonb_build_object('ok', false, 'error', 'not_signed_in');
  end if;

  select s.library_version, s.library_floor into v_ver, v_floor
    from public.tv_state s where s.user_id = v_uid;
  v_ver := coalesce(v_ver, 0);
  v_floor := coalesce(v_floor, 0);

  -- the device is ahead of the server (server reset) or missed forgotten removals: send everything
  if v_since > 0 and (v_since > v_ver or v_since < v_floor) then
    v_since := 0;
    v_reset := true;
  end if;

  select coalesce(jsonb_agg(jsonb_build_object(
           'type', l.media_type, 'tmdb_id', l.tmdb_id, 'removed', l.removed, 'version', l.version
         ) order by l.version desc), '[]'::jsonb)
    into v_items
    from public.tv_library l
   where l.user_id = v_uid
     and l.version > v_since
     and (v_since > 0 or not l.removed);

  return jsonb_build_object('ok', true, 'version', v_ver, 'reset', v_reset, 'items', v_items);
end;
$$;

create or replace function public.add_to_tv_library(p_type text, p_tmdb_id integer)
returns jsonb
language plpgsql
security definer
set search_path = public
as $$
declare
  v_uid    uuid := auth.uid();
  v_type   text := lower(btrim(coalesce(p_type, '')));
  v_ver    bigint;
  v_count  integer;
  v_exists boolean;
begin
  if v_uid is null then
    return jsonb_build_object('ok', false, 'error', 'not_signed_in');
  end if;
  if v_type not in ('movie', 'tv') or p_tmdb_id is null or p_tmdb_id <= 0 then
    return jsonb_build_object('ok', false, 'error', 'bad_request');
  end if;

  perform public._tv_lock(v_uid);

  select s.library_version into v_ver from public.tv_state s where s.user_id = v_uid;
  v_ver := coalesce(v_ver, 0);

  select exists (
    select 1 from public.tv_library l
     where l.user_id = v_uid and l.media_type = v_type and l.tmdb_id = p_tmdb_id and not l.removed
  ) into v_exists;
  if v_exists then
    return jsonb_build_object('ok', true, 'version', v_ver, 'unchanged', true);
  end if;

  select count(*) into v_count from public.tv_library l where l.user_id = v_uid and not l.removed;
  if v_count >= 300 then
    return jsonb_build_object('ok', false, 'error', 'library_full', 'limit', 300, 'version', v_ver);
  end if;

  v_ver := public._tv_next_library(v_uid);
  insert into public.tv_library (user_id, media_type, tmdb_id, removed, version, added_at, updated_at)
  values (v_uid, v_type, p_tmdb_id, false, v_ver, now(), now())
  on conflict (user_id, media_type, tmdb_id) do update
    set removed = false, version = excluded.version, added_at = now(), updated_at = now();

  perform public._tv_trim_library(v_uid);
  return jsonb_build_object('ok', true, 'version', v_ver);
end;
$$;

create or replace function public.remove_from_tv_library(p_type text, p_tmdb_id integer)
returns jsonb
language plpgsql
security definer
set search_path = public
as $$
declare
  v_uid    uuid := auth.uid();
  v_type   text := lower(btrim(coalesce(p_type, '')));
  v_ver    bigint;
  v_exists boolean;
begin
  if v_uid is null then
    return jsonb_build_object('ok', false, 'error', 'not_signed_in');
  end if;
  if v_type not in ('movie', 'tv') or p_tmdb_id is null or p_tmdb_id <= 0 then
    return jsonb_build_object('ok', false, 'error', 'bad_request');
  end if;

  perform public._tv_lock(v_uid);

  select s.library_version into v_ver from public.tv_state s where s.user_id = v_uid;
  v_ver := coalesce(v_ver, 0);

  select exists (
    select 1 from public.tv_library l
     where l.user_id = v_uid and l.media_type = v_type and l.tmdb_id = p_tmdb_id and not l.removed
  ) into v_exists;
  if not v_exists then
    return jsonb_build_object('ok', true, 'version', v_ver, 'unchanged', true);
  end if;

  v_ver := public._tv_next_library(v_uid);
  update public.tv_library l
     set removed = true, version = v_ver, updated_at = now()
   where l.user_id = v_uid and l.media_type = v_type and l.tmdb_id = p_tmdb_id;

  perform public._tv_trim_library(v_uid);
  return jsonb_build_object('ok', true, 'version', v_ver);
end;
$$;

-- ---------------------------------------------------------------------
-- 4. Recently watched, max 100 titles
-- ---------------------------------------------------------------------

create or replace function public.get_tv_recents(p_since bigint default 0)
returns jsonb
language plpgsql
security definer
set search_path = public
as $$
declare
  v_uid   uuid := auth.uid();
  v_ver   bigint;
  v_floor bigint;
  v_since bigint := greatest(coalesce(p_since, 0), 0);
  v_reset boolean := false;
  v_items jsonb;
begin
  if v_uid is null then
    return jsonb_build_object('ok', false, 'error', 'not_signed_in');
  end if;

  select s.recents_version, s.recents_floor into v_ver, v_floor
    from public.tv_state s where s.user_id = v_uid;
  v_ver := coalesce(v_ver, 0);
  v_floor := coalesce(v_floor, 0);

  -- device is ahead of the server, or history was cleared since: replace everything
  if v_since > 0 and (v_since > v_ver or v_since < v_floor) then
    v_since := 0;
    v_reset := true;
  end if;

  select coalesce(jsonb_agg(jsonb_build_object(
           'type', r.media_type, 'tmdb_id', r.tmdb_id, 'season', r.season, 'episode', r.episode,
           'position', r.position, 'duration', r.duration, 'version', r.version,
           'updated_at', extract(epoch from r.updated_at)
         ) order by r.version desc), '[]'::jsonb)
    into v_items
    from public.tv_recents r
   where r.user_id = v_uid and r.version > v_since;

  return jsonb_build_object('ok', true, 'version', v_ver, 'reset', v_reset, 'items', v_items);
end;
$$;

-- Every call bumps the recents version and stamps that title's row with it.
-- Past 100 titles the oldest one is dropped in the same call.
create or replace function public.record_tv_progress(
  p_type     text,
  p_tmdb_id  integer,
  p_season   integer default null,
  p_episode  integer default null,
  p_position integer default 0,
  p_duration integer default 0
)
returns jsonb
language plpgsql
security definer
set search_path = public
as $$
declare
  v_uid     uuid := auth.uid();
  v_type    text := lower(btrim(coalesce(p_type, '')));
  v_season  integer := case when p_season  between 0 and 10000 then p_season  else null end;
  v_episode integer := case when p_episode between 0 and 100000 then p_episode else null end;
  v_dur     integer := least(greatest(coalesce(p_duration, 0), 0), 86400);
  v_pos     integer := least(greatest(coalesce(p_position, 0), 0), 86400);
  v_ver     bigint;
  v_old     public.tv_recents%rowtype;
begin
  if v_uid is null then
    return jsonb_build_object('ok', false, 'error', 'not_signed_in');
  end if;
  if v_type not in ('movie', 'tv') or p_tmdb_id is null or p_tmdb_id <= 0 then
    return jsonb_build_object('ok', false, 'error', 'bad_request');
  end if;
  if v_dur > 0 and v_pos > v_dur then
    v_pos := v_dur;
  end if;

  perform public._tv_lock(v_uid);

  select s.recents_version into v_ver from public.tv_state s where s.user_id = v_uid;
  v_ver := coalesce(v_ver, 0);

  -- nothing new (a retried request): don't bump anything
  select * into v_old from public.tv_recents r
   where r.user_id = v_uid and r.media_type = v_type and r.tmdb_id = p_tmdb_id;
  if found
     and v_old.season is not distinct from v_season
     and v_old.episode is not distinct from v_episode
     and v_old.position = v_pos and v_old.duration = v_dur then
    return jsonb_build_object('ok', true, 'version', v_ver, 'unchanged', true);
  end if;

  v_ver := public._tv_next_recents(v_uid);
  insert into public.tv_recents (user_id, media_type, tmdb_id, season, episode, position, duration, version, updated_at)
  values (v_uid, v_type, p_tmdb_id, v_season, v_episode, v_pos, v_dur, v_ver, now())
  on conflict (user_id, media_type, tmdb_id) do update
    set season = excluded.season, episode = excluded.episode,
        position = excluded.position, duration = excluded.duration,
        version = excluded.version, updated_at = now();

  perform public._tv_trim_recents(v_uid);
  return jsonb_build_object('ok', true, 'version', v_ver);
end;
$$;

-- "Clear watch history": removes everything and makes every other device reload
create or replace function public.clear_tv_recents()
returns jsonb
language plpgsql
security definer
set search_path = public
as $$
declare
  v_uid uuid := auth.uid();
  v_ver bigint;
begin
  if v_uid is null then
    return jsonb_build_object('ok', false, 'error', 'not_signed_in');
  end if;

  perform public._tv_lock(v_uid);

  delete from public.tv_recents r where r.user_id = v_uid;
  v_ver := public._tv_next_recents(v_uid);
  update public.tv_state set recents_floor = v_ver where user_id = v_uid;

  return jsonb_build_object('ok', true, 'version', v_ver);
end;
$$;

-- ---------------------------------------------------------------------
-- 5. First sign-in on a device: merge what is on the device into the account
--    (one call instead of hundreds). Nothing newer on the server is overwritten.
--    p_library: [{type, tmdb_id}, ...] newest first
--    p_recents: [{type, tmdb_id, season, episode, position, duration, updated_at (epoch seconds)}, ...]
-- ---------------------------------------------------------------------

create or replace function public.tv_import(p_library jsonb default '[]'::jsonb, p_recents jsonb default '[]'::jsonb)
returns jsonb
language plpgsql
security definer
set search_path = public
as $$
declare
  v_uid       uuid := auth.uid();
  v_lib_ver   bigint;
  v_rec_ver   bigint;
  v_lib_start bigint;
  v_rec_start bigint;
  v_count     integer;
  v_old       timestamptz;
  v_type      text;
  v_id        integer;
  v_season    integer;
  v_episode   integer;
  v_pos       integer;
  v_dur       integer;
  v_upd       double precision;
  r           record;
begin
  if v_uid is null then
    return jsonb_build_object('ok', false, 'error', 'not_signed_in');
  end if;
  if p_library is null or jsonb_typeof(p_library) <> 'array' then p_library := '[]'::jsonb; end if;
  if p_recents is null or jsonb_typeof(p_recents) <> 'array' then p_recents := '[]'::jsonb; end if;

  perform public._tv_lock(v_uid);

  insert into public.tv_state (user_id) values (v_uid) on conflict (user_id) do nothing;
  select s.library_version, s.recents_version into v_lib_ver, v_rec_ver
    from public.tv_state s where s.user_id = v_uid;
  v_lib_start := v_lib_ver;
  v_rec_start := v_rec_ver;

  select count(*) into v_count from public.tv_library l where l.user_id = v_uid and not l.removed;

  -- library: first element is the newest, so walk backwards: the newest ends up with the highest version
  for r in
    select t.val
      from (select e.value as val, e.ord
              from jsonb_array_elements(p_library) with ordinality as e(value, ord)
             order by e.ord asc
             limit 300) t
     order by t.ord desc
  loop
    v_type := lower(coalesce(r.val ->> 'type', ''));
    begin
      v_id := (r.val ->> 'tmdb_id')::integer;
    exception when others then
      v_id := null;
    end;
    continue when v_type not in ('movie', 'tv') or v_id is null or v_id <= 0;
    continue when exists (
      select 1 from public.tv_library l
       where l.user_id = v_uid and l.media_type = v_type and l.tmdb_id = v_id and not l.removed
    );
    exit when v_count >= 300;

    v_lib_ver := v_lib_ver + 1;
    v_count := v_count + 1;
    insert into public.tv_library (user_id, media_type, tmdb_id, removed, version, added_at, updated_at)
    values (v_uid, v_type, v_id, false, v_lib_ver, now(), now())
    on conflict (user_id, media_type, tmdb_id) do update
      set removed = false, version = excluded.version, added_at = now(), updated_at = now();
  end loop;

  -- recents: oldest first, so the most recently watched gets the highest version
  for r in
    select e.value as val
      from jsonb_array_elements(p_recents) as e(value)
     order by case when (e.value ->> 'updated_at') ~ '^[0-9]+(\.[0-9]+)?$'
                   then (e.value ->> 'updated_at')::double precision else 0 end asc
     limit 200
  loop
    v_type := lower(coalesce(r.val ->> 'type', ''));
    begin v_id := (r.val ->> 'tmdb_id')::integer; exception when others then v_id := null; end;
    begin v_season := (r.val ->> 'season')::integer; exception when others then v_season := null; end;
    begin v_episode := (r.val ->> 'episode')::integer; exception when others then v_episode := null; end;
    begin v_pos := (r.val ->> 'position')::integer; exception when others then v_pos := 0; end;
    begin v_dur := (r.val ->> 'duration')::integer; exception when others then v_dur := 0; end;
    begin v_upd := (r.val ->> 'updated_at')::double precision; exception when others then v_upd := 0; end;
    continue when v_type not in ('movie', 'tv') or v_id is null or v_id <= 0;

    v_season  := case when v_season  between 0 and 10000 then v_season  else null end;
    v_episode := case when v_episode between 0 and 100000 then v_episode else null end;
    v_dur := least(greatest(coalesce(v_dur, 0), 0), 86400);
    v_pos := least(greatest(coalesce(v_pos, 0), 0), 86400);
    if v_dur > 0 and v_pos > v_dur then v_pos := v_dur; end if;
    if v_upd is null or v_upd <= 0 or v_upd > extract(epoch from now()) then
      v_upd := extract(epoch from now());
    end if;

    select x.updated_at into v_old from public.tv_recents x
     where x.user_id = v_uid and x.media_type = v_type and x.tmdb_id = v_id;
    continue when v_old is not null and v_old >= to_timestamp(v_upd);

    v_rec_ver := v_rec_ver + 1;
    insert into public.tv_recents (user_id, media_type, tmdb_id, season, episode, position, duration, version, updated_at)
    values (v_uid, v_type, v_id, v_season, v_episode, v_pos, v_dur, v_rec_ver, to_timestamp(v_upd))
    on conflict (user_id, media_type, tmdb_id) do update
      set season = excluded.season, episode = excluded.episode,
          position = excluded.position, duration = excluded.duration,
          version = excluded.version, updated_at = excluded.updated_at;
  end loop;

  -- bump the counters once, and only if something really changed
  if v_lib_ver <> v_lib_start or v_rec_ver <> v_rec_start then
    update public.tv_state
       set library_version = v_lib_ver, recents_version = v_rec_ver, updated_at = now()
     where user_id = v_uid;
  end if;

  perform public._tv_trim_recents(v_uid);
  perform public._tv_trim_library(v_uid);

  return jsonb_build_object('ok', true, 'library_version', v_lib_ver, 'recents_version', v_rec_ver);
end;
$$;

-- ---------------------------------------------------------------------
-- 6. Who may call what
-- ---------------------------------------------------------------------
do $$
declare
  r record;
begin
  -- helpers: not callable from the app at all
  for r in
    select p.oid::regprocedure as sig
      from pg_proc p
      join pg_namespace n on n.oid = p.pronamespace
     where n.nspname = 'public'
       and p.proname in ('_tv_lock', '_tv_next_library', '_tv_next_recents', '_tv_trim_library', '_tv_trim_recents')
  loop
    execute format('revoke all on function %s from public, anon, authenticated', r.sig);
  end loop;

  -- RPCs the app calls: signed-in users only
  for r in
    select p.oid::regprocedure as sig
      from pg_proc p
      join pg_namespace n on n.oid = p.pronamespace
     where n.nspname = 'public'
       and p.proname in ('get_tv_library', 'add_to_tv_library', 'remove_from_tv_library',
                         'get_tv_recents', 'record_tv_progress', 'clear_tv_recents', 'tv_import')
  loop
    execute format('revoke all on function %s from public, anon', r.sig);
    execute format('grant execute on function %s to authenticated', r.sig);
  end loop;
end;
$$;

-- ---------------------------------------------------------------------
-- 7. Realtime: devices that have the app open hear about every bump
--    (they listen to their own tv_state row)
-- ---------------------------------------------------------------------
do $$
begin
  drop policy if exists tv_state_select_own on public.tv_state;
  create policy tv_state_select_own on public.tv_state
    for select to authenticated using (auth.uid() = user_id);
  grant select on public.tv_state to authenticated;

  if not exists (select 1 from pg_publication_tables
                  where pubname = 'supabase_realtime' and schemaname = 'public' and tablename = 'tv_state') then
    alter publication supabase_realtime add table public.tv_state;
  end if;
end;
$$;
