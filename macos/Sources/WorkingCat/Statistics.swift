import AppKit
import SwiftUI
import CatCore

/// Counting is off until the user turns the diary on.
private let enabledKey = "statsEnabled"
private let legacyHistoryKey = "dailyStatsV1"

/// The history file: ~/Library/Application Support/WorkingCat/diary.bin.
/// A file that cannot be understood is kept as "diary-damaged-….bin", never overwritten.
private struct DiaryFile {
    let folder: URL
    var url: URL { folder.appendingPathComponent("diary.bin") }

    init() {
        let support = FileManager.default.urls(for: .applicationSupportDirectory, in: .userDomainMask)[0]
        folder = support.appendingPathComponent("WorkingCat", isDirectory: true)
    }

    /// nil when there is no file yet.
    func read() throws -> Data? {
        do {
            return try Data(contentsOf: url)
        } catch CocoaError.fileReadNoSuchFile {
            return nil
        }
    }

    func write(_ data: Data) throws {
        let files = FileManager.default
        try files.createDirectory(at: folder, withIntermediateDirectories: true, attributes: [.posixPermissions: 0o700])
        try data.write(to: url, options: .atomic)
        try files.setAttributes([.posixPermissions: 0o600], ofItemAtPath: url.path)
    }

    func setAside() throws {
        let format = DateFormatter()
        format.locale = Locale(identifier: "en_US_POSIX")
        format.dateFormat = "yyyyMMdd-HHmmss"
        let name = "diary-damaged-\(format.string(from: Date())).bin"
        try FileManager.default.moveItem(at: url, to: folder.appendingPathComponent(name))
    }

    /// Everything about the diary, the files set aside too.
    func deleteAll() throws {
        UserDefaults.standard.removeObject(forKey: legacyHistoryKey)
        let files = FileManager.default
        guard files.fileExists(atPath: folder.path) else { return }
        for name in try files.contentsOfDirectory(atPath: folder.path) where name.hasPrefix("diary") {
            try files.removeItem(at: folder.appendingPathComponent(name))
        }
    }
}

@MainActor
final class Statistics: NSObject, NSWindowDelegate, ObservableObject {
    fileprivate let cat: OpaquePointer
    fileprivate let stats: OpaquePointer
    private let file = DiaryFile()
    private var window: NSWindow?
    /// The old history can be neither read nor set aside: do not write over it.
    private var locked = false
    @Published fileprivate var storageError = false
    @Published fileprivate private(set) var enabled = UserDefaults.standard.bool(forKey: enabledKey)

