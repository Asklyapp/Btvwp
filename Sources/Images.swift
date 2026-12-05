import UIKit

enum ImageCache {
    static let shared = NSCache<NSString, UIImage>()
}

final class RemoteImageView: UIImageView {
    private var task: URLSessionDataTask?
    private var current: String?

    func set(path: String?, size: String) {
        task?.cancel()
        image = nil
        current = nil
        guard let path = path else { return }
        let key = size + path
        current = key
        if let cached = ImageCache.shared.object(forKey: key as NSString) {
            image = cached
            return
        }
        guard let url = URL(string: "https://image.tmdb.org/t/p/" + size + path) else { return }
        task = URLSession.shared.dataTask(with: url) { [weak self] data, _, _ in
            guard let data = data, let img = UIImage(data: data) else { return }
            ImageCache.shared.setObject(img, forKey: key as NSString)
            DispatchQueue.main.async {
                guard let self = self, self.current == key else { return }
                self.alpha = 0
                self.image = img
                UIView.animate(withDuration: 0.2) { self.alpha = 1 }
            }
        }
        task?.resume()
    }
}
