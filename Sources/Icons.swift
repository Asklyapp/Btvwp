import UIKit

enum Icons {
    /// SF Symbols on iOS 13+, hand-drawn template icons on iOS 12.
    static func tab(_ name: String) -> UIImage? {
        if #available(iOS 13.0, *) {
            let symbols = ["home": "house.fill", "movies": "film", "tv": "tv", "library": "rectangle.stack.fill", "search": "magnifyingglass"]
            if let sym = symbols[name], let img = UIImage(systemName: sym) { return img }
        }
        let renderer = UIGraphicsImageRenderer(size: CGSize(width: 26, height: 26))
        let img = renderer.image { _ in
            UIColor.black.setFill()
            UIColor.black.setStroke()
            switch name {
            case "home":
                let p = UIBezierPath()
                p.move(to: CGPoint(x: 13, y: 2.5)); p.addLine(to: CGPoint(x: 24, y: 12)); p.addLine(to: CGPoint(x: 21, y: 12))
                p.addLine(to: CGPoint(x: 21, y: 23)); p.addLine(to: CGPoint(x: 5, y: 23)); p.addLine(to: CGPoint(x: 5, y: 12))
                p.addLine(to: CGPoint(x: 2, y: 12)); p.close(); p.fill()
            case "movies":
                let p = UIBezierPath(roundedRect: CGRect(x: 2, y: 5, width: 22, height: 16), cornerRadius: 3)
                p.move(to: CGPoint(x: 10, y: 9)); p.addLine(to: CGPoint(x: 17, y: 13)); p.addLine(to: CGPoint(x: 10, y: 17)); p.close()
                p.usesEvenOddFillRule = true; p.fill()
            case "tv":
                let p = UIBezierPath(roundedRect: CGRect(x: 2, y: 4, width: 22, height: 15), cornerRadius: 3)
                p.append(UIBezierPath(roundedRect: CGRect(x: 5, y: 7, width: 16, height: 9), cornerRadius: 1.5))
                p.usesEvenOddFillRule = true; p.fill()
                UIBezierPath(roundedRect: CGRect(x: 8, y: 21, width: 10, height: 2.5), cornerRadius: 1).fill()
            case "library":
                for r in [CGRect(x: 6, y: 3, width: 14, height: 3), CGRect(x: 4, y: 8, width: 18, height: 3), CGRect(x: 2, y: 13, width: 22, height: 10)] {
                    UIBezierPath(roundedRect: r, cornerRadius: 2).fill()
                }
            default:
                let c = UIBezierPath(ovalIn: CGRect(x: 3.5, y: 3.5, width: 14, height: 14)); c.lineWidth = 2.6; c.stroke()
                let h = UIBezierPath(); h.move(to: CGPoint(x: 16, y: 16)); h.addLine(to: CGPoint(x: 23, y: 23))
                h.lineWidth = 3; h.lineCapStyle = .round; h.stroke()
            }
        }
        return img.withRenderingMode(.alwaysTemplate)
    }
}
