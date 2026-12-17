import AppKit
import SwiftUI
import UniformTypeIdentifiers
import CatCore

extension Diary {
    private func rate(_ value: Double) -> String {
        value.formatted(.number.precision(.fractionLength(1)))
    }

    private func pace(_ title: String, _ count: UInt32, _ divisor: Double, _ date: Int32, _ color: Color) -> some View {
        VStack(alignment: .leading, spacing: 6) {
            Text(title).font(.headline)
            Text(date > 0 ? rate(Double(count) / divisor) : "—").font(.title.bold())
            Text(date > 0 ? label(date, year: true) : tr("No data", "Нет данных")).font(.caption)
        }.padding(14).frame(maxWidth: .infinity, alignment: .leading)
            .background(color.opacity(0.16), in: RoundedRectangle(cornerRadius: 12))
    }

    var speedPage: some View {
        var s = cat_stats_speed(stats, period)
        let bins = (0..<5).map { cat_speed_band(&s, Int32($0)) }
        let top = max(1, bins.max() ?? 0)
        let labels = ["1–29", "30–59", "60–119", "120–179", "180+"]
        return VStack(spacing: 12) {
            HStack {
                pace(tr("10 s · keys/s", "10 с · наж./с"), s.sprint, 10, s.sprint_date, .orange)
                pace(tr("60 s · keys/min", "60 с · наж./мин"), s.minute, 1, s.minute_date, .purple)
                pace(tr("5 min · keys/min", "5 мин · наж./мин"), s.five, 5, s.five_date, .teal)
            }
            VStack {
                Text(tr("Typing minutes by pace", "Минуты печати по скорости")).font(.headline)
                if s.minutes == 0 {
                    Spacer()
                    Text(tr("No measurements yet. Speed tracking starts with this update.",
                            "Нет замеров. Скорость измеряется с этой версии."))
                    Spacer()
                } else {
                    HStack(alignment: .bottom) {
                        ForEach(bins.indices, id: \.self) { i in
                            VStack {
                                Text(bins[i].formatted()).bold()
                                RoundedRectangle(cornerRadius: 5)
                                    .fill(Color.purple.opacity(bins[i] == top ? 0.9 : 0.45))
                                    .frame(width: 62, height: 75 * CGFloat(bins[i]) / CGFloat(top))
                                Text(labels[i])
                            }.frame(maxWidth: .infinity)
                        }
                    }.frame(maxHeight: .infinity)
                    Text(tr("Keys per clock minute · idle minutes excluded", "Нажатий за календарную минуту · без минут простоя"))
                        .font(.caption).foregroundColor(.secondary)
                }
            }.card()
            VStack(spacing: 8) {
                row(tr("Average per typing minute", "В среднем за минуту печати"),
                    s.minutes == 0 ? "—" : rate(Double(s.measured_keys) / Double(s.minutes)))
                row(tr("Average · 30 days before this period", "Среднее за 30 дней до периода"),
                    s.prior_minutes == 0 ? "—" : rate(Double(s.prior_keys) / Double(s.prior_minutes)))
                row(tr("Best 60 seconds · all time", "Рекорд за 60 секунд · за всё время"),
                    s.record == 0 ? "—" : s.record.formatted())
            }.card()
        }
    }

    private func heat(_ count: UInt64, _ top: UInt64) -> Color {
        guard count > 0 else { return .secondary.opacity(0.12) }
        let colors: [Color] = [.orange.opacity(0.22), .orange.opacity(0.42), .orange.opacity(0.72),
                               .orange, .pink, .purple]
        return colors[Int(5 * sqrt(Double(count) / Double(max(1, top))))]
    }

    private func key(_ cap: CatCap, _ i: Int, _ top: UInt64, width: CGFloat) -> some View {
        let name = String(cString: cap.label)
        let other = String(cString: cap.alternate)
        let main = cap.row == 5 && !other.isEmpty ? other : name
        return VStack(spacing: 1) {
            Text(main).font(.system(size: main.count > 2 ? 10 : 12, weight: .semibold))
            if cap.row != 5 && !other.isEmpty { Text(other).font(.caption2) }
        }.frame(width: width, height: 34)
            .background(heat(cap.count, top), in: RoundedRectangle(cornerRadius: 5))
            .overlay(RoundedRectangle(cornerRadius: 5).stroke(state.hover == i ? Color.teal : .clear, lineWidth: 2))
            .onHover { inside in
                if inside { state.hover = i } else if state.hover == i { state.hover = nil }
            }
    }

