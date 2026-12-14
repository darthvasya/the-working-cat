// Developer tool: renders the cat from the shared core into PNG files.
//
//   CatPreview frames <dir>   preview frames + docs/preview-style contact sheet
//   CatPreview icons <dir>    AppIcon.iconset (for iconutil) and cat.ico
import CatCore
import CoreGraphics
import Foundation
import ImageIO
import UniformTypeIdentifiers

struct Bitmap {
    var width: Int
    var height: Int
    var rgba: [UInt8]

    init(width: Int, height: Int, rgba: [UInt8]? = nil) {
        self.width = width
        self.height = height
        self.rgba = rgba ?? [UInt8](repeating: 0, count: width * height * 4)
    }

    /// Nearest-neighbour upscale (or downscale) to the given size.
    func resized(_ w: Int, _ h: Int) -> Bitmap {
        var out = Bitmap(width: w, height: h)
        for y in 0..<h {
            for x in 0..<w {
                let sx = x * width / w, sy = y * height / h
                for c in 0..<4 { out.rgba[(y * w + x) * 4 + c] = rgba[(sy * width + sx) * 4 + c] }
            }
        }
        return out
    }

    /// Copy `other` into this bitmap at (ox, oy), alpha-blended.
    mutating func draw(_ other: Bitmap, at ox: Int, _ oy: Int) {
        for y in 0..<other.height {
            for x in 0..<other.width {
                let s = (y * other.width + x) * 4
                let a = Int(other.rgba[s + 3])
                guard a > 0 else { continue }
                let d = ((y + oy) * width + x + ox) * 4
                for c in 0..<3 {
                    rgba[d + c] = UInt8((Int(other.rgba[s + c]) * a + Int(rgba[d + c]) * (255 - a)) / 255)
                }
                rgba[d + 3] = UInt8(max(Int(rgba[d + 3]), a))
            }
        }
    }

    mutating func fill(_ r: UInt8, _ g: UInt8, _ b: UInt8) {
        for i in stride(from: 0, to: rgba.count, by: 4) {
            rgba[i] = r; rgba[i + 1] = g; rgba[i + 2] = b; rgba[i + 3] = 255
        }
    }

    func pngData() -> Data {
        let provider = CGDataProvider(data: Data(rgba) as CFData)!
        let image = CGImage(
            width: width, height: height, bitsPerComponent: 8, bitsPerPixel: 32,
            bytesPerRow: width * 4, space: CGColorSpace(name: CGColorSpace.sRGB)!,
            bitmapInfo: CGBitmapInfo(rawValue: CGImageAlphaInfo.last.rawValue),
            provider: provider, decode: nil, shouldInterpolate: false, intent: .defaultIntent)!
        let data = NSMutableData()
        let dest = CGImageDestinationCreateWithData(data, UTType.png.identifier as CFString, 1, nil)!
        CGImageDestinationAddImage(dest, image, nil)
        CGImageDestinationFinalize(dest)
        return data as Data
    }

    func writePNG(to url: URL) throws {
        try pngData().write(to: url)
        print("wrote \(url.path)")
    }
}

/// Renders the cat in a style at `scale` picture pixels per cat pixel.
func render(_ cat: OpaquePointer, style: Int32, scale: Int) -> Bitmap {
    var bmp = Bitmap(width: Int(CAT_WIDTH) * scale, height: Int(CAT_HEIGHT) * scale)
    cat_set_style(cat, style)
    cat_render_scaled(cat, &bmp.rgba, Int32(scale))
    return bmp
}

func tick(_ cat: OpaquePointer, seconds: Double) {
    var t = 0.0
    while t < seconds {
        cat_tick(cat, 1.0 / 60.0)
        t += 1.0 / 60.0
    }
}

