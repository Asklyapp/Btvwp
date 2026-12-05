import UIKit

final class CardCell: UICollectionViewCell {
    static let id = "CardCell"
    private let image = RemoteImageView()
    private let titleLabel = UILabel()
    private let subLabel = UILabel()
    private var landscape = false

    override init(frame: CGRect) {
        super.init(frame: frame)
        image.contentMode = .scaleAspectFill
        image.clipsToBounds = true
        image.layer.cornerRadius = 10
        image.backgroundColor = Theme.card
        titleLabel.font = .systemFont(ofSize: 13, weight: .semibold)
        titleLabel.textColor = Theme.text
        subLabel.font = .systemFont(ofSize: 12)
        subLabel.textColor = Theme.secondary
        [image, titleLabel, subLabel].forEach { contentView.addSubview($0) }
    }
    required init?(coder: NSCoder) { fatalError() }

    override var isHighlighted: Bool {
        didSet {
            UIView.animate(withDuration: 0.15) {
                self.transform = self.isHighlighted ? CGAffineTransform(scaleX: 0.96, y: 0.96) : .identity
            }
        }
    }

    func configure(_ item: Item, landscape: Bool) {
        self.landscape = landscape
        image.set(path: landscape ? (item.back ?? item.poster) : item.poster, size: landscape ? "w500" : "w342")
        titleLabel.text = item.title
        subLabel.text = item.sub
        setNeedsLayout()
    }

    override func layoutSubviews() {
        super.layoutSubviews()
        let w = bounds.width
        let h = landscape ? w * 9 / 16 : w * 1.5
        image.frame = CGRect(x: 0, y: 0, width: w, height: h)
        titleLabel.frame = CGRect(x: 0, y: h + 6, width: w, height: 17)
        subLabel.frame = CGRect(x: 0, y: h + 23, width: w, height: 15)
    }
}

/// Titled horizontal rail of cards (used on Home/Movies/TV and in the detail sheet).
final class RailView: UIView, UICollectionViewDataSource, UICollectionViewDelegate {
    var items: [Item] = [] {
        didSet {
            collection.reloadData()
            if oldValue.map({ $0.id }) != items.map({ $0.id }) { collection.contentOffset = CGPoint(x: -sideInset, y: 0) }
        }
    }
    var onSelect: ((Item) -> Void)?
    var title: String {
        get { return titleLabel.text ?? "" }
        set { titleLabel.text = newValue }
    }
    var sideInset: CGFloat = 20 {
        didSet {
            layout.sectionInset = UIEdgeInsets(top: 0, left: sideInset, bottom: 0, right: sideInset)
            setNeedsLayout()
        }
    }
    let landscape: Bool
    private let titleLabel = UILabel()
    private let layout: UICollectionViewFlowLayout
    private let collection: UICollectionView

    static func cardSize(landscape: Bool) -> CGSize {
        let s = Theme.scale
        return landscape ? CGSize(width: 240 * s, height: 135 * s + 42) : CGSize(width: 130 * s, height: 195 * s + 42)
    }
    static func height(landscape: Bool) -> CGFloat { return cardSize(landscape: landscape).height + 46 + 18 }

    init(title: String, landscape: Bool) {
        self.landscape = landscape
        let l = UICollectionViewFlowLayout()
        layout = l
        collection = UICollectionView(frame: .zero, collectionViewLayout: l)
        super.init(frame: .zero)
        l.scrollDirection = .horizontal
        l.itemSize = RailView.cardSize(landscape: landscape)
        l.minimumLineSpacing = 14
        l.sectionInset = UIEdgeInsets(top: 0, left: sideInset, bottom: 0, right: sideInset)
        collection.backgroundColor = .clear
        collection.showsHorizontalScrollIndicator = false
        collection.dataSource = self
        collection.delegate = self
        collection.register(CardCell.self, forCellWithReuseIdentifier: CardCell.id)
        titleLabel.font = .systemFont(ofSize: 21, weight: .bold)
        titleLabel.textColor = Theme.text
        titleLabel.text = title
        addSubview(titleLabel)
        addSubview(collection)
    }
    required init?(coder: NSCoder) { fatalError() }

    override func layoutSubviews() {
        super.layoutSubviews()
        titleLabel.frame = CGRect(x: sideInset, y: 10, width: bounds.width - sideInset * 2, height: 28)
        collection.frame = CGRect(x: 0, y: 46, width: bounds.width, height: bounds.height - 46)
    }

    func collectionView(_ cv: UICollectionView, numberOfItemsInSection section: Int) -> Int { return items.count }
    func collectionView(_ cv: UICollectionView, cellForItemAt indexPath: IndexPath) -> UICollectionViewCell {
        let cell = cv.dequeueReusableCell(withReuseIdentifier: CardCell.id, for: indexPath) as! CardCell
        cell.configure(items[indexPath.item], landscape: landscape)
        return cell
    }
    func collectionView(_ cv: UICollectionView, didSelectItemAt indexPath: IndexPath) {
        onSelect?(items[indexPath.item])
    }
}

final class RailTableCell: UITableViewCell {
    let rail: RailView
    init(landscape: Bool, reuseIdentifier: String) {
        rail = RailView(title: "", landscape: landscape)
        super.init(style: .default, reuseIdentifier: reuseIdentifier)
        backgroundColor = .clear
        selectionStyle = .none
        contentView.addSubview(rail)
    }
    required init?(coder: NSCoder) { fatalError() }
    override func layoutSubviews() {
        super.layoutSubviews()
        rail.frame = contentView.bounds
    }
}
