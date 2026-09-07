import AppKit
import SwiftUI
import CatCore

private let storageKey = "dailyStatsV1"
private let pauseKey = "statsPaused"

@MainActor
final class Statistics: NSObject, NSWindowDelegate {
    private let stats: OpaquePointer
    private var window: NSWindow?

    init(cat: OpaquePointer) {
        stats = cat_stats_start(cat)
        super.init()
        cat_stats_set_paused(stats, UserDefaults.standard.bool(forKey: pauseKey) ? 1 : 0)
        if let data = UserDefaults.standard.data(forKey: storageKey) {
            _ = data.withUnsafeBytes { cat_stats_restore(stats, $0.baseAddress, $0.count) }
        }
        let timer = Timer(timeInterval: 30, target: self, selector: #selector(save), userInfo: nil, repeats: true)
        RunLoop.main.add(timer, forMode: .common)
    }

    @objc func save() {
        guard cat_stats_dirty(stats) != 0 else { return }
        var size = 0
        guard let bytes = cat_stats_data(stats, &size) else { return }
        UserDefaults.standard.set(Data(bytes: bytes, count: size), forKey: storageKey)
        cat_stats_saved(stats)
    }

    func show() {
        if window == nil {
            let panel = NSWindow(contentViewController: NSHostingController(rootView: Diary(stats: stats)))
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

private struct Diary: View {
    let stats: OpaquePointer
    @State private var dates: [Int32] = []
    @State private var date: Int32 = cat_stats_today()
    @State private var group = 0
    @State private var report = CatReport()
    @State private var hover: Int?
    @State private var ranks: [CatKeyCount] = []
    @State private var confirmingClear = false
    @AppStorage(pauseKey) private var paused = false
    private let tr = Strings.pick
    private let ginger = Color(red: 0.95, green: 0.54, blue: 0.26)
    private let teal = Color(red: 0.14, green: 0.62, blue: 0.59)

    private var index: Int { dates.firstIndex(of: date) ?? 0 }

    private func refresh() {
        if dates.first != cat_stats_today() {
            var days: [Int32] = []
            var next = cat_stats_date(stats, 0)
            while next > 0 {
                days.append(next)
                next = cat_stats_date(stats, Int32(days.count))
            }
            if date == dates.first || !days.contains(date) { date = days[0] }
            dates = days
        }
        report = cat_stats_report(stats, date)
        if group != 0 {
            var entries = Array(repeating: CatKeyCount(), count: Int(CAT_STATS_MAX_RANKS))
            let n = cat_stats_ranking(stats, date, Int32(group), &entries)
            ranks = Array(entries.prefix(Int(n)))
        }
    }

    var body: some View {
        VStack(spacing: 14) {
            HStack {
                Image(nsImage: NSApp.applicationIconImage).resizable().frame(width: 34, height: 34)
                Text(tr("Cat diary", "Дневник котика")).font(.title2.bold())
                Spacer()
                Button("‹") { date = dates[index + 1] }.disabled(index + 1 >= dates.count)
                Picker("", selection: $date) {
                    ForEach(dates, id: \.self) { d in
                        Text(String(format: "%02d.%02d.%04d", d % 100, d / 100 % 100, d / 10000)).tag(d)
                    }
                }.labelsHidden().frame(width: 140)
                Button("›") { date = dates[index - 1] }.disabled(index == 0)
                Button(tr("Today", "Сегодня")) { date = cat_stats_today() }.disabled(index == 0)
            }
            Picker("", selection: $group) {
                Text(tr("Overview", "Обзор")).tag(0)
                Text(tr("Letters", "Буквы")).tag(1)
                Text(tr("Digits and symbols", "Цифры и знаки")).tag(2)
                Text(tr("Special keys", "Служебные")).tag(3)
            }.labelsHidden().pickerStyle(.segmented)
            if group == 0 {
                overview
            } else {
                ranking
            }
            HStack {
                Toggle(tr("Pause", "На паузе"), isOn: $paused)
                    .onChange(of: paused) { cat_stats_set_paused(stats, $0 ? 1 : 0) }
                Spacer()
                Text(group == 0
                     ? tr("Local counts only. No typed text.", "Только локальные счётчики, без текста")
                     : tr("Base labels without modifiers", "По раскладке без модификаторов"))
                    .font(.caption).foregroundColor(.secondary)
                Spacer()
                Button(tr("Clear history…", "Очистить…")) { confirmingClear = true }
                    .alert(tr("Delete statistics for all days?", "Удалить статистику за все дни?"),
                           isPresented: $confirmingClear) {
                        Button(tr("Cancel", "Отмена"), role: .cancel) {}
                        Button(tr("Delete", "Удалить"), role: .destructive) {
                            UserDefaults.standard.removeObject(forKey: storageKey)
                            cat_stats_clear(stats)
                            dates = []
                            date = cat_stats_today()
                            refresh()
                        }
                    }
            }
        }
        .padding(20).frame(width: 620, height: 565)
        .onAppear { refresh() }
        .onChange(of: date) { _ in refresh() }
        .onChange(of: group) { _ in hover = nil; refresh() }
        .onReceive(Timer.publish(every: 1, on: .main, in: .common).autoconnect()) { _ in
            if index == 0 || dates.first != cat_stats_today() { refresh() }
        }
    }

    private func metric(_ title: String, _ value: UInt32, _ color: Color) -> some View {
        VStack(alignment: .leading, spacing: 4) {
            HStack {
                Circle().fill(color).frame(width: 9, height: 9)
                Text(title).foregroundColor(.secondary)
            }
            Text(value.formatted()).font(.title.bold())
        }.card()
    }

    private func row(_ title: String, _ value: String) -> some View {
        HStack {
            Text(title).foregroundColor(.secondary)
            Spacer()
            Text(value).fontWeight(.semibold)
        }
    }

    private var overview: some View {
        let r = report
        let peak = String(format: "%02d:%02d", r.peak_minute / 60, r.peak_minute % 60)
        return VStack(spacing: 12) {
            HStack(spacing: 12) {
                metric(tr("Key presses", "Нажатия клавиш"), r.keys, ginger)
                metric(tr("Mouse clicks", "Клики мыши"), r.clicks, teal)
                metric(tr("Active minutes", "Активные минуты"), r.active_minutes, .secondary)
            }
            chart
            HStack(spacing: 12) {
                VStack(alignment: .leading, spacing: 9) {
                    Text(tr("Typing", "Клавиатура")).font(.headline)
                    row(tr("Best minute", "Лучшая минута"), r.peak_keys == 0 ? "—" : "\(peak)   ·   \(r.peak_keys)")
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

    private func hour(_ h: Int) -> CatHour {
        var copy = report
        return cat_report_hour(&copy, Int32(h))
    }

    private func bar(_ h: Int, top: CGFloat) -> some View {
        let item = hour(h)
        func height(_ value: UInt32) -> CGFloat { value == 0 ? 0 : max(2, 88 * CGFloat(value) / top) }
        return VStack(spacing: 1) {
            Spacer()
            RoundedRectangle(cornerRadius: 2).fill(teal).frame(height: height(item.clicks))
            RoundedRectangle(cornerRadius: 2).fill(ginger).frame(height: height(item.keys))
            Text(h % 3 == 0 || h == 23 ? String(format: "%02d", h) : " ")
                .font(.caption.monospacedDigit()).foregroundColor(.secondary).padding(.top, 4)
        }
        .frame(maxWidth: .infinity)
        .background(hover == h ? Color.secondary.opacity(0.12) : .clear)
        .contentShape(Rectangle())
        .onHover { inside in
            if inside { hover = h } else if hover == h { hover = nil }
        }
    }

    private var chart: some View {
        let peak = hour(Int(report.peak_hour))
        let top = max(1, CGFloat(peak.keys) + CGFloat(peak.clicks))
        let h = hover ?? Int(report.peak_hour)
        let item = hour(h)
        return VStack {
            HStack {
                Text(tr("By hour", "По часам")).font(.headline)
                Spacer()
                if h >= 0 {
                    Text((hover == nil ? tr("Peak  ", "Пик  ") : "") + String(format: "%02d:00", h))
                    Text(tr("Keys  ", "Клавиши  ") + item.keys.formatted())
                    Text(tr("Clicks  ", "Клики  ") + item.clicks.formatted())
                } else {
                    Text(tr("No keys or clicks yet", "Пока нет нажатий и кликов"))
                }
            }
            HStack(alignment: .bottom, spacing: 6) {
                ForEach(0..<24, id: \.self) { h in bar(h, top: top) }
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
                Text(tr("No presses in this group", "В этой группе пока нет нажатий"))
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

private extension View {
    func card() -> some View {
        padding(14).frame(maxWidth: .infinity, alignment: .leading)
            .background(Color(nsColor: .controlBackgroundColor), in: RoundedRectangle(cornerRadius: 12))
    }
}
