import UIKit

class GridViewController: UICollectionViewController, UICollectionViewDelegateFlowLayout {
    var items: [Item] = [] {
        didSet { if isViewLoaded { collectionView.reloadData(); updateEmpty() } }
    }
    var emptyText: String = "" {
        didSet { if isViewLoaded { updateEmpty() } }
    }
    private let emptyLabel = UILabel()

    init() {
        let l = UICollectionViewFlowLayout()
        l.sectionInset = UIEdgeInsets(top: 8, left: 20, bottom: 24, right: 20)
        l.minimumLineSpacing = 18
        l.minimumInteritemSpacing = 14
        super.init(collectionViewLayout: l)
    }
    required init?(coder: NSCoder) { fatalError() }

    override func viewDidLoad() {
        super.viewDidLoad()
        collectionView.backgroundColor = Theme.bg
        collectionView.alwaysBounceVertical = true
        collectionView.register(CardCell.self, forCellWithReuseIdentifier: CardCell.id)
        emptyLabel.textColor = Theme.secondary
        emptyLabel.textAlignment = .center
        emptyLabel.numberOfLines = 0
        emptyLabel.font = .systemFont(ofSize: 15)
        collectionView.backgroundView = emptyLabel
        updateEmpty()
    }

    private func updateEmpty() {
        emptyLabel.text = emptyText
        emptyLabel.isHidden = !items.isEmpty
    }

    override func viewWillTransition(to size: CGSize, with coordinator: UIViewControllerTransitionCoordinator) {
        super.viewWillTransition(to: size, with: coordinator)
        coordinator.animate(alongsideTransition: { _ in self.collectionView.collectionViewLayout.invalidateLayout() }, completion: nil)
    }

    override func collectionView(_ cv: UICollectionView, numberOfItemsInSection section: Int) -> Int { return items.count }
    override func collectionView(_ cv: UICollectionView, cellForItemAt indexPath: IndexPath) -> UICollectionViewCell {
        let cell = cv.dequeueReusableCell(withReuseIdentifier: CardCell.id, for: indexPath) as! CardCell
        cell.configure(items[indexPath.item], landscape: false)
        return cell
    }
    override func collectionView(_ cv: UICollectionView, didSelectItemAt indexPath: IndexPath) {
        presentDetail(items[indexPath.item])
    }
    func collectionView(_ cv: UICollectionView, layout l: UICollectionViewLayout, sizeForItemAt indexPath: IndexPath) -> CGSize {
        let spacing: CGFloat = 14
        let width = cv.bounds.width - 40 - view.safeAreaInsets.left - view.safeAreaInsets.right
        let cols = max(3, Int((width + spacing) / (140 * Theme.scale + spacing)))
        let w = floor((width - spacing * CGFloat(cols - 1)) / CGFloat(cols))
        return CGSize(width: w, height: w * 1.5 + 42)
    }
}

final class LibraryViewController: GridViewController {
    override func viewDidLoad() {
        super.viewDidLoad()
        navigationItem.title = "Library"
        addSettingsButton()          // the only place with the settings button
        emptyText = "Nothing in Up Next\nTap + on a title to add it here."
        items = Watchlist.shared.items
        NotificationCenter.default.addObserver(self, selector: #selector(refresh), name: Watchlist.didChange, object: nil)
    }
    override func viewWillAppear(_ animated: Bool) { super.viewWillAppear(animated); refresh() }
    @objc private func refresh() { items = Watchlist.shared.items }
}

final class SearchViewController: GridViewController, UISearchResultsUpdating {
    private let searchController = UISearchController(searchResultsController: nil)
    private var pending: DispatchWorkItem?
    private var token = 0

    override func viewDidLoad() {
        super.viewDidLoad()
        navigationItem.title = "Search"
        searchController.searchResultsUpdater = self
        searchController.obscuresBackgroundDuringPresentation = false
        searchController.searchBar.placeholder = "Shows, Movies, and More"
        searchController.searchBar.barStyle = Theme.barStyle
        navigationItem.searchController = searchController
        navigationItem.hidesSearchBarWhenScrolling = false
        definesPresentationContext = true
        run("")
    }

    func updateSearchResults(for searchController: UISearchController) {
        let q = (searchController.searchBar.text ?? "").trimmingCharacters(in: .whitespaces)
        pending?.cancel()
        let work = DispatchWorkItem { [weak self] in self?.run(q) }
        pending = work
        DispatchQueue.main.asyncAfter(deadline: .now() + 0.3, execute: work)
    }

    private func run(_ q: String) {
        token += 1
        let mine = token
        let path = q.isEmpty ? "/trending/all/day" : "/search/multi"
        let query: [String: String] = q.isEmpty ? [:] : ["query": q, "include_adult": "false"]
        API.shared.titles(path, query: query) { [weak self] res in
            guard let self = self, self.token == mine else { return }
            switch res {
            case .success(let titles):
                let list = titles.filter { $0.mediaType != "person" && $0.posterPath != nil }.map { Item($0, defaultType: nil) }
                self.emptyText = "No results for “\(q)”.\nCheck the spelling or try a different title."
                self.items = list
            case .failure(let e):
                self.emptyText = "Search failed\n\(e.localizedDescription)"
                self.items = []
            }
        }
    }
}
