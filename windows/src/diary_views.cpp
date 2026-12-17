#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "diary_views.h"
#include "cat_library.h"
#include <commdlg.h>
#include <objidl.h>
#include <gdiplus.h>

namespace diary {
namespace {
constexpr COLORREF purple = RGB(109, 77, 165), lavender = RGB(241, 235, 252);
constexpr COLORREF ocean = RGB(15, 113, 113), mint = RGB(220, 244, 238);
constexpr COLORREF amber = RGB(166, 68, 23), peach = RGB(255, 232, 209);

std::wstring Wide(const char *text) {
    wchar_t result[128] = {};
    MultiByteToWideChar(CP_UTF8, 0, text, -1, result, 128);
    return result;
}

std::wstring Rate(double value) {
    wchar_t text[40];
    swprintf(text, 40, L"%.1f", value);
    if (ru) for (auto &ch : text) {
        if (!ch) break;
        if (ch == L'.') ch = L',';
    }
    return text;
}

const wchar_t *Weekday(int i) {
    const wchar_t *en[] = {L"Mon", L"Tue", L"Wed", L"Thu", L"Fri", L"Sat", L"Sun"};
    const wchar_t *rus[] = {L"Пн", L"Вт", L"Ср", L"Чт", L"Пт", L"Сб", L"Вс"};
    return i < 0 ? L"—" : (ru ? rus[i] : en[i]);
}

COLORREF Heat(uint64_t n, uint64_t top) {
    constexpr COLORREF colors[] = {RGB(243,239,237), RGB(246,227,206), RGB(255,201,146),
        RGB(250,160,91), RGB(200,96,55), RGB(145,60,74), RGB(91,46,90)};
    return colors[n ? 1 + static_cast<int>(5 * std::sqrt(double(n) / top)) : 0];
}

void Legend(Canvas &c, int y) {
    c.Label(40, y, 150, Tr(L"Less", L"Меньше"), 13, muted, FW_NORMAL, DT_RIGHT);
    for (int i = 0; i <= 6; ++i) {
        int n = i ? (i-1)*(i-1)*4 + 1 : 0;
        c.Box(202 + i*28, y+5, 25, 12, Heat(n, 101), 4);
    }
    c.Label(406, y, 135, Tr(L"More", L"Больше"), 13, muted);
}

template<class Visit>
void KeyGrid(const CatCap *caps, int n, Visit visit) {
    int units[6] = {};
    for (int i = 0; i < n; ++i) units[caps[i].row] += caps[i].units;
    int pos = 0;
    for (int i = 0; i < n; ++i) {
        int row = caps[i].row;
        if (!i || caps[i-1].row != row) pos = 0;
        int left = pos * 536 / units[row];
        pos += caps[i].units;
        visit(i, 34+left, 153 + row*39, pos*536/units[row]-left-4);
    }
}
} // namespace

void View::Speed(Canvas &c) const {
    const auto s = cat_stats_speed(stats, period);
    auto card = [&](int x, const wchar_t *name, double rate, int date, COLORREF bg, COLORREF fg) {
        c.Box(x, 61, 180, 110, bg, 14);
        c.Label(x+14, 70, 154, name, 15, fg, FW_SEMIBOLD);
        c.Label(x+14, 94, 152, date ? Rate(rate) : L"—", 32, ink, FW_BOLD);
        c.Label(x+14, 138, 155, date ? DateLabel(date, true) : Tr(L"No data", L"Нет данных"), 13, fg);
    };
    card(20, Tr(L"10 s · keys/s", L"10 с · наж./с"), s.sprint/10., s.sprint_date, peach, amber);
    card(210, Tr(L"60 s · keys/min", L"60 с · наж./мин"), s.minute, s.minute_date, lavender, purple);
    card(400, Tr(L"5 min · keys/min", L"5 мин · наж./мин"), s.five/5., s.five_date, mint, ocean);
    c.Box(20, 183, 560, 193, white, 12);
    c.Label(37, 193, 310, Tr(L"Typing minutes by pace", L"Минуты печати по скорости"), 17, ink, FW_BOLD);
    if (!s.minutes) {
        c.Label(32, 259, 536, Tr(L"No speed samples for this period", L"Нет замеров скорости за этот период"),
                16, muted, FW_SEMIBOLD, DT_CENTER);
        c.Label(32, 286, 536, Tr(L"New measurements start with this update.", L"Замеры начинаются с этой версии."),
                14, muted, FW_NORMAL, DT_CENTER);
    } else {
        const wchar_t *ranges[] = {L"1–29", L"30–59", L"60–119", L"120–179", L"180+"};
        uint64_t top = *std::max_element(s.bands, s.bands+5);
        c.Label(342, 195, 220, Tr(L"Top band   ", L"Ведущий диапазон   ") +
                Number((100 * top + s.minutes/2) / s.minutes) + L"%", 13, purple, FW_SEMIBOLD, DT_RIGHT);
        for (int i = 0; i < 5; ++i) {
            int x = 38 + i * 106;
            int h = s.bands[i] ? std::max(3, static_cast<int>(71. * s.bands[i] / top)) : 0;
            if (h) c.Box(x+16, 319-h, 68, h, s.bands[i] == top ? purple : RGB(202,180,236), 5);
            c.Label(x, 295-h, 100, Number(s.bands[i]), 14, ink, FW_SEMIBOLD, DT_CENTER);
            c.Label(x, 321, 100, ranges[i], 14, muted, FW_SEMIBOLD, DT_CENTER);
        }
        c.Label(35, 345, 530, Tr(L"Keys per clock minute · idle minutes excluded", L"Нажатий за календарную минуту · без минут простоя"),
                13, muted, FW_NORMAL, DT_CENTER);
    }
    c.Box(20, 388, 560, 96, white, 12);
    auto lineItem = [&](int y, const wchar_t *name, const std::wstring &value) {
        c.Label(38, y, 380, name, 14, muted);
        c.Label(412, y, 148, value, 15, ink, FW_SEMIBOLD, DT_RIGHT);
    };
    lineItem(396, Tr(L"Average per typing minute", L"В среднем за минуту печати"),
             s.minutes ? Rate(double(s.measured_keys)/s.minutes) : L"—");
    lineItem(423, Tr(L"Average · 30 days before this period", L"Среднее за 30 дней до периода"),
             s.prior_minutes ? Rate(double(s.prior_keys)/s.prior_minutes) : L"—");
    lineItem(450, Tr(L"Best 60 seconds · all time", L"Рекорд за 60 секунд · за всё время"),
             s.record ? Number(s.record) : L"—");
}

int KeyHit(int x, int y) {
    CatCap caps[CAT_CAP_MAX];
    int hit = -1;
    int n = cat_stats_keyboard(nullptr, {}, caps);
    KeyGrid(caps, n, [&](int i, int left, int top, int width) {
        if (x >= left && x < left+width && y >= top && y < top+35) hit = i;
    });
    return hit;
}

void View::Keyboard(Canvas &c) const {
    CatCap caps[CAT_CAP_MAX], before[CAT_CAP_MAX];
    int n = cat_stats_keyboard(stats, period, caps);
    CatPeriod prev = cat_stats_previous_period(period);
    bool compare = period.mode != CAT_PERIOD_ALL && prev.first && cat_stats_summary(stats, prev).ranked_days;
    if (compare) cat_stats_keyboard(stats, prev, before);
    int best = 0;
    for (int i = 1; i < n; ++i) if (caps[i].count > caps[best].count) best = i;
    uint64_t top = caps[best].count;
    c.Label(240, 66, 337, Tr(L"Cat paws  L / R   ", L"Лапки  Л / П   ") + Number(report.left_paw) +
            L" / " + Number(report.keys - report.left_paw), 14, muted, FW_SEMIBOLD, DT_RIGHT);
    c.Box(20, 103, 560, 381, white, 12);
    int pick = hover >= 0 && hover < n ? hover : best;
    if (report.ranked_days && (top || hover >= 0)) {
        auto key = Wide(caps[pick].label);
        if (*caps[pick].alternate) key += L" / " + Wide(caps[pick].alternate);
        c.Label(36, 113, 260, (hover < 0 ? Tr(L"Top   ", L"Лидер   ") : L"") + key +
                L"   ·   " + Number(caps[pick].count), 17, ink, FW_BOLD);
        if (compare)
            c.Label(264, 115, 298, DateLabel(prev.first,true) + L"–" + DateLabel(prev.last,true) + L"   ·   " +
                    Number(before[pick].count), 13, muted, FW_NORMAL, DT_RIGHT);
    } else c.Label(36, 114, 535, Tr(L"Keyboard heatmap", L"Карта клавиш"), 17, ink, FW_BOLD);
    KeyGrid(caps, n, [&](int i, int x, int y, int w) {
        const auto &k = caps[i];
        COLORREF bg = Heat(k.count, top), fg = GetGValue(bg) < 120 ? white : ink;
        if (i == hover) c.Box(x-2, y-2, w+4, 39, teal, 6);
        c.Box(x, y, w, 35, bg, 5);
        bool paired = *k.alternate && k.row != 5;
        auto name = Wide(k.label);
        c.Label(x, y + (paired ? 0 : 7), w, name, name.size() > 2 ? 11 : 13, fg, FW_SEMIBOLD, DT_CENTER);
        if (paired) c.Label(x, y+14, w, Wide(k.alternate), 11, fg, FW_NORMAL, DT_CENTER);
    });
    Legend(c, 393);
    auto info = report.ranked_days ? Tr(L"US + RU layout · hover a key for its total", L"Раскладки EN + RU · наведите на клавишу")
        : Tr(L"Available after 200 characters in a day", L"Карта появится после 200 символов за день");
    c.Label(30, 421, 540, info, 14, muted, FW_SEMIBOLD, DT_CENTER);
    if (compare || !report.ranked_days)
        c.Label(30, 445, 540, report.ranked_days ? Tr(L"Right value compares the preceding period", L"Справа показан предыдущий такой же период")
            : Tr(L"Quiet days are excluded from the map", L"Дни ниже порога исключаются из карты"), 13, muted, FW_NORMAL, DT_CENTER);
}

int PatternHit(int x, int y) {
    if (x < 78 || x >= 558 || y < 150 || y >= 332) return -1;
    return (y-150)/26*24 + (x-78)/20;
}

void View::Patterns(Canvas &c) const {
    auto p = cat_stats_patterns(stats, period);
    int pick = hover < 0 ? p.peak_cell : hover;
    auto peak = cat_pattern_cell(&p, p.peak_cell);
    c.Box(20, 61, 560, 321, white, 12);
    c.Label(38, 72, 524, Tr(L"Weekly rhythm", L"Ритм недели"), 18, ink, FW_BOLD);
    if (p.peak_block >= 0) {
        auto total = report.keys + report.clicks;
        auto share = Number((p.block_total * 100 + total/2) / std::max<uint64_t>(1,total));
        auto block = TimeLabel(p.peak_block*60) + L"–" + TimeLabel((p.peak_block+3)%24*60);
        c.Label(191, 74, 370, block + L"  ·  " + share +
                Tr(L"% of keys and clicks", L"% нажатий и кликов"), 14, purple, FW_SEMIBOLD, DT_RIGHT);
    }
    std::wstring text = Tr(L"No keys or clicks yet", L"Пока нет нажатий и кликов");
    if (pick >= 0) {
        auto cell = cat_pattern_cell(&p, pick);
        text = std::wstring(Weekday(pick/24)) + L"  " + TimeLabel(pick%24*60) + L"    ·    " +
               Tr(L"Keys  ", L"Нажатия  ") + Number(cell.keys) + L"    ·    " +
               Tr(L"Clicks  ", L"Клики  ") + Number(cell.clicks);
    }
    c.Label(38, 99, 524, text, 14, muted, FW_SEMIBOLD);
    for (int h = 0; h < 24; h += 2)
        c.Label(71+h*20, 124, 32, TimeLabel(h*60).substr(0,2), 12, muted, FW_NORMAL, DT_CENTER);
    for (int d = 0; d < 7; ++d) {
        int y = 150 + d*26;
        c.Label(36, y, 40, Weekday(d), 13, ink, FW_SEMIBOLD);
        for (int h = 0; h < 24; ++h) {
            int x = 78+h*20, i = d*24+h;
            const auto &cell = p.cells[i];
            if (i == pick) c.Box(x-2, y-2, 21, 26, teal, 5);
            c.Box(x, y, 17, 22, Heat(cell.keys+cell.clicks, peak.keys+peak.clicks), 4);
        }
    }
    Legend(c, 342);
    c.Box(20, 394, 275, 90, lavender, 12);
    c.Box(305, 394, 275, 90, mint, 12);
    c.Label(37, 405, 242, Tr(L"Busiest hour", L"Самый активный час"), 14, purple, FW_SEMIBOLD);
    c.Label(322, 405, 242, Tr(L"Busiest weekday", L"Самый активный день"), 14, ocean, FW_SEMIBOLD);
    c.Label(37, 430, 242, p.peak_hour < 0 ? L"—" : TimeLabel(60*p.peak_hour)+L" · "+Number(p.peak_hour_total),
            19, ink, FW_BOLD);
    c.Label(322, 430, 242, p.peak_weekday < 0 ? L"—" : Weekday(p.peak_weekday)+std::wstring(L" · ")+Number(p.peak_weekday_total),
            19, ink, FW_BOLD);
}

void View::Awards(Canvas &c, int page) const {
    CatAward awards[CAT_AWARD_COUNT], visible[CAT_AWARD_SLOTS];
    int n = cat_stats_awards(stats, period.last, ru, awards);
    int rows = cat_award_page(awards, page, visible);
    c.Label(235, 65, 340, Tr(L"Through ", L"К ") + DateLabel(std::min(period.last,cat_stats_today()), true) +
            L"    ·    " + Number(n) + L" / " + Number(CAT_AWARD_COUNT), 15, muted, FW_SEMIBOLD, DT_RIGHT);
    if (!rows) {
        c.Box(20, 104, 560, 380, white, 12);
        c.Label(40, 267, 520, page == 0 ? Tr(L"Collection complete!", L"Коллекция собрана!") :
                Tr(L"No awards yet", L"Пока нет открытых наград"), 20, purple, FW_BOLD, DT_CENTER);
        return;
    }
    const wchar_t *symbols[] = {L"★", L"ϟ", L"◷", L"♫", L"♥", L"✎", L"▦", L"♪",
                                L"☀", L"♯", L"◆", L"♥", L"∞", L"◴", L"♛"};
    const COLORREF palette[] = {amber, purple, ocean};
    const COLORREF fills[] = {peach, lavender, mint};
    for (int i = 0; i < rows; ++i) {
        const auto &a = visible[i];
        int color = a.collection % 3;
        int x = 20 + i%2*285, y = 104 + i/2*130;
        bool earned = a.earned != 0;
        COLORREF tone = earned ? palette[color] : muted;
        c.Box(x, y, 275, 120, white, 12);
        c.Box(x+13, y+12, 31, 31, earned ? fills[color] : line, 16);
        c.Label(x+13, y+12, 31, earned ? symbols[a.collection] : L"◇", 20, tone, FW_BOLD, DT_CENTER);
        c.Label(x+53, y+14, 210, Wide(a.name), 16, ink, FW_BOLD);
        auto detail = Wide(a.detail);
        c.Label(x+14, y+47, 250, detail, detail.size() > 32 ? 12 : 13, muted);
        std::wstring value = earned ? Tr(L"Earned  ", L"Открыто  ") + DateLabel(a.earned, true)
                                     : Number(a.value) + L" / " + Number(a.goal);
        c.Label(x+14, y+70, 248, value, 13, tone, FW_SEMIBOLD);
        int percent = static_cast<int>(100.*std::min(a.value,a.goal)/a.goal);
        c.Label(x+14, y+70, 248, !percent && a.value ? L"<1%" : Number(percent)+L"%", 13, tone, FW_SEMIBOLD, DT_RIGHT);
        c.Box(x+14, y+98, 247, 7, line, 4);
        if (a.value) c.Box(x+14, y+98, earned ? 247 : std::max(2,static_cast<int>(247.*a.value/a.goal)),
                           7, earned ? tone : RGB(177,152,214), 4);
    }
}

void View::Wrapped(Canvas &c) const {
    const auto p = cat_stats_patterns(stats, period);
    const auto s = cat_stats_speed(stats, period);
    const auto &r = report;
    const auto name = !r.active_days ? Tr(L"Quiet paws", L"Тихие лапки")
        : r.clicks > r.keys ? Tr(L"Mouse hunter", L"Мышелов")
        : p.peak_hour < 0 ? Tr(L"Purr master", L"Мастер уюта")
        : p.peak_hour < 5 || p.peak_hour >= 22 ? Tr(L"Night pianist", L"Ночной пианист")
        : p.peak_hour < 10 ? Tr(L"Early bird", L"Жаворонок")
        : s.sprint >= 60 ? Tr(L"Lightning paws", L"Быстрые лапки")
        : p.peak_hour < 17 ? Tr(L"Sun chaser", L"Солнечный кот")
        : Tr(L"Sunset poet", L"Вечерний поэт");
    int last = std::min(period.last, cat_stats_today());
    auto dates = DateLabel(period.first, true);
    if (last > period.first) dates += L"  –  " + DateLabel(last, true);
    c.Box(20, 61, 560, 372, lavender, 18);
    c.Label(42, 78, 340, L"THE WORKING CAT    /    WRAPPED", 13, purple, FW_BOLD);
    c.Label(42, 106, 345, name, 29, ink, FW_BOLD);
    c.Label(43, 149, 310, dates, 15, muted, FW_SEMIBOLD);
    c.Label(43, 178, 315, Tr(L"Active days   ", L"Активных дней   ") + Number(r.active_days), 15, purple, FW_SEMIBOLD);
    RECT box{c.X(386), c.Y(75), c.X(561), c.Y(210)};
    DrawCatPortrait(c.dc, box, look, lavender, 6);
    auto item = [&](int i, const wchar_t *title, const std::wstring &value) {
        int x = 38 + i%3*177, y = 225 + i/3*78;
        c.Box(x, y, 169, 70, white, 10);
        c.Label(x+12, y+6, 148, title, 13, muted, FW_SEMIBOLD);
        c.Label(x+12, y+26, 148, value, value.size()>10 ? 18 : 23, ink, FW_BOLD);
    };
    item(0, Tr(L"Key presses", L"Нажатия клавиш"), Number(r.keys));
    item(1, Tr(L"Clicks", L"Клики"), Number(r.clicks));
    item(2, Tr(L"Active minutes", L"Активные минуты"), Number(r.active_minutes));
    item(3, Tr(L"Best 10 s · keys/s", L"Пик за 10 с · наж./с"), s.sprint ? Rate(s.sprint/10.) : L"—");
    item(4, Tr(L"Busiest hour", L"Пиковый час"), p.peak_hour >= 0 ? TimeLabel(p.peak_hour*60) : L"—");
    item(5, Tr(L"Head pats", L"Поглаживания"), Number(r.pets));
    for (int h = 0; h < 24; ++h) {
        uint64_t value = 0;
        for (int d = 0; d < 7; ++d) value += p.cells[d*24+h].keys + p.cells[d*24+h].clicks;
        int height = 4 + static_cast<int>(31.*value/std::max<uint64_t>(1,p.peak_hour_total));
        c.Box(39+h*22, 415-height, 17, height, h == p.peak_hour ? ginger : value ? purple : RGB(217,202,240), 3);
    }
    c.Label(23, 449, 362, Tr(L"Your cat and totals only", L"Только портрет кота и итоги"), 14, muted);
}

bool View::WritePNG(const wchar_t *path) const {
    Gdiplus::GdiplusStartupInput input;
    ULONG_PTR token;
    if (Gdiplus::GdiplusStartup(&token, &input, nullptr) != Gdiplus::Ok) return false;
    bool ok = false, rendered = false;
    {
        Gdiplus::Bitmap bitmap(1800, 1242, PixelFormat24bppRGB);
        {
            Gdiplus::Graphics graphics(&bitmap);
            if (HDC dc = graphics.GetHDC()) {
                int saved = SaveDC(dc);
                SelectObject(dc, GetStockObject(NULL_PEN));
                SelectObject(dc, GetStockObject(DC_BRUSH));
                SetBkMode(dc, TRANSPARENT);
                Canvas c{dc, 3, 3};
                c.Box(0, 0, 600, 414, paper);
                SetViewportOrgEx(dc, 0, -120, nullptr);
                IntersectClipRect(dc, 0, c.Y(40), c.X(600), c.Y(440));
                Wrapped(c);
                RestoreDC(dc, saved);
                graphics.ReleaseHDC(dc);
                rendered = graphics.GetLastStatus() == Gdiplus::Ok;
            }
        }
        // CLSID of the system GDI+ PNG encoder.
        const CLSID png = {0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0x00,0x00,0xf8,0x1e,0xf3,0x2e}};
        ok = rendered && bitmap.Save(path, &png, nullptr) == Gdiplus::Ok;
    }
    Gdiplus::GdiplusShutdown(token);
    return ok;
}

void View::Export(HWND owner) const {
    wchar_t file[MAX_PATH];
    swprintf(file, MAX_PATH, L"WorkingCat-%d-%d.png", period.first, std::min(period.last, cat_stats_today()));
    OPENFILENAMEW dialog{};
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = owner;
    dialog.lpstrFilter = L"PNG\0*.png\0";
    dialog.lpstrDefExt = L"png";
    dialog.lpstrFile = file;
    dialog.nMaxFile = MAX_PATH;
    dialog.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (!GetSaveFileNameW(&dialog)) return;
    View updated = *this;
    updated.report = cat_stats_summary(stats, period);
    if (!updated.WritePNG(file))
        MessageBoxW(owner, Tr(L"Could not save PNG.", L"Не удалось сохранить PNG."), L"The Working Cat", MB_ICONERROR);
}
} // namespace diary
