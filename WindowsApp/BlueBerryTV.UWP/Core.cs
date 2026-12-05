using System;
using System.Collections.Generic;
using System.Net.Http;
using System.Text;
using System.Threading.Tasks;
using Windows.Data.Json;
using Windows.Storage;

namespace BlueBerryTV
{
    static class J
    {
        public static string S(JsonObject o, string k) { return o.ContainsKey(k) && o[k].ValueType == JsonValueType.String ? o.GetNamedString(k) : ""; }
        public static int I(JsonObject o, string k) { return o.ContainsKey(k) && o[k].ValueType == JsonValueType.Number ? (int)o.GetNamedNumber(k) : 0; }
        public static JsonArray A(JsonObject o, string k) { return o.ContainsKey(k) && o[k].ValueType == JsonValueType.Array ? o.GetNamedArray(k) : new JsonArray(); }
    }

    class Item
    {
        public int Id; public string Type, Title, Poster, Back, Year, Overview;
        public static Item From(JsonObject o, string defType)
        {
            var t = J.S(o, "media_type"); if (t == "") t = defType ?? (o.ContainsKey("title") ? "movie" : "tv");
            var d = J.S(o, "release_date") + J.S(o, "first_air_date");
            return new Item { Id = J.I(o, "id"), Type = t, Title = J.S(o, "title") + J.S(o, "name"), Poster = J.S(o, "poster_path"), Back = J.S(o, "backdrop_path"), Year = d.Length >= 4 ? d.Substring(0, 4) : "", Overview = J.S(o, "overview") };
        }
        public JsonObject ToJson() { var o = new JsonObject(); o["id"] = JsonValue.CreateNumberValue(Id); o["media_type"] = JsonValue.CreateStringValue(Type); o["title"] = JsonValue.CreateStringValue(Title ?? ""); o["poster_path"] = JsonValue.CreateStringValue(Poster ?? ""); o["backdrop_path"] = JsonValue.CreateStringValue(Back ?? ""); o["release_date"] = JsonValue.CreateStringValue(Year ?? ""); o["overview"] = JsonValue.CreateStringValue(Overview ?? ""); return o; }
    }

    static class Net
    {
        static readonly HttpClient http = new HttpClient();
        public static async Task<string> Send(HttpMethod m, string url, Dictionary<string, string> headers, string body = null)
        {
            var req = new HttpRequestMessage(m, url);
            foreach (var h in headers) req.Headers.TryAddWithoutValidation(h.Key, h.Value);
            if (body != null) req.Content = new StringContent(body, Encoding.UTF8, "application/json");
            var resp = await http.SendAsync(req);
            var text = await resp.Content.ReadAsStringAsync();
            if (!resp.IsSuccessStatusCode) throw new Exception(text.Length > 0 ? text : ((int)resp.StatusCode).ToString());
            return text;
        }
        public static async Task<JsonObject> Tmdb(string path, string query = "")
        {
            var h = new Dictionary<string, string> { { "Authorization", "Bearer " + Config.TmdbToken }, { "accept", "application/json" } };
            return JsonObject.Parse(await Send(HttpMethod.Get, "https://api.themoviedb.org/3" + path + (query == "" ? "" : "?" + query), h));
        }
        public static async Task<List<Item>> Titles(string path, string type, string query = "")
        {
            var list = new List<Item>();
            foreach (var v in J.A(await Tmdb(path, query), "results")) { var o = v.GetObject(); if (J.S(o, "media_type") == "person") continue; list.Add(Item.From(o, type)); }
            return list;
        }
        public static string Img(string p, string size = "w342") { return "https://image.tmdb.org/t/p/" + size + p; }

        /// Same Supabase RPC the iOS app uses to get the player URL.
        public static async Task<string> TrailerUrl(string type, int id, int? season, int? episode)
        {
            var b = new JsonObject();
            b["p_type"] = JsonValue.CreateStringValue(type); b["p_media_id"] = JsonValue.CreateStringValue(id.ToString());
            b["p_season"] = season.HasValue ? JsonValue.CreateNumberValue(season.Value) : JsonValue.CreateNullValue();
            b["p_episode"] = episode.HasValue ? JsonValue.CreateNumberValue(episode.Value) : JsonValue.CreateNullValue();
            var h = new Dictionary<string, string> { { "apikey", Config.SupabaseKey }, { "Authorization", "Bearer " + Config.SupabaseKey } };
            var r = await Send(HttpMethod.Post, Config.SupabaseUrl + "/rest/v1/rpc/get_trailer_url", h, b.Stringify());
            var v = JsonValue.Parse(r); return v.ValueType == JsonValueType.String ? v.GetString() : null;
        }
    }

    /// BlueBerry ID (Supabase auth), same project as the iOS app.
    static class Auth
    {
        static ApplicationDataContainer S { get { return ApplicationData.Current.LocalSettings; } }
        public static bool SignedIn { get { return S.Values.ContainsKey("access"); } }
        public static async Task SignIn(string email, string password)
        {
            var b = new JsonObject(); b["email"] = JsonValue.CreateStringValue(email); b["password"] = JsonValue.CreateStringValue(password);
            var h = new Dictionary<string, string> { { "apikey", Config.IdKey }, { "Authorization", "Bearer " + Config.IdKey } };
            try
            {
                var o = JsonObject.Parse(await Net.Send(HttpMethod.Post, Config.IdUrl + "/auth/v1/token?grant_type=password", h, b.Stringify()));
                S.Values["access"] = J.S(o, "access_token"); S.Values["refresh"] = J.S(o, "refresh_token");
            }
            catch (Exception e) { throw new Exception(Friendly(e.Message)); }
        }
        static string Friendly(string m)
        {
            if (m.Contains("invalid_grant") || m.Contains("Invalid login")) return "Wrong email or password.";
            if (m.Contains("not confirmed")) return "Confirm your email first.";
            return "Could not sign in. Check your connection.";
        }
        public static void SignOut() { S.Values.Remove("access"); S.Values.Remove("refresh"); }
    }

    /// Local library (Windows has no keychain/UserDefaults; this lives in LocalSettings).
    static class Watchlist
    {
        static ApplicationDataContainer S { get { return ApplicationData.Current.LocalSettings; } }
        public static List<Item> All()
        {
            var l = new List<Item>(); JsonArray a;
            if (S.Values.ContainsKey("watchlist") && JsonArray.TryParse((string)S.Values["watchlist"], out a)) foreach (var v in a) l.Add(Item.From(v.GetObject(), null));
            return l;
        }
        static void Save(List<Item> l) { var a = new JsonArray(); foreach (var i in l) a.Add(i.ToJson()); S.Values["watchlist"] = a.Stringify(); }
        public static bool Has(int id, string type) { return All().Exists(i => i.Id == id && i.Type == type); }
        public static void Toggle(Item it) { var l = All(); if (l.RemoveAll(i => i.Id == it.Id && i.Type == it.Type) == 0) l.Insert(0, it); Save(l); }
    }
}
