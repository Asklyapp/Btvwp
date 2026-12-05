import UIKit
import WebKit

enum TrailerService {
    private static func opt(_ v: Int?) -> Any { if let v = v { return v }; return NSNull() }

    /// Calls the Supabase RPC `get_trailer_url` and returns the URL string.
    static func fetch(type: String, id: Int, season: Int?, episode: Int?, completion: @escaping (String?) -> Void) {
        var req = URLRequest(url: URL(string: Config.supabaseURL + "/rest/v1/rpc/get_trailer_url")!)
        req.httpMethod = "POST"
        req.setValue("application/json", forHTTPHeaderField: "Content-Type")
        req.setValue(Config.supabaseKey, forHTTPHeaderField: "apikey")
        req.setValue("Bearer " + Config.supabaseKey, forHTTPHeaderField: "Authorization")
        let body: [String: Any] = ["p_type": type, "p_media_id": String(id),
                                   "p_season": opt(season), "p_episode": opt(episode)]
        req.httpBody = try? JSONSerialization.data(withJSONObject: body)
        URLSession.shared.dataTask(with: req) { data, resp, _ in
            var result: String?
            let code = (resp as? HTTPURLResponse)?.statusCode ?? 500
            if let data = data, code < 300,
               let s = try? JSONSerialization.jsonObject(with: data, options: [.allowFragments]) as? String {
                result = s
            }
            DispatchQueue.main.async { completion(result) }
        }.resume()
    }
}

private final class WeakScriptHandler: NSObject, WKScriptMessageHandler {
    private weak var target: WKScriptMessageHandler?
    init(_ target: WKScriptMessageHandler) { self.target = target }
    func userContentController(_ userContentController: WKUserContentController, didReceive message: WKScriptMessage) {
        target?.userContentController(userContentController, didReceive: message)
    }
}

/// Floating "Skip Intro" / "Next Episode" buttons. They live in their own transparent window above
/// everything, so they also sit on top of iOS's native fullscreen video player.
private final class PassThroughWindow: UIWindow {
    override func hitTest(_ point: CGPoint, with event: UIEvent?) -> UIView? {
        let v = super.hitTest(point, with: event)
        return v === rootViewController?.view ? nil : v   // touches elsewhere fall through to the player
    }
}

private final class OverlayController: UIViewController {
    let skipButton = UIButton(type: .system)
    let nextButton = UIButton(type: .system)
    let cancelButton = UIButton(type: .system)
    let nextRow = UIStackView()
    var onSkip: (() -> Void)?
    var onNext: (() -> Void)?
    var onCancel: (() -> Void)?

    override var supportedInterfaceOrientations: UIInterfaceOrientationMask { return .all }

    private func style(_ b: UIButton, title: String, bg: UIColor, fg: UIColor, border: Bool) {
        b.setTitle(title, for: .normal)
        b.setTitleColor(fg, for: .normal)
        b.titleLabel?.font = .systemFont(ofSize: 16, weight: .semibold)
        b.backgroundColor = bg
        b.layer.cornerRadius = 8
        if border { b.layer.borderWidth = 1.5; b.layer.borderColor = UIColor(white: 1, alpha: 0.9).cgColor }
        b.contentEdgeInsets = UIEdgeInsets(top: 11, left: 18, bottom: 11, right: 18)
    }

