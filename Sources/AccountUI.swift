import UIKit

/// Base for the BlueBerry ID screens: a scrolling vertical form that moves out of the keyboard's way.
class FormViewController: UIViewController {
    let scroll = UIScrollView()
    let stack = UIStackView()

    override func viewDidLoad() {
        super.viewDidLoad()
        view.backgroundColor = Theme.bg
        scroll.keyboardDismissMode = .interactive
        scroll.alwaysBounceVertical = true
        stack.axis = .vertical
        stack.spacing = 14
        scroll.translatesAutoresizingMaskIntoConstraints = false
        stack.translatesAutoresizingMaskIntoConstraints = false
        view.addSubview(scroll)
        scroll.addSubview(stack)
        NSLayoutConstraint.activate([
            scroll.topAnchor.constraint(equalTo: view.topAnchor),
            scroll.bottomAnchor.constraint(equalTo: view.bottomAnchor),
            scroll.leadingAnchor.constraint(equalTo: view.leadingAnchor),
            scroll.trailingAnchor.constraint(equalTo: view.trailingAnchor),
            stack.topAnchor.constraint(equalTo: scroll.topAnchor, constant: 24),
            stack.bottomAnchor.constraint(equalTo: scroll.bottomAnchor, constant: -24),
            stack.leadingAnchor.constraint(equalTo: scroll.leadingAnchor, constant: 24),
            stack.trailingAnchor.constraint(equalTo: scroll.trailingAnchor, constant: -24),
            stack.widthAnchor.constraint(equalTo: scroll.widthAnchor, constant: -48)
        ])
        NotificationCenter.default.addObserver(self, selector: #selector(keyboardChanged(_:)),
                                               name: UIResponder.keyboardWillChangeFrameNotification, object: nil)
        NotificationCenter.default.addObserver(self, selector: #selector(keyboardChanged(_:)),
                                               name: UIResponder.keyboardWillHideNotification, object: nil)
    }

    deinit { NotificationCenter.default.removeObserver(self) }

    @objc private func keyboardChanged(_ n: Notification) {
        guard let end = (n.userInfo?[UIResponder.keyboardFrameEndUserInfoKey] as? NSValue)?.cgRectValue else { return }
        let overlap = max(0, view.convert(end, from: nil).intersection(view.bounds).height)
        scroll.contentInset.bottom = overlap
        scroll.scrollIndicatorInsets.bottom = overlap
    }

    override func viewWillAppear(_ animated: Bool) {
        super.viewWillAppear(animated)
        navigationController?.setNavigationBarHidden(false, animated: animated)
    }

    // MARK: building blocks

    /// A card with a title, a small explanation and a switch.
    func toggleRow(_ title: String, _ subtitle: String?, on: Bool, action: Selector) {
        let card = UIView()
        card.backgroundColor = Theme.card
        card.layer.cornerRadius = 12
        let t = UILabel()
        t.text = title
        t.font = .systemFont(ofSize: 17, weight: .semibold)
        t.textColor = Theme.text
        let texts = UIStackView(arrangedSubviews: [t])
        texts.axis = .vertical
        texts.spacing = 4
        if let s = subtitle {
            let l = UILabel()
            l.text = s
            l.font = .systemFont(ofSize: 13)
            l.textColor = Theme.secondary
            l.numberOfLines = 0
            texts.addArrangedSubview(l)
        }
        let sw = UISwitch()
        sw.isOn = on
        sw.addTarget(self, action: action, for: .valueChanged)
        sw.setContentHuggingPriority(.required, for: .horizontal)
        let row = UIStackView(arrangedSubviews: [texts, sw])
        row.axis = .horizontal
        row.alignment = .center
        row.spacing = 12
        row.translatesAutoresizingMaskIntoConstraints = false
        card.addSubview(row)
        NSLayoutConstraint.activate([
            row.topAnchor.constraint(equalTo: card.topAnchor, constant: 14),
            row.bottomAnchor.constraint(equalTo: card.bottomAnchor, constant: -14),
            row.leadingAnchor.constraint(equalTo: card.leadingAnchor, constant: 14),
            row.trailingAnchor.constraint(equalTo: card.trailingAnchor, constant: -14)
        ])
        stack.addArrangedSubview(card)
    }

