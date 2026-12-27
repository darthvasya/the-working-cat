import CatCore
import CoreGraphics

/// Where each macOS virtual key sits on the core's 15-unit laptop layout
/// (see cat_core.h), so the cat presses the same key on its own keyboard.
enum KeyLayout {
    struct Position {
        var row: Int32
        var x: Float // centre of the key in key units from the left edge
        var label: String? = nil // bubble name when the core's own name does not fit
    }

    static func position(for keyCode: Int) -> Position {
        table[keyCode] ?? Position(row: Int32(CAT_ROW_FUNCTION), x: 14.25)
    }

    /// Device-dependent modifier flags (NX_DEVICE*KEYMASK), to tell left and right keys apart.
    static let modifierMask: [Int: UInt64] = [
        0x3B: 0x0000_0001, // left control
        0x38: 0x0000_0002, // left shift
        0x3C: 0x0000_0004, // right shift
        0x37: 0x0000_0008, // left command
        0x36: 0x0000_0010, // right command
        0x3A: 0x0000_0020, // left option
        0x3D: 0x0000_0040, // right option
        0x3E: 0x0000_2000, // right control
        0x3F: 0x0080_0000, // fn
    ]

    /// The modifier each of those keys is, whichever side it is on.
    static let modifierFlag: [Int: CGEventFlags] = [
        0x3B: .maskControl, 0x3E: .maskControl, 0x38: .maskShift, 0x3C: .maskShift,
        0x37: .maskCommand, 0x36: .maskCommand, 0x3A: .maskAlternate, 0x3D: .maskAlternate,
        0x3F: .maskSecondaryFn,
    ]

    private static let table: [Int: Position] = {
        var t: [Int: Position] = [:]
        func key(_ code: Int, _ row: Int32, _ x: Float, _ label: String? = nil) {
            t[code] = Position(row: row, x: x, label: label)
        }
        func run(_ row: Int32, _ codes: [Int], from x: Float) {
            for (i, code) in codes.enumerated() { key(code, row, x + Float(i)) }
        }
        let f = Int32(CAT_ROW_FUNCTION), num = Int32(CAT_ROW_NUMBER), top = Int32(CAT_ROW_TOP)
        let home = Int32(CAT_ROW_HOME), bottom = Int32(CAT_ROW_BOTTOM), space = Int32(CAT_ROW_SPACE)

        key(0x35, f, 0.75) // esc
        run(f, [0x7A, 0x78, 0x63, 0x76, 0x60, 0x61, 0x62, 0x64, 0x65, 0x6D, 0x67, 0x6F], from: 2) // F1..F12

        key(0x32, num, 0.5) // `
        key(0x0A, num, 0.5) // § on ISO keyboards
        run(num, [0x12, 0x13, 0x14, 0x15, 0x17, 0x16, 0x1A, 0x1C, 0x19, 0x1D, 0x1B, 0x18], from: 1.5) // 1 .. =
        key(0x33, num, 14) // delete
        key(0x75, num, 14, "DEL") // forward delete
        key(0x73, f, 14.25, "HOME")
        key(0x77, f, 14.25, "END")
        key(0x74, f, 14.25, "PGUP")
        key(0x79, f, 14.25, "PGDN")
        key(0x72, f, 14.25, "HELP")

        key(0x30, top, 0.75) // tab
        run(top, [0x0C, 0x0D, 0x0E, 0x0F, 0x11, 0x10, 0x20, 0x22, 0x1F, 0x23, 0x21, 0x1E], from: 2) // Q .. ]
        key(0x2A, top, 14.25) // backslash

        key(0x39, home, 0.875) // caps lock
        run(home, [0x00, 0x01, 0x02, 0x03, 0x05, 0x04, 0x26, 0x28, 0x25, 0x29, 0x27], from: 2.25) // A .. '
        key(0x24, home, 13.875) // return

        key(0x38, bottom, 1.125) // left shift
        run(bottom, [0x06, 0x07, 0x08, 0x09, 0x0B, 0x2D, 0x2E, 0x2B, 0x2F, 0x2C], from: 2.75) // Z .. /
        key(0x3C, bottom, 13.625) // right shift

        key(0x3F, space, 0.5)    // fn
        key(0x3B, space, 1.5)    // control
        key(0x3A, space, 2.5)    // option
        key(0x37, space, 3.625)  // command
        key(0x31, space, 7)      // space
        key(0x36, space, 10.375) // right command
        key(0x3D, space, 11.5)   // right option
        key(0x3E, space, 11.5)   // right control
        key(0x7B, space, CAT_X_ARROW_LEFT)
        key(0x7E, space, CAT_X_ARROW_UP)
        key(0x7D, space, CAT_X_ARROW_DOWN)
        key(0x7C, space, CAT_X_ARROW_RIGHT)

        // Keypad: digits and operators press their twins on the main block.
        let keypadDigits = [0x52, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5B, 0x5C] // 0..9
        for (digit, code) in keypadDigits.enumerated() {
            key(code, num, digit == 0 ? 10.5 : 0.5 + Float(digit))
        }
        key(0x41, bottom, 10.75) // .
        key(0x4B, bottom, 11.75) // /
        key(0x43, num, 8.5, "*")
        key(0x4E, num, 11.5)     // -
        key(0x45, num, 12.5, "+")
        key(0x51, num, 12.5)     // =
        key(0x4C, home, 13.875)  // enter
        return t
    }()
}
