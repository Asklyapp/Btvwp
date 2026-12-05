import UIKit
import Starscream

/// One queued change that still has to reach the server (kept on disk, so it survives offline / relaunch).
struct CloudOp: Codable {
    var uid = UUID().uuidString
    var kind: String            // add, remove, progress, clear
    var type = ""
    var id = 0
    var season: Int?
    var episode: Int?
    var position = 0.0
    var duration = 0.0
    init(kind: String) { self.kind = kind }
}

/// Keeps Up Next + watch history in step with the BlueBerry ID account.
///
/// - Everything is saved locally first; the server is told in the background.
/// - Progress is sent 3 s after playback starts, right away on pause / close / app background, 5 s after a
///   jump (fast-forward / rewind) is left alone, and then at most every 5 minutes while playing.
/// - Every server change carries a version number; a device only asks for rows newer than its version.
/// - Realtime (a WebSocket) tells open devices when a version moves; a slow poll covers the gaps.
/// Everything runs on the main thread.
final class CloudSync {
    static let shared = CloudSync()
    static let statusDidChange = Notification.Name("CloudStatusDidChange")

    private(set) var status = "Off" {
        didSet { NotificationCenter.default.post(name: CloudSync.statusDidChange, object: nil) }
    }

    private let ud = UserDefaults.standard
    private let realtime = TVRealtime()
    private var queue: [CloudOp] = []
    private var pumping = false
    private var retryScheduled = false
    private var idleCallbacks: [() -> Void] = []
    private var pullingLib = false, pullingRec = false
    private var againLib = false, againRec = false
    private var unsent = Set<String>()
    private var latest: [String: WatchProgress] = [:]
    private var lastPush: [String: Date] = [:]
    private var lastPos: [String: Double] = [:]
    private var failures: [String: Int] = [:]
    private var pollTimer: Timer?
    private var active = false

    private var libVersion: Int64 {
        get { return Int64(ud.integer(forKey: "tv.libVersion")) }
        set { ud.set(Int(newValue), forKey: "tv.libVersion") }
    }
    private var recVersion: Int64 {
        get { return Int64(ud.integer(forKey: "tv.recVersion")) }
        set { ud.set(Int(newValue), forKey: "tv.recVersion") }
    }
    private var signedIn: Bool { return AccountStore.shared.isSignedIn }

    private let queueURL = FileManager.default
        .urls(for: .documentDirectory, in: .userDomainMask)[0].appendingPathComponent("cloud_queue.json")

    private init() {
        if let d = try? Data(contentsOf: queueURL), let q = try? JSONDecoder().decode([CloudOp].self, from: d) { queue = q }
        realtime.onStatus = { [weak self] s in self?.status = s }
        realtime.onJoined = { [weak self] in self?.pullAll(); self?.pump() }
        realtime.onChange = { [weak self] lib, rec in self?.remoteChanged(lib: lib, rec: rec) }
        NotificationCenter.default.addObserver(self, selector: #selector(progressStoreChanged),
                                               name: ProgressStore.didChange, object: nil)
    }

    private static func tkey(_ type: String, _ id: Int) -> String { return "\(type)-\(id)" }
    private func nz(_ i: Int?) -> Any { if let i = i { return i }; return NSNull() }

    // MARK: - App lifecycle

    func appDidBecomeActive() {
        active = true
        guard signedIn else { status = "Signed out"; return }
        realtime.start()
        if ud.bool(forKey: "tv.needsImport") { importLocal() } else { pullAll() }
        pump()
        pollTimer?.invalidate()
        pollTimer = Timer.scheduledTimer(withTimeInterval: 45, repeats: true) { [weak self] _ in self?.poll() }
    }

    func appDidEnterBackground(_ done: @escaping () -> Void) {
        active = false
        pollTimer?.invalidate(); pollTimer = nil
        flushProgress()
        realtime.stop()
        whenIdle(done)
    }

    /// Slow safety net: send whatever is waiting, and look for changes if the live connection is down.
    private func poll() {
        guard signedIn else { return }
        pump()
        if !realtime.isLive { pullAll() }
    }

    func accountDidChange() {
        queue = []; saveQueue()
        unsent = []; latest = [:]; lastPush = [:]; lastPos = [:]; failures = [:]
        libVersion = 0; recVersion = 0
        realtime.stop()
        if signedIn {
            ud.set(true, forKey: "tv.needsImport")
            if active { realtime.start() }
            importLocal()
        } else {
            ud.set(false, forKey: "tv.needsImport")
            status = "Signed out"
        }
    }

