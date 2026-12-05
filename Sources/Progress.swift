import Foundation

enum Format {
    static func time(_ seconds: Double) -> String {
        let s = max(0, Int(seconds))
        let h = s / 3600, m = (s % 3600) / 60, sec = s % 60
        return h > 0 ? String(format: "%d:%02d:%02d", h, m, sec) : String(format: "%d:%02d", m, sec)
    }
}

/// Playback position for one title (movie) or one episode (TV).
struct WatchProgress: Codable, Equatable {
    let item: Item
    var season: Int?
    var episode: Int?
    var position: Double
    var duration: Double
    var updated: Date

    var finished: Bool { return duration > 0 && position / duration >= 0.9 }
    var key: String { return ProgressStore.key(item, season, episode) }

    /// Card for the "Continue Watching" row.
    var cardItem: Item {
        var label = Format.time(position)
        if item.type == "tv", let s = season, let e = episode { label = "S\(s) E\(e) · " + label }
        return item.with(sub: label)
    }
}

final class ProgressStore {
    static let shared = ProgressStore()
    static let didChange = Notification.Name("ProgressDidChange")

    private(set) var entries: [WatchProgress] = []
    private let url: URL = FileManager.default
        .urls(for: .documentDirectory, in: .userDomainMask)[0]
        .appendingPathComponent("progress.json")
    private let encoder: JSONEncoder = { let e = JSONEncoder(); e.dateEncodingStrategy = .iso8601; return e }()
    private let decoder: JSONDecoder = { let d = JSONDecoder(); d.dateDecodingStrategy = .iso8601; return d }()

    static func key(_ item: Item, _ season: Int?, _ episode: Int?) -> String {
        return "\(item.type)-\(item.id)-\(season ?? 0)-\(episode ?? 0)"
    }

    private init() {
        if let data = try? Data(contentsOf: url), let list = try? decoder.decode([WatchProgress].self, from: data) {
            entries = list
        }
    }

    func entry(for item: Item, season: Int?, episode: Int?) -> WatchProgress? {
        let k = ProgressStore.key(item, season, episode)
        return entries.first { $0.key == k }
    }

    /// Most recently watched entry for a title (any episode).
    func latest(for item: Item) -> WatchProgress? {
        return entries.filter { $0.item.id == item.id && $0.item.type == item.type }.max { $0.updated < $1.updated }
    }

    /// Newest unfinished entry per title, most recent first.
    func continueWatching() -> [WatchProgress] {
        var best: [String: WatchProgress] = [:]
        for p in entries {
            let k = "\(p.item.type)-\(p.item.id)"
            if let cur = best[k], cur.updated >= p.updated { continue }
            best[k] = p
        }
        return best.values.filter { !$0.finished && $0.position > 30 }.sorted { $0.updated > $1.updated }
    }

    /// Called every few seconds while playing. Saves silently; call notify() when playback ends.
    func update(item: Item, season: Int?, episode: Int?, position: Double, duration: Double) {
        guard duration > 0, position.isFinite, duration.isFinite else { return }
        let p = WatchProgress(item: item, season: season, episode: episode, position: position, duration: duration, updated: Date())
        if let idx = entries.firstIndex(where: { $0.key == p.key }) { entries[idx] = p } else { entries.append(p) }
        trim()
        save()
        CloudSync.shared.progress(p)
    }

    static let maxTitles = 100

    private func titleKey(_ p: WatchProgress) -> String { return "\(p.item.type)-\(p.item.id)" }

    /// Keeps only the 100 most recently watched titles.
    private func trim() {
        var newest: [String: Date] = [:]
        for p in entries {
            let k = titleKey(p)
            if let d = newest[k], d >= p.updated { continue }
            newest[k] = p.updated
        }
        if newest.count <= ProgressStore.maxTitles { return }
        let keep = Set(newest.sorted { $0.value > $1.value }.prefix(ProgressStore.maxTitles).map { $0.key })
        entries = entries.filter { keep.contains(titleKey($0)) }
    }

    /// The newest entry of every title (what the account stores: one row per title).
    func latestPerTitle() -> [WatchProgress] {
        var best: [String: WatchProgress] = [:]
        for p in entries {
            let k = titleKey(p)
            if let cur = best[k], cur.updated >= p.updated { continue }
            best[k] = p
        }
        return Array(best.values)
    }

    /// Rows that arrived from the account. `replaceAll` = the server says "this is the whole list".
    func applyRemote(_ list: [WatchProgress], replaceAll: Bool, keepTitles: Set<String>) {
        if replaceAll { entries = entries.filter { keepTitles.contains(titleKey($0)) } }
        for p in list {
            if let idx = entries.firstIndex(where: { $0.key == p.key }) {
                if p.updated > entries[idx].updated { entries[idx] = p }
            } else {
                entries.append(p)
            }
        }
        trim()
        save()
        notify()
    }

    func merge(_ list: [WatchProgress]) -> Int {
        var changed = 0
        for p in list {
            if let idx = entries.firstIndex(where: { $0.key == p.key }) {
                if p.updated > entries[idx].updated { entries[idx] = p; changed += 1 }
            } else { entries.append(p); changed += 1 }
        }
        if changed > 0 { save(); notify() }
        return changed
    }

    func clear() { entries = []; save(); notify(); CloudSync.shared.historyCleared() }
    func notify() { NotificationCenter.default.post(name: ProgressStore.didChange, object: nil) }

    private func save() {
        if let data = try? encoder.encode(entries) { try? data.write(to: url, options: .atomic) }
    }
}
