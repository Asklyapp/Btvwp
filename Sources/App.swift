import UIKit
import AVFoundation

@main
final class AppDelegate: UIResponder, UIApplicationDelegate {
    var window: UIWindow?
    private var welcomeNav: UINavigationController?

    func application(_ application: UIApplication,
                     didFinishLaunchingWithOptions launchOptions: [UIApplication.LaunchOptionsKey: Any]?) -> Bool {
        try? AVAudioSession.sharedInstance().setCategory(.playback)   // trailer audio even in silent mode
        window = UIWindow(frame: UIScreen.main.bounds)
        applyTheme(reopenSettings: false)
        window?.makeKeyAndVisible()
        NotificationCenter.default.addObserver(self, selector: #selector(accountChanged),
                                               name: AccountStore.didChange, object: nil)
        DispatchQueue.main.async { self.showWelcomeIfNeeded() }
        return true
    }

    // MARK: - A BlueBerry ID is required to watch

    @objc private func accountChanged() {
        if AccountStore.shared.isSignedIn {
            welcomeNav?.dismiss(animated: true)
            welcomeNav = nil
        } else {
            showWelcomeIfNeeded()
        }
    }

    /// Covers the app with the sign-in / create-account screen while nobody is signed in.
    func showWelcomeIfNeeded() {
        guard !AccountStore.shared.isSignedIn, welcomeNav == nil, let root = window?.rootViewController else { return }
        var top: UIViewController = root
        while let p = top.presentedViewController { top = p }
        let nav = UINavigationController(rootViewController: WelcomeViewController())
        nav.navigationBar.barStyle = Theme.barStyle
        nav.navigationBar.tintColor = Theme.text
        nav.modalPresentationStyle = .fullScreen
        if #available(iOS 13.0, *) { nav.isModalInPresentation = true }
        welcomeNav = nav
        top.present(nav, animated: false)
    }

    func applicationDidBecomeActive(_ application: UIApplication) {
        showWelcomeIfNeeded()
        CloudSync.shared.appDidBecomeActive()
    }

    func applicationDidEnterBackground(_ application: UIApplication) {
        // give the app a moment to send the latest watch position before it is suspended
        var task = UIBackgroundTaskIdentifier.invalid
        task = application.beginBackgroundTask(withName: "cloud-flush") {
            application.endBackgroundTask(task)
            task = .invalid
        }
        CloudSync.shared.appDidEnterBackground {
            if task != .invalid {
                application.endBackgroundTask(task)
                task = .invalid
            }
        }
    }

    /// (Re)builds the whole UI with the current light/dark setting.
    func applyTheme(reopenSettings: Bool) {
        UIApplication.shared.statusBarStyle = Theme.isDark ? .lightContent : .default
        if #available(iOS 13.0, *) { window?.overrideUserInterfaceStyle = Theme.isDark ? .dark : .light }
        window?.backgroundColor = Theme.bg
        let root = MainTabBarController()
        window?.rootViewController = root
        if reopenSettings {
            DispatchQueue.main.async { root.presentSettings(animated: false) }
        }
    }
}

final class MainTabBarController: UITabBarController {
    override func viewDidLoad() {
        super.viewDidLoad()
        tabBar.barStyle = Theme.barStyle
        tabBar.tintColor = Theme.text
        tabBar.unselectedItemTintColor = Theme.secondary
        view.backgroundColor = Theme.bg

        let home = RailsViewController(rows: [
            RowSpec(title: "Trending this week", path: "/trending/all/week", type: nil, landscape: true),
            RowSpec(title: "Popular movies", path: "/movie/popular", type: "movie", landscape: false),
            RowSpec(title: "Popular shows", path: "/tv/popular", type: "tv", landscape: true),
            RowSpec(title: "Top rated movies", path: "/movie/top_rated", type: "movie", landscape: false),
            RowSpec(title: "Top rated shows", path: "/tv/top_rated", type: "tv", landscape: true)
        ], heading: nil, isHome: true)
        home.tabBarItem = UITabBarItem(title: "Home", image: Icons.tab("home"), tag: 0)

        let movies = RailsViewController(rows: [
            RowSpec(title: "Now playing", path: "/movie/now_playing", type: "movie", landscape: true),
            RowSpec(title: "Popular", path: "/movie/popular", type: "movie", landscape: false),
            RowSpec(title: "Top rated", path: "/movie/top_rated", type: "movie", landscape: false),
            RowSpec(title: "Coming soon", path: "/movie/upcoming", type: "movie", landscape: true)
        ], heading: "Movies", isHome: false)

        let tv = RailsViewController(rows: [
            RowSpec(title: "On the air", path: "/tv/on_the_air", type: "tv", landscape: true),
            RowSpec(title: "Popular", path: "/tv/popular", type: "tv", landscape: false),
            RowSpec(title: "Top rated", path: "/tv/top_rated", type: "tv", landscape: false),
            RowSpec(title: "Airing today", path: "/tv/airing_today", type: "tv", landscape: true)
        ], heading: "TV Shows", isHome: false)

        func nav(_ vc: UIViewController, _ title: String, _ icon: String, _ tag: Int) -> UINavigationController {
            let n = UINavigationController(rootViewController: vc)
            n.navigationBar.barStyle = Theme.barStyle
            n.navigationBar.tintColor = Theme.text
            n.navigationBar.prefersLargeTitles = true
            n.tabBarItem = UITabBarItem(title: title, image: Icons.tab(icon), tag: tag)
            return n
        }
        viewControllers = [home,
                           nav(movies, "Movies", "movies", 1),
                           nav(tv, "TV Shows", "tv", 2),
                           nav(LibraryViewController(), "Library", "library", 3),
                           nav(SearchViewController(), "Search", "search", 4)]
    }
}

extension UIViewController {
    func addSettingsButton() {
        let b = UIBarButtonItem(title: "⚙︎", style: .plain, target: self, action: #selector(openSettings))
        let attrs: [NSAttributedString.Key: Any] = [.font: UIFont.systemFont(ofSize: 24)]
        b.setTitleTextAttributes(attrs, for: .normal)
        b.setTitleTextAttributes(attrs, for: .highlighted)
        navigationItem.rightBarButtonItem = b
    }

    @objc func openSettings() { presentSettings(animated: true) }

    func presentSettings(animated: Bool) {
        let nav = UINavigationController(rootViewController: SettingsViewController())
        nav.navigationBar.barStyle = Theme.barStyle
        nav.navigationBar.tintColor = Theme.text
        if Theme.isPad { nav.modalPresentationStyle = .formSheet }
        present(nav, animated: animated)
    }

    func presentDetail(_ item: Item) {
        let vc = DetailViewController(item: item)
        if Theme.isPad {
            vc.modalPresentationStyle = .formSheet
            vc.preferredContentSize = CGSize(width: 720, height: 900)
        } else if #available(iOS 13.0, *) {
            vc.modalPresentationStyle = .pageSheet
        } else {
            vc.modalPresentationStyle = .fullScreen
        }
        present(vc, animated: true)
    }
}