    /// Settings → "Sync Now".
    func syncNow() {
        guard signedIn else { return }
        pump()
        if ud.bool(forKey: "tv.needsImport") { importLocal() } else { pullAll() }
    }

    // MARK: - Changes made on this device

    func library(_ item: Item, added: Bool) {
        guard signedIn else { return }
        var op = CloudOp(kind: added ? "add" : "remove")
        op.type = item.type
        op.id = item.id
        enqueue(op)
    }

    func historyCleared() {
        unsent = []; latest = [:]
        guard signedIn else { return }
        enqueue(CloudOp(kind: "clear"))
    }

    /// Called every few seconds while playing. Cheap: only decides whether it is time to tell the server.
    func progress(_ p: WatchProgress) {
        guard signedIn else { return }
        let k = CloudSync.tkey(p.item.type, p.item.id)
        latest[k] = p
        unsent.insert(k)
        // The player asks for an immediate send (flushNow) when playback starts (after 3 s), pauses or jumps (after 5 s).
        // On top of that: while playing, at most every 5 minutes.
        if let last = lastPush[k] {
            let moved = abs(p.position - (lastPos[k] ?? 0))
            if Date().timeIntervalSince(last) >= 300 && moved >= 30 { queueProgress(k) }
        }
    }

    /// Send the latest position of everything not yet sent, right now.
    func flushNow() { flushProgress() }

    @objc private func progressStoreChanged() { flushProgress() }

    /// Playback ended / paused / app backgrounded: send the latest position of everything not yet sent.
    private func flushProgress() {
        for k in unsent { queueProgress(k) }
    }

    private func queueProgress(_ k: String) {
        guard let p = latest[k] else { unsent.remove(k); return }
        unsent.remove(k)
        lastPush[k] = Date()
        lastPos[k] = p.position
        var op = CloudOp(kind: "progress")
        op.type = p.item.type; op.id = p.item.id
        op.season = p.season; op.episode = p.episode
        op.position = p.position; op.duration = p.duration
        enqueue(op)
    }

    // MARK: - Queue

    private func enqueue(_ op: CloudOp) {
        switch op.kind {
        case "progress":
            queue.removeAll { $0.kind == "progress" && $0.type == op.type && $0.id == op.id }
        case "clear":
            queue.removeAll { $0.kind == "progress" || $0.kind == "clear" }
        default: break
        }
        queue.append(op)
        saveQueue()
        pump()
    }

    private func saveQueue() {
        if let d = try? JSONEncoder().encode(queue) { try? d.write(to: queueURL, options: .atomic) }
    }

    private func pump() {
        guard signedIn, !pumping else { return }
        guard !queue.isEmpty else { finishIdle(); return }
        pumping = true
        sendNext()
    }

    private func sendNext() {
        guard signedIn, let op = queue.first else { pumping = false; finishIdle(); return }
        let (fn, body) = request(for: op)
        AccountStore.shared.rpc(fn, body) { [weak self] res in
            guard let self = self else { return }
            switch res {
            case .success(let o):
                self.ack(op, o)
                self.queue.removeAll { $0.uid == op.uid }
                self.saveQueue()
                self.sendNext()
            case .failure(let e):
                if e.isPermanent {                                  // bad data: drop it, carry on
                    self.queue.removeAll { $0.uid == op.uid }
                    self.saveQueue()
                    self.sendNext()
                    return
                }
                self.pumping = false
                self.finishIdle()
                self.scheduleRetry()
            }
        }
    }

    private func scheduleRetry() {
        guard !retryScheduled else { return }
        retryScheduled = true
        DispatchQueue.main.asyncAfter(deadline: .now() + 45) { [weak self] in
            self?.retryScheduled = false
            self?.pump()
        }
    }

    private func request(for op: CloudOp) -> (String, [String: Any]) {
        switch op.kind {
        case "add": return ("add_to_tv_library", ["p_type": op.type, "p_tmdb_id": op.id])
        case "remove": return ("remove_from_tv_library", ["p_type": op.type, "p_tmdb_id": op.id])
        case "progress":
            return ("record_tv_progress", ["p_type": op.type, "p_tmdb_id": op.id,
                                           "p_season": nz(op.season), "p_episode": nz(op.episode),
                                           "p_position": Int(op.position), "p_duration": Int(op.duration)])
        default: return ("clear_tv_recents", [:])
        }
    }