    private func keyRow(_ caps: [CatCap], _ index: Int, _ top: UInt64) -> some View {
        let indices = caps.indices.filter { caps[$0].row == Int32(index) }
        let units = indices.reduce(0) { $0 + Int(caps[$1].units) }
        let width = (552 - CGFloat(indices.count - 1) * 4) / CGFloat(max(units, 1))
        return HStack(spacing: 4) {
            ForEach(indices, id: \.self) { i in
                key(caps[i], i, top, width: CGFloat(caps[i].units) * width)
            }
        }
    }

    var keyboardPage: some View {
        var caps = Array(repeating: CatCap(), count: Int(CAT_CAP_MAX))
        let count = cat_stats_keyboard(stats, period, &caps)
        caps = Array(caps.prefix(Int(count)))
        let best = caps.indices.max { caps[$0].count < caps[$1].count } ?? 0
        let pick = state.hover.flatMap { caps.indices.contains($0) ? $0 : nil } ?? best
        let entry = caps[pick]
        let prev = cat_stats_previous_period(period)
        let compare = period.mode != CAT_PERIOD_ALL && prev.first > 0 && cat_stats_summary(stats, prev).ranked_days > 0
        var earlier = Array(repeating: CatCap(), count: Int(CAT_CAP_MAX))
        if compare { _ = cat_stats_keyboard(stats, prev, &earlier) }
        let name = [String(cString: entry.label), String(cString: entry.alternate)].filter { !$0.isEmpty }.joined(separator: " / ")
        return VStack(spacing: 10) {
            if report.ranked_days > 0 {
                row("\(name)   ·   \(entry.count.formatted())", compare ?
                    "\(label(prev.first)) – \(label(prev.last))   ·   \(earlier[pick].count.formatted())" : "")
            } else {
                Text(tr("Available after 200 characters in a day", "Карта появится после 200 символов за день"))
            }
            VStack(spacing: 4) {
                ForEach(0..<6, id: \.self) { i in keyRow(caps, i, caps[best].count) }
            }
            Text(tr("US + RU layout · hover a key for its total", "Раскладки EN + RU · наведите на клавишу"))
                .foregroundColor(.secondary)
            row(tr("Cat paws  L / R", "Лапки  Л / П"), "\(report.left_paw) / \(report.keys &- report.left_paw)")
        }.frame(maxHeight: .infinity).card()
    }

    private func weekday(_ index: Int) -> String {
        let days = Strings.russian ? ["Пн","Вт","Ср","Чт","Пт","Сб","Вс"] : ["Mon","Tue","Wed","Thu","Fri","Sat","Sun"]
        return days.indices.contains(index) ? days[index] : "—"
    }

    private func patternRow(_ cells: [CatActivity], day: Int, top: UInt64, pick: Int) -> some View {
        HStack(spacing: 3) {
            Text(weekday(day)).font(.caption).frame(width: 30)
            ForEach(0..<24, id: \.self) { h in
                let i = day * 24 + h
                let cell = cells[i]
                RoundedRectangle(cornerRadius: 4).fill(heat(cell.keys + cell.clicks, top))
                    .frame(height: 24)
                    .overlay(RoundedRectangle(cornerRadius: 4).stroke(i == pick ? Color.teal : .clear, lineWidth: 2))
                    .onHover { inside in
                        if inside { state.hover = i } else if state.hover == i { state.hover = nil }
                    }
            }
        }
    }

