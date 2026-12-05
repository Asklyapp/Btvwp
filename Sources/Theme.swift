import UIKit

/// Light/dark is app-controlled so it works on iOS 12 too. Changing it rebuilds the UI.
enum Theme {
    private static let darkKey = "bbtv.dark"
    static var isDark: Bool {
        get { return UserDefaults.standard.object(forKey: darkKey) as? Bool ?? true }
        set { UserDefaults.standard.set(newValue, forKey: darkKey) }
    }
    static var bg: UIColor { return isDark ? UIColor.black : UIColor(white: 0.96, alpha: 1) }
    static var card: UIColor { return isDark ? UIColor(white: 0.11, alpha: 1) : UIColor(white: 0.88, alpha: 1) }
    static var text: UIColor { return isDark ? UIColor.white : UIColor.black }
    static var secondary: UIColor { return isDark ? UIColor(white: 1, alpha: 0.6) : UIColor(white: 0, alpha: 0.55) }
    static var fill: UIColor { return isDark ? UIColor(white: 1, alpha: 0.18) : UIColor(white: 0, alpha: 0.08) }
    static var buttonBg: UIColor { return isDark ? UIColor.white : UIColor.black }
    static var buttonFg: UIColor { return isDark ? UIColor.black : UIColor.white }
    static var barStyle: UIBarStyle { return isDark ? .black : .default }
    static var spinner: UIActivityIndicatorView.Style { return isDark ? .white : .gray }
    static var isPad: Bool { return UIDevice.current.userInterfaceIdiom == .pad }
    static var scale: CGFloat { return isPad ? 1.3 : 1 }
}

enum Prefs {
    private static let advancedKey = "bbtv.advancedPlayer"
    /// Advanced Player: hides the provider's player, opens the native iOS player and adds Next Episode.
    /// Off = the provider's own embedded player, as in the earlier version.
    static var advancedPlayer: Bool {
        get { return UserDefaults.standard.object(forKey: advancedKey) as? Bool ?? true }
        set { UserDefaults.standard.set(newValue, forKey: advancedKey) }
    }
    private static let debugKey = "bbtv.debug"
    /// Shows a small readout over the player (video found? current time?).
    static var debug: Bool {
        get { return UserDefaults.standard.bool(forKey: debugKey) }
        set { UserDefaults.standard.set(newValue, forKey: debugKey) }
    }
}

final class GradientView: UIView {
    override class var layerClass: AnyClass { return CAGradientLayer.self }
    var gradient: CAGradientLayer { return layer as! CAGradientLayer }
    init(colors: [UIColor], locations: [NSNumber]? = nil) {
        super.init(frame: .zero)
        gradient.colors = colors.map { $0.cgColor }
        gradient.locations = locations
        isUserInteractionEnabled = false
    }
    required init?(coder: NSCoder) { fatalError() }
}