/// A few hand-made situations to look at the art.
func frames() -> [(String, OpaquePointer)] {
    var result: [(String, OpaquePointer)] = []

    // Simple keyboard, right-handed (the defaults): both paws type (Q and P).
    let simple = cat_create(7)!
    cat_mouse_move(simple, 0.5, 0.5)
    tick(simple, seconds: 0.5)
    // Types "HI", then presses Q and P together: the bubbles show the key names.
    for (id, x) in [(10, Float(7.25)), (11, Float(9.0))] {
        cat_key(simple, Int32(id), 1, x, Int32(id == 10 ? CAT_ROW_HOME : CAT_ROW_TOP))
        tick(simple, seconds: 0.1)
        cat_key(simple, Int32(id), 0, x, Int32(id == 10 ? CAT_ROW_HOME : CAT_ROW_TOP))
        tick(simple, seconds: 0.1)
    }
    cat_key(simple, 1, 1, 2.0, Int32(CAT_ROW_TOP))
    cat_key(simple, 2, 1, 11.0, Int32(CAT_ROW_TOP))
    tick(simple, seconds: 0.1)
    result.append(("simple", simple))

    // Full keyboard, right-handed: the right paw holds the mouse and clicks,
    // the left paw presses Enter (a right-hand key) for it.
    let full = cat_create(7)!
    cat_set_keyboard(full, Int32(CAT_KEYBOARD_FULL))
    cat_mouse_move(full, 0.5, 0.5)
    tick(full, seconds: 0.3)
    cat_mouse_move(full, 0.1, 0.2)
    cat_look_at(full, -300, -200)
    cat_mouse_button(full, Int32(CAT_BUTTON_LEFT), 1)
    tick(full, seconds: 0.4)
    cat_key(full, 4, 1, 13.875, Int32(CAT_ROW_HOME))
    tick(full, seconds: 0.05)
    result.append(("full", full))

    // Full keyboard, left-handed, typing F and J with both paws.
    let lefty = cat_create(7)!
    cat_set_keyboard(lefty, Int32(CAT_KEYBOARD_FULL))
    cat_set_left_handed(lefty, 1)
    cat_mouse_move(lefty, 0.5, 0.5)
    cat_look_at(lefty, 400, 300)
    tick(lefty, seconds: 0.5)
    cat_key(lefty, 5, 1, 5.25, Int32(CAT_ROW_HOME))
    cat_key(lefty, 6, 1, 8.25, Int32(CAT_ROW_HOME))
    tick(lefty, seconds: 0.05)
    result.append(("left-handed", lefty))

    // Flying letters: types M, E, O, W with pauses, so they are at different heights.
    let flying = cat_create(7)!
    cat_set_bubbles(flying, Int32(CAT_BUBBLES_FLOAT))
    cat_mouse_move(flying, 0.5, 0.5)
    tick(flying, seconds: 0.5)
    for (id, x, row) in [(20, Float(8.75), CAT_ROW_BOTTOM), (21, Float(4.0), CAT_ROW_TOP),
                         (22, Float(10.0), CAT_ROW_TOP), (23, Float(3.0), CAT_ROW_TOP)] {
        cat_key(flying, Int32(id), 1, x, Int32(row))
        tick(flying, seconds: 0.08)
        cat_key(flying, Int32(id), 0, x, Int32(row))
        tick(flying, seconds: 0.2)
    }
    result.append(("flying-letters", flying))

    let petted = cat_create(7)!
    cat_mouse_move(petted, 0.5, 0.5)
    tick(petted, seconds: 0.5)
    cat_pet(petted, 1)
    tick(petted, seconds: 0.1)
    result.append(("petted", petted))

    let sleepy = cat_create(7)!
    tick(sleepy, seconds: 32.0)
    result.append(("sleeping", sleepy))

    return result
}

/// Writes every situation in both styles, plus a contact sheet per style.
func writeFrames(to dir: URL, scale: Int = 6) throws {
    let shots = frames()
    let w = Int(CAT_WIDTH) * scale, h = Int(CAT_HEIGHT) * scale, gap = 4 * scale
    let columns = 2, rows = (shots.count + columns - 1) / columns
    for (style, suffix) in [(Int32(CAT_STYLE_PIXEL), ""), (Int32(CAT_STYLE_CARTOON), "-cartoon")] {
        var sheet = Bitmap(width: w * columns + gap * (columns + 1), height: h * rows + gap * (rows + 1))
        sheet.fill(0x2E, 0x34, 0x40)
        for (i, (name, cat)) in shots.enumerated() {
            let big = render(cat, style: style, scale: scale)
            try big.writePNG(to: dir.appendingPathComponent("\(name)\(suffix).png"))
            sheet.draw(big, at: gap + (i % columns) * (w + gap), gap + (i / columns) * (h + gap))
        }
        try sheet.writePNG(to: dir.appendingPathComponent("preview\(suffix).png"))
    }

    // One situation in every style: preview-styles.png.
    let styles = [CAT_STYLE_CARTOON, CAT_STYLE_PIXEL, CAT_STYLE_SKETCH, CAT_STYLE_NEON].map { Int32($0) }
    var sheet = Bitmap(width: w * 2 + gap * 3, height: h * 2 + gap * 3)
    sheet.fill(0x2E, 0x34, 0x40)
    for (i, style) in styles.enumerated() {
        sheet.draw(render(shots[0].1, style: style, scale: scale), at: gap + (i % 2) * (w + gap), gap + (i / 2) * (h + gap))
    }
    try sheet.writePNG(to: dir.appendingPathComponent("preview-styles.png"))
}

