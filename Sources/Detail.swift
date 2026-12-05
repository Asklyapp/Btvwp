import UIKit

final class EpisodeRow: UIControl {
    var onTap: (() -> Void)?
    private let still = RemoteImageView()
    private let titleLabel = UILabel()
    private let overview = UILabel()

    init(episode: Episode) {
        super.init(frame: .zero)
        still.contentMode = .scaleAspectFill
        still.clipsToBounds = true
        still.layer.cornerRadius = 6
        still.backgroundColor = Theme.card
        still.set(path: episode.stillPath, size: "w300")
        titleLabel.font = .systemFont(ofSize: 15, weight: .semibold)
        titleLabel.textColor = Theme.text
        titleLabel.numberOfLines = 2
        titleLabel.text = "\(episode.episodeNumber). \(episode.name ?? "Episode \(episode.episodeNumber)")"
        overview.font = .systemFont(ofSize: 13)
        overview.textColor = Theme.secondary
        overview.numberOfLines = 3
        overview.text = episode.overview
        for v in [still, titleLabel, overview] as [UIView] {
            v.translatesAutoresizingMaskIntoConstraints = false
            v.isUserInteractionEnabled = false
            addSubview(v)
        }
        NSLayoutConstraint.activate([
            still.leadingAnchor.constraint(equalTo: leadingAnchor),
            still.topAnchor.constraint(equalTo: topAnchor),
            still.widthAnchor.constraint(equalToConstant: 112),
            still.heightAnchor.constraint(equalToConstant: 63),
            titleLabel.leadingAnchor.constraint(equalTo: still.trailingAnchor, constant: 12),
            titleLabel.trailingAnchor.constraint(equalTo: trailingAnchor),
            titleLabel.topAnchor.constraint(equalTo: topAnchor),
            overview.leadingAnchor.constraint(equalTo: titleLabel.leadingAnchor),
            overview.trailingAnchor.constraint(equalTo: trailingAnchor),
            overview.topAnchor.constraint(equalTo: titleLabel.bottomAnchor, constant: 3),
            overview.bottomAnchor.constraint(lessThanOrEqualTo: bottomAnchor),
            bottomAnchor.constraint(greaterThanOrEqualTo: still.bottomAnchor)
        ])
        addTarget(self, action: #selector(tapped), for: .touchUpInside)
    }
    required init?(coder: NSCoder) { fatalError() }
    @objc private func tapped() { onTap?() }
    override var isHighlighted: Bool { didSet { alpha = isHighlighted ? 0.6 : 1 } }
}

final class DetailViewController: UIViewController {
    private let item: Item
    private var detail: Detail?
    private var seasonNumber = 1
    private var playing: (season: Int?, episode: Int?)?
    private var nextTarget: (season: Int, episode: Int)?
    private var episodeCache: [Int: [Episode]] = [:]

    private let scroll = UIScrollView()
    private let content = UIView()
    private let heroBox = UIView()
    private let heroImage = RemoteImageView()
    private let player = TrailerView()
    private let stack = UIStackView()
    private let titleLabel = UILabel()
    private let metaLabel = UILabel()
    private let overviewLabel = UILabel()
    private let castLabel = UILabel()
    private let playButton = UIButton(type: .system)
    private let listButton = UIButton(type: .system)
    private let seasonButton = UIButton(type: .system)
    private let episodesStack = UIStackView()
    private let recs = RailView(title: "You Might Also Like", landscape: false)

    init(item: Item) {
        self.item = item
        super.init(nibName: nil, bundle: nil)
    }
    required init?(coder: NSCoder) { fatalError() }

    override func viewDidLoad() {
        super.viewDidLoad()
        view.backgroundColor = Theme.bg
        buildLayout()
        titleLabel.text = item.title
        overviewLabel.text = item.overview
        metaLabel.text = [item.year, item.sub].filter { !$0.isEmpty }.joined(separator: " · ")
        heroImage.set(path: item.back ?? item.poster, size: "w780")
        updateListButton()
        updatePlayButton()
        let isTV = item.type == "tv"
        seasonButton.isHidden = !isTV
        episodesStack.isHidden = !isTV
        API.shared.get("/\(item.type)/\(item.id)", query: ["append_to_response": "credits,recommendations"],
                       as: Detail.self) { [weak self] res in
            if case .success(let d) = res { self?.apply(d) }
        }
    }