    init(cat: OpaquePointer) {
        self.cat = cat
        stats = cat_stats_start(cat)
        super.init()
        load()
        cat_stats_set_enabled(stats, enabled ? 1 : 0)
        let timer = Timer(timeInterval: 300, target: self, selector: #selector(save), userInfo: nil, repeats: true)
        RunLoop.main.add(timer, forMode: .common)
    }

    private func load() {
        do {
            guard let data = try file.read() else {
                // Early builds stored the same records in user defaults.
                if let old = UserDefaults.standard.data(forKey: legacyHistoryKey),
                   old.withUnsafeBytes({ cat_stats_restore(stats, $0.baseAddress, $0.count) }) == 0 {
                    locked = true
                    storageError = true
                }
                return
            }
            if data.withUnsafeBytes({ cat_stats_restore(stats, $0.baseAddress, $0.count) }) == 0 { try file.setAside() }
        } catch {
            locked = true
            storageError = true
        }
    }

    @objc func save() {
        guard !locked, cat_stats_dirty(stats) != 0 else { return }
        var size = 0
        guard let bytes = cat_stats_data(stats, &size) else { return }
        do {
            try file.write(Data(bytes: bytes, count: size))
            cat_stats_saved(stats)
            storageError = false
        } catch {
            storageError = true
        }
    }

    fileprivate func setEnabled(_ on: Bool) {
        enabled = on
        UserDefaults.standard.set(on, forKey: enabledKey)
        cat_stats_set_enabled(stats, on ? 1 : 0)
        save()
    }

    fileprivate func clear() {
        do {
            try file.deleteAll()
            cat_stats_clear(stats)
            locked = false
            storageError = false
        } catch {
            storageError = true
        }
    }

    func show() {
        if window == nil {
            let panel = NSWindow(contentViewController: NSHostingController(rootView: Diary(diary: self, state: DiaryState())))
            panel.title = Strings.statistics
            panel.styleMask = [.titled, .closable, .miniaturizable]
            panel.isReleasedWhenClosed = false
            panel.delegate = self
            panel.center()
            window = panel
        }
        NSApp.activate(ignoringOtherApps: true)
        window?.makeKeyAndOrderFront(nil)
    }

    func windowWillClose(_ notification: Notification) {
        save()
        window = nil
    }
}

/// What the window shows. A plain object instead of @State, which is a macro in
/// the newest SDKs and cannot be built without full Xcode.
@MainActor
final class DiaryState: ObservableObject {
    @Published var today = cat_stats_today()
    @Published var period = CatPeriod(mode: CAT_PERIOD_DAY, first: cat_stats_today(), last: cat_stats_today())
    @Published var group = 0
    @Published var tab = 0
    @Published var awardPage = 0
    @Published var report = CatReport()
    @Published var hover: Int?
    @Published var ranks: [CatKeyCount] = []
    @Published var confirmingStart = false
    @Published var confirmingClear = false
}

@MainActor
struct Diary: View {
    @ObservedObject var diary: Statistics
    @ObservedObject var state: DiaryState
    var period: CatPeriod { state.period }
    private var hourly: Bool { period.first == period.last }
    private var showYear: Bool { period.first / 10000 != period.last / 10000 }
    private var group: Int { state.group }
    var report: CatReport { state.report }
    private var hover: Int? { state.hover }
    private var ranks: [CatKeyCount] { state.ranks }
    var stats: OpaquePointer { diary.stats }
    var portrait: NSImage? { CatLibrary.diaryPortrait(diary.cat) }
    let tr = Strings.pick
    private let ginger = Color(red: 0.95, green: 0.54, blue: 0.26)
    private let teal = Color(red: 0.14, green: 0.62, blue: 0.59)

    private let calendar: Calendar = {
        var cal = Calendar(identifier: .gregorian)
        cal.firstWeekday = 2 // Monday
        return cal
    }()

    private func localDate(_ day: Int32) -> Date {
        let d = Int(day)
        return calendar.date(from: DateComponents(year: d / 10000, month: d / 100 % 100, day: d % 100, hour: 12)) ?? Date()
    }

    func label(_ d: Int32, year: Bool = false) -> String {
        String(format: year ? "%02d.%02d.%04d" : "%02d.%02d", d % 100, d / 100 % 100, d / 10000)
    }

    private func select(_ next: CatPeriod) {
        state.period = next
        state.hover = nil
        refresh()
    }

    private func shift(_ direction: Int32) -> CatPeriod {
        cat_stats_shift(stats, period, direction, state.today)
    }

    private func chooseMode(_ mode: Int32) {
        let first = mode == CAT_PERIOD_DAY && period.last >= state.today ? state.today : period.first
        var next = cat_stats_period(stats, mode, first, period.last, state.today)
        if mode == CAT_PERIOD_WEEK || mode == CAT_PERIOD_YEAR { next.mode = mode }
        select(next)
    }

    private func reset() {
        state.today = cat_stats_today()
        select(cat_stats_period(stats, CAT_PERIOD_DAY, state.today, state.today, state.today))
    }

    private func datePicker(end: Bool) -> some View {
        let week = period.mode >= CAT_PERIOD_THIS_WEEK && period.mode <= CAT_PERIOD_WEEK
        let year = period.mode >= CAT_PERIOD_THIS_YEAR
        let latest = year ? state.today / 10000 * 10000 + 1231 :
            week ? cat_stats_period(stats, CAT_PERIOD_THIS_WEEK, 0, 0, state.today).last : state.today
        let selection = Binding<Date>(
            get: { localDate(end ? period.last : period.first) },
            set: { date in
                let c = calendar.dateComponents([.year, .month, .day], from: date)
                guard let y = c.year, let m = c.month, let d = c.day else { return }
                let day = Int32(y * 10000 + m * 100 + d)
                if period.mode == CAT_PERIOD_RANGE {
                    let first = end ? min(day, period.first) : day
                    let last = end ? day : max(day, period.last)
                    select(cat_stats_period(stats, CAT_PERIOD_RANGE, first, last, state.today))
                } else {
                    let mode = year ? CAT_PERIOD_YEAR : week ? CAT_PERIOD_WEEK : CAT_PERIOD_DAY
                    select(cat_stats_period(stats, mode, day, day, state.today))
                }
            })
        return DatePicker(end ? tr("End", "Конец") : tr("Start", "Начало"), selection: selection,
                          in: localDate(19000101)...localDate(latest), displayedComponents: .date)
            .environment(\.calendar, calendar)
            .datePickerStyle(.compact).labelsHidden().disabled(period.mode == CAT_PERIOD_ALL)
    }