    override func viewDidLoad() {
        super.viewDidLoad()
        view.backgroundColor = .clear
        style(skipButton, title: "Skip Intro", bg: UIColor(white: 0, alpha: 0.6), fg: .white, border: true)
        style(nextButton, title: "Next Episode  ⏭", bg: UIColor(white: 1, alpha: 0.95), fg: .black, border: false)
        style(cancelButton, title: "✕", bg: UIColor(white: 0, alpha: 0.6), fg: .white, border: true)
        cancelButton.contentEdgeInsets = UIEdgeInsets(top: 11, left: 14, bottom: 11, right: 14)
        skipButton.addTarget(self, action: #selector(skipTapped), for: .touchUpInside)
        nextButton.addTarget(self, action: #selector(nextTapped), for: .touchUpInside)
        cancelButton.addTarget(self, action: #selector(cancelTapped), for: .touchUpInside)
        skipButton.isHidden = true
        nextRow.isHidden = true
        cancelButton.isHidden = true
        nextRow.axis = .horizontal
        nextRow.spacing = 8
        nextRow.addArrangedSubview(cancelButton)     // ✕ next to the button: stops the automatic switch
        nextRow.addArrangedSubview(nextButton)
        let stack = UIStackView(arrangedSubviews: [skipButton, nextRow])
        stack.axis = .vertical
        stack.spacing = 10
        stack.alignment = .trailing
        stack.translatesAutoresizingMaskIntoConstraints = false
        view.addSubview(stack)
        var guide = view.layoutMarginsGuide
        if #available(iOS 11.0, *) { guide = view.safeAreaLayoutGuide }
        NSLayoutConstraint.activate([
            stack.trailingAnchor.constraint(equalTo: guide.trailingAnchor, constant: -24),
            stack.bottomAnchor.constraint(equalTo: guide.bottomAnchor, constant: -84)
        ])
    }
    @objc private func skipTapped() { onSkip?() }
    @objc private func nextTapped() { onNext?() }
    @objc private func cancelTapped() { onCancel?() }
}

private final class ControlsOverlay {
    private var window: PassThroughWindow?
    private var controller: OverlayController?
    var onSkip: (() -> Void)?
    var onNext: (() -> Void)?
    var onCancel: (() -> Void)?

    /// nil titles hide that button; the whole window goes away when nothing is shown.
    func update(skipTitle: String?, nextTitle: String?, showCancel: Bool) {
        if skipTitle == nil && nextTitle == nil { hide(); return }
        if window == nil {
            let vc = OverlayController()
            vc.onSkip = { [weak self] in self?.onSkip?() }
            vc.onNext = { [weak self] in self?.onNext?() }
            vc.onCancel = { [weak self] in self?.onCancel?() }
            let w = PassThroughWindow(frame: UIScreen.main.bounds)
            w.windowLevel = UIWindow.Level.alert + 1
            w.backgroundColor = .clear
            w.rootViewController = vc
            w.isHidden = false
            window = w
            controller = vc
        }
        controller?.loadViewIfNeeded()
        if let title = skipTitle { controller?.skipButton.setTitle(title, for: .normal) }
        controller?.skipButton.isHidden = (skipTitle == nil)
        if let title = nextTitle { controller?.nextButton.setTitle(title, for: .normal) }
        controller?.nextRow.isHidden = (nextTitle == nil)
        controller?.cancelButton.isHidden = !showCancel
    }

    func hide() {
        window?.isHidden = true
        window?.rootViewController = nil
        window = nil
        controller = nil
    }
}

/// Intro / recap / credits times from TheIntroDB (community database, matched by TMDB id).
enum SegmentService {
    struct Seg { let start: Double; let end: Double? }   // seconds; end == nil -> until the video ends
    struct Set { var intro: Seg?; var recap: Seg?; var credits: Seg? }

    static func fetch(type: String, id: Int, season: Int?, episode: Int?, durationSeconds: Double,
                      completion: @escaping (Set?) -> Void) {
        var c = URLComponents(string: "https://api.theintrodb.org/v4/media")!
        var q = [URLQueryItem(name: "tmdb_id", value: String(id))]
        if type == "tv", let s = season, let e = episode {
            q.append(URLQueryItem(name: "season", value: String(s)))
            q.append(URLQueryItem(name: "episode", value: String(e)))
        }
        if durationSeconds > 0 { q.append(URLQueryItem(name: "duration_ms", value: String(Int(durationSeconds * 1000)))) }
        c.queryItems = q
        guard let url = c.url else { completion(nil); return }
        var req = URLRequest(url: url)
        req.timeoutInterval = 10
        URLSession.shared.dataTask(with: req) { data, resp, _ in
            var result: Set?
            let code = (resp as? HTTPURLResponse)?.statusCode ?? 500
            if let data = data, code < 300, let json = try? JSONSerialization.jsonObject(with: data, options: []) {
                result = parse(json)
            }
            DispatchQueue.main.async { completion(result) }
        }.resume()
    }

    private static let kinds = ["intro", "recap", "credits"]

    /// Finds the first object that holds intro/recap/credits lists, wherever the reply nests it.
    private static func findHolder(_ any: Any) -> [String: Any]? {
        if let d = any as? [String: Any] {
            if kinds.contains(where: { d[$0] != nil }) { return d }
            for (_, v) in d { if let f = findHolder(v) { return f } }
        } else if let arr = any as? [Any] {
            for v in arr { if let f = findHolder(v) { return f } }
        }
        return nil
    }

    private static func seg(_ any: Any?) -> Seg? {
        var obj = any as? [String: Any]
        if obj == nil, let arr = any as? [Any] { obj = arr.first as? [String: Any] }   // first segment is used
        guard let o = obj else { return nil }
        let s = ((o["start_ms"] as? NSNumber)?.doubleValue ?? 0) / 1000
        let e = (o["end_ms"] as? NSNumber).map { $0.doubleValue / 1000 }
        if let e = e, e <= s { return nil }
        return Seg(start: s, end: e)
    }

    static func parse(_ json: Any) -> Set? {
        guard let h = findHolder(json) else { return nil }
        let r = Set(intro: seg(h["intro"]), recap: seg(h["recap"]), credits: seg(h["credits"]))
        return (r.intro == nil && r.recap == nil && r.credits == nil) ? nil : r
    }
}

/// The only web content in the app: a player view that is normally kept invisible.
/// - The provider's page loads off-screen; the injected script starts playback itself, and iOS
///   (allowsInlineMediaPlayback = false) puts the video straight into the native fullscreen player.
/// - The provider's player is never shown while Advanced Player is on, however long it takes to load.
/// - Closing the native player closes this view. Near the end of an episode a "Next Episode" button
///   floats over the native player.
/// - window.open / target=_blank requests are dropped (no pop-up ads, no Safari)
/// - top-level redirects and non-http(s) schemes are cancelled
/// - no content blocking, so the provider's own ads load normally
/// - a script injected into every frame (incl. the provider's iframe) reports the <video> position
///   so Continue Watching can work, and seeks to the saved time on resume.
final class TrailerView: UIView, WKNavigationDelegate, WKUIDelegate, WKScriptMessageHandler {
    private var web: WKWebView!
    private var webAdvanced = true
    private var advanced = true        // "Advanced Player" setting, read at each load
    private let spinner = UIActivityIndicatorView(style: .white)
    private let errorLabel = UILabel()
    private let closeButton = UIButton(type: .system)
    private let debugLabel = UILabel()
    private let overlay = ControlsOverlay()
    private var foundText: String?
    private var hosts = Set<String>()
    private var token = 0
    private var hiddenMode = false     // player page is invisible; we only show the native player
    private var fsSeen = false         // native fullscreen has started for this load
    private var curPaused = false
    private var autoCancelled = false   // viewer pressed ✕: no automatic switch for this video
    private var countdown: Int?          // seconds left before the next episode starts by itself
    private var countdownTimer: Timer?
    private var switching = false      // moving on to the next episode
    private var curTime = 0.0, curDur = 0.0
    private var segments: SegmentService.Set?
    private var segFetched = false
    private var params: (type: String, id: Int, season: Int?, episode: Int?) = ("", 0, nil, nil)
    var onClose: (() -> Void)?
    /// (position seconds, duration seconds)
    var onProgress: ((Double, Double) -> Void)?
    /// Called when the user taps "Next Episode" (after the native player has been dismissed).
    var onNext: (() -> Void)?
    /// Set by the owner when a next episode exists.
    var hasNext = false { didSet { updateOverlay() } }

    private static let script = #"""
    (function () {
      if (window.__bbtvInstalled) return;
      window.__bbtvInstalled = true;
      var RESUME = __RESUME__, DEBUG = __DEBUG__, AUTO = __AUTO__, HOST = location.host || 'frame';
      var isTop = (window === window.top);
      var resumed = 0, lastSent = 0, lastDbg = 0;
      var started = false, tries = 0, lastClick = 0, fsTries = 0;
      function post(m) { try { m.h = HOST; window.webkit.messageHandlers.bbtv.postMessage(m); } catch (e) {} }
      // Longest real video in this frame; ignore short ones (pre-roll ads).
      function best() {
        var vs = document.getElementsByTagName('video'), b = null;
        for (var i = 0; i < vs.length; i++) {
          var d = vs[i].duration;
          if (!isFinite(d) || d < 45) continue;
          if (!b || d > b.duration) b = vs[i];
        }
        return b;
      }
      function isMain(el) { var d = el.duration; return isFinite(d) && d >= 45; }
      function ready() { return RESUME <= 5 || resumed >= 8; }
      function anyPlaying() {
        var vs = document.getElementsByTagName('video');
        for (var i = 0; i < vs.length; i++) {
          if (!vs[i].paused && !vs[i].ended && vs[i].readyState > 2) return true;
        }
        return false;
      }
      function visible(el) { var r = el.getBoundingClientRect(); return r.width > 4 && r.height > 4; }
      function clickEl(el) {
        try {
          var r = el.getBoundingClientRect(), x = r.left + r.width / 2, y = r.top + r.height / 2;
          ['pointerdown', 'mousedown', 'pointerup', 'mouseup', 'click'].forEach(function (t) {
            var C = (t.indexOf('pointer') === 0 && window.PointerEvent) ? PointerEvent : MouseEvent;
            el.dispatchEvent(new C(t, { bubbles: true, cancelable: true, view: window, clientX: x, clientY: y }));
          });
        } catch (e) {}
      }
      var SEL = ['.jw-icon-display', '.vjs-big-play-button', '.plyr__control--overlaid', '.ytp-large-play-button',
                 '.play-button', '.play-btn', '.btn-play', '#play', '[class*="play-button"]', '[class*="PlayButton"]',
                 '[class*="big-play"]', '[aria-label*="play" i]', '[title*="play" i]', 'button[class*="play"]', 'div[class*="play"]'];
      // Presses play for the viewer, so the provider's own player never has to be seen.
      function autoStart(now) {
        if (!AUTO || started || tries > 600) return;
        if (anyPlaying()) { started = true; post({ k: 'started' }); return; }
        tries++;
        var v = best();
        if (v && v.paused) { try { var p = v.play(); if (p && p.catch) p.catch(function () {}); } catch (e) {} }
        if (tries >= 2 && !isTop && window.innerWidth > 200 && window.innerHeight > 120 && now - lastClick > 4000) {
          var done = false;
          for (var i = 0; i < SEL.length && !done; i++) {
            var els; try { els = document.querySelectorAll(SEL[i]); } catch (e) { continue; }
            for (var j = 0; j < els.length; j++) { if (visible(els[j])) { clickEl(els[j]); done = true; break; } }
          }
          if (!done && tries >= 4) { clickEl(document.elementFromPoint(window.innerWidth / 2, window.innerHeight / 2) || document.body); done = true; }
          if (done) lastClick = now;
        }
      }
      // Native (iOS) fullscreen start / end.
      document.addEventListener('webkitbeginfullscreen', function () { post({ k: 'fs', v: 1 }); }, true);
      document.addEventListener('webkitendfullscreen', function (e) {
        if (e.target && isMain(e.target)) post({ k: 'fs', v: 0 });
      }, true);
      // Native side asks us to leave fullscreen (switching episodes); relay into nested frames.
      window.addEventListener('message', function (e) {
        var d = e.data;
        if (typeof d !== 'string') return;
        var isSeek = d.indexOf('bbtv-seek:') === 0;
        if (d !== 'bbtv-exit' && !isSeek) return;
        if (isSeek) {
          var b = best(), s = parseFloat(d.slice(10));
          if (b && isFinite(s)) { try { b.currentTime = s; } catch (x) {} }
        } else {
          var vs = document.getElementsByTagName('video');
          for (var i = 0; i < vs.length; i++) {
            try { vs[i].pause(); } catch (x) {}
            try { vs[i].webkitExitFullscreen(); } catch (x) {}
          }
        }
        var fr = document.getElementsByTagName('iframe');
        for (var j = 0; j < fr.length; j++) { try { fr[j].contentWindow.postMessage(d, '*'); } catch (x) {} }
      });
      function tick() {
        var v = best(), now = Date.now();
        autoStart(now);
        if (DEBUG && now - lastDbg > 1000) {
          lastDbg = now;
          post(v ? { k: 'dbg', f: true, t: v.currentTime, d: v.duration, p: v.paused } : { k: 'dbg', f: false });
        }
        if (!v) return;
        post({ k: 't', t: v.currentTime, d: v.duration, p: v.paused });
        if (AUTO && started && !v.paused && !v.webkitDisplayingFullscreen && fsTries < 5) {
          fsTries++;
          try { v.webkitEnterFullscreen(); } catch (e) {}   // backup if iOS didn't go fullscreen on its own
        }
        if (RESUME > 5 && resumed < 8 && v.readyState >= 1 && v.duration > RESUME + 5) {
          if (v.currentTime >= RESUME - 3) { resumed = 99; }
          else { try { v.currentTime = RESUME; } catch (e) {} resumed++; }
        }
        if (!v.__bb) {
          v.__bb = 1;
          var pend = null, seekT = null;
          var snap = function () { if (ready() && v.currentTime > 1) post({ k: 'p', t: v.currentTime, d: v.duration }); };
          var sync = function () { snap(); post({ k: 'sync' }); };           // position + "tell the server now"
          v.addEventListener('playing', function () {                        // playing for 3 s -> tell the server
            if (pend) clearTimeout(pend);
            pend = setTimeout(function () { if (!v.paused) sync(); }, 3000);
          });
          v.addEventListener('pause', function () { if (pend) clearTimeout(pend); sync(); });   // paused -> right away
          v.addEventListener('ended', function () { sync(); });
          v.addEventListener('seeked', function () {                         // jumped, then left alone for 5 s
            if (seekT) clearTimeout(seekT);
            seekT = setTimeout(function () { sync(); }, 5000);
          });
          if (!v.paused) pend = setTimeout(function () { if (!v.paused) sync(); }, 3000);   // already playing when found
        }
        if (!v.paused && ready() && v.currentTime > 1 && now - lastSent > 3000) {
          lastSent = now;
          post({ k: 'p', t: v.currentTime, d: v.duration });
        }
      }
      setInterval(tick, 1000);
    })();
    """#

    override init(frame: CGRect) {
        super.init(frame: frame)
        backgroundColor = .black
        errorLabel.text = "Video unavailable for this title."
        errorLabel.textColor = UIColor(white: 1, alpha: 0.6)
        errorLabel.font = .systemFont(ofSize: 15)
        errorLabel.isHidden = true

        closeButton.setTitle("✕", for: .normal)
        closeButton.setTitleColor(.white, for: .normal)
        closeButton.titleLabel?.font = .systemFont(ofSize: 15, weight: .bold)
        closeButton.backgroundColor = UIColor(white: 0, alpha: 0.55)
        closeButton.layer.cornerRadius = 17
        closeButton.addTarget(self, action: #selector(closeTapped), for: .touchUpInside)

        debugLabel.font = .systemFont(ofSize: 10, weight: .medium)
        debugLabel.textColor = UIColor(red: 0.4, green: 1, blue: 0.5, alpha: 1)
        debugLabel.backgroundColor = UIColor(white: 0, alpha: 0.6)
        debugLabel.numberOfLines = 2
        debugLabel.isHidden = true

        overlay.onNext = { [weak self] in self?.nextTapped() }
        overlay.onCancel = { [weak self] in self?.cancelTapped() }
        overlay.onSkip = { [weak self] in self?.skipTapped() }

        for v in [spinner, errorLabel, closeButton, debugLabel] as [UIView] {
            v.translatesAutoresizingMaskIntoConstraints = false
            addSubview(v)
        }
        NSLayoutConstraint.activate([
            spinner.centerXAnchor.constraint(equalTo: centerXAnchor), spinner.centerYAnchor.constraint(equalTo: centerYAnchor),
            errorLabel.centerXAnchor.constraint(equalTo: centerXAnchor), errorLabel.centerYAnchor.constraint(equalTo: centerYAnchor),
            closeButton.topAnchor.constraint(equalTo: topAnchor, constant: 10),
            closeButton.leadingAnchor.constraint(equalTo: leadingAnchor, constant: 10),
            closeButton.widthAnchor.constraint(equalToConstant: 34), closeButton.heightAnchor.constraint(equalToConstant: 34),
            debugLabel.leadingAnchor.constraint(equalTo: leadingAnchor, constant: 8),
            debugLabel.bottomAnchor.constraint(equalTo: bottomAnchor, constant: -8),
            debugLabel.trailingAnchor.constraint(lessThanOrEqualTo: trailingAnchor, constant: -8)
        ])
        makeWeb(advanced: Prefs.advancedPlayer)
    }
    required init?(coder: NSCoder) { fatalError() }

    deinit { overlay.hide() }

    /// (Re)creates the web view. Inline playback can only be chosen when the web view is created,
    /// so it is rebuilt whenever the "Advanced Player" setting changes.
    private func makeWeb(advanced adv: Bool) {
        if let old = web {
            old.loadHTMLString("", baseURL: nil)
            old.configuration.userContentController.removeScriptMessageHandler(forName: "bbtv")
            old.removeFromSuperview()
        }
        let cfg = WKWebViewConfiguration()
        cfg.allowsInlineMediaPlayback = !adv           // advanced: video goes straight to iOS's native player
        cfg.mediaTypesRequiringUserActionForPlayback = []
        cfg.preferences.javaScriptCanOpenWindowsAutomatically = false
        cfg.userContentController.add(WeakScriptHandler(self), name: "bbtv")
        let w = WKWebView(frame: .zero, configuration: cfg)
        w.navigationDelegate = self
        w.uiDelegate = self
        w.isOpaque = false
        w.backgroundColor = .black
        w.scrollView.backgroundColor = .black
        w.scrollView.isScrollEnabled = false
        w.translatesAutoresizingMaskIntoConstraints = false
        insertSubview(w, at: 0)
        NSLayoutConstraint.activate([
            w.topAnchor.constraint(equalTo: topAnchor), w.bottomAnchor.constraint(equalTo: bottomAnchor),
            w.leadingAnchor.constraint(equalTo: leadingAnchor), w.trailingAnchor.constraint(equalTo: trailingAnchor)
        ])
        web = w
        webAdvanced = adv
    }

    @objc private func closeTapped() { stop(); onClose?() }

    func stop() {
        token += 1
        web.configuration.userContentController.removeAllUserScripts()
        web.loadHTMLString("", baseURL: nil)
        spinner.stopAnimating()
        foundText = nil
        hosts.removeAll()
        stopCountdown()
        hasNext = false
        overlay.hide()
        fsSeen = false
        hiddenMode = false
        showWeb(false)
    }

    // MARK: - Hidden player / fallback

    /// Shows the provider's own player (true) or keeps it invisible (false).
    private func showWeb(_ visible: Bool) {
        web.alpha = visible ? 1 : 0.01          // not 0: iOS may suspend fully hidden web views
        web.isUserInteractionEnabled = visible
    }

    /// The skip button that applies right now (intro / recap), if any.
    private func currentSkip() -> (title: String, target: Double)? {
        guard let s = segments else { return nil }
        let t = curTime
        if let i = s.intro, let e = i.end, t >= i.start - 1, t < e - 1 { return ("Skip Intro", e) }
        if let r = s.recap, let e = r.end, t >= r.start - 1, t < e - 1 { return ("Skip Recap", e) }
        return nil
    }

    /// True during the credits, but only when TheIntroDB told us where they start (no guessing).
    private func inCredits() -> Bool {
        guard let c = segments?.credits, curDur > 0, c.start >= curDur * 0.5 else { return false }
        return curTime >= c.start
    }

    private func updateOverlay() {
        guard advanced, !switching else { stopCountdown(); overlay.hide(); return }
        let showNext = hasNext && inCredits()
        if showNext && !autoCancelled { startCountdownIfNeeded() } else { stopCountdown() }
        var nextTitle: String?
        if showNext {
            if let n = countdown { nextTitle = "Next Episode in \(n)" } else { nextTitle = "Next Episode  ⏭" }
        }
        overlay.update(skipTitle: currentSkip()?.title, nextTitle: nextTitle, showCancel: showNext && countdown != nil)
    }

    /// Netflix-style: 5 seconds from the start of the credits, then the next episode starts by itself.
    private func startCountdownIfNeeded() {
        guard countdown == nil else { return }
        countdown = 5
        countdownTimer?.invalidate()
        countdownTimer = Timer.scheduledTimer(withTimeInterval: 1, repeats: true) { [weak self] _ in self?.countdownTick() }
    }

    private func countdownTick() {
        guard let n = countdown else { stopCountdown(); return }
        if curPaused { return }                      // waits while the video is paused
        if n <= 1 { stopCountdown(); nextTapped(); return }
        countdown = n - 1
        updateOverlay()
    }

    private func stopCountdown() {
        countdownTimer?.invalidate()
        countdownTimer = nil
        countdown = nil
    }

    private func cancelTapped() {
        autoCancelled = true
        stopCountdown()
        updateOverlay()
    }

    private func skipTapped() {
        guard let target = currentSkip()?.target else { return }
        curTime = target
        updateOverlay()
        web.evaluateJavaScript("var f=document.getElementsByTagName('iframe');for(var i=0;i<f.length;i++){try{f[i].contentWindow.postMessage('bbtv-seek:\(target)','*')}catch(e){}}", completionHandler: nil)
    }

    private func nextTapped() {
        guard hasNext, !switching else { return }
        switching = true
        overlay.hide()
        // Tell every frame to pause + leave native fullscreen, then move on.
        web.evaluateJavaScript("var f=document.getElementsByTagName('iframe');for(var i=0;i<f.length;i++){try{f[i].contentWindow.postMessage('bbtv-exit','*')}catch(e){}}", completionHandler: nil)
        DispatchQueue.main.asyncAfter(deadline: .now() + 0.6) { [weak self] in self?.onNext?() }
    }

    private func refreshDebug() {
        debugLabel.isHidden = !Prefs.debug
        guard Prefs.debug else { return }
        if let f = foundText { debugLabel.text = f }
        else if hosts.isEmpty { debugLabel.text = "waiting for player…" }
        else { debugLabel.text = "no video found · frames: " + hosts.sorted().joined(separator: ", ") }
    }

    func load(type: String, id: Int, season: Int?, episode: Int?, resume: Double) {
        token += 1
        let mine = token
        advanced = Prefs.advancedPlayer
        if webAdvanced != advanced { makeWeb(advanced: advanced) }
        errorLabel.isHidden = true
        spinner.startAnimating()
        foundText = nil
        hosts.removeAll()
        stopCountdown()
        autoCancelled = false
        curPaused = false
        fsSeen = false
        switching = false
        hasNext = false
        curTime = 0; curDur = 0
        segments = nil
        segFetched = false
        params = (type, id, season, episode)
        overlay.hide()
        hiddenMode = advanced
        showWeb(!advanced)       // Advanced Player off: provider's own player, shown like before
        refreshDebug()

        let ucc = web.configuration.userContentController
        ucc.removeAllUserScripts()
        let src = TrailerView.script
            .replacingOccurrences(of: "__RESUME__", with: String(format: "%.1f", resume))
            .replacingOccurrences(of: "__DEBUG__", with: Prefs.debug ? "true" : "false")
            .replacingOccurrences(of: "__AUTO__", with: advanced ? "true" : "false")
        ucc.addUserScript(WKUserScript(source: src, injectionTime: .atDocumentStart, forMainFrameOnly: false))
        web.loadHTMLString("", baseURL: nil)

        TrailerService.fetch(type: type, id: id, season: season, episode: episode) { [weak self] urlString in
            guard let self = self, self.token == mine else { return }
            if !self.advanced { self.spinner.stopAnimating() }
            guard var u = urlString, !u.isEmpty else {
                self.spinner.stopAnimating()
                self.hiddenMode = false
                self.errorLabel.isHidden = false
                return
            }
            if var c = URLComponents(string: u), let host = c.host,
               host.hasSuffix("youtube.com") || host.hasSuffix("youtube-nocookie.com") {
                var q = (c.queryItems ?? []).filter { !["playsinline", "fs", "autoplay", "start"].contains($0.name) }
                q.append(URLQueryItem(name: "playsinline", value: "0"))
                q.append(URLQueryItem(name: "fs", value: "1"))
                q.append(URLQueryItem(name: "autoplay", value: "1"))
                if resume > 5 { q.append(URLQueryItem(name: "start", value: String(Int(resume)))) }
                c.queryItems = q
                u = c.string ?? u
            }
            let safe = u.replacingOccurrences(of: "\"", with: "%22")
            let html = """
            <!doctype html><html><head><meta name="viewport" content="width=device-width,initial-scale=1">
            <style>html,body{margin:0;height:100%;background:#000}iframe{position:absolute;top:0;left:0;width:100%;height:100%;border:0}</style></head>
            <body><iframe src="\(safe)" allowfullscreen webkitallowfullscreen allow="autoplay; fullscreen; picture-in-picture; encrypted-media" referrerpolicy="origin"></iframe></body></html>
            """
            self.web.loadHTMLString(html, baseURL: URL(string: Config.embedOrigin))
        }
    }

    // MARK: - Playback reports from the injected script

    func userContentController(_ userContentController: WKUserContentController, didReceive message: WKScriptMessage) {
        guard let body = message.body as? [String: Any], let kind = body["k"] as? String else { return }
        let host = body["h"] as? String ?? "?"
        if kind == "p" {
            if let t = (body["t"] as? NSNumber)?.doubleValue, let d = (body["d"] as? NSNumber)?.doubleValue {
                onProgress?(t, d)
            }
        } else if kind == "t" {
            curTime = (body["t"] as? NSNumber)?.doubleValue ?? curTime
            curPaused = (body["p"] as? Bool) == true
            let d = (body["d"] as? NSNumber)?.doubleValue ?? 0
            if d > 0 { curDur = d }
            if advanced && !segFetched && curDur >= 45 && !switching {
                segFetched = true
                let mine = token, p = params
                SegmentService.fetch(type: p.type, id: p.id, season: p.season, episode: p.episode,
                                     durationSeconds: curDur) { [weak self] set in
                    guard let self = self, self.token == mine else { return }
                    self.segments = set
                    self.updateOverlay()
                }
            }
            updateOverlay()
        } else if kind == "sync" {
            CloudSync.shared.flushNow()          // played 3 s / paused / jumped and stayed 5 s: tell the account now
        } else if kind == "fs" {
            if (body["v"] as? NSNumber)?.intValue == 1 {
                fsSeen = true
                spinner.stopAnimating()
            } else if fsSeen && hiddenMode && !switching {
                // Viewer closed the native player: stop and go back to the details screen.
                stop()
                onClose?()
            }
        } else if kind == "dbg" {
            if (body["f"] as? Bool) == true {
                let t = (body["t"] as? NSNumber)?.doubleValue ?? 0
                let d = (body["d"] as? NSNumber)?.doubleValue ?? 0
                let paused = (body["p"] as? Bool) == true
                foundText = String(format: "video found · %.1f / %.0f s · %@ · %@", t, d, paused ? "paused" : "playing", host)
            } else {
                hosts.insert(host)
            }
            refreshDebug()
        }
    }

    // MARK: - Pop-up / redirect blocking

    func webView(_ webView: WKWebView, createWebViewWith configuration: WKWebViewConfiguration,
                 for navigationAction: WKNavigationAction, windowFeatures: WKWindowFeatures) -> WKWebView? {
        return nil   // never open a new window / tab / browser
    }

    func webView(_ webView: WKWebView, decidePolicyFor navigationAction: WKNavigationAction,
                 decisionHandler: @escaping (WKNavigationActionPolicy) -> Void) {
        guard let url = navigationAction.request.url else { decisionHandler(.cancel); return }
        let scheme = url.scheme?.lowercased() ?? ""
        if !["http", "https", "about", "data", "blob"].contains(scheme) { decisionHandler(.cancel); return }
        guard let target = navigationAction.targetFrame else { decisionHandler(.cancel); return }  // new-window request
        if target.isMainFrame {
            let base = URL(string: Config.embedOrigin)
            let isOurPage = scheme == "about" || (url.host == base?.host && (url.path.isEmpty || url.path == "/"))
            decisionHandler(isOurPage ? .allow : .cancel)   // blocks ad scripts redirecting the top page
        } else {
            decisionHandler(.allow)   // everything inside the player iframe (incl. its ads) works normally
        }
    }
}