    func cloudHeader(_ title: String, _ subtitle: String?) {
        let cloud = UILabel()
        cloud.text = "☁️"
        cloud.font = .systemFont(ofSize: 64)
        cloud.textAlignment = .center
        stack.addArrangedSubview(cloud)
        let t = UILabel()
        t.text = title
        t.font = .systemFont(ofSize: 24, weight: .bold)
        t.textColor = Theme.text
        t.textAlignment = .center
        t.numberOfLines = 0
        stack.addArrangedSubview(t)
        if let s = subtitle {
            let l = UILabel()
            l.text = s
            l.font = .systemFont(ofSize: 15)
            l.textColor = Theme.secondary
            l.textAlignment = .center
            l.numberOfLines = 0
            stack.addArrangedSubview(l)
        }
    }

    func field(_ placeholder: String, secure: Bool = false, email: Bool = false) -> UITextField {
        let f = UITextField()
        f.attributedPlaceholder = NSAttributedString(string: placeholder, attributes: [.foregroundColor: Theme.secondary])
        f.textColor = Theme.text
        f.backgroundColor = Theme.card
        f.layer.cornerRadius = 10
        f.isSecureTextEntry = secure
        f.autocapitalizationType = email ? .none : .words
        f.autocorrectionType = .no
        f.keyboardType = email ? .emailAddress : .default
        f.keyboardAppearance = Theme.isDark ? .dark : .light
        f.leftView = UIView(frame: CGRect(x: 0, y: 0, width: 14, height: 1))
        f.leftViewMode = .always
        f.heightAnchor.constraint(equalToConstant: 48).isActive = true
        if secure || email { f.autocapitalizationType = .none }
        stack.addArrangedSubview(f)
        return f
    }

    func button(_ title: String, primary: Bool = true, destructive: Bool = false, action: Selector) -> UIButton {
        let b = UIButton(type: .system)
        b.setTitle(title, for: .normal)
        b.titleLabel?.font = .systemFont(ofSize: 17, weight: primary ? .semibold : .regular)
        if primary {
            b.backgroundColor = Theme.buttonBg
            b.setTitleColor(Theme.buttonFg, for: .normal)
            b.layer.cornerRadius = 12
            b.heightAnchor.constraint(equalToConstant: 50).isActive = true
        } else {
            b.setTitleColor(destructive ? UIColor(red: 1, green: 0.27, blue: 0.23, alpha: 1) : Theme.text, for: .normal)
            b.heightAnchor.constraint(equalToConstant: 40).isActive = true
        }
        b.addTarget(self, action: action, for: .touchUpInside)
        stack.addArrangedSubview(b)
        return b
    }

    func errorLabel() -> UILabel {
        let l = UILabel()
        l.font = .systemFont(ofSize: 14)
        l.textColor = UIColor(red: 1, green: 0.27, blue: 0.23, alpha: 1)
        l.numberOfLines = 0
        l.textAlignment = .center
        l.isHidden = true
        stack.addArrangedSubview(l)
        return l
    }

    func setError(_ label: UILabel, _ text: String?) {
        label.text = text
        label.isHidden = (text == nil)
    }

    func alert(_ title: String, _ message: String, then: (() -> Void)? = nil) {
        let a = UIAlertController(title: title, message: message, preferredStyle: .alert)
        a.addAction(UIAlertAction(title: "OK", style: .default) { _ in then?() })
        present(a, animated: true)
    }
}

/// Entry point used by Settings: sign-in screen when signed out, account screen when signed in.
enum AccountScreens {
    static func make() -> UIViewController {
        return AccountStore.shared.isSignedIn ? AccountViewController() : SignInViewController()
    }
}