    private var navigation: some View {
        VStack(spacing: 10) {
            HStack {
                Image(nsImage: NSApp.applicationIconImage).resizable().frame(width: 34, height: 34)
                Text(tr("Cat diary", "Дневник котика")).font(.title2.bold())
                Spacer()
                Picker("", selection: Binding(get: { period.mode }, set: chooseMode)) {
                    Text(tr("Day", "День")).tag(CAT_PERIOD_DAY)
                    Text(tr("This week", "Текущая неделя")).tag(CAT_PERIOD_THIS_WEEK)
                    Text(tr("Last week", "Прошлая неделя")).tag(CAT_PERIOD_LAST_WEEK)
                    Text(tr("Week by date", "Неделя по дате")).tag(CAT_PERIOD_WEEK)
                    Text(tr("Date range", "Период")).tag(CAT_PERIOD_RANGE)
                    Text(tr("All time", "За всё время")).tag(CAT_PERIOD_ALL)
                    Text(tr("This year", "Текущий год")).tag(CAT_PERIOD_THIS_YEAR)
                    Text(tr("Last year", "Прошлый год")).tag(CAT_PERIOD_LAST_YEAR)
                    Text(tr("Year by date", "Год по дате")).tag(CAT_PERIOD_YEAR)
                }.labelsHidden().frame(width: 190)
                Button(tr("Today", "Сегодня"), action: reset)
                    .disabled(period.mode == CAT_PERIOD_DAY && period.first == state.today)
            }
            HStack {
                Button("‹") { select(shift(-1)) }.disabled(shift(-1).first == period.first)
                datePicker(end: false)
                if period.mode != CAT_PERIOD_DAY {
                    Text("–")
                    datePicker(end: true)
                }
                Button("›") { select(shift(1)) }.disabled(shift(1).first == period.first)
                Spacer()
                Text(state.tab != 2 ? tr("Active days  ", "Активных дней  ") + String(report.active_days)
                                : tr("Ranked days  ", "Дней в рейтинге  ") + String(report.ranked_days))
                    .foregroundColor(.secondary)
            }
        }
    }

    private var hint: String {
        if diary.storageError { return tr("Cannot read or save the history", "Не удаётся прочитать или сохранить историю") }
        if !diary.enabled { return tr("The diary is off, nothing is counted", "Дневник выключен, ничего не считается") }
        return state.tab != 2 ? tr("Local counts only. No typed text.", "Только локальные счётчики, без текста")
                          : tr("Base labels without modifiers", "По раскладке без модификаторов")
    }

    private func refresh() {
        state.report = cat_stats_summary(stats, period)
        if state.tab == 2 && group != 0 {
            var entries = Array(repeating: CatKeyCount(), count: Int(CAT_STATS_MAX_RANKS))
            let n = cat_stats_period_ranking(stats, period, Int32(group), &entries)
            state.ranks = Array(entries.prefix(Int(n)))
        }
    }

