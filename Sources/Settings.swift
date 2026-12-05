import UIKit

final class SettingsViewController: UITableViewController {
    private enum Row { case account, dark, clear, code }
    private let model: [(header: String, rows: [Row])] = [
        ("BlueBerry ID", [.account]),
        ("Appearance", [.dark]),
        ("Your Data", [.clear]),
        ("More", [.code])
    ]

    init() { super.init(style: .grouped) }
    required init?(coder: NSCoder) { fatalError() }

    override func viewDidLoad() {
        super.viewDidLoad()
        navigationItem.title = "Settings"
        navigationItem.rightBarButtonItem = UIBarButtonItem(barButtonSystemItem: .done, target: self, action: #selector(done))
        tableView.backgroundColor = Theme.bg
        tableView.separatorColor = Theme.fill
        NotificationCenter.default.addObserver(self, selector: #selector(accountChanged), name: AccountStore.didChange, object: nil)
        NotificationCenter.default.addObserver(self, selector: #selector(accountChanged), name: CloudSync.statusDidChange, object: nil)
    }

    override func viewWillAppear(_ animated: Bool) {
        super.viewWillAppear(animated)
        tableView.reloadData()
    }

    @objc private func accountChanged() { tableView.reloadData() }
    @objc private func done() { dismiss(animated: true) }

    override func numberOfSections(in tableView: UITableView) -> Int { return model.count }
    override func tableView(_ tv: UITableView, numberOfRowsInSection section: Int) -> Int { return model[section].rows.count }
    override func tableView(_ tv: UITableView, titleForHeaderInSection section: Int) -> String? { return model[section].header }
    override func tableView(_ tv: UITableView, titleForFooterInSection section: Int) -> String? {
        switch section {
        case 0: return "Your BlueBerry ID keeps Up Next and watch history in step on all your devices, in real time."
        case 2: return "Up Next: \(Watchlist.shared.items.count) · Watch history: \(ProgressStore.shared.entries.count) entries"
        default: return nil
        }
    }

    override func tableView(_ tv: UITableView, cellForRowAt indexPath: IndexPath) -> UITableViewCell {
        let cell = UITableViewCell(style: .subtitle, reuseIdentifier: nil)
        cell.backgroundColor = Theme.card
        cell.textLabel?.textColor = Theme.text
        cell.detailTextLabel?.textColor = Theme.secondary
        switch model[indexPath.section].rows[indexPath.row] {
        case .account:
            let acct = AccountStore.shared
            cell.accessoryType = .disclosureIndicator
            if acct.isSignedIn {
                cell.textLabel?.text = "☁️  " + (acct.displayName.isEmpty ? acct.email : acct.displayName)
                cell.detailTextLabel?.text = CloudSync.shared.status
            } else {
                cell.textLabel?.text = "☁️  Sign in with BlueBerry ID"
                cell.detailTextLabel?.text = "Sync Up Next and watch history across devices"
            }
        case .dark:
            cell.textLabel?.text = "Dark Mode"
            let sw = UISwitch(); sw.isOn = Theme.isDark
            sw.addTarget(self, action: #selector(darkChanged(_:)), for: .valueChanged)
            cell.accessoryView = sw; cell.selectionStyle = .none
        case .clear:
            cell.textLabel?.text = "Clear Watch History"
            cell.textLabel?.textColor = UIColor(red: 1, green: 0.27, blue: 0.23, alpha: 1)
        case .code:
            cell.textLabel?.text = "Enter Code…"
            cell.accessoryType = .disclosureIndicator
        }
        return cell
    }

    override func tableView(_ tv: UITableView, didSelectRowAt indexPath: IndexPath) {
        tv.deselectRow(at: indexPath, animated: true)
        switch model[indexPath.section].rows[indexPath.row] {
        case .account: navigationController?.pushViewController(AccountScreens.make(), animated: true)
        case .clear: confirmClear()
        case .code: askForCode()
        default: break
        }
    }

    @objc private func darkChanged(_ sw: UISwitch) {
        Theme.isDark = sw.isOn
        (UIApplication.shared.delegate as? AppDelegate)?.applyTheme(reopenSettings: true)
    }

    // MARK: - Hidden options (code 7500)

    private func askForCode() {
        let a = UIAlertController(title: "Enter Code", message: nil, preferredStyle: .alert)
        a.addTextField { f in
            f.keyboardType = .numberPad
            f.isSecureTextEntry = true
            f.placeholder = "Code"
        }
        a.addAction(UIAlertAction(title: "Cancel", style: .cancel))
        a.addAction(UIAlertAction(title: "OK", style: .default) { [weak self] _ in
            let code = a.textFields?.first?.text ?? ""
            if code == "7500" {
                self?.showAdvancedPlayerModal()
            } else {
                self?.alert("Invalid code", "That code isn’t right.")
            }
        })
        present(a, animated: true)
    }

    private func showAdvancedPlayerModal() {
        let nav = UINavigationController(rootViewController: AdvancedPlayerViewController())
        nav.navigationBar.barStyle = Theme.barStyle
        nav.navigationBar.tintColor = Theme.text
        if Theme.isPad { nav.modalPresentationStyle = .formSheet }
        present(nav, animated: true)
    }

    private func confirmClear() {
        let sheet = UIAlertController(title: "Clear watch history?",
                                      message: "This removes Continue Watching and all saved positions, also in your BlueBerry ID account. Up Next is kept.",
                                      preferredStyle: .alert)
        sheet.addAction(UIAlertAction(title: "Cancel", style: .cancel))
        sheet.addAction(UIAlertAction(title: "Clear", style: .destructive) { [weak self] _ in
            ProgressStore.shared.clear()
            self?.tableView.reloadData()
        })
        present(sheet, animated: true)
    }

    private func alert(_ title: String, _ message: String) {
        let a = UIAlertController(title: title, message: message, preferredStyle: .alert)
        a.addAction(UIAlertAction(title: "OK", style: .default))
        present(a, animated: true)
    }
}

/// Opened by the code 7500 in Settings.
final class AdvancedPlayerViewController: FormViewController {
    override func viewDidLoad() {
        super.viewDidLoad()
        navigationItem.title = "Advanced"
        navigationItem.rightBarButtonItem = UIBarButtonItem(barButtonSystemItem: .done, target: self, action: #selector(done))
        cloudHeader("Advanced Player", "Takes effect the next time a video is started.")
        toggleRow("Advanced Player",
                  "On: the provider’s player stays hidden, videos open in the native iOS player, with Skip Intro and Next Episode. Off: the provider’s own player.",
                  on: Prefs.advancedPlayer, action: #selector(advancedChanged(_:)))
        toggleRow("Show Player Readout", "A small overlay on the player (video found, current time).",
                  on: Prefs.debug, action: #selector(debugChanged(_:)))
    }
    @objc private func done() { dismiss(animated: true) }
    @objc private func advancedChanged(_ sw: UISwitch) { Prefs.advancedPlayer = sw.isOn }
    @objc private func debugChanged(_ sw: UISwitch) { Prefs.debug = sw.isOn }
}