    var patternPage: some View {
        var p = cat_stats_patterns(stats, period)
        let cells = (0..<168).map { cat_pattern_cell(&p, Int32($0)) }
        let peak = cat_pattern_cell(&p, p.peak_cell)
        let pick = state.hover ?? Int(p.peak_cell)
        let cell = cat_pattern_cell(&p, Int32(pick))
        let hour = String(format: "%02d:00", p.peak_hour)
        let block = String(format: "%02d:00–%02d:00", p.peak_block, (p.peak_block + 3) % 24)
        let total = max(1, report.keys + report.clicks)
        let share = (p.block_total * 100 + total / 2) / total
        return VStack(spacing: 12) {
            VStack(spacing: 5) {
                if p.peak_block >= 0 {
                    Text("\(block)   ·   \(share)" + tr("% of keys and clicks", "% нажатий и кликов")).font(.headline)
                }
                if pick >= 0 {
                    row(weekday(pick / 24) + String(format: "  %02d:00", pick % 24),
                        tr("Keys  ", "Нажатия  ") + cell.keys.formatted() + tr("   ·   Clicks  ", "   ·   Клики  ") + cell.clicks.formatted())
                } else {
                    Text(tr("No keys or clicks yet", "Пока нет нажатий и кликов"))
                }
                HStack(spacing: 3) {
                    Color.clear.frame(width: 30)
                    ForEach(0..<24, id: \.self) { h in
                        Text(h % 2 == 0 ? String(h) : "").font(.caption2).frame(maxWidth: .infinity)
                    }
                }.frame(height: 20)
                ForEach(0..<7, id: \.self) { d in
                    patternRow(cells, day: d, top: peak.keys + peak.clicks, pick: pick)
                }
            }.frame(maxHeight: .infinity).card()
            VStack(spacing: 10) {
                row(tr("Busiest hour", "Самый активный час"), p.peak_hour < 0 ? "—" : "\(hour) · \(p.peak_hour_total.formatted())")
                row(tr("Busiest weekday", "Самый активный день"), p.peak_weekday < 0 ? "—" :
                    "\(weekday(Int(p.peak_weekday))) · \(p.peak_weekday_total.formatted())")
            }.card()
        }
    }

    private func badge(_ a: CatAward) -> some View {
        let earned = a.earned > 0
        let icons = ["star.fill", "bolt.fill", "clock.fill", "keyboard", "heart.fill",
                     "pencil", "calendar", "music.note", "sun.max.fill", "textformat",
                     "cursorarrow", "heart.fill", "hands.clap.fill", "timer", "crown.fill"]
        let value = earned ? tr("Earned  ", "Открыто  ") + label(a.earned, year: true) :
            "\(a.value.formatted()) / \(a.goal.formatted())"
        return VStack(alignment: .leading, spacing: 6) {
            HStack {
                Image(systemName: earned ? icons[Int(a.collection)] : "lock")
                    .foregroundColor(earned ? Color.orange : .secondary)
                Text(String(cString: a.name)).font(.headline)
            }
            Text(String(cString: a.detail)).lineLimit(1).minimumScaleFactor(0.8)
            Text(value).font(.caption).foregroundColor(.secondary)
            ProgressView(value: Double(min(a.value, a.goal)), total: Double(a.goal))
                .tint(earned ? .teal : .purple)
        }.card()
    }

    var awardPage: some View {
        var entries = Array(repeating: CatAward(), count: Int(CAT_AWARD_COUNT))
        let count = cat_stats_awards(stats, period.last, Strings.russian ? 1 : 0, &entries)
        var visible = Array(repeating: CatAward(), count: Int(CAT_AWARD_SLOTS))
        let shown = Int(cat_award_page(entries, Int32(state.awardPage), &visible))
        return VStack(spacing: 10) {
            HStack {
                Picker("", selection: $state.awardPage) {
                    ForEach(0..<Int(CAT_AWARD_PAGES), id: \.self) { i in
                        Text(String(cString: cat_award_page_name(Int32(i), Strings.russian ? 1 : 0))).tag(i)
                    }
                }.labelsHidden().frame(width: 200)
                Spacer()
                Text(tr("Through ", "К ") + label(min(period.last, state.today), year: true) + "   ·   \(count) / \(CAT_AWARD_COUNT)")
            }
            if shown == 0 {
                Spacer()
                Text(state.awardPage == 0 ? tr("Collection complete!", "Коллекция собрана!") :
                        tr("No awards yet", "Пока нет открытых наград")).font(.headline)
            }
            ForEach(0..<((shown + 1) / 2), id: \.self) { i in
                HStack(spacing: 10) {
                    badge(visible[2*i])
                    if 2*i + 1 < shown { badge(visible[2*i + 1]) }
                    else { Color.clear.frame(height: 1) }
                }
            }
            if shown < 5 { Spacer() }
        }.frame(maxHeight: .infinity)
    }