    var body: some View {
        VStack(spacing: 14) {
            navigation
            Picker("", selection: $state.tab) {
                Text(tr("Overview", "Обзор")).tag(0)
                Text(tr("Speed", "Скорость")).tag(1)
                Text(tr("Keyboard", "Клавиатура")).tag(2)
                Text(tr("Patterns", "Ритм")).tag(3)
                Text(tr("Awards", "Награды")).tag(4)
                Text(tr("Wrapped", "Итоги")).tag(5)
            }.labelsHidden().pickerStyle(.segmented)
            switch state.tab {
            case 1: speedPage
            case 2:
                VStack {
                    Picker("", selection: $state.group) {
                        Text(tr("Heatmap", "Карта клавиш")).tag(0)
                        Text(tr("Letters", "Буквы")).tag(1)
                        Text(tr("Digits and symbols", "Цифры и знаки")).tag(2)
                        Text(tr("Special keys", "Служебные")).tag(3)
                    }.labelsHidden().pickerStyle(.segmented)
                    if group == 0 { keyboardPage } else { ranking }
                }
            case 3: patternPage
            case 4: awardPage
            case 5: wrappedPage
            default: overview
            }
            HStack {
                Toggle(tr("Keep the diary", "Вести дневник"), isOn: Binding(
                    get: { diary.enabled },
                    set: { if $0 { state.confirmingStart = true } else { diary.setEnabled(false) } }))
                    .alert(tr("Keep a diary?", "Вести дневник?"), isPresented: $state.confirmingStart) {
                        Button(tr("Cancel", "Отмена"), role: .cancel) {}
                        Button(tr("Keep", "Вести")) { diary.setEnabled(true) }
                    } message: {
                        Text(Strings.diaryConsent)
                    }
                Spacer()
                Text(hint).font(.caption).foregroundColor(.secondary)
                Spacer()
                Button(tr("Clear history…", "Очистить…")) { state.confirmingClear = true }
                    .alert(tr("Delete statistics for all days?", "Удалить статистику за все дни?"),
                           isPresented: $state.confirmingClear) {
                        Button(tr("Cancel", "Отмена"), role: .cancel) {}
                        Button(tr("Delete", "Удалить"), role: .destructive) {
                            diary.clear()
                            reset()
                        }
                    }
            }
        }
        .padding(20).frame(width: 620, height: 607)
        .onAppear { reset() }
        .onChange(of: group) { _ in state.hover = nil; refresh() }
        .onChange(of: state.tab) { _ in state.hover = nil; refresh() }
        .onReceive(Timer.publish(every: 1, on: .main, in: .common).autoconnect()) { _ in
            let today = cat_stats_today()
            if state.today != today {
                let follow = period.mode == CAT_PERIOD_DAY && period.first == state.today
                state.today = today
                if follow { reset() }
                else { select(cat_stats_period(stats, period.mode, period.first, period.last, today)) }
            } else if period.last >= today { refresh() }
        }
    }

    private func metric(_ title: String, _ value: UInt64, _ color: Color) -> some View {
        VStack(alignment: .leading, spacing: 4) {
            HStack {
                Circle().fill(color).frame(width: 9, height: 9)
                Text(title).foregroundColor(.secondary)
            }
            Text(value.formatted()).font(.title.bold())
        }.card()
    }

    func row(_ title: String, _ value: String) -> some View {
        HStack {
            Text(title).foregroundColor(.secondary)
            Spacer()
            Text(value).fontWeight(.semibold).lineLimit(1).minimumScaleFactor(0.75)
        }
    }

    private var overview: some View {
        let r = report
        let peak = (hourly ? "" : label(r.peak_date, year: showYear) + " ") + String(format: "%02d:%02d", r.peak_minute / 60, r.peak_minute % 60)
        return VStack(spacing: 12) {
            HStack(spacing: 12) {
                metric(tr("Key presses", "Нажатия клавиш"), r.keys, ginger)
                metric(tr("Mouse clicks", "Клики мыши"), r.clicks, teal)
                metric(tr("Active minutes", "Активные минуты"), UInt64(r.active_minutes), .secondary)
            }
            chart
            HStack(spacing: 12) {
                VStack(alignment: .leading, spacing: 9) {
                    Text(tr("Typing", "Клавиатура")).font(.headline)
                    row(hourly ? tr("Best minute", "Лучшая минута") : tr("Best min", "Рекорд/мин"), r.peak_keys == 0 ? "—" : "\(peak)   ·   \(r.peak_keys)")
                    row(tr("Longest active run", "Активность подряд"), "\(r.longest_run)" + tr(" min", " мин"))
                    row(tr("Left / right paw", "Лапки  Л / П"), "\(r.left_paw) / \(r.keys &- r.left_paw)")
                    GeometryReader { geo in
                        ZStack(alignment: .leading) {
                            Capsule().fill(Color.secondary)
                            Capsule().fill(ginger).frame(width: geo.size.width * CGFloat(r.left_paw) / CGFloat(max(r.keys, 1)))
                        }
                    }.frame(height: 7).padding(.top, 5)
                }.card()
                VStack(alignment: .leading, spacing: 8) {
                    Text(tr("Mouse & cat", "Мышка и котик")).font(.headline)
                    row(tr("Left / right", "Левая / правая"), "\(r.left) / \(r.right)")
                    row(tr("Middle button", "Средняя кнопка"), "\(r.middle)")
                    row(tr("Scroll events", "Прокрутки"), "\(r.scrolls)")
                    row(tr("Head pats", "Поглаживания"), "\(r.pets)")
                }.card()
            }
        }
    }

