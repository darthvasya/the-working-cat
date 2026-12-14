import AppKit
import CatCore

@MainActor
final class AppDelegate: NSObject, NSApplicationDelegate, NSMenuDelegate {
    private let cat: OpaquePointer = cat_create(UInt32.random(in: 1...UInt32.max))
    private var panel: CatPanel!
    private var catView: CatView!
    private var statusItem: NSStatusItem!
    private var keyboard: KeyboardMonitor!
    private var scrollMonitors: [Any] = []
    private var timer: Timer?
    private var lastTick = CACurrentMediaTime()
    private var lastButtons = 0
    private let defaults = UserDefaults.standard
    private var statistics: Statistics!

    private static let scales = 2...6

    private var scale: Int {
        get {
            let value = defaults.integer(forKey: "scale")
            return Self.scales.contains(value) ? value : 4
        }
        set { defaults.set(newValue, forKey: "scale") }
    }

    private var onTop: Bool {
        get { defaults.object(forKey: "onTop") as? Bool ?? true }
        set { defaults.set(newValue, forKey: "onTop") }
    }

    private var leftHanded: Bool {
        get { defaults.bool(forKey: "leftHanded") }
        set { defaults.set(newValue, forKey: "leftHanded") }
    }

    static let mouseHoldRange: ClosedRange<Double> = 0.1...60
    static let sleepAfterRange: ClosedRange<Double> = 5...3600 // or 0 = never

    private var mouseHold: Double {
        get { defaults.object(forKey: "mouseHold") as? Double ?? 1.5 }
        set { defaults.set(newValue, forKey: "mouseHold") }
    }

    /// The custom letter colour, 0xRRGGBB.
    private var letterRGB: Int {
        get { defaults.object(forKey: "letterRGB") as? Int ?? 0xFF8A3D }
        set { defaults.set(newValue, forKey: "letterRGB") }
    }

    static let deskLengthRange = Double(CAT_DESK_LENGTH_MIN)...Double(CAT_DESK_LENGTH_MAX) // percent

    private var deskLength: Int {
        get { defaults.object(forKey: "deskLength") as? Int ?? 100 }
        set { defaults.set(newValue, forKey: "deskLength") }
    }

    private var sleepAfter: Double {
        get { defaults.object(forKey: "sleepAfter") as? Double ?? 30 }
        set { defaults.set(newValue, forKey: "sleepAfter") }
    }

    private var letterSize: Int {
        get {
            let value = defaults.integer(forKey: "letterSize")
            return (1...4).contains(value) ? value : 2
        }
        set { defaults.set(newValue, forKey: "letterSize") }
    }

    private var bubbleMode: Int {
        get {
            if defaults.object(forKey: "bubbleMode") == nil { // settings from versions with an on/off switch
                return defaults.object(forKey: "bubbles") as? Bool ?? true ? Int(CAT_BUBBLES_CLOUDS) : Int(CAT_BUBBLES_OFF)
            }
            let value = defaults.integer(forKey: "bubbleMode")
            return (Int(CAT_BUBBLES_OFF)...Int(CAT_BUBBLES_FLOAT)).contains(value) ? value : Int(CAT_BUBBLES_CLOUDS)
        }
        set { defaults.set(newValue, forKey: "bubbleMode") }
    }

    private var style: Int {
        get {
            if defaults.object(forKey: "style") == nil { // settings from versions with a cartoon switch
                return defaults.bool(forKey: "cartoon") ? Int(CAT_STYLE_CARTOON) : Int(CAT_STYLE_PIXEL)
            }
            let value = defaults.integer(forKey: "style")
            return (0..<Int(CAT_STYLE_COUNT)).contains(value) ? value : 0
        }
        set { defaults.set(newValue, forKey: "style") }
    }

    private var coat: Int {
        get {
            let value = defaults.integer(forKey: "coat")
            return (0..<Int(CAT_COAT_COUNT)).contains(value) ? value : 0
        }
        set { defaults.set(newValue, forKey: "coat") }
    }

    private var fullKeyboard: Bool {
        get { defaults.bool(forKey: "fullKeyboard") }
        set { defaults.set(newValue, forKey: "fullKeyboard") }
    }

    // MARK: - Lifecycle