/// All coats side by side, in both styles: preview-coats.png and preview-coats-pixel.png.
func writeCoats(to dir: URL, scale: Int = 4) throws {
    let w = Int(CAT_WIDTH) * scale, h = Int(CAT_HEIGHT) * scale, gap = 4 * scale
    let count = Int(CAT_COAT_COUNT), columns = 4, rows = (count + columns - 1) / columns
    for (style, suffix) in [(Int32(CAT_STYLE_CARTOON), ""), (Int32(CAT_STYLE_PIXEL), "-pixel")] {
        var sheet = Bitmap(width: w * columns + gap * (columns + 1), height: h * rows + gap * (rows + 1))
        sheet.fill(0x2E, 0x34, 0x40)
        for i in 0..<count {
            let cat = cat_create(7)!
            cat_set_coat(cat, Int32(i))
            cat_set_bubbles(cat, 0)
            cat_mouse_move(cat, 0.5, 0.5)
            tick(cat, seconds: 0.5)
            if i == 3 { cat_pet(cat, 1) }
            cat_key(cat, 1, 1, 5.25, Int32(CAT_ROW_HOME))
            tick(cat, seconds: 0.05)
            sheet.draw(render(cat, style: style, scale: scale), at: gap + (i % columns) * (w + gap), gap + (i / columns) * (h + gap))
            cat_destroy(cat)
        }
        try sheet.writePNG(to: dir.appendingPathComponent("preview-coats\(suffix).png"))
    }
}

/// Every outline style: preview-outlines.png (cartoon) and preview-outlines-pixel.png.
func writeOutlines(to dir: URL, scale: Int = 4) throws {
    let w = Int(CAT_WIDTH) * scale, h = Int(CAT_HEIGHT) * scale, gap = 4 * scale
    let count = Int(CAT_OUTLINE_COUNT), columns = 3, rows = (count + columns - 1) / columns
    for (style, suffix) in [(Int32(CAT_STYLE_CARTOON), ""), (Int32(CAT_STYLE_PIXEL), "-pixel")] {
        var sheet = Bitmap(width: w * columns + gap * (columns + 1), height: h * rows + gap * (rows + 1))
        sheet.fill(0x2E, 0x34, 0x40)
        for i in 0..<count {
            let cat = cat_create(7)!
            cat_set_outline(cat, Int32(i))
            cat_set_bubbles(cat, 0)
            cat_mouse_move(cat, 0.5, 0.5)
            tick(cat, seconds: 0.5)
            cat_key(cat, 1, 1, 5.25, Int32(CAT_ROW_HOME))
            tick(cat, seconds: 0.05)
            sheet.draw(render(cat, style: style, scale: scale), at: gap + (i % columns) * (w + gap), gap + (i / columns) * (h + gap))
            cat_destroy(cat)
        }
        try sheet.writePNG(to: dir.appendingPathComponent("preview-outlines\(suffix).png"))
    }
}

/// Every figure: preview-figures.png (cartoon) and preview-figures-pixel.png.
func writeFigures(to dir: URL, scale: Int = 4) throws {
    let w = Int(CAT_WIDTH) * scale, h = Int(CAT_HEIGHT) * scale, gap = 4 * scale
    let count = Int(CAT_BODY_COUNT), columns = 4, rows = (count + columns - 1) / columns
    for (style, suffix) in [(Int32(CAT_STYLE_CARTOON), ""), (Int32(CAT_STYLE_PIXEL), "-pixel")] {
        var sheet = Bitmap(width: w * columns + gap * (columns + 1), height: h * rows + gap * (rows + 1))
        sheet.fill(0x2E, 0x34, 0x40)
        for i in 0..<count {
            let cat = cat_create(7)!
            cat_set_figure(cat, Int32(i))
            cat_set_bubbles(cat, 0)
            if i == 5 { cat_set_coat(cat, Int32(CAT_COAT_BLACK)) }
            if i == 3 { cat_set_coat(cat, Int32(CAT_COAT_SIAMESE)) }
            if i == 4 { cat_set_coat(cat, Int32(CAT_COAT_GREY_TABBY)) }
            if i == 6 { cat_set_coat(cat, Int32(CAT_COAT_CALICO)) }
            if i == 7 { cat_set_coat(cat, Int32(CAT_COAT_BLACK)); cat_set_desk(cat, 0) }
            cat_mouse_move(cat, 0.5, 0.5)
            tick(cat, seconds: 0.5)
            cat_key(cat, 1, 1, 5.25, Int32(CAT_ROW_HOME))
            tick(cat, seconds: 0.05)
            sheet.draw(render(cat, style: style, scale: scale), at: gap + (i % columns) * (w + gap), gap + (i / columns) * (h + gap))
            cat_destroy(cat)
        }
        try sheet.writePNG(to: dir.appendingPathComponent("preview-figures\(suffix).png"))
    }
}

