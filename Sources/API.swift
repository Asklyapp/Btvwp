import Foundation

enum APIError: LocalizedError {
    case http(Int), empty
    var errorDescription: String? {
        switch self {
        case .http(let c): return "TMDB error \(c)"
        case .empty: return "Empty response"
        }
    }
}

final class API {
    static let shared = API()
    private let session = URLSession(configuration: .default)
    private let decoder: JSONDecoder = {
        let d = JSONDecoder()
        d.keyDecodingStrategy = .convertFromSnakeCase
        return d
    }()

    func get<T: Decodable>(_ path: String, query: [String: String] = [:], as type: T.Type,
                           completion: @escaping (Result<T, Error>) -> Void) {
        var comps = URLComponents(string: "https://api.themoviedb.org/3" + path)!
        if !query.isEmpty { comps.queryItems = query.map { URLQueryItem(name: $0.key, value: $0.value) } }
        var req = URLRequest(url: comps.url!)
        req.setValue("Bearer " + Config.tmdbToken, forHTTPHeaderField: "Authorization")
        req.setValue("application/json", forHTTPHeaderField: "accept")
        session.dataTask(with: req) { [decoder] data, resp, err in
            let result: Result<T, Error>
            if let err = err {
                result = .failure(err)
            } else if let http = resp as? HTTPURLResponse, http.statusCode >= 400 {
                result = .failure(APIError.http(http.statusCode))
            } else if let data = data {
                do { result = .success(try decoder.decode(T.self, from: data)) }
                catch { result = .failure(error) }
            } else {
                result = .failure(APIError.empty)
            }
            DispatchQueue.main.async { completion(result) }
        }.resume()
    }

    func titles(_ path: String, query: [String: String] = [:],
                completion: @escaping (Result<[Title], Error>) -> Void) {
        get(path, query: query, as: Page.self) { res in
            completion(res.map { $0.results })
        }
    }
}