    func applicationDidFinishLaunching(_ notification: Notification) {
        statistics = Statistics(cat: cat)
        applyCatSettings()
        catView = CatView(cat: cat)
        catView.menuProvider = { [unowned self] in
            let menu = NSMenu()
            self.fill(menu)
            return menu
        }
        panel = CatPanel(view: catView)
        panel.setContentSize(contentSize)
        restorePosition()
        applyOnTop()
        panel.orderFrontRegardless()

        setupStatusItem()
        setupScrollMonitors()
        keyboard = KeyboardMonitor(cat: cat)
        keyboard.start()

        NotificationCenter.default.addObserver(
            self, selector: #selector(panelMoved), name: NSWindow.didMoveNotification, object: panel)
        NotificationCenter.default.addObserver(
            self, selector: #selector(screensChanged),
            name: NSApplication.didChangeScreenParametersNotification, object: nil)

        let timer = Timer(timeInterval: 1.0 / 60.0, target: self, selector: #selector(tick),
                          userInfo: nil, repeats: true)
        RunLoop.main.add(timer, forMode: .common)
        self.timer = timer
    }

    func applicationWillTerminate(_ notification: Notification) {
        statistics.save()
        savePosition()
    }

    // MARK: - Animation loop

    @objc private func tick() {
        let now = CACurrentMediaTime()
        let dt = now - lastTick
        lastTick = now

        // Cursor position needs no permission, so the mouse paw always works.
        let cursor = NSEvent.mouseLocation
        if let screen = NSScreen.screens.first(where: { NSMouseInRect(cursor, $0.frame, false) }) ?? NSScreen.main {
            let f = screen.frame
            cat_mouse_move(cat, Float((cursor.x - f.minX) / f.width), Float(1 - (cursor.y - f.minY) / f.height))
        }
        let frame = panel.frame
        var face = (x: Float(0), y: Float(0))
        cat_face_position(cat, &face.x, &face.y)
        let faceX = frame.minX + frame.width * CGFloat(face.x) / CGFloat(cat_picture_width(cat))
        let faceY = frame.maxY - frame.height * CGFloat(face.y) / CGFloat(CAT_HEIGHT)
        cat_look_at(cat, Float(cursor.x - faceX), Float(faceY - cursor.y))

        let buttons = NSEvent.pressedMouseButtons
        if buttons != lastButtons {
            let mapping: [(bit: Int, button: Int32)] = [
                (0, Int32(CAT_BUTTON_LEFT)), (1, Int32(CAT_BUTTON_RIGHT)), (2, Int32(CAT_BUTTON_MIDDLE)),
            ]
            for (bit, button) in mapping {
                let isDown = buttons & (1 << bit) != 0
                if isDown != (lastButtons & (1 << bit) != 0) { cat_mouse_button(cat, button, isDown ? 1 : 0) }
            }
            lastButtons = buttons
        }

        if cat_tick(cat, dt) != 0 { catView.needsDisplay = true }
    }

    private func setupScrollMonitors() {
        let cat = self.cat
        let handle: (NSEvent) -> Void = { event in
            let delta = event.hasPreciseScrollingDeltas ? event.scrollingDeltaY / 12 : event.scrollingDeltaY
            if delta != 0 { cat_scroll(cat, Float(delta)) }
        }
        if let monitor = NSEvent.addGlobalMonitorForEvents(matching: .scrollWheel, handler: handle) {
            scrollMonitors.append(monitor)
        }
        if let monitor = NSEvent.addLocalMonitorForEvents(matching: .scrollWheel, handler: { handle($0); return $0 }) {
            scrollMonitors.append(monitor)
        }
    }

    // MARK: - Window placement

    private var contentSize: NSSize {
        NSSize(width: CGFloat(cat_picture_width(cat)) * CGFloat(scale), height: CGFloat(CAT_HEIGHT) * CGFloat(scale))
    }

    /// After the scale or the length of the desk has changed. The cat keeps
    /// standing on the same spot: same bottom edge and centre.
    private func fitPanel() {
        let old = panel.frame, size = contentSize
        guard old.size != size else { return }
        panel.setFrame(NSRect(x: old.midX - size.width / 2, y: old.minY, width: size.width, height: size.height),
                       display: true)
        savePosition()
    }

    private func restorePosition() {
        if defaults.object(forKey: "x") != nil {
            let origin = NSPoint(x: defaults.double(forKey: "x"), y: defaults.double(forKey: "y"))
            let frame = NSRect(origin: origin, size: contentSize)
            if NSScreen.screens.contains(where: { $0.visibleFrame.intersects(frame) }) {
                panel.setFrameOrigin(origin)
                return
            }
        }
        moveToCorner()
    }

    @objc private func moveToCorner() {
        guard let screen = NSScreen.main else { return }
        let area = screen.visibleFrame, size = contentSize
        panel.setFrameOrigin(NSPoint(x: area.maxX - size.width - 24, y: area.minY + 24))
        savePosition()
    }

    private func savePosition() {
        guard let panel else { return }
        defaults.set(panel.frame.minX, forKey: "x")
        defaults.set(panel.frame.minY, forKey: "y")
    }

    @objc private func panelMoved() { savePosition() }

    @objc private func screensChanged() {
        if !NSScreen.screens.contains(where: { $0.visibleFrame.intersects(panel.frame) }) { moveToCorner() }
    }

    private func applyOnTop() {
        panel.level = onTop ? .floating : .normal
    }

    private func applyCatSettings() {
        cat_set_left_handed(cat, leftHanded ? 1 : 0)
        cat_set_keyboard(cat, Int32(fullKeyboard ? CAT_KEYBOARD_FULL : CAT_KEYBOARD_SIMPLE))
        cat_set_bubbles(cat, Int32(bubbleMode))
        cat_set_letter_size(cat, Int32(letterSize))
        cat_set_key_icons(cat, defaults.bool(forKey: "keyIcons") ? 1 : 0)
        cat_set_style(cat, Int32(style))
        cat_set_coat(cat, Int32(coat))
        cat_set_outline(cat, Int32(defaults.integer(forKey: "outline")))
        cat_set_figure(cat, Int32(defaults.integer(forKey: "figure")))
        cat_set_desk(cat, defaults.object(forKey: "desk") as? Bool ?? true ? 1 : 0)
        cat_set_desk_length(cat, Int32(deskLength))
        cat_set_pad(cat, defaults.object(forKey: "pad") as? Bool ?? true ? 1 : 0)
        cat_set_mouse_hold(cat, mouseHold)
        cat_set_sleep_after(cat, sleepAfter)
        for part in 0..<Int(CAT_PART_COUNT) {
            cat_set_color(cat, Int32(part), Int32(defaults.integer(forKey: "color\(part)")))
        }
        cat_set_custom_letter_color(cat, UInt32(truncatingIfNeeded: letterRGB))
        if panel != nil { fitPanel() }
        catView?.needsDisplay = true
    }

    // MARK: - Menu

    private func setupStatusItem() {
        statusItem = NSStatusBar.system.statusItem(withLength: NSStatusItem.squareLength)
        if let button = statusItem.button {
            if let image = NSImage(systemSymbolName: "cat.fill", accessibilityDescription: "The Working Cat") {
                image.isTemplate = true
                button.image = image
            } else {
                button.title = "🐱"
            }
        }
        let menu = NSMenu()
        menu.delegate = self
        statusItem.menu = menu
    }

    func menuNeedsUpdate(_ menu: NSMenu) {
        menu.removeAllItems()
        fill(menu)
    }

    private func fill(_ menu: NSMenu) {
        menu.addItem(withTitle: Strings.statistics + "…", action: #selector(openStatistics), keyEquivalent: "").target = self
        menu.addItem(withTitle: Strings.randomCat, action: #selector(randomCat), keyEquivalent: "").target = self
        menu.addItem(.separator())

        let sizeMenu = NSMenu()
        for value in Self.scales {
            let item = NSMenuItem(title: "\(value)×", action: #selector(chooseScale(_:)), keyEquivalent: "")
            item.target = self
            item.tag = value
            item.state = value == scale ? .on : .off
            sizeMenu.addItem(item)
        }
        let sizeItem = NSMenuItem(title: Strings.size, action: nil, keyEquivalent: "")
        sizeItem.submenu = sizeMenu
        menu.addItem(sizeItem)

        let styleMenu = NSMenu()
        for (index, title) in Strings.styles.enumerated() where index < Int(CAT_STYLE_COUNT) {
            let item = NSMenuItem(title: title, action: #selector(chooseStyle(_:)), keyEquivalent: "")
            item.target = self
            item.tag = index
            item.state = index == style ? .on : .off
            styleMenu.addItem(item)
        }
        let styleItem = NSMenuItem(title: Strings.style, action: nil, keyEquivalent: "")
        styleItem.submenu = styleMenu
        menu.addItem(styleItem)

        let figureMenu = NSMenu()
        let figure = defaults.integer(forKey: "figure")
        for (index, title) in Strings.figures.enumerated() where index < Int(CAT_BODY_COUNT) {
            let item = NSMenuItem(title: title, action: #selector(chooseFigure(_:)), keyEquivalent: "")
            item.target = self
            item.tag = index
            item.state = index == figure ? .on : .off
            figureMenu.addItem(item)
        }
        let figureItem = NSMenuItem(title: Strings.figure, action: nil, keyEquivalent: "")
        figureItem.submenu = figureMenu
        menu.addItem(figureItem)

        let outlineMenu = NSMenu()
        let outline = defaults.integer(forKey: "outline")
        for (index, title) in Strings.outlines.enumerated() where index < Int(CAT_OUTLINE_COUNT) {
            let item = NSMenuItem(title: title, action: #selector(chooseOutline(_:)), keyEquivalent: "")
            item.target = self
            item.tag = index
            item.state = index == outline ? .on : .off
            outlineMenu.addItem(item)
        }
        let outlineItem = NSMenuItem(title: Strings.outline, action: nil, keyEquivalent: "")
        outlineItem.submenu = outlineMenu
        menu.addItem(outlineItem)

        let coatMenu = NSMenu()
        for (index, title) in Strings.coats.enumerated() {
            let item = NSMenuItem(title: title, action: #selector(chooseCoat(_:)), keyEquivalent: "")
            item.target = self
            item.tag = index
            item.state = index == coat ? .on : .off
            coatMenu.addItem(item)
        }
        let coatItem = NSMenuItem(title: Strings.coat, action: nil, keyEquivalent: "")
        coatItem.submenu = coatMenu
        menu.addItem(coatItem)

        let colorsMenu = NSMenu()
        for (part, entry) in Strings.colorParts.enumerated() {
            let partMenu = NSMenu()
            let chosen = defaults.integer(forKey: "color\(part)")
            let count = min(entry.options.count, Int(cat_color_count(Int32(part))))
            for choice in 0..<count {
                let item = NSMenuItem(title: entry.options[choice], action: #selector(chooseColor(_:)), keyEquivalent: "")
                item.target = self
                item.tag = part * 100 + choice
                item.state = choice == chosen ? .on : .off
                partMenu.addItem(item)
            }
            let partItem = NSMenuItem(title: entry.title, action: nil, keyEquivalent: "")
            partItem.submenu = partMenu
            colorsMenu.addItem(partItem)
        }
        let colorsItem = NSMenuItem(title: Strings.colors, action: nil, keyEquivalent: "")
        colorsItem.submenu = colorsMenu
        menu.addItem(colorsItem)

        let keyboardMenu = NSMenu()
        for (title, full) in [(Strings.keyboardSimple, false), (Strings.keyboardFull, true)] {
            let item = NSMenuItem(title: title, action: #selector(chooseKeyboard(_:)), keyEquivalent: "")
            item.target = self
            item.tag = full ? 1 : 0
            item.state = full == fullKeyboard ? .on : .off
            keyboardMenu.addItem(item)
        }
        let keyboardItem = NSMenuItem(title: Strings.keyboard, action: nil, keyEquivalent: "")
        keyboardItem.submenu = keyboardMenu
        menu.addItem(keyboardItem)

        let deskItem = menu.addItem(withTitle: Strings.desk, action: #selector(toggleDesk), keyEquivalent: "")
        deskItem.target = self
        deskItem.state = defaults.object(forKey: "desk") as? Bool ?? true ? .on : .off

        let padItem = menu.addItem(withTitle: Strings.pad, action: #selector(togglePad), keyEquivalent: "")
        padItem.target = self
        padItem.state = defaults.object(forKey: "pad") as? Bool ?? true ? .on : .off

        let handItem = menu.addItem(withTitle: Strings.leftHanded, action: #selector(toggleLeftHanded), keyEquivalent: "")
        handItem.target = self
        handItem.state = leftHanded ? .on : .off

        let bubblesMenu = NSMenu()
        for (index, title) in Strings.bubbleModes.enumerated() {
            let item = NSMenuItem(title: title, action: #selector(chooseBubbles(_:)), keyEquivalent: "")
            item.target = self
            item.tag = index
            item.state = index == bubbleMode ? .on : .off
            bubblesMenu.addItem(item)
        }
        bubblesMenu.addItem(.separator())
        for (index, title) in Strings.letterSizes.enumerated() {
            let item = NSMenuItem(title: title, action: #selector(chooseLetterSize(_:)), keyEquivalent: "")
            item.target = self
            item.tag = index + 1
            item.state = index + 1 == letterSize ? .on : .off
            bubblesMenu.addItem(item)
        }
        bubblesMenu.addItem(.separator())
        let iconsItem = NSMenuItem(title: Strings.keyIcons, action: #selector(toggleKeyIcons), keyEquivalent: "")
        iconsItem.target = self
        iconsItem.state = defaults.bool(forKey: "keyIcons") ? .on : .off
        bubblesMenu.addItem(iconsItem)
        let bubblesItem = NSMenuItem(title: Strings.bubbles, action: nil, keyEquivalent: "")
        bubblesItem.submenu = bubblesMenu
        menu.addItem(bubblesItem)

        menu.addItem(withTitle: Strings.tuningItem, action: #selector(openTuning), keyEquivalent: "").target = self

        let topItem = menu.addItem(withTitle: Strings.alwaysOnTop, action: #selector(toggleOnTop), keyEquivalent: "")
        topItem.target = self
        topItem.state = onTop ? .on : .off
        menu.addItem(withTitle: Strings.moveToCorner, action: #selector(moveToCorner), keyEquivalent: "").target = self

        if !keyboard.hasAccess {
            menu.addItem(.separator())
            menu.addItem(withTitle: Strings.allowKeyboard, action: #selector(allowKeyboard), keyEquivalent: "")
                .target = self
        }
        menu.addItem(.separator())
        menu.addItem(withTitle: Strings.quit, action: #selector(NSApplication.terminate(_:)), keyEquivalent: "q")
    }

    @objc private func chooseScale(_ sender: NSMenuItem) {
        scale = sender.tag
        fitPanel()
    }

    @objc private func chooseStyle(_ sender: NSMenuItem) {
        style = sender.tag
        applyCatSettings()
    }

    @objc private func openStatistics() { statistics.show() }

    /// Fine tuning: the user types their own numbers within the ranges.
    @objc private func openTuning() {
        func field(_ value: Double) -> NSTextField {
            let field = NSTextField(string: Strings.number(value))
            field.alignment = .right
            field.widthAnchor.constraint(equalToConstant: 72).isActive = true
            return field
        }
        let hold = field(mouseHold), sleep = field(sleepAfter), length = field(Double(deskLength))
        let grid = NSGridView(views: [
            [NSTextField(labelWithString: Strings.mouseHold), hold, NSTextField(labelWithString: Strings.mouseHoldRange)],
            [NSTextField(labelWithString: Strings.sleepAfter), sleep, NSTextField(labelWithString: Strings.sleepAfterRange)],
            [NSTextField(labelWithString: Strings.deskLength), length, NSTextField(labelWithString: Strings.deskLengthRange)],
        ])
        grid.rowSpacing = 8
        grid.columnSpacing = 8
        grid.rowAlignment = .firstBaseline
        grid.frame = NSRect(origin: .zero, size: grid.fittingSize)

        NSApp.activate(ignoringOtherApps: true)
        var problem: String?
        while true {
            let alert = NSAlert()
            alert.messageText = Strings.tuning
            alert.informativeText = problem ?? Strings.tuningHint
            if problem != nil { alert.alertStyle = .warning }
            alert.accessoryView = grid
            alert.addButton(withTitle: Strings.ok)
            alert.addButton(withTitle: Strings.cancel)
            alert.window.initialFirstResponder = hold
            guard alert.runModal() == .alertFirstButtonReturn else { return }
            guard let newHold = Strings.parseNumber(hold.stringValue), Self.mouseHoldRange.contains(newHold) else {
                problem = Strings.mouseHoldError
                continue
            }
            guard let newSleep = Strings.parseNumber(sleep.stringValue),
                  newSleep == 0 || Self.sleepAfterRange.contains(newSleep) else {
                problem = Strings.sleepAfterError
                continue
            }
            guard let newLength = Strings.parseNumber(length.stringValue), Self.deskLengthRange.contains(newLength) else {
                problem = Strings.deskLengthError
                continue
            }
            mouseHold = newHold
            sleepAfter = newSleep
            deskLength = Int(newLength.rounded())
            applyCatSettings()
            return
        }
    }

    /// Everything about the cat's looks at random: style, figure, coat, outline,
    /// colours, keyboard, desk, pad and key names. Hand, sizes and timings stay.
    @objc private func randomCat() {
        func pick(_ count: Int32) -> Int { Int.random(in: 0..<Int(count)) }
        defaults.set(pick(CAT_STYLE_COUNT), forKey: "style")
        defaults.set(pick(CAT_BODY_COUNT), forKey: "figure")
        defaults.set(pick(CAT_COAT_COUNT), forKey: "coat")
        defaults.set(pick(CAT_OUTLINE_COUNT), forKey: "outline")
        for part in 0..<Int(CAT_PART_COUNT) {
            defaults.set(Int.random(in: 0..<Int(cat_color_count(Int32(part)))), forKey: "color\(part)")
        }
        fullKeyboard = Bool.random()
        defaults.set(Int.random(in: 0..<4) != 0, forKey: "desk")
        defaults.set(Int.random(in: 0..<4) != 0, forKey: "pad")
        bubbleMode = Bool.random() ? Int(CAT_BUBBLES_CLOUDS) : Int(CAT_BUBBLES_FLOAT)
        letterSize = Int.random(in: 1...3)
        defaults.set(Bool.random(), forKey: "keyIcons")
        applyCatSettings()
        cat_shuffle_odd_eyes(cat)
    }

    @objc private func toggleDesk() {
        defaults.set(!(defaults.object(forKey: "desk") as? Bool ?? true), forKey: "desk")
        applyCatSettings()
    }

    @objc private func togglePad() {
        defaults.set(!(defaults.object(forKey: "pad") as? Bool ?? true), forKey: "pad")
        applyCatSettings()
    }

    @objc private func chooseFigure(_ sender: NSMenuItem) {
        defaults.set(sender.tag, forKey: "figure")
        applyCatSettings()
    }

    @objc private func chooseOutline(_ sender: NSMenuItem) {
        defaults.set(sender.tag, forKey: "outline")
        applyCatSettings()
    }

    @objc private func chooseCoat(_ sender: NSMenuItem) {
        coat = sender.tag
        applyCatSettings()
    }

    @objc private func chooseColor(_ sender: NSMenuItem) {
        defaults.set(sender.tag % 100, forKey: "color\(sender.tag / 100)")
        applyCatSettings()
        if sender.tag == Int(CAT_PART_LETTERS) * 100 + Int(CAT_LETTER_CUSTOM) { showLetterColorPanel() }
        if sender.tag == Int(CAT_PART_EYES) * 100 + Int(CAT_EYE_COLORS) - 1 { cat_shuffle_odd_eyes(cat) } // new odd eyes
    }

    /// Any colour for the letters: the system colour panel, applied as it changes.
    private func showLetterColorPanel() {
        let panel = NSColorPanel.shared
        panel.showsAlpha = false
        panel.isContinuous = true
        panel.setTarget(self)
        panel.setAction(#selector(letterColorChanged(_:)))
        let rgb = letterRGB
        panel.color = NSColor(srgbRed: CGFloat((rgb >> 16) & 0xFF) / 255, green: CGFloat((rgb >> 8) & 0xFF) / 255,
                              blue: CGFloat(rgb & 0xFF) / 255, alpha: 1)
        NSApp.activate(ignoringOtherApps: true)
        panel.orderFront(nil)
    }

    @objc private func letterColorChanged(_ sender: NSColorPanel) {
        guard let color = sender.color.usingColorSpace(.sRGB) else { return }
        func byte(_ value: CGFloat) -> Int { Int((min(max(value, 0), 1) * 255).rounded()) }
        letterRGB = byte(color.redComponent) << 16 | byte(color.greenComponent) << 8 | byte(color.blueComponent)
        defaults.set(Int(CAT_LETTER_CUSTOM), forKey: "color\(CAT_PART_LETTERS)")
        applyCatSettings()
    }

    @objc private func chooseKeyboard(_ sender: NSMenuItem) {
        fullKeyboard = sender.tag == 1
        applyCatSettings()
    }

    @objc private func toggleKeyIcons() {
        defaults.set(!defaults.bool(forKey: "keyIcons"), forKey: "keyIcons")
        applyCatSettings()
    }

    @objc private func chooseLetterSize(_ sender: NSMenuItem) {
        letterSize = sender.tag
        applyCatSettings()
    }

    @objc private func chooseBubbles(_ sender: NSMenuItem) {
        bubbleMode = sender.tag
        applyCatSettings()
    }

    @objc private func toggleLeftHanded() {
        leftHanded.toggle()
        applyCatSettings()
    }

    @objc private func toggleOnTop() {
        onTop.toggle()
        applyOnTop()
    }

    @objc private func allowKeyboard() {
        keyboard.requestAccess()
    }
}