/// The desk from above and in perspective, with either way for the paws to rest: preview-views.png.
func writeViews(to dir: URL, scale: Int = 5) throws {
    let w = Int(CAT_WIDTH) * scale, top = 26 * scale, h = Int(CAT_HEIGHT) * scale - top, gap = 4 * scale
    var sheet = Bitmap(width: w * 2 + gap * 3, height: h * 2 + gap * 3)
    sheet.fill(0x2E, 0x34, 0x40)
    for i in 0..<4 {
        let cat = cat_create(7)!
        cat_set_bubbles(cat, 0) // nothing above the cat: the empty rows are cut off
        cat_set_perspective(cat, Int32(i % 2))
        cat_set_rest(cat, Int32(i / 2))
        cat_set_keyboard(cat, Int32(i / 2))
        cat_mouse_move(cat, 0.5, 0.5)
        tick(cat, seconds: 2)
        if i / 2 == 1 { cat_mouse_button(cat, Int32(CAT_BUTTON_LEFT), 1) }
        tick(cat, seconds: 0.1)
        var picture = render(cat, style: Int32(CAT_STYLE_CARTOON), scale: scale)
        picture = Bitmap(width: w, height: h, rgba: Array(picture.rgba[(top * w * 4)...]))
        sheet.draw(picture, at: gap + (i % 2) * (w + gap), gap + (i / 2) * (h + gap))
        cat_destroy(cat)
    }
    try sheet.writePNG(to: dir.appendingPathComponent("preview-views.png"))
}

/// Six cats with very different settings: preview-showcase.png, the README's first picture.
func writeShowcase(to dir: URL, scale: Int = 4) throws {
    struct Look {
        var style, figure, coat, outline: Int32
        var colors: [Int32] // eyes, whiskers, desk, keyboard, mouse, pad
        var full = false, leftHanded = false, icons = false, petted = false
        var bubbles = Int32(CAT_BUBBLES_CLOUDS), letters: Int32 = 2
        var keys: [(Int32, Float, Int32)] = [] // row, x, id
    }
    let H = Int32(CAT_ROW_HOME), T = Int32(CAT_ROW_TOP), B = Int32(CAT_ROW_BOTTOM), S = Int32(CAT_ROW_SPACE)
    let looks: [Look] = [
        Look(style: Int32(CAT_STYLE_CARTOON), figure: Int32(CAT_BODY_CLASSIC), coat: Int32(CAT_COAT_GINGER),
             outline: Int32(CAT_OUTLINE_NORMAL), colors: [0, 0, 0, 0, 0, 0], keys: [(H, 7.25, 1), (T, 9.0, 2)]),
        Look(style: Int32(CAT_STYLE_NEON), figure: Int32(CAT_BODY_SLENDER), coat: Int32(CAT_COAT_SIAMESE),
             outline: Int32(CAT_OUTLINE_NORMAL), colors: [4, 2, 1, 2, 3, 3], full: true,
             bubbles: Int32(CAT_BUBBLES_FLOAT), keys: [(B, 8.75, 1), (T, 4.0, 2), (T, 10.0, 3)]),
        Look(style: Int32(CAT_STYLE_PIXEL), figure: Int32(CAT_BODY_CHUBBY), coat: Int32(CAT_COAT_GREY_TABBY),
             outline: Int32(CAT_OUTLINE_THICK), colors: [3, 0, 5, 4, 4, 2], full: true, leftHanded: true,
             letters: 1, keys: [(T, 2.0, 1), (T, 3.0, 2), (H, 9.25, 3)]),
        Look(style: Int32(CAT_STYLE_SKETCH), figure: Int32(CAT_BODY_KITTEN), coat: Int32(CAT_COAT_CALICO),
             outline: Int32(CAT_OUTLINE_STICKER), colors: [0, 0, 4, 3, 3, 5], keys: [(H, 5.25, 1)]),
        Look(style: Int32(CAT_STYLE_CARTOON), figure: Int32(CAT_BODY_UPRIGHT), coat: Int32(CAT_COAT_BLACK),
             outline: Int32(CAT_OUTLINE_TINTED), colors: [3, 2, 2, 5, 5, 1], petted: true),
        Look(style: Int32(CAT_STYLE_CARTOON), figure: Int32(CAT_BODY_SITTING), coat: Int32(CAT_COAT_WHITE),
             outline: Int32(CAT_OUTLINE_THICK), colors: [6, 1, 1, 1, 1, 4], icons: true,
             keys: [(B, 1.125, 1), (S, 7.0, 2)]),
    ]
    let w = Int(CAT_WIDTH) * scale, h = Int(CAT_HEIGHT) * scale, gap = 3 * scale, columns = 3
    var sheet = Bitmap(width: w * columns + gap * (columns + 1), height: h * 2 + gap * 3)
    sheet.fill(0x2E, 0x34, 0x40)
    for (i, look) in looks.enumerated() {
        let cat = cat_create(11)!
        cat_set_figure(cat, look.figure)
        cat_set_coat(cat, look.coat)
        cat_set_outline(cat, look.outline)
        for (part, choice) in look.colors.enumerated() { cat_set_color(cat, Int32(part), choice) }
        if look.full { cat_set_keyboard(cat, Int32(CAT_KEYBOARD_FULL)) }
        if look.leftHanded { cat_set_left_handed(cat, 1) }
        cat_set_key_icons(cat, look.icons ? 1 : 0)
        cat_set_bubbles(cat, look.bubbles)
        cat_set_letter_size(cat, look.letters)
        cat_mouse_move(cat, 0.5, 0.5)
        cat_look_at(cat, i % 2 == 0 ? -200 : 200, 120)
        tick(cat, seconds: 0.5)
        for (row, x, id) in look.keys {
            cat_key(cat, id, 1, x, row)
            tick(cat, seconds: 0.12)
            if id != look.keys.last?.2 { cat_key(cat, id, 0, x, row) }
            tick(cat, seconds: 0.12)
        }
        if look.petted { cat_pet(cat, 1); tick(cat, seconds: 0.1) }
        sheet.draw(render(cat, style: look.style, scale: scale), at: gap + (i % columns) * (w + gap), gap + (i / columns) * (h + gap))
        cat_destroy(cat)
    }
    try sheet.writePNG(to: dir.appendingPathComponent("preview-showcase.png"))
}

