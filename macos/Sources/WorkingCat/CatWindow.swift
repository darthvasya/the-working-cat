import AppKit
import CatCore

/// Borderless, transparent panel that never steals focus from the user's app.
/// Clicks on fully transparent pixels fall through to whatever is below.
final class CatPanel: NSPanel {
    init(view: NSView) {
        super.init(contentRect: NSRect(x: 0, y: 0, width: 100, height: 100),
                   styleMask: [.borderless, .nonactivatingPanel], backing: .buffered, defer: false)
        isOpaque = false
        backgroundColor = .clear
        hasShadow = false
        isReleasedWhenClosed = false
        hidesOnDeactivate = false
        becomesKeyOnlyIfNeeded = true
        collectionBehavior = [.canJoinAllSpaces, .stationary, .fullScreenAuxiliary, .ignoresCycle]
        contentView = view
    }

    override var canBecomeKey: Bool { false }
    override var canBecomeMain: Bool { false }
}

/// Draws the core's picture scaled up with crisp pixels; drag to move, right-click for the menu.
final class CatView: NSView {
    private let cat: OpaquePointer
    private var pixels: [UInt8] = []
    private let colorSpace = CGColorSpace(name: CGColorSpace.sRGB)!
    private var petting = false
    var menuProvider: (() -> NSMenu)?

    init(cat: OpaquePointer) {
        self.cat = cat
        super.init(frame: .zero)
    }

    @available(*, unavailable)
    required init?(coder: NSCoder) { fatalError("not used") }

    override var isOpaque: Bool { false }

    override func draw(_ dirtyRect: NSRect) {
        guard let context = NSGraphicsContext.current?.cgContext else { return }
        // Render at the real pixel size of the view, so the cartoon style is crisp on Retina.
        let backing = window?.backingScaleFactor ?? 2
        let catWidth = cat_picture_width(cat)
        let scale = max(1, Int((bounds.width * backing / CGFloat(catWidth)).rounded()))
        let width = Int(catWidth) * scale, height = Int(CAT_HEIGHT) * scale
        if pixels.count != width * height * 4 { pixels = [UInt8](repeating: 0, count: width * height * 4) }
        cat_render_scaled(cat, &pixels, Int32(scale))
        guard let provider = CGDataProvider(data: Data(pixels) as CFData),
              let image = CGImage(
                  width: width, height: height,
                  bitsPerComponent: 8, bitsPerPixel: 32, bytesPerRow: width * 4,
                  space: colorSpace,
                  bitmapInfo: CGBitmapInfo(rawValue: CGImageAlphaInfo.last.rawValue),
                  provider: provider, decode: nil, shouldInterpolate: false, intent: .defaultIntent)
        else { return }
        context.clear(bounds)
        context.interpolationQuality = .none
        context.draw(image, in: bounds)
    }

    override func acceptsFirstMouse(for event: NSEvent?) -> Bool { true }

    /// Pressing on the top of the head pets the cat; pressing anywhere else drags it.
    override func mouseDown(with event: NSEvent) {
        let point = convert(event.locationInWindow, from: nil)
        let x = Float(point.x / bounds.width) * Float(cat_picture_width(cat))
        let y = Float((bounds.height - point.y) / bounds.height) * Float(CAT_HEIGHT)
        if cat_head_hit(cat, x, y) != 0 {
            petting = true
            cat_pet(cat, 1)
        } else {
            window?.performDrag(with: event)
        }
    }

    override func mouseUp(with event: NSEvent) {
        if petting {
            petting = false
            cat_pet(cat, 0)
        }
    }

    override func menu(for event: NSEvent) -> NSMenu? {
        menuProvider?()
    }
}