    override func viewDidDisappear(_ animated: Bool) {
        super.viewDidDisappear(animated)
        if isBeingDismissed { player.stop(); ProgressStore.shared.notify() }
    }

    private func buildLayout() {
        for v in [scroll, content, heroBox, heroImage, player, stack, closeButtonContainer] as [UIView] { v.translatesAutoresizingMaskIntoConstraints = false }
        view.addSubview(scroll)
        scroll.addSubview(content)
        content.addSubview(heroBox)
        content.addSubview(stack)
        heroBox.backgroundColor = .black
        heroBox.addSubview(heroImage)
        heroImage.contentMode = .scaleAspectFill
        heroImage.clipsToBounds = true
        let fade = GradientView(colors: [Theme.bg.withAlphaComponent(0), Theme.bg])
        fade.translatesAutoresizingMaskIntoConstraints = false
        heroBox.addSubview(fade)
        heroBox.addSubview(player)
        player.isHidden = true
        player.onClose = { [weak self] in
            self?.player.isHidden = true
            self?.playing = nil
            ProgressStore.shared.notify()
            self?.updatePlayButton()
        }
        player.onNext = { [weak self] in
            guard let self = self, let n = self.nextTarget else { return }
            self.beginPlayback(season: n.season, episode: n.episode, resume: 0)
        }
        player.onProgress = { [weak self] t, d in
            guard let self = self, let ctx = self.playing else { return }
            ProgressStore.shared.update(item: self.item, season: ctx.season, episode: ctx.episode, position: t, duration: d)
        }
        view.addSubview(closeButtonContainer)

        stack.axis = .vertical
        stack.spacing = 16
        stack.isLayoutMarginsRelativeArrangement = true
        let side: CGFloat = Theme.isPad ? 28 : 20
        stack.layoutMargins = UIEdgeInsets(top: 0, left: side, bottom: 0, right: side)

        titleLabel.font = .systemFont(ofSize: 28, weight: .bold)
        titleLabel.textColor = Theme.text
        titleLabel.numberOfLines = 0
        metaLabel.font = .systemFont(ofSize: 14, weight: .medium)
        metaLabel.textColor = Theme.secondary
        metaLabel.numberOfLines = 0
        overviewLabel.font = .systemFont(ofSize: 15)
        overviewLabel.textColor = Theme.text.withAlphaComponent(0.85)
        overviewLabel.numberOfLines = 0
        castLabel.font = .systemFont(ofSize: 13)
        castLabel.textColor = Theme.secondary
        castLabel.numberOfLines = 0

        style(playButton, title: "▶  Watch", bg: Theme.buttonBg, fg: Theme.buttonFg)
        playButton.addTarget(self, action: #selector(playTapped), for: .touchUpInside)
        style(listButton, title: "+ Up Next", bg: Theme.fill, fg: Theme.text)
        listButton.addTarget(self, action: #selector(listTapped), for: .touchUpInside)
        let buttons = UIStackView(arrangedSubviews: [playButton, listButton])
        buttons.spacing = 10
        buttons.distribution = .fillEqually
        buttons.heightAnchor.constraint(equalToConstant: 48).isActive = true

        seasonButton.setTitle("Season 1  ▾", for: .normal)
        seasonButton.setTitleColor(Theme.text, for: .normal)
        seasonButton.titleLabel?.font = .systemFont(ofSize: 18, weight: .bold)
        seasonButton.contentHorizontalAlignment = .left
        seasonButton.addTarget(self, action: #selector(pickSeason), for: .touchUpInside)
        episodesStack.axis = .vertical
        episodesStack.spacing = 14

        recs.sideInset = 0
        recs.isHidden = true
        recs.onSelect = { [weak self] in self?.presentDetail($0) }
        recs.heightAnchor.constraint(equalToConstant: RailView.height(landscape: false)).isActive = true

        [titleLabel, metaLabel, buttons, overviewLabel, seasonButton, episodesStack, castLabel, recs]
            .forEach { stack.addArrangedSubview($0) }

        NSLayoutConstraint.activate([
            scroll.topAnchor.constraint(equalTo: view.topAnchor),
            scroll.bottomAnchor.constraint(equalTo: view.bottomAnchor),
            scroll.leadingAnchor.constraint(equalTo: view.leadingAnchor),
            scroll.trailingAnchor.constraint(equalTo: view.trailingAnchor),
            content.topAnchor.constraint(equalTo: scroll.contentLayoutGuide.topAnchor),
            content.bottomAnchor.constraint(equalTo: scroll.contentLayoutGuide.bottomAnchor),
            content.leadingAnchor.constraint(equalTo: scroll.contentLayoutGuide.leadingAnchor),
            content.trailingAnchor.constraint(equalTo: scroll.contentLayoutGuide.trailingAnchor),
            content.widthAnchor.constraint(equalTo: scroll.frameLayoutGuide.widthAnchor),
            heroBox.topAnchor.constraint(equalTo: content.topAnchor),
            heroBox.leadingAnchor.constraint(equalTo: content.leadingAnchor),
            heroBox.trailingAnchor.constraint(equalTo: content.trailingAnchor),
            heroBox.heightAnchor.constraint(equalTo: heroBox.widthAnchor, multiplier: 9.0 / 16.0),
            heroImage.topAnchor.constraint(equalTo: heroBox.topAnchor),
            heroImage.bottomAnchor.constraint(equalTo: heroBox.bottomAnchor),
            heroImage.leadingAnchor.constraint(equalTo: heroBox.leadingAnchor),
            heroImage.trailingAnchor.constraint(equalTo: heroBox.trailingAnchor),
            fade.leadingAnchor.constraint(equalTo: heroBox.leadingAnchor),
            fade.trailingAnchor.constraint(equalTo: heroBox.trailingAnchor),
            fade.bottomAnchor.constraint(equalTo: heroBox.bottomAnchor),
            fade.heightAnchor.constraint(equalTo: heroBox.heightAnchor, multiplier: 0.4),
            player.topAnchor.constraint(equalTo: heroBox.topAnchor),
            player.bottomAnchor.constraint(equalTo: heroBox.bottomAnchor),
            player.leadingAnchor.constraint(equalTo: heroBox.leadingAnchor),
            player.trailingAnchor.constraint(equalTo: heroBox.trailingAnchor),
            stack.topAnchor.constraint(equalTo: heroBox.bottomAnchor, constant: 8),
            stack.leadingAnchor.constraint(equalTo: content.leadingAnchor),
            stack.trailingAnchor.constraint(equalTo: content.trailingAnchor),
            stack.bottomAnchor.constraint(equalTo: content.bottomAnchor, constant: -40),
            closeButtonContainer.topAnchor.constraint(equalTo: view.safeAreaLayoutGuide.topAnchor, constant: 12),
            closeButtonContainer.trailingAnchor.constraint(equalTo: view.trailingAnchor, constant: -14),
            closeButtonContainer.widthAnchor.constraint(equalToConstant: 34),
            closeButtonContainer.heightAnchor.constraint(equalToConstant: 34)
        ])
    }

    private lazy var closeButtonContainer: UIButton = {
        let b = UIButton(type: .system)
        b.setTitle("✕", for: .normal)
        b.setTitleColor(.white, for: .normal)
        b.titleLabel?.font = .systemFont(ofSize: 15, weight: .bold)
        b.backgroundColor = UIColor(white: 0, alpha: 0.55)
        b.layer.cornerRadius = 17
        b.addTarget(self, action: #selector(closeTapped), for: .touchUpInside)
        return b
    }()

    private func style(_ b: UIButton, title: String, bg: UIColor, fg: UIColor) {
        b.setTitle(title, for: .normal)
        b.setTitleColor(fg, for: .normal)
        b.titleLabel?.font = .systemFont(ofSize: 17, weight: .semibold)
        b.titleLabel?.adjustsFontSizeToFitWidth = true
        b.titleLabel?.minimumScaleFactor = 0.7
        b.backgroundColor = bg
        b.layer.cornerRadius = 12
    }

    private func apply(_ d: Detail) {
        detail = d
        if let b = d.backdropPath { heroImage.set(path: b, size: "w780") }
        if let o = d.overview, !o.isEmpty { overviewLabel.text = o }
        var parts: [String] = []
        let y = String((d.releaseDate ?? d.firstAirDate ?? "").prefix(4))
        if !y.isEmpty { parts.append(y) }
        if item.type == "movie", let r = d.runtime, r > 0 { parts.append(r >= 60 ? "\(r / 60)h \(r % 60)m" : "\(r)m") }
        else if let r = d.episodeRunTime?.first, r > 0 { parts.append("\(r)m") }
        let g = (d.genres ?? []).prefix(2).map { $0.name }
        if !g.isEmpty { parts.append(g.joined(separator: ", ")) }
        if let v = d.voteAverage, v > 0 { parts.append(String(format: "★ %.1f", v)) }
        let seasons = (d.seasons ?? []).filter { $0.seasonNumber > 0 }
        if item.type == "tv", !seasons.isEmpty { parts.append("\(seasons.count) Season\(seasons.count == 1 ? "" : "s")") }
        metaLabel.text = parts.joined(separator: " · ")
        let cast = (d.credits?.cast ?? []).prefix(8).map { $0.name }
        castLabel.text = cast.isEmpty ? nil : "Starring: " + cast.joined(separator: ", ")
        castLabel.isHidden = cast.isEmpty
        let rec = (d.recommendations?.results ?? []).filter { $0.posterPath != nil }.map { Item($0, defaultType: item.type) }
        recs.items = rec
        recs.isHidden = rec.isEmpty
        if item.type == "tv", let first = seasons.first {
            let hasOne = seasons.contains(where: { $0.seasonNumber == 1 })
            loadSeason(hasOne ? 1 : first.seasonNumber)
        }
    }

    private func updateListButton() {
        listButton.setTitle(Watchlist.shared.contains(item) ? "✓ Up Next" : "+ Up Next", for: .normal)
    }

    private func updatePlayButton() {
        let isTV = item.type == "tv"
        if let p = ProgressStore.shared.latest(for: item), p.position > 30 {
            let tag = (isTV && p.season != nil) ? " S\(p.season ?? 1) E\(p.episode ?? 1)" : ""
            playButton.setTitle("▶  Resume" + tag, for: .normal)
        } else {
            playButton.setTitle(isTV ? "▶  Watch S1 E1" : "▶  Watch Movie", for: .normal)
        }
    }

    /// "Close to the end" = last 5 minutes (and at least halfway through).
    private static let nearEndSeconds = 300.0

    /// Starts playback, asking first when there is a saved position:
    /// Resume / Start Over, plus Next Episode when the viewer stopped within 5 minutes of the end.
    private func startPlayer(season: Int?, episode: Int?) {
        guard AccountStore.shared.isSignedIn else {         // a BlueBerry ID is required to watch
            (UIApplication.shared.delegate as? AppDelegate)?.showWelcomeIfNeeded()
            return
        }
        let isTV = item.type == "tv"
        let s: Int? = isTV ? (season ?? 1) : nil
        let e: Int? = isTV ? (episode ?? 1) : nil
        guard let p = ProgressStore.shared.entry(for: item, season: s, episode: e), p.position > 30 else {
            beginPlayback(season: s, episode: e, resume: 0)
            return
        }
        let nearEnd = p.duration > 0 && p.position >= p.duration * 0.5
            && (p.duration - p.position) <= DetailViewController.nearEndSeconds
        if isTV, nearEnd, let sn = s, let en = e {
            resolveNext(season: sn, episode: en) { [weak self] next in
                self?.presentResumeSheet(p, season: s, episode: e, next: next)
            }
        } else {
            presentResumeSheet(p, season: s, episode: e, next: nil)
        }
    }

    private func presentResumeSheet(_ p: WatchProgress, season s: Int?, episode e: Int?,
                                    next: (season: Int, episode: Int)?) {
        let msg: String? = item.type == "tv" ? "Season \(s ?? 1), Episode \(e ?? 1)" : nil
        let sheet = UIAlertController(title: item.title, message: msg, preferredStyle: .actionSheet)
        if let n = next {
            sheet.addAction(UIAlertAction(title: "Play Next Episode (S\(n.season) E\(n.episode))", style: .default) { [weak self] _ in
                self?.beginPlayback(season: n.season, episode: n.episode, resume: 0)
            })
        }
        sheet.addAction(UIAlertAction(title: "Resume from \(Format.time(p.position))", style: .default) { [weak self] _ in
            self?.beginPlayback(season: s, episode: e, resume: p.position)
        })
        sheet.addAction(UIAlertAction(title: "Start Over", style: .default) { [weak self] _ in
            self?.beginPlayback(season: s, episode: e, resume: 0)
        })
        sheet.addAction(UIAlertAction(title: "Cancel", style: .cancel))
        sheet.popoverPresentationController?.sourceView = playButton
        sheet.popoverPresentationController?.sourceRect = playButton.bounds
        present(sheet, animated: true)
    }

    private func beginPlayback(season: Int?, episode: Int?, resume: Double) {
        playing = (season: season, episode: episode)
        nextTarget = nil
        player.isHidden = false
        scroll.setContentOffset(.zero, animated: true)
        player.load(type: item.type, id: item.id, season: season, episode: episode, resume: resume)
        if item.type == "tv", let s = season, let e = episode {
            resolveNext(season: s, episode: e) { [weak self] next in
                guard let self = self, let cur = self.playing, cur.season == s, cur.episode == e else { return }
                self.nextTarget = next
                self.player.hasNext = (next != nil)
            }
        }
    }

    /// Episodes of a season (cached), empty on failure.
    private func fetchEpisodes(season: Int, completion: @escaping ([Episode]) -> Void) {
        if let cached = episodeCache[season] { completion(cached); return }
        API.shared.get("/tv/\(item.id)/season/\(season)", as: Season.self) { [weak self] res in
            guard let self = self else { return }
            if case .success(let s) = res {
                let eps = s.episodes ?? []
                self.episodeCache[season] = eps
                completion(eps)
            } else {
                completion([])
            }
        }
    }

    /// The episode after (season, episode): next in the season, else first of the next season.
    private func resolveNext(season: Int, episode: Int, completion: @escaping ((season: Int, episode: Int)?) -> Void) {
        fetchEpisodes(season: season) { [weak self] eps in
            guard let self = self else { return }
            if let n = eps.map({ $0.episodeNumber }).filter({ $0 > episode }).min() {
                completion((season: season, episode: n)); return
            }
            let later = (self.detail?.seasons ?? []).map { $0.seasonNumber }.filter { $0 > season }.min()
            guard let ns = later else { completion(nil); return }
            self.fetchEpisodes(season: ns) { eps2 in
                if let first = eps2.map({ $0.episodeNumber }).min() { completion((season: ns, episode: first)) }
                else { completion(nil) }
            }
        }
    }

    private func loadSeason(_ n: Int) {
        seasonNumber = n
        seasonButton.setTitle("Season \(n)  ▾", for: .normal)
        episodesStack.arrangedSubviews.forEach { $0.removeFromSuperview() }
        API.shared.get("/tv/\(item.id)/season/\(n)", as: Season.self) { [weak self] res in
            guard let self = self, self.seasonNumber == n, case .success(let s) = res else { return }
            self.episodeCache[n] = s.episodes ?? []
            for ep in s.episodes ?? [] {
                let row = EpisodeRow(episode: ep)
                row.onTap = { [weak self] in self?.startPlayer(season: n, episode: ep.episodeNumber) }
                self.episodesStack.addArrangedSubview(row)
            }
        }
    }

    @objc private func playTapped() {
        let latest = ProgressStore.shared.latest(for: item)
        startPlayer(season: latest?.season, episode: latest?.episode)
    }
    @objc private func listTapped() {
        if !Watchlist.shared.contains(item) && Watchlist.shared.items.count >= Watchlist.maxItems {
            let a = UIAlertController(title: "Up Next is full",
                                      message: "You can keep up to \(Watchlist.maxItems) titles. Remove one to add another.",
                                      preferredStyle: .alert)
            a.addAction(UIAlertAction(title: "OK", style: .default))
            present(a, animated: true)
            return
        }
        Watchlist.shared.toggle(item)
        updateListButton()
    }
    @objc private func closeTapped() { player.stop(); ProgressStore.shared.notify(); dismiss(animated: true) }

    @objc private func pickSeason() {
        let seasons = (detail?.seasons ?? []).filter { $0.seasonNumber > 0 }
        guard !seasons.isEmpty else { return }
        let sheet = UIAlertController(title: "Season", message: nil, preferredStyle: .actionSheet)
        for s in seasons {
            sheet.addAction(UIAlertAction(title: s.name ?? "Season \(s.seasonNumber)", style: .default) { [weak self] _ in
                self?.loadSeason(s.seasonNumber)
            })
        }
        sheet.addAction(UIAlertAction(title: "Cancel", style: .cancel))
        sheet.popoverPresentationController?.sourceView = seasonButton
        sheet.popoverPresentationController?.sourceRect = seasonButton.bounds
        present(sheet, animated: true)
    }
}