func writeIcons(to dir: URL) throws {
    var base = Bitmap(width: Int(CAT_ICON_SIZE), height: Int(CAT_ICON_SIZE))
    cat_render_icon(&base.rgba)

    let iconset = dir.appendingPathComponent("AppIcon.iconset")
    try FileManager.default.createDirectory(at: iconset, withIntermediateDirectories: true)
    for size in [16, 32, 128, 256, 512] {
        try base.resized(size, size).writePNG(to: iconset.appendingPathComponent("icon_\(size)x\(size).png"))
        try base.resized(size * 2, size * 2)
            .writePNG(to: iconset.appendingPathComponent("icon_\(size)x\(size)@2x.png"))
    }

    // .ico with PNG-compressed entries (supported since Windows Vista).
    let sizes = [16, 32, 48, 64, 128, 256]
    let pngs = sizes.map { base.resized($0, $0).pngData() }
    var ico = Data()
    func u16(_ v: Int) { ico.append(UInt8(v & 0xFF)); ico.append(UInt8(v >> 8 & 0xFF)) }
    func u32(_ v: Int) { u16(v & 0xFFFF); u16(v >> 16 & 0xFFFF) }
    u16(0); u16(1); u16(sizes.count)
    var offset = 6 + 16 * sizes.count
    for (size, png) in zip(sizes, pngs) {
        ico.append(UInt8(size >= 256 ? 0 : size))
        ico.append(UInt8(size >= 256 ? 0 : size))
        ico.append(0); ico.append(0)
        u16(1); u16(32)
        u32(png.count); u32(offset)
        offset += png.count
    }
    pngs.forEach { ico.append($0) }
    let icoURL = dir.appendingPathComponent("cat.ico")
    try ico.write(to: icoURL)
    print("wrote \(icoURL.path)")
}

let args = CommandLine.arguments
guard args.count == 3, ["frames", "icons"].contains(args[1]) else {
    print("usage: CatPreview frames|icons <output dir>")
    exit(2)
}
let out = URL(fileURLWithPath: args[2], isDirectory: true)
try FileManager.default.createDirectory(at: out, withIntermediateDirectories: true)
if args[1] == "frames" {
    try writeFrames(to: out)
    try writeCoats(to: out)
    try writeOutlines(to: out)
    try writeFigures(to: out)
    try writeViews(to: out)
    try writeShowcase(to: out)
} else {
    try writeIcons(to: out)
}