    private func bucket(_ i: Int) -> CatBucket {
        var copy = report
        return cat_report_bucket(&copy, Int32(i))
    }

    private func bar(_ i: Int, top: CGFloat) -> some View {
        let item = bucket(i)
        let step = hourly ? 3 : (Int(report.bucket_count) + 8) / 9
        let tick = hourly ? String(format: "%02d", i) : label(item.first)
        func height(_ value: UInt64) -> CGFloat { value == 0 ? 0 : max(2, 88 * CGFloat(value) / top) }
        return VStack(spacing: 1) {
            Spacer()
            RoundedRectangle(cornerRadius: 2).fill(teal).frame(maxWidth: 42).frame(height: height(item.clicks))
            RoundedRectangle(cornerRadius: 2).fill(ginger).frame(maxWidth: 42).frame(height: height(item.keys))
            Color.clear.frame(height: 18).overlay {
                if i % step == 0 || (hourly && i == 23) {
                    Text(tick).font(.caption.monospacedDigit()).foregroundColor(.secondary).fixedSize()
                }
            }
        }
        .frame(maxWidth: .infinity)
        .background(hover == i ? Color.secondary.opacity(0.12) : .clear)
        .contentShape(Rectangle())
        .onHover { inside in
            if inside { state.hover = i } else if state.hover == i { state.hover = nil }
        }
    }

    private var chart: some View {
        let peak = bucket(Int(report.peak_index))
        let top = max(1, CGFloat(peak.keys) + CGFloat(peak.clicks))
        let i = hover ?? Int(report.peak_index)
        let item = bucket(i)
        let grouped = bucket(0).first != bucket(0).last
        let title = hourly ? tr("By hour", "По часам") : grouped ? tr("By period", "По периодам") : tr("By day", "По дням")
        let when = hourly ? String(format: "%02d:00", i) : label(item.first, year: showYear)
            + (item.last == item.first ? "" : "–" + label(item.last, year: showYear))
        return VStack {
            HStack {
                Text(title).font(.headline)
                Spacer()
                if i >= 0 {
                    Text((hover == nil ? tr("Peak  ", "Пик  ") : "") + when)
                    Text(tr("Keys  ", "Клавиши  ") + item.keys.formatted())
                    Text(tr("Clicks  ", "Клики  ") + item.clicks.formatted())
                } else {
                    Text(tr("No keys or clicks yet", "Пока нет нажатий и кликов"))
                }
            }.lineLimit(1).minimumScaleFactor(0.75)
            HStack(alignment: .bottom, spacing: 6) {
                ForEach(0..<Int(report.bucket_count), id: \.self) { i in bar(i, top: top) }
            }.frame(minHeight: 116)
        }.card()
    }

    private var ranking: some View {
        let total = ranks.reduce(0) { $0 + Int($1.count) }
        let top = CGFloat(ranks.first?.count ?? 1)
        return VStack {
            row(tr("Key frequency", "Частота нажатий"), tr("Total  ", "Всего  ") + total.formatted())
            if ranks.isEmpty {
                Spacer()
                Text(report.ranked_days == 0 ? Strings.rankingNotReady
                     : tr("No presses in this group", "В этой группе пока нет нажатий"))
                    .multilineTextAlignment(.center)
                Spacer()
            } else {
                ScrollView {
                    LazyVGrid(columns: [GridItem(.flexible()), GridItem(.flexible())]) {
                        ForEach(ranks.indices, id: \.self) { i in
                            let entry = ranks[i]
                            HStack {
                                Text(String(cString: entry.label)).bold()
                                Spacer()
                                Text(entry.count.formatted())
                            }.padding(9).background(GeometryReader { geo in
                                RoundedRectangle(cornerRadius: 6).fill(ginger.opacity(0.28))
                                    .frame(width: geo.size.width * CGFloat(entry.count) / top)
                            })
                        }
                    }
                }
            }
        }.card()
    }
}

extension View {
    func card() -> some View {
        padding(14).frame(maxWidth: .infinity, alignment: .leading)
            .background(Color(nsColor: .controlBackgroundColor), in: RoundedRectangle(cornerRadius: 12))
    }
}