    private func ack(_ op: CloudOp, _ o: [String: Any]) {
        switch op.kind {
        case "add", "remove":
            if o.bool("ok") == false {
                if o.string("error") == "library_full" {
                    Watchlist.shared.applyRemote(adds: [], removes: [(type: op.type, id: op.id)], replaceAll: false, keep: [])
                    showAlert("Up Next is full", "You can keep up to \(Watchlist.maxItems) titles. Remove one to add another.")
                }
            } else if let v = o.int64("version"), v == libVersion + 1 {
                libVersion = v          // nothing else happened elsewhere in between
            }
        default:
            if let v = o.int64("version"), v == recVersion + 1 { recVersion = v }
        }
    }

    /// Calls `done` once nothing is waiting to be sent (or after a short while).
    private func whenIdle(_ done: @escaping () -> Void) {
        if !signedIn || (queue.isEmpty && !pumping) { done(); return }
        var fired = false
        let once: () -> Void = { if !fired { fired = true; done() } }
        idleCallbacks.append(once)
        DispatchQueue.main.asyncAfter(deadline: .now() + 12, execute: once)
        pump()
    }

    private func finishIdle() {
        let cbs = idleCallbacks
        idleCallbacks = []
        for cb in cbs { cb() }
    }

    // MARK: - First sign-in: merge this device into the account

    /// Uploads what is on this device (Up Next + latest position per title), then loads the account's data.
    func importLocal() {
        guard signedIn else { return }
        ud.set(true, forKey: "tv.needsImport")
        let lib: [[String: Any]] = Watchlist.shared.items.prefix(Watchlist.maxItems).map {
            ["type": $0.type, "tmdb_id": $0.id]
        }
        var rec: [[String: Any]] = []
        for p in ProgressStore.shared.latestPerTitle() where p.position > 0 {
            rec.append(["type": p.item.type, "tmdb_id": p.item.id, "season": nz(p.season), "episode": nz(p.episode),
                        "position": Int(p.position), "duration": Int(p.duration),
                        "updated_at": p.updated.timeIntervalSince1970])
        }
        AccountStore.shared.rpc("tv_import", ["p_library": lib, "p_recents": rec]) { [weak self] res in
            if case .success(let o) = res, o.bool("ok") == true { self?.ud.set(false, forKey: "tv.needsImport") }
            self?.pullAll()
        }
    }

    // MARK: - Changes made on other devices

    private func remoteChanged(lib: Int64, rec: Int64) {
        DispatchQueue.main.asyncAfter(deadline: .now() + 0.4) { [weak self] in      // let our own answer land first
            guard let self = self else { return }
            if lib > self.libVersion { self.pullLibrary() }
            if rec > self.recVersion { self.pullRecents() }
        }
    }

    func pullAll() {
        pullLibrary()
        pullRecents()
    }

    private func knownItem(_ type: String, _ id: Int) -> Item? {
        if let i = Watchlist.shared.items.first(where: { $0.type == type && $0.id == id }) { return i }
        return ProgressStore.shared.entries.first(where: { $0.item.type == type && $0.item.id == id })?.item
    }

    /// Looks up titles we don't have yet (the server only stores ids). `allOK` is false if a lookup failed.
    private func hydrate(_ keys: [(type: String, id: Int)], done: @escaping ([String: Item], Bool) -> Void) {
        var out: [String: Item] = [:]
        var missing: [(type: String, id: Int)] = []
        for k in keys {
            if let i = knownItem(k.type, k.id) { out[CloudSync.tkey(k.type, k.id)] = i } else { missing.append(k) }
        }
        var allOK = true
        func step(_ start: Int) {
            if start >= missing.count { done(out, allOK); return }
            let chunk = Array(missing[start..<min(start + 6, missing.count)])
            let group = DispatchGroup()
            for k in chunk {
                group.enter()
                API.shared.get("/\(k.type)/\(k.id)", as: Detail.self) { res in
                    let key = CloudSync.tkey(k.type, k.id)
                    switch res {
                    case .success(let d):
                        out[key] = Item(detail: d, type: k.type)
                    case .failure:
                        let n = (self.failures[key] ?? 0) + 1
                        self.failures[key] = n
                        if n < 3 { allOK = false }          // after 3 tries give up on this one (e.g. removed from TMDB)
                    }
                    group.leave()
                }
            }
            group.notify(queue: .main) { step(start + 6) }
        }
        step(0)
    }

