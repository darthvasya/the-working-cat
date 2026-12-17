import AppKit
import SwiftUI
import CatCore

private struct SavedCat: Codable {
    var name: String
    let record: Data

    init(name: String, look: CatLook) {
        self.name = name
        record = withUnsafeBytes(of: look) { Data($0) }
    }

    var look: CatLook? {
        var value = CatLook()
        guard record.count == MemoryLayout<CatLook>.size else { return nil }
        _ = withUnsafeMutableBytes(of: &value) { record.copyBytes(to: $0) }
        return cat_look_valid(&value) != 0 ? value : nil
    }

    // Render an idle copy so a live key bubble never ends up in the library.
    @MainActor func picture(scale: Int) -> NSImage? {
        guard var value = look, let copy = cat_create(1) else { return nil }
        defer { cat_destroy(copy) }
        cat_apply_look(copy, &value)
        let w = Int(cat_picture_width(copy)) * scale, h = Int(CAT_HEIGHT) * scale
        var pixels = [UInt8](repeating: 0, count: w * h * 4)
        cat_render_scaled(copy, &pixels, Int32(scale))
        guard let provider = CGDataProvider(data: Data(pixels) as CFData),
              let image = CGImage(width: w, height: h, bitsPerComponent: 8, bitsPerPixel: 32, bytesPerRow: w * 4,
                                  space: CGColorSpaceCreateDeviceRGB(),
                                  bitmapInfo: CGBitmapInfo(rawValue: CGImageAlphaInfo.last.rawValue),
                                  provider: provider, decode: nil, shouldInterpolate: false, intent: .defaultIntent)
        else { return nil }
        return NSImage(cgImage: image, size: .zero)
    }
}

@MainActor
final class CatLibrary: NSObject, ObservableObject, NSWindowDelegate {
    static func diaryPortrait(_ cat: OpaquePointer) -> NSImage? {
        SavedCat(name: "", look: cat_capture_look(cat)).picture(scale: 5)
    }

    private let cat: OpaquePointer
    private let apply: (CatLook) -> Void
    private let key = "savedCatsV1"
    private let tr = Strings.pick
    private var window: NSWindow?
    @Published fileprivate var cats: [SavedCat] = []
    @Published fileprivate var selected: String?

    init(cat: OpaquePointer, apply: @escaping (CatLook) -> Void) {
        self.cat = cat
        self.apply = apply
        super.init()
    }

    private func message(_ text: String) {
        let alert = NSAlert()
        alert.messageText = text
        alert.runModal()
    }

    private func confirm(_ text: String, action: String) -> Bool {
        let alert = NSAlert()
        alert.messageText = text
        alert.addButton(withTitle: Strings.cancel)
        alert.addButton(withTitle: action)
        return alert.runModal() == .alertSecondButtonReturn
    }

    private func load() -> Bool {
        NSApp.activate(ignoringOtherApps: true)
        if window != nil { return true }
        if let data = UserDefaults.standard.data(forKey: key) {
            guard let saved = try? PropertyListDecoder().decode([SavedCat].self, from: data),
                  saved.allSatisfy({ !$0.name.isEmpty && $0.look != nil }) else {
                message(tr("Cannot read the saved cats.", "Не удалось прочитать библиотеку котиков."))
                return false
            }
            cats = saved
        }
        selected = cats.first?.name
        return true
    }

    private func commit(_ next: [SavedCat], select name: String?) {
        guard let data = try? PropertyListEncoder().encode(next) else {
            message(tr("Could not save your cats.", "Не удалось сохранить библиотеку."))
            return
        }
        UserDefaults.standard.set(data, forKey: key)
        cats = next
        selected = name
    }

    func show() {
        guard load() else { return }
        if window == nil {
            let panel = NSWindow(contentViewController: NSHostingController(rootView: LibraryView(library: self)))
            panel.title = Strings.savedCats
            panel.styleMask = [.titled, .closable]
            panel.isReleasedWhenClosed = false
            panel.delegate = self
            panel.center()
            window = panel
        }
        window?.makeKeyAndOrderFront(nil)
    }

    func windowWillClose(_ notification: Notification) { window = nil }

    func saveCurrent() {
        guard load() else { return }
        editName(at: nil)
    }

