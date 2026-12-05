import UIKit

struct RowSpec {
    let title: String
    let path: String
    let type: String?
    let landscape: Bool
}

/// Home / Movies / TV Shows: featured carousel + rails.
final class RailsViewController: UITableViewController {
    private let rows: [RowSpec]
    private let heading: String?
    private let isHome: Bool
    private var loaded: [[Item]] = []
    private var featured: [Item] = []
    private var sections: [(title: String, items: [Item], landscape: Bool)] = []
    private let header = FeaturedView()
    private let spinner = UIActivityIndicatorView(style: Theme.spinner)
    private let message = UILabel()

    init(rows: [RowSpec], heading: String?, isHome: Bool) {
        self.rows = rows
        self.heading = heading
        self.isHome = isHome
        super.init(style: .plain)
    }
    required init?(coder: NSCoder) { fatalError() }

    override func viewDidLoad() {
        super.viewDidLoad()
        navigationItem.title = heading
        tableView.backgroundColor = Theme.bg
        tableView.separatorStyle = .none
        tableView.allowsSelection = false
        if isHome { tableView.contentInsetAdjustmentBehavior = .never }
        header.onSelect = { [weak self] in self?.presentDetail($0) }

        let refresh = UIRefreshControl()
        refresh.tintColor = Theme.text
        refresh.addTarget(self, action: #selector(reload), for: .valueChanged)
        tableView.refreshControl = refresh

        message.textColor = Theme.secondary
        message.textAlignment = .center
        message.numberOfLines = 0
        message.font = .systemFont(ofSize: 15)
        let bgView = UIView()
        for v in [spinner, message] as [UIView] { bgView.addSubview(v) }
        spinner.translatesAutoresizingMaskIntoConstraints = false
        message.translatesAutoresizingMaskIntoConstraints = false
        NSLayoutConstraint.activate([
            spinner.centerXAnchor.constraint(equalTo: bgView.centerXAnchor),
            spinner.centerYAnchor.constraint(equalTo: bgView.centerYAnchor),
            message.centerXAnchor.constraint(equalTo: bgView.centerXAnchor),
            message.centerYAnchor.constraint(equalTo: bgView.centerYAnchor),
            message.leadingAnchor.constraint(equalTo: bgView.leadingAnchor, constant: 30),
            message.trailingAnchor.constraint(equalTo: bgView.trailingAnchor, constant: -30)
        ])
        tableView.backgroundView = bgView

        NotificationCenter.default.addObserver(self, selector: #selector(watchlistChanged),
                                               name: Watchlist.didChange, object: nil)
        NotificationCenter.default.addObserver(self, selector: #selector(watchlistChanged),
                                               name: ProgressStore.didChange, object: nil)
        spinner.startAnimating()
        reload()
    }

    @objc private func watchlistChanged() {
        if isViewLoaded, !loaded.isEmpty { rebuild() }
    }

    @objc private func reload() {
        message.text = nil
        let group = DispatchGroup()
        var results = [[Title]?](repeating: nil, count: rows.count)
        var lastError: Error?
        for (i, row) in rows.enumerated() {
            group.enter()
            API.shared.titles(row.path) { res in
                switch res {
                case .success(let t): results[i] = t
                case .failure(let e): lastError = e
                }
                group.leave()
            }
        }
        group.notify(queue: .main) { [weak self] in
            guard let self = self else { return }
            self.spinner.stopAnimating()
            self.tableView.refreshControl?.endRefreshing()
            if results.allSatisfy({ $0 == nil }) {
                self.message.text = "Can’t load titles\nCheck your connection.\n\(lastError?.localizedDescription ?? "")"
                return
            }
            var all: [[Item]] = []
            for (i, row) in self.rows.enumerated() {
                let titles = (results[i] ?? []).filter { $0.mediaType != "person" }
                all.append(titles.map { Item($0, defaultType: row.type) })
            }
            self.loaded = all
            let first = (results[0] ?? []).filter { $0.posterPath != nil && !($0.overview ?? "").isEmpty && $0.mediaType != "person" }
            self.featured = first.prefix(6).map { Item($0, defaultType: self.rows[0].type) }
            self.rebuild()
        }
    }

    private func rebuild() {
        var s: [(title: String, items: [Item], landscape: Bool)] = []
        let cw = isHome ? ProgressStore.shared.continueWatching().map { $0.cardItem } : []
        if !cw.isEmpty { s.append((title: "Continue Watching", items: cw, landscape: true)) }
        let upNext = Watchlist.shared.items.filter { $0.poster != nil }
        if isHome, !upNext.isEmpty { s.append((title: "Up Next", items: upNext, landscape: false)) }
        for (i, row) in rows.enumerated() where i < loaded.count {
            let items = loaded[i].filter { row.landscape ? $0.back != nil : $0.poster != nil }
            s.append((title: row.title, items: items, landscape: row.landscape))
        }
        sections = s
        header.items = featured
        tableView.tableHeaderView = featured.isEmpty ? nil : header
        tableView.reloadData()
    }

    override func viewDidLayoutSubviews() {
        super.viewDidLayoutSubviews()
        if tableView.tableHeaderView === header {
            let w = tableView.bounds.width
            let size = CGSize(width: w, height: FeaturedView.height(for: w))
            if header.frame.size != size {
                header.frame = CGRect(origin: .zero, size: size)
                tableView.tableHeaderView = header
            }
        }
        if isHome {
            tableView.contentInset.bottom = view.safeAreaInsets.bottom
            tableView.scrollIndicatorInsets.bottom = view.safeAreaInsets.bottom
        }
    }

    override func viewWillTransition(to size: CGSize, with coordinator: UIViewControllerTransitionCoordinator) {
        super.viewWillTransition(to: size, with: coordinator)
        coordinator.animate(alongsideTransition: { _ in self.tableView.reloadData() }, completion: nil)
    }

    override func tableView(_ tv: UITableView, numberOfRowsInSection section: Int) -> Int { return sections.count }
    override func tableView(_ tv: UITableView, heightForRowAt indexPath: IndexPath) -> CGFloat {
        return RailView.height(landscape: sections[indexPath.row].landscape)
    }
    override func tableView(_ tv: UITableView, cellForRowAt indexPath: IndexPath) -> UITableViewCell {
        let s = sections[indexPath.row]
        let id = s.landscape ? "rail-l" : "rail-p"
        let cell = (tv.dequeueReusableCell(withIdentifier: id) as? RailTableCell)
            ?? RailTableCell(landscape: s.landscape, reuseIdentifier: id)
        cell.rail.title = s.title + "  ›"
        cell.rail.items = s.items
        cell.rail.onSelect = { [weak self] in self?.presentDetail($0) }
        return cell
    }
}
