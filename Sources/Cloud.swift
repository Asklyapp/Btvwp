import UIKit
import Security

// MARK: - Errors

enum BackendError: LocalizedError {
    case offline
    case notSignedIn
    case message(String)
    /// The server answered, but with an HTTP error (function missing, bad data, ...).
    case server(status: Int, code: String, message: String)

    var errorDescription: String? {
        switch self {
        case .offline: return "You\u{2019}re offline. Try again when you\u{2019}re connected."
        case .notSignedIn: return "Please sign in again."
        case .message(let m): return m
        case .server(_, _, let m): return m
        }
    }
    /// A data error (bad value, constraint) that retrying will never fix.
    var isPermanent: Bool {
        if case .server(let status, let code, _) = self {
            return (400...499).contains(status) && (code.hasPrefix("22") || code.hasPrefix("23"))
        }
        return false
    }
}

extension Dictionary where Key == String, Value == Any {
    func int64(_ k: String) -> Int64? { return (self[k] as? NSNumber)?.int64Value }
    func int(_ k: String) -> Int? { return (self[k] as? NSNumber)?.intValue }
    func double(_ k: String) -> Double? { return (self[k] as? NSNumber)?.doubleValue }
    func string(_ k: String) -> String? { return self[k] as? String }
    func bool(_ k: String) -> Bool? { return (self[k] as? NSNumber)?.boolValue }
    func array(_ k: String) -> [[String: Any]] { return (self[k] as? [[String: Any]]) ?? [] }
}

// MARK: - Secret storage (Keychain, with a fallback for sideloaded builds where the Keychain refuses)

enum SecretStore {
    private static let service = "com.blueberry.tv.account"

    private static func query(_ account: String) -> [String: Any] {
        return [kSecClass as String: kSecClassGenericPassword,
                kSecAttrService as String: service,
                kSecAttrAccount as String: account]
    }
    static func save(_ data: Data, account: String) {
        SecItemDelete(query(account) as CFDictionary)
        var add = query(account)
        add[kSecValueData as String] = data
        add[kSecAttrAccessible as String] = kSecAttrAccessibleAfterFirstUnlock
        if SecItemAdd(add as CFDictionary, nil) == errSecSuccess {
            UserDefaults.standard.removeObject(forKey: "secret." + account)
        } else {
            UserDefaults.standard.set(data, forKey: "secret." + account)
        }
    }
    static func load(account: String) -> Data? {
        var q = query(account)
        q[kSecReturnData as String] = true
        q[kSecMatchLimit as String] = kSecMatchLimitOne
        var out: AnyObject?
        if SecItemCopyMatching(q as CFDictionary, &out) == errSecSuccess, let d = out as? Data { return d }
        return UserDefaults.standard.data(forKey: "secret." + account)
    }
    static func delete(account: String) {
        SecItemDelete(query(account) as CFDictionary)
        UserDefaults.standard.removeObject(forKey: "secret." + account)
    }
}

// MARK: - BlueBerry ID account

struct AccountSession: Codable {
    var accessToken: String
    var refreshToken: String
    var expiresAt: Date
    var userID: String
    var email: String
}

enum SignUpResult { case signedIn, confirmEmail }

/// Same BlueBerry ID as the music app (plain Supabase Auth). Everything runs on the main thread.
final class AccountStore {
    static let shared = AccountStore()
    static let didChange = Notification.Name("AccountDidChange")

    private(set) var session: AccountSession?
    private(set) var displayName: String
    private var refreshing = false
    private var refreshWaiters: [(Result<Void, BackendError>) -> Void] = []

    var isSignedIn: Bool { return session != nil }
    var email: String { return session?.email ?? "" }
    var userID: String? { return session?.userID }

    private init() {
        displayName = UserDefaults.standard.string(forKey: "acct.name") ?? ""
        if let data = SecretStore.load(account: "session"),
           let s = try? JSONDecoder().decode(AccountSession.self, from: data) {
            session = s
        }
    }

    // MARK: HTTP