    fileprivate func editName(at index: Int?) {
        func match(_ name: String) -> Int? {
            cats.firstIndex { $0.name.caseInsensitiveCompare(name) == .orderedSame }
        }
        let alert = NSAlert()
        alert.messageText = index == nil ? Strings.saveCat : tr("Rename Cat", "Переименовать котика")
        let field = NSTextField(frame: NSRect(x: 0, y: 0, width: 280, height: 24))
        if let index {
            field.stringValue = cats[index].name
        } else {
            var n = 1
            let prefix = tr("Cat ", "Котик ")
            while match(prefix + String(n)) != nil { n += 1 }
            field.stringValue = prefix + String(n)
        }
        alert.accessoryView = field
        alert.window.initialFirstResponder = field
        alert.addButton(withTitle: tr("Save", "Сохранить"))
        alert.addButton(withTitle: Strings.cancel)
        while alert.runModal() == .alertFirstButtonReturn {
            let name = field.stringValue.trimmingCharacters(in: .whitespacesAndNewlines)
            guard !name.isEmpty, name.utf16.count <= 48 else {
                alert.informativeText = tr("Enter a name of up to 48 characters.", "Введите имя до 48 символов.")
                continue
            }
            var next = cats
            if let index {
                if let taken = match(name), taken != index {
                    alert.informativeText = tr("That name is already in use.", "Это имя уже занято.")
                    continue
                }
                next[index].name = name
            } else {
                let entry = SavedCat(name: name, look: cat_capture_look(cat))
                if let taken = match(name) {
                    guard confirm(tr("Replace “\(name)”?", "Заменить котика «\(name)»?"),
                                  action: tr("Replace", "Заменить")) else { continue }
                    next[taken] = entry
                } else {
                    next.insert(entry, at: 0)
                }
            }
            commit(next, select: name)
            return
        }
    }

    fileprivate func delete(_ index: Int) {
        let name = cats[index].name
        guard confirm(tr("Delete “\(name)”?", "Удалить котика «\(name)» из библиотеки?"),
                      action: tr("Delete", "Удалить")) else { return }
        var next = cats
        next.remove(at: index)
        commit(next, select: next.isEmpty ? nil : next[min(index, next.count - 1)].name)
    }

    fileprivate func use(_ entry: SavedCat) {
        guard let look = entry.look else { return }
        apply(look)
        window?.close()
    }
}

private struct LibraryView: View {
    @ObservedObject var library: CatLibrary
    private let tr = Strings.pick
    private var index: Int? { library.cats.firstIndex { $0.name == library.selected } }

    var body: some View {
        VStack(spacing: 16) {
            HStack(spacing: 12) {
                List(selection: $library.selected) {
                    ForEach(library.cats, id: \.name) { entry in
                        HStack {
                            if let image = entry.picture(scale: 1) {
                                Image(nsImage: image).resizable().scaledToFit().frame(width: 56, height: 52)
                            }
                            Text(entry.name).lineLimit(1)
                        }.tag(entry.name)
                    }
                }.frame(width: 220)
                VStack {
                    if let index {
                        let entry = library.cats[index]
                        if let image = entry.picture(scale: 5) {
                            Image(nsImage: image).resizable().scaledToFit()
                        }
                        Text(entry.name).font(.headline).lineLimit(1)
                    } else {
                        Text(tr("Save your first cat", "Сохраните первого котика")).foregroundColor(.secondary)
                    }
                }
                .padding().frame(maxWidth: .infinity, maxHeight: .infinity)
                .background(Color(nsColor: .controlBackgroundColor), in: RoundedRectangle(cornerRadius: 12))
            }
            HStack {
                Button(Strings.saveCat + "…") { library.saveCurrent() }
                Button(tr("Rename…", "Переименовать…")) {
                    if let index { library.editName(at: index) }
                }.disabled(index == nil)
                Button(tr("Delete…", "Удалить…")) {
                    if let index { library.delete(index) }
                }.disabled(index == nil)
                Spacer()
                Button(tr("Apply", "Применить")) {
                    if let index { library.use(library.cats[index]) }
                }.disabled(index == nil).keyboardShortcut(.defaultAction)
            }
        }.padding(16).frame(width: 600, height: 390)
    }
}
