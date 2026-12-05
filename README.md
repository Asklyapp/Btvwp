# BlueBerry TV (native UIKit, iOS 12+, iPhone + iPad)

1. Put this folder in a private GitHub repo (`Sources/Config.swift` holds your keys) and push to `main`.
2. Actions -> "Build BlueBerry TV (unsigned IPA)" -> download the `BlueBerryTV-ipa` artifact and sign it yourself.
3. In `Sources/Config.swift` set `embedOrigin` to the domain the web version was hosted on, if your trailer site checks the referrer.

## Continue Watching
`Trailer.swift` injects a script into every frame of the player. It finds the longest <video> (>= 45 s, so ads are ignored),
reports the time every ~3 s, and seeks to the saved time on resume. Progress is stored in `progress.json` (`Progress.swift`).
Turn on Settings -> "Show Player Readout" to see whether a video was found on your site.

## Native player + Next Episode
`allowsInlineMediaPlayback` is off and the provider's page is loaded invisibly; the injected script presses play,
so the video opens straight in iOS's native fullscreen player. The provider's player is never shown while **Advanced
Player** is on, however long it takes. Closing the native player returns to the details screen.
Advanced Player is hidden: Settings -> "Enter Code..." -> `7500` opens a modal where it (and the player readout) can be
turned off, which gives the plain provider player back. Takes effect the next time a video is started.

## Skip Intro / auto next episode (TheIntroDB)
With Advanced Player on, the app asks TheIntroDB (api.theintrodb.org, community timestamps matched by TMDB id +
season/episode + the video's length) once playback starts. These controls only exist when TheIntroDB has the data - there
is no hard-coded guess:
- intro / recap known: a "Skip Intro" / "Skip Recap" button floats over the native player and seeks to the end of it.
- credits start known (TV): "Next Episode in 5..." counts down (paused while the video is paused) and then starts the
  next episode by itself, rolling over to the next season. The ✕ next to the button cancels the automatic switch;
  the plain "Next Episode" button stays.
The request format is in `SegmentService` (`Trailer.swift`); the reply parser is deliberately tolerant.

## Resume / Next Episode prompt
The main button says "Watch Movie", "Watch S1 E1" or "Resume S1 E2". With a saved position you get Resume / Start Over;
if you stopped within the last 5 minutes of a TV episode, "Play Next Episode" is offered too (not shown if you stopped earlier).

## BlueBerry ID cloud (Settings → BlueBerry ID)
Same account as BlueBerry Music (Supabase project `bzlbyagjpblzgeiixyud`; see `Config.idURL`). Run `Backend/backend_tv.sql`
once in that project's SQL editor. Up Next (max 300) and recently watched (max 100 titles, latest episode each) are
saved locally first and synced in the background: 3 s after playback starts, right away on pause / close / app background,
5 s after a fast-forward or rewind is left alone, and at most every 5 minutes while playing. Every change bumps a server version; devices only fetch rows newer than their version, and
Realtime (Starscream, so iOS 12 works too) tells open devices when a version moves. The server stores only TMDB ids and
numbers; titles/posters are looked up from TMDB. Code: `Cloud.swift` (account), `CloudSync.swift` (queue, pull, realtime),
`AccountUI.swift` (screens).

## Sign-in is required
A BlueBerry ID is needed to watch: while nobody is signed in the app is covered by a sign-in / create-account screen
(`WelcomeViewController`). Signing out brings it back.

## Settings (gear icon, Library tab only)
BlueBerry ID, dark/light mode, clear watch history (also in the account), and "Enter Code...".

## Windows 10 Mobile port (`WindowsApp/`)
UWP (C# + XAML) app, min OS 10.0.15063 (Creators Update). Push to `main` -> Actions -> "Build BlueBerry TV (Windows 10 Mobile, sideload)"
-> download `BlueBerryTV-ARM`. Sideload: phone Settings -> Update & security -> For developers -> Developer mode + Device discovery,
open the phone's Device Portal in a browser -> Apps -> upload the `.appx` plus everything in `Dependencies/ARM`, and install `BlueBerryTV.cer`
(Device Portal -> Apps, or open the .cer on the phone). Ported: sign-in, Home/Movies/TV rails, search, details + season/episode picker, My List, playback
via the provider page. Not ported yet: sign-up, cloud sync, Continue Watching, Skip Intro / Next Episode.

Install the package from `out-coreclr` (needs the `.appx` plus the `Dependencies/ARM` files next to it). `out-native` only exists if the optional .NET Native build worked.