    private func http(_ path: String, method: String = "POST", body: Any? = nil, token: String? = nil,
                      done: @escaping (Data?, Int, BackendError?) -> Void) {
        guard let url = URL(string: Config.idURL + path) else { done(nil, 0, .message("Bad address.")); return }
        var req = URLRequest(url: url)
        req.httpMethod = method
        req.timeoutInterval = 20
        req.setValue("application/json", forHTTPHeaderField: "Content-Type")
        req.setValue(Config.idKey, forHTTPHeaderField: "apikey")
        req.setValue("Bearer " + (token ?? Config.idKey), forHTTPHeaderField: "Authorization")
        if let b = body { req.httpBody = try? JSONSerialization.data(withJSONObject: b) }
        URLSession.shared.dataTask(with: req) { data, resp, err in
            DispatchQueue.main.async {
                if err != nil { done(nil, 0, .offline); return }
                done(data, (resp as? HTTPURLResponse)?.statusCode ?? 0, nil)
            }
        }.resume()
    }

    fileprivate static func object(_ d: Data) -> [String: Any]? {
        return (try? JSONSerialization.jsonObject(with: d, options: [.allowFragments])) as? [String: Any]
    }

    private static func errorText(_ d: Data?) -> String {
        if let d = d, let o = object(d) {
            for k in ["msg", "error_description", "message", "error"] {
                if let s = o[k] as? String, !s.isEmpty { return friendly(s) }
            }
        }
        return "Something went wrong. Please try again."
    }

    private static func friendly(_ s: String) -> String {
        let l = s.lowercased()
        if l.contains("invalid login") { return "Incorrect email or password." }
        if l.contains("already registered") || l.contains("already been registered") { return "An account with this email already exists." }
        if l.contains("email not confirmed") { return "Please confirm your email first. Check your inbox." }
        if l.contains("password") && l.contains("at least") { return "Your password is too short." }
        if l.contains("rate limit") || l.contains("too many") { return "Too many attempts. Please wait a moment." }
        if l.contains("at least 13") || l.contains("database error saving new user") { return "You must be at least 13 years old to create an account." }
        return s
    }

    private func parseSession(_ o: [String: Any]) -> AccountSession? {
        guard let at = o["access_token"] as? String, let rt = o["refresh_token"] as? String,
              let user = o["user"] as? [String: Any], let id = user["id"] as? String else { return nil }
        let exp: Date
        if let e = (o["expires_at"] as? NSNumber)?.doubleValue { exp = Date(timeIntervalSince1970: e) }
        else if let i = (o["expires_in"] as? NSNumber)?.doubleValue { exp = Date().addingTimeInterval(i) }
        else { exp = Date().addingTimeInterval(3000) }
        return AccountSession(accessToken: at, refreshToken: rt, expiresAt: exp, userID: id, email: (user["email"] as? String) ?? "")
    }

    // MARK: Sign up / in / out

    func signUp(email: String, password: String, name: String, birthDate: Date,
                done: @escaping (Result<SignUpResult, BackendError>) -> Void) {
        let f = DateFormatter()
        f.locale = Locale(identifier: "en_US_POSIX")
        f.dateFormat = "yyyy-MM-dd"
        let body: [String: Any] = ["email": email, "password": password,
                                   "data": ["display_name": name, "birth_date": f.string(from: birthDate)]]
        http("/auth/v1/signup", body: body) { d, code, err in
            if let err = err { done(.failure(err)); return }
            guard (200...299).contains(code), let d = d, let o = AccountStore.object(d) else {
                done(.failure(.message(AccountStore.errorText(d)))); return
            }
            if let s = self.parseSession(o) {
                self.adopt(s)
                done(.success(.signedIn))
            } else {
                done(.success(.confirmEmail))
            }
        }
    }

    func signIn(email: String, password: String, done: @escaping (Result<Void, BackendError>) -> Void) {
        http("/auth/v1/token?grant_type=password", body: ["email": email, "password": password]) { d, code, err in
            if let err = err { done(.failure(err)); return }
            guard code == 200, let d = d, let o = AccountStore.object(d), let s = self.parseSession(o) else {
                done(.failure(.message(AccountStore.errorText(d)))); return
            }
            self.adopt(s)
            done(.success(()))
        }
    }

    func signOut() {
        if let s = session { http("/auth/v1/logout", token: s.accessToken) { _, _, _ in } }
        clearSession()
    }

