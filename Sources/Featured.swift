import UIKit

final class FeatureCell: UICollectionViewCell {
    static let id = "FeatureCell"
    private let image = RemoteImageView()
    private let fade = GradientView(colors: [UIColor.black.withAlphaComponent(0), UIColor.black.withAlphaComponent(0.85)])
    private let kind = UILabel()
    private let titleLabel = UILabel()
    private let blurb = UILabel()

    override init(frame: CGRect) {
        super.init(frame: frame)
        image.contentMode = .scaleAspectFill
        image.clipsToBounds = true
        image.backgroundColor = Theme.card
        kind.font = .systemFont(ofSize: 12, weight: .semibold)
        kind.textColor = Theme.secondary
        titleLabel.font = .systemFont(ofSize: 32, weight: .bold)
        titleLabel.textColor = .white
        titleLabel.numberOfLines = 2
        titleLabel.adjustsFontSizeToFitWidth = true
        titleLabel.minimumScaleFactor = 0.7
        blurb.font = .systemFont(ofSize: 14)
        blurb.textColor = UIColor(white: 1, alpha: 0.8)
        blurb.numberOfLines = 2
        [image, fade, kind, titleLabel, blurb].forEach { contentView.addSubview($0) }
    }
    required init?(coder: NSCoder) { fatalError() }

    func configure(_ item: Item, usePoster: Bool) {
        image.set(path: usePoster ? (item.poster ?? item.back) : (item.back ?? item.poster), size: usePoster ? "w780" : "w1280")
        kind.text = (item.type == "tv" ? "TV SHOW" : "MOVIE") + (item.year.isEmpty ? "" : " · " + item.year)
        titleLabel.text = item.title
        blurb.text = item.overview
    }

    override func layoutSubviews() {
        super.layoutSubviews()
        let b = bounds
        image.frame = b
        fade.frame = CGRect(x: 0, y: b.height * 0.4, width: b.width, height: b.height * 0.6)
        let pad: CGFloat = 20, w = b.width - pad * 2
        blurb.frame = CGRect(x: pad, y: b.height - 80, width: w, height: 40)
        titleLabel.frame = CGRect(x: pad, y: b.height - 80 - 44, width: w, height: 40)
        kind.frame = CGRect(x: pad, y: b.height - 80 - 44 - 18, width: w, height: 16)
    }
}

final class FeaturedView: UIView, UICollectionViewDataSource, UICollectionViewDelegateFlowLayout {
    var items: [Item] = [] {
        didSet { collection.reloadData(); pager.numberOfPages = items.count }
    }
    var onSelect: ((Item) -> Void)?
    private let layout: UICollectionViewFlowLayout
    private let collection: UICollectionView
    private let pager = UIPageControl()
    private var page = 0
    private var lastWidth: CGFloat = 0

    static func height(for width: CGFloat) -> CGFloat {
        return width > 700 ? width * 0.5 : min(width * 1.2, 560)
    }

    override init(frame: CGRect) {
        let l = UICollectionViewFlowLayout()
        layout = l
        collection = UICollectionView(frame: .zero, collectionViewLayout: l)
        super.init(frame: frame)
        layout.scrollDirection = .horizontal
        layout.minimumLineSpacing = 0
        layout.minimumInteritemSpacing = 0
        collection.backgroundColor = .black
        collection.isPagingEnabled = true
        collection.showsHorizontalScrollIndicator = false
        collection.dataSource = self
        collection.delegate = self
        collection.register(FeatureCell.self, forCellWithReuseIdentifier: FeatureCell.id)
        pager.isUserInteractionEnabled = false
        addSubview(collection)
        addSubview(pager)
    }

    required init?(coder: NSCoder) { fatalError() }

    override func layoutSubviews() {
        super.layoutSubviews()
        collection.frame = bounds
        pager.frame = CGRect(x: 0, y: bounds.height - 22, width: bounds.width, height: 18)
        if bounds.width != lastWidth {
            lastWidth = bounds.width
            layout.invalidateLayout()
            collection.contentOffset = CGPoint(x: CGFloat(page) * bounds.width, y: 0)
        }
    }

    func collectionView(_ cv: UICollectionView, numberOfItemsInSection section: Int) -> Int { return items.count }
    func collectionView(_ cv: UICollectionView, cellForItemAt indexPath: IndexPath) -> UICollectionViewCell {
        let cell = cv.dequeueReusableCell(withReuseIdentifier: FeatureCell.id, for: indexPath) as! FeatureCell
        cell.configure(items[indexPath.item], usePoster: bounds.width < 700)
        return cell
    }
    func collectionView(_ cv: UICollectionView, layout l: UICollectionViewLayout, sizeForItemAt indexPath: IndexPath) -> CGSize {
        return CGSize(width: max(bounds.width, 1), height: max(bounds.height, 1))
    }
    func collectionView(_ cv: UICollectionView, didSelectItemAt indexPath: IndexPath) {
        onSelect?(items[indexPath.item])
    }
    func scrollViewDidScroll(_ sv: UIScrollView) {
        guard bounds.width > 0 else { return }
        let p = Int(round(sv.contentOffset.x / bounds.width))
        if p != page, p >= 0, p < items.count { page = p; pager.currentPage = p }
    }
}