    private func pendingKeys(kind: String) -> Set<String> {
        return Set(queue.filter { $0.kind == kind }.map { CloudSync.tkey($0.type, $0.id) })
    }

    private func pullLibrary() {
        guard signedIn else { return }
        if pullingLib { againLib = true; return }
        pullingLib = true
        AccountStore.shared.rpc("get_tv_library", ["p_since": libVersion]) { [weak self] res in
            guard let self = self else { return }
            guard case .success(let o) = res, o.bool("ok") == true else { self.finishLibraryPull(); return }
            let ver = o.int64("version") ?? 0
            let reset = o.bool("reset") ?? false
            var adds: [(type: String, id: Int)] = []
            var removes: [(type: String, id: Int)] = []
            for row in o.array("items") {
                guard let t = row.string("type"), let id = row.int("tmdb_id") else { continue }
                if row.bool("removed") == true { removes.append((type: t, id: id)) } else { adds.append((type: t, id: id)) }
            }
            self.hydrate(adds) { items, allOK in
                var list: [Item] = []
                for a in adds { if let i = items[CloudSync.tkey(a.type, a.id)] { list.append(i) } }
                Watchlist.shared.applyRemote(adds: list, removes: removes, replaceAll: reset, keep: self.pendingKeys(kind: "add"))
                if allOK { self.libVersion = ver }
                self.finishLibraryPull()
            }
        }
    }

    private func finishLibraryPull() {
        pullingLib = false
        if againLib { againLib = false; pullLibrary() }
    }

    private func pullRecents() {
        guard signedIn else { return }
        if pullingRec { againRec = true; return }
        pullingRec = true
        AccountStore.shared.rpc("get_tv_recents", ["p_since": recVersion]) { [weak self] res in
            guard let self = self else { return }
            guard case .success(let o) = res, o.bool("ok") == true else { self.finishRecentsPull(); return }
            let ver = o.int64("version") ?? 0
            let reset = o.bool("reset") ?? false
            let rows = o.array("items")
            var keys: [(type: String, id: Int)] = []
            for row in rows {
                if let t = row.string("type"), let id = row.int("tmdb_id") { keys.append((type: t, id: id)) }
            }
            self.hydrate(keys) { items, allOK in
                var list: [WatchProgress] = []
                for row in rows {
                    guard let t = row.string("type"), let id = row.int("tmdb_id"),
                          let item = items[CloudSync.tkey(t, id)] else { continue }
                    list.append(WatchProgress(item: item, season: row.int("season"), episode: row.int("episode"),
                                              position: row.double("position") ?? 0, duration: row.double("duration") ?? 0,
                                              updated: Date(timeIntervalSince1970: row.double("updated_at") ?? Date().timeIntervalSince1970)))
                }
                let keep = self.pendingKeys(kind: "progress").union(self.unsent)
                ProgressStore.shared.applyRemote(list, replaceAll: reset, keepTitles: keep)
                if allOK { self.recVersion = ver }
                self.finishRecentsPull()
            }
        }
    }

    private func finishRecentsPull() {
        pullingRec = false
        if againRec { againRec = false; pullRecents() }
    }

    // MARK: - Alerts

    private func showAlert(_ title: String, _ message: String) {
        var top = UIApplication.shared.keyWindow?.rootViewController
        while let p = top?.presentedViewController { top = p }
        guard let vc = top else { return }
        let a = UIAlertController(title: title, message: message, preferredStyle: .alert)
        a.addAction(UIAlertAction(title: "OK", style: .default))
        vc.present(a, animated: true)
    }
}

// MARK: - Realtime (Supabase Realtime over a WebSocket; Starscream so it also works on iOS 12)

/// Listens to this account's `tv_state` row. Its two counters move on every change from any device.
final class TVRealtime {
    private(set) var isLive = false
    var onStatus: ((String) -> Void)?
    var onJoined: (() -> Void)?
    var onChange: ((Int64, Int64) -> Void)?

    private let topic = "realtime:tv-state"
    private var socket: WebSocket?
    private var heartbeat: Timer?
    private var wanted = false
    private var retry = 1.0
    private var ref = 0
    private var generation = 0
    private var sentToken = ""

    func start() {
        wanted = true
        guard socket == nil else { return }
        connect()
    }

    func stop() {
        wanted = false
        teardown()
        onStatus?("Off")
    }