    private func adopt(_ s: AccountSession) {
        setSession(s)
        refreshProfile()
        NotificationCenter.default.post(name: AccountStore.didChange, object: nil)
        CloudSync.shared.accountDidChange()
    }

    private func setSession(_ s: AccountSession) {
        session = s
        if let d = try? JSONEncoder().encode(s) { SecretStore.save(d, account: "session") }
    }

    private func clearSession() {
        session = nil
        displayName = ""
        SecretStore.delete(account: "session")
        UserDefaults.standard.removeObject(forKey: "acct.name")
        NotificationCenter.default.post(name: AccountStore.didChange, object: nil)
        CloudSync.shared.accountDidChange()
    }

    // MARK: Tokens

    /// A token that is good for at least another minute (refreshing it if needed).
    func validToken(_ done: @escaping (Result<String, BackendError>) -> Void) {
        guard let s = session else { done(.failure(.notSignedIn)); return }
        if s.expiresAt.timeIntervalSinceNow >= 60 { done(.success(s.accessToken)); return }
        refresh { r in
            switch r {
            case .failure(let e): done(.failure(e))
            case .success:
                if let n = self.session { done(.success(n.accessToken)) } else { done(.failure(.notSignedIn)) }
            }
        }
    }

    private func refresh(_ done: @escaping (Result<Void, BackendError>) -> Void) {
        refreshWaiters.append(done)
        if refreshing { return }
        refreshing = true
        guard let s = session else { finishRefresh(.failure(.notSignedIn)); return }
        http("/auth/v1/token?grant_type=refresh_token", body: ["refresh_token": s.refreshToken]) { d, code, err in
            if let err = err { self.finishRefresh(.failure(err)); return }
            if code == 200, let d = d, let o = AccountStore.object(d), let n = self.parseSession(o) {
                self.setSession(n)
                self.finishRefresh(.success(()))
            } else if code == 400 || code == 401 || code == 403 {
                self.finishRefresh(.failure(.notSignedIn))
                self.clearSession()                       // the refresh token is no longer valid
            } else {
                self.finishRefresh(.failure(.message(AccountStore.errorText(d))))
            }
        }
    }

    private func finishRefresh(_ r: Result<Void, BackendError>) {
        let w = refreshWaiters
        refreshWaiters = []
        refreshing = false
        for cb in w { cb(r) }
    }

    // MARK: RPC

    /// Calls /rest/v1/rpc/<fn> as the signed-in user. Every RPC returns a JSON object.
    func rpc(_ fn: String, _ body: [String: Any] = [:], _ done: @escaping (Result<[String: Any], BackendError>) -> Void) {
        sendRPC(fn, body, retried: false, done)
    }

    private func sendRPC(_ fn: String, _ body: [String: Any], retried: Bool,
                         _ done: @escaping (Result<[String: Any], BackendError>) -> Void) {
        validToken { res in
            switch res {
            case .failure(let e): done(.failure(e))
            case .success(let token):
                self.http("/rest/v1/rpc/\(fn)", body: body, token: token) { d, code, err in
                    if let err = err { done(.failure(err)); return }
                    if code == 401 {
                        if retried { done(.failure(.notSignedIn)); return }
                        self.refresh { r in
                            if case .failure(let e) = r { done(.failure(e)); return }
                            self.sendRPC(fn, body, retried: true, done)
                        }
                        return
                    }
                    let obj = d.flatMap { AccountStore.object($0) }
                    guard (200...299).contains(code) else {
                        done(.failure(.server(status: code, code: (obj?["code"] as? String) ?? "",
                                              message: (obj?["message"] as? String) ?? "Server error (\(code)).")))
                        return
                    }
                    done(.success(obj ?? [:]))
                }
            }
        }
    }

    // MARK: Profile

    func refreshProfile() {
        guard isSignedIn else { return }
        rpc("get_my_profile") { res in
            guard case .success(let o) = res, o.bool("ok") == true, let n = o.string("display_name") else { return }
            self.displayName = n
            UserDefaults.standard.set(n, forKey: "acct.name")
            NotificationCenter.default.post(name: AccountStore.didChange, object: nil)
        }
    }
}
