import Foundation

/// Local, offline "Up Next" list stored as JSON in Documents.
final class Watchlist {
    static let shared = Watchlist()
    static let didChange = Notification.Name("WatchlistDidChange")
    /// Up Next holds at most this many titles.
    static let maxItems = 300

    private(set) var items: [Item] = []
    private let url: URL = FileManager.default
        .urls(for: .documentDirectory, in: .userDomainMask)[0]
        .appendingPathComponent("watchlist.json")

    private init() {
        if let data = try? Data(contentsOf: url),
           let list = try? JSONDecoder().decode([Item].self, from: data) {
            items = list
        }
    }

    func contains(_ item: Item) -> Bool {
        return items.contains { $0.id == item.id && $0.type == item.type }
    }

    func toggle(_ item: Item) {
        let added: Bool
        if let idx = items.firstIndex(where: { $0.id == item.id && $0.type == item.type }) {
            items.remove(at: idx)
            added = false
        } else {
            if items.count >= Watchlist.maxItems { return }
            items.insert(item, at: 0)
            added = true
        }
        persist()
        CloudSync.shared.library(item, added: added)
    }

    /// Changes that arrived from the account (no echo back to the server).
    func applyRemote(adds: [Item], removes: [(type: String, id: Int)], replaceAll: Bool, keep: Set<String>) {
        func key(_ i: Item) -> String { return "\(i.type)-\(i.id)" }
        var list = items
        if replaceAll {
            let addKeys = Set(adds.map { key($0) })
            let pending = items.filter { keep.contains(key($0)) && !addKeys.contains(key($0)) }
            list = pending + adds
        } else {
            for r in removes { list.removeAll { $0.type == r.type && $0.id == r.id } }
            var fresh: [Item] = []
            for a in adds where !list.contains(where: { $0.type == a.type && $0.id == a.id }) { fresh.append(a) }
            list.insert(contentsOf: fresh, at: 0)
        }
        if list.count > Watchlist.maxItems { list = Array(list.prefix(Watchlist.maxItems)) }
        items = list
        persist()
    }

    /// Adds items that aren't already in the list (used by import). Returns how many were added.
    @discardableResult
    func merge(_ list: [Item]) -> Int {
        var added = 0
        for i in list where !contains(i) && items.count < Watchlist.maxItems { items.append(i); added += 1 }
        if added > 0 { persist() }
        return added
    }

    private func persist() {
        if let data = try? JSONEncoder().encode(items) { try? data.write(to: url, options: .atomic) }
        NotificationCenter.default.post(name: Watchlist.didChange, object: nil)
    }
}