    private func teardown() {
        generation += 1
        isLive = false
        heartbeat?.invalidate(); heartbeat = nil
        socket?.onEvent = nil
        socket?.disconnect()
        socket = nil
    }

    private func connect() {
        guard wanted, let uid = AccountStore.shared.userID else { return }
        onStatus?("Connecting…")
        generation += 1
        let gen = generation
        AccountStore.shared.validToken { [weak self] res in
            guard let self = self, self.wanted, gen == self.generation, self.socket == nil else { return }
            guard case .success(let token) = res else { self.scheduleReconnect(); return }
            let base = Config.idURL.replacingOccurrences(of: "https://", with: "wss://")
            guard let url = URL(string: "\(base)/realtime/v1/websocket?apikey=\(Config.idKey)&vsn=1.0.0") else { return }
            var req = URLRequest(url: url)
            req.timeoutInterval = 10
            let ws = WebSocket(request: req)
            ws.onEvent = { [weak self] event in
                guard let self = self, gen == self.generation else { return }
                self.handle(event, uid: uid, token: token)
            }
            self.socket = ws
            ws.connect()
        }
    }

    private func scheduleReconnect() {
        guard wanted else { return }
        teardown()
        let delay = retry
        retry = min(retry * 2, 30)
        onStatus?("Reconnecting…")
        DispatchQueue.main.asyncAfter(deadline: .now() + delay) { [weak self] in
            guard let self = self, self.wanted, self.socket == nil else { return }
            self.connect()
        }
    }

    private func handle(_ event: WebSocketEvent, uid: String, token: String) {
        switch event {
        case .connected:
            sentToken = token
            send(topic: topic, event: "phx_join", payload: [
                "config": [
                    "broadcast": ["ack": false, "self": false],
                    "presence": ["key": ""],
                    "postgres_changes": [["event": "*", "schema": "public", "table": "tv_state",
                                          "filter": "user_id=eq.\(uid)"]],
                    "private": false
                ],
                "access_token": token
            ])
            heartbeat?.invalidate()
            heartbeat = Timer.scheduledTimer(withTimeInterval: 25, repeats: true) { [weak self] _ in self?.beat() }
        case .text(let s):
            handleMessage(s)
        case .disconnected, .cancelled, .error:
            scheduleReconnect()
        default:
            break
        }
    }

    private func beat() {
        send(topic: "phoenix", event: "heartbeat", payload: [:])
        AccountStore.shared.validToken { [weak self] res in      // keep the socket authorised after a token refresh
            guard let self = self, case .success(let t) = res, t != self.sentToken else { return }
            self.sentToken = t
            self.send(topic: self.topic, event: "access_token", payload: ["access_token": t])
        }
    }

    private func send(topic: String, event: String, payload: [String: Any]) {
        ref += 1
        let o: [String: Any] = ["topic": topic, "event": event, "payload": payload, "ref": String(ref)]
        guard let d = try? JSONSerialization.data(withJSONObject: o),
              let s = String(data: d, encoding: .utf8) else { return }
        socket?.write(string: s)
    }

    private func handleMessage(_ s: String) {
        guard let d = s.data(using: .utf8),
              let o = (try? JSONSerialization.jsonObject(with: d)) as? [String: Any] else { return }
        let event = o["event"] as? String ?? ""
        let payload = o["payload"] as? [String: Any] ?? [:]
        switch event {
        case "phx_reply":
            guard (o["topic"] as? String) == topic else { return }
            if (payload["status"] as? String) == "ok" {
                retry = 1
                onStatus?("Joined, waiting for the server…")
                onJoined?()                         // (re)connected: catch up on anything missed
            } else {
                onStatus?("Join refused")
                scheduleReconnect()
            }
        case "phx_error", "phx_close":
            if (o["topic"] as? String) == topic { scheduleReconnect() }
        case "system":
            if (payload["status"] as? String) == "ok" {
                isLive = true
                onStatus?("Live ✓")
            } else if (payload["status"] as? String) == "error" {
                isLive = false
                onStatus?("Server error: \(payload["message"] as? String ?? "")")
            }
        case "postgres_changes":
            guard let rec = (payload["data"] as? [String: Any])?["record"] as? [String: Any] else { return }
            let lib = (rec["library_version"] as? NSNumber)?.int64Value ?? 0
            let recents = (rec["recents_version"] as? NSNumber)?.int64Value ?? 0
            onChange?(lib, recents)
        default:
            break
        }
    }
}