    private func title(_ hour: Int32, _ sprint: UInt32) -> String {
        if report.active_days == 0 { return tr("Quiet paws", "Тихие лапки") }
        if report.clicks > report.keys { return tr("Mouse hunter", "Мышелов") }
        if hour < 0 { return tr("Purr master", "Мастер уюта") }
        if hour < 5 || hour >= 22 { return tr("Night pianist", "Ночной пианист") }
        if hour < 10 { return tr("Early bird", "Жаворонок") }
        if sprint >= 60 { return tr("Lightning paws", "Быстрые лапки") }
        return hour < 17 ? tr("Sun chaser", "Солнечный кот") : tr("Sunset poet", "Вечерний поэт")
    }

    private func result(_ name: String, _ value: String) -> some View {
        VStack(alignment: .leading) {
            Text(name).font(.caption).foregroundColor(.secondary)
            Text(value).font(.title2.bold()).lineLimit(1).minimumScaleFactor(0.6)
        }.card()
    }

    private var summaryCard: some View {
        var p = cat_stats_patterns(stats, period)
        let s = cat_stats_speed(stats, period)
        let last = min(period.last, state.today)
        let dates = label(period.first, year: true) + (period.first < last ? " – " + label(last, year: true) : "")
        var hours = [UInt64](repeating: 0, count: 24)
        for i in 0..<168 {
            let item = cat_pattern_cell(&p, Int32(i))
            hours[i%24] += item.keys + item.clicks
        }
        let maxHour = CGFloat(max(1, p.peak_hour_total))
        return VStack(spacing: 10) {
            HStack {
                VStack(alignment: .leading, spacing: 8) {
                    Text("THE WORKING CAT  /  WRAPPED").font(.caption.bold()).foregroundColor(.purple)
                    Text(title(p.peak_hour, s.sprint)).font(.largeTitle.bold())
                    Text(dates)
                    Text(tr("Active days   ", "Активных дней   ") + report.active_days.formatted())
                }
                Spacer()
                if let picture = portrait {
                    Image(nsImage: picture).resizable().scaledToFit().frame(width: 170, height: 140)
                }
            }
            HStack {
                result(tr("Key presses", "Нажатия клавиш"), report.keys.formatted())
                result(tr("Clicks", "Клики"), report.clicks.formatted())
                result(tr("Active minutes", "Активные минуты"), report.active_minutes.formatted())
            }
            HStack {
                result(tr("Best 10 s · keys/s", "Пик за 10 с · наж./с"), s.sprint == 0 ? "—" : rate(Double(s.sprint)/10))
                result(tr("Busiest hour", "Пиковый час"), p.peak_hour < 0 ? "—" : String(format: "%02d:00", p.peak_hour))
                result(tr("Head pats", "Поглаживания"), report.pets.formatted())
            }
            HStack(alignment: .bottom, spacing: 4) {
                ForEach(hours.indices, id: \.self) { i in
                    RoundedRectangle(cornerRadius: 3)
                        .fill(i == Int(p.peak_hour) ? Color.orange : Color.purple.opacity(hours[i] == 0 ? 0.2 : 0.9))
                        .frame(height: 4 + 24 * CGFloat(hours[i]) / maxHour)
                }
            }.frame(height: 28, alignment: .bottom)
        }.padding(16).frame(width: 580, height: 376)
            .background(Color.purple.opacity(0.12), in: RoundedRectangle(cornerRadius: 16))
            .background(Color(nsColor: .windowBackgroundColor))
    }

    private func exportSummary() {
        let panel = NSSavePanel()
        panel.allowedContentTypes = [.png]
        panel.nameFieldStringValue = "WorkingCat-\(period.first)-\(min(period.last, state.today)).png"
        guard panel.runModal() == .OK, let url = panel.url else { return }
        let host = NSHostingView(rootView: summaryCard)
        host.frame = NSRect(origin: .zero, size: host.fittingSize)
        host.layoutSubtreeIfNeeded()
        do {
            guard let bitmap = host.bitmapImageRepForCachingDisplay(in: host.bounds) else { throw CocoaError(.fileWriteUnknown) }
            host.cacheDisplay(in: host.bounds, to: bitmap)
            guard let data = bitmap.representation(using: .png, properties: [:]) else { throw CocoaError(.fileWriteUnknown) }
            try data.write(to: url, options: .atomic)
        } catch {
            NSAlert(error: error).runModal()
        }
    }

    var wrappedPage: some View {
        VStack {
            summaryCard
            Button(tr("Save PNG…", "Сохранить PNG…"), action: exportSummary)
        }.frame(maxHeight: .infinity)
    }
}