// MARK: - Welcome (shown whenever nobody is signed in: a BlueBerry ID is needed to watch)

final class WelcomeViewController: FormViewController {
    override func viewDidLoad() {
        super.viewDidLoad()
        cloudHeader("BlueBerry TV",
                    "Sign in with your BlueBerry ID to start watching, or create one. It’s the same account as BlueBerry Music.")
        _ = button("Sign In", action: #selector(signInTapped))
        _ = button("Create BlueBerry ID", primary: false, action: #selector(createTapped))
    }

    override func viewWillAppear(_ animated: Bool) {
        super.viewWillAppear(animated)
        navigationController?.setNavigationBarHidden(true, animated: animated)
    }

    @objc private func signInTapped() { navigationController?.pushViewController(SignInViewController(), animated: true) }
    @objc private func createTapped() { navigationController?.pushViewController(CreateAccountViewController(), animated: true) }
}

// MARK: - Sign in

final class SignInViewController: FormViewController {
    private var email: UITextField!
    private var password: UITextField!
    private var error: UILabel!
    private var signInButton: UIButton!
    private var busy = false

    override func viewDidLoad() {
        super.viewDidLoad()
        navigationItem.title = "BlueBerry ID"
        cloudHeader("Sign in with your BlueBerry ID",
                    "Keep Up Next and your watch history in step on all your devices, in real time.")
        email = field("BlueBerry ID (email)", email: true)
        password = field("Password", secure: true)
        error = errorLabel()
        signInButton = button("Sign In", action: #selector(signInTapped))
        _ = button("Don’t have a BlueBerry ID? Create one", primary: false, action: #selector(createTapped))
    }

    @objc private func signInTapped() {
        view.endEditing(true)
        let e = (email.text ?? "").trimmingCharacters(in: .whitespacesAndNewlines)
        let p = password.text ?? ""
        guard !e.isEmpty, !p.isEmpty else { setError(error, "Enter your BlueBerry ID and password."); return }
        guard !busy else { return }
        busy = true
        setError(error, nil)
        signInButton.setTitle("Signing in…", for: .normal)
        AccountStore.shared.signIn(email: e, password: p) { [weak self] res in
            guard let self = self else { return }
            self.busy = false
            self.signInButton.setTitle("Sign In", for: .normal)
            switch res {
            case .success: self.navigationController?.popViewController(animated: true)
            case .failure(let err): self.setError(self.error, err.localizedDescription)
            }
        }
    }

    @objc private func createTapped() {
        navigationController?.pushViewController(CreateAccountViewController(), animated: true)
    }
}

// MARK: - Create account

final class CreateAccountViewController: FormViewController {
    private var name: UITextField!
    private var email: UITextField!
    private var password: UITextField!
    private var birth: UITextField!
    private var error: UILabel!
    private var createButton: UIButton!
    private let picker = UIDatePicker()
    private var birthDate: Date?
    private var busy = false

    override func viewDidLoad() {
        super.viewDidLoad()
        navigationItem.title = "Create BlueBerry ID"
        cloudHeader("Create a BlueBerry ID",
                    "One account for BlueBerry Music and BlueBerry TV. You must be at least 13.")
        name = field("Name")
        email = field("BlueBerry ID (email)", email: true)
        password = field("Password (at least 8 characters)", secure: true)
        birth = field("Birthday")
        picker.datePickerMode = .date
        picker.maximumDate = Date()
        picker.date = Calendar.current.date(byAdding: .year, value: -20, to: Date()) ?? Date()
        picker.addTarget(self, action: #selector(birthChanged), for: .valueChanged)
        birth.inputView = picker
        error = errorLabel()
        createButton = button("Create BlueBerry ID", action: #selector(createTapped))
    }

    @objc private func birthChanged() {
        birthDate = picker.date
        let f = DateFormatter()
        f.dateStyle = .long
        birth.text = f.string(from: picker.date)
    }

    @objc private func createTapped() {
        view.endEditing(true)
        let n = (name.text ?? "").trimmingCharacters(in: .whitespacesAndNewlines)
        let e = (email.text ?? "").trimmingCharacters(in: .whitespacesAndNewlines)
        let p = password.text ?? ""
        if birthDate == nil && !(birth.text ?? "").isEmpty { birthDate = picker.date }
        guard !n.isEmpty, !e.isEmpty, p.count >= 8, let b = birthDate else {
            setError(error, "Fill in every field. The password needs at least 8 characters.")
            return
        }
        guard !busy else { return }
        busy = true
        setError(error, nil)
        createButton.setTitle("Creating…", for: .normal)
        AccountStore.shared.signUp(email: e, password: p, name: n, birthDate: b) { [weak self] res in
            guard let self = self else { return }
            self.busy = false
            self.createButton.setTitle("Create BlueBerry ID", for: .normal)
            switch res {
            case .success(.signedIn):
                self.navigationController?.popToRootViewController(animated: true)
            case .success(.confirmEmail):
                self.alert("Check your email", "Confirm your email address, then sign in with your BlueBerry ID.") {
                    self.navigationController?.popToRootViewController(animated: true)
                }
            case .failure(let err):
                self.setError(self.error, err.localizedDescription)
            }
        }
    }
}

// MARK: - Signed-in account

final class AccountViewController: FormViewController {
    private let statusLabel = UILabel()
    private let countsLabel = UILabel()

    override func viewDidLoad() {
        super.viewDidLoad()
        navigationItem.title = "BlueBerry ID"
        let name = AccountStore.shared.displayName
        cloudHeader(name.isEmpty ? "BlueBerry ID" : name, AccountStore.shared.email)

        for l in [statusLabel, countsLabel] {
            l.font = .systemFont(ofSize: 15)
            l.textColor = Theme.secondary
            l.textAlignment = .center
            l.numberOfLines = 0
            stack.addArrangedSubview(l)
        }
        _ = button("Sync Now", action: #selector(syncTapped))
        _ = button("Sign Out", primary: false, destructive: true, action: #selector(signOutTapped))
        let note = UILabel()
        note.text = "Signing out keeps Up Next and watch history on this device. They stay in your account and come back when you sign in."
        note.font = .systemFont(ofSize: 13)
        note.textColor = Theme.secondary
        note.textAlignment = .center
        note.numberOfLines = 0
        stack.addArrangedSubview(note)

        refresh()
        NotificationCenter.default.addObserver(self, selector: #selector(refresh), name: CloudSync.statusDidChange, object: nil)
        NotificationCenter.default.addObserver(self, selector: #selector(refresh), name: Watchlist.didChange, object: nil)
        NotificationCenter.default.addObserver(self, selector: #selector(refresh), name: ProgressStore.didChange, object: nil)
        NotificationCenter.default.addObserver(self, selector: #selector(refresh), name: AccountStore.didChange, object: nil)
    }

    @objc private func refresh() {
        statusLabel.text = "Live updates: " + CloudSync.shared.status
        countsLabel.text = "Up Next \(Watchlist.shared.items.count) of \(Watchlist.maxItems) · "
            + "Watch history \(ProgressStore.shared.latestPerTitle().count) of \(ProgressStore.maxTitles) titles"
    }

    @objc private func syncTapped() { CloudSync.shared.syncNow() }

    @objc private func signOutTapped() {
        let a = UIAlertController(title: "Sign out?", message: "Up Next and watch history stay on this device.",
                                  preferredStyle: .alert)
        a.addAction(UIAlertAction(title: "Cancel", style: .cancel))
        a.addAction(UIAlertAction(title: "Sign Out", style: .destructive) { [weak self] _ in
            AccountStore.shared.signOut()
            self?.navigationController?.popViewController(animated: true)
        })
        present(a, animated: true)
    }
}
