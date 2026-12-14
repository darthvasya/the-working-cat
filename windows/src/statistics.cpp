#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include "statistics.h"
#include "cat_stats.h"
#include "resource.h"

#include <windowsx.h>
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace {
constexpr wchar_t kPath[] = L"Software\\TheWorkingCat";
constexpr wchar_t kHistory[] = L"DailyStatsV1";
constexpr wchar_t kPaused[] = L"StatsPaused";
CatStats *stats;
HWND window;
HICON catIcon;
bool ru, storageError;
DWORD paused;
int today, selected, selectedDate, group, hover = -1;
CatReport report;

const wchar_t *Tr(const wchar_t *en, const wchar_t *rus) { return ru ? rus : en; }

std::wstring Number(uint32_t value) {
    auto s = std::to_wstring(value);
    for (int i = static_cast<int>(s.size()) - 3; i > 0; i -= 3) s.insert(i, ru ? L" " : L",");
    return s;
}

std::wstring TimeLabel(int minute) {
    wchar_t result[16];
    swprintf(result, 16, L"%02d:%02d", minute / 60, minute % 60);
    return result;
}

void SelectDay(int index) {
    int date = cat_stats_date(stats, index);
    if (!date) return;
    selected = index;
    selectedDate = date;
    SendDlgItemMessageW(window, IDC_DATE, CB_SETCURSEL, index, 0);
    EnableWindow(GetDlgItem(window, IDC_PREVIOUS), cat_stats_date(stats, index + 1) != 0);
    EnableWindow(GetDlgItem(window, IDC_NEXT), index > 0);
    EnableWindow(GetDlgItem(window, IDC_TODAY), index > 0);
    report = cat_stats_report(stats, date);
    InvalidateRect(window, nullptr, FALSE);
}

void LoadDates(int keepDate = 0) {
    today = cat_stats_today();
    SendDlgItemMessageW(window, IDC_DATE, CB_RESETCONTENT, 0, 0);
    int target = 0;
    for (int i = 0; int date = cat_stats_date(stats, i); ++i) {
        wchar_t label[32];
        swprintf(label, 32, L"%02d.%02d.%04d", date % 100, date / 100 % 100, date / 10000);
        SendDlgItemMessageW(window, IDC_DATE, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label));
        if (date == keepDate) target = i;
    }
    SelectDay(target);
}

constexpr COLORREF ink = RGB(55, 42, 57), muted = RGB(108, 94, 103), white = RGB(255, 255, 255);
constexpr COLORREF paper = RGB(249, 246, 242), ginger = RGB(242, 137, 67), teal = RGB(36, 159, 150);
constexpr COLORREF line = RGB(234, 229, 226);

// Draw in a 600 x 520 coordinate space, scaled to the dialog's current DPI.
struct Canvas {
    HDC dc;
    double sx, sy;
    int X(int n) const { return static_cast<int>(std::round(n * sx)); }
    int Y(int n) const { return static_cast<int>(std::round(n * sy)); }
    void Box(int x, int y, int width, int height, COLORREF color, int radius = 0) {
        SetDCBrushColor(dc, color);
        if (radius) RoundRect(dc, X(x), Y(y), X(x + width), Y(y + height), X(radius * 2), Y(radius * 2));
        else Rectangle(dc, X(x), Y(y), X(x + width), Y(y + height));
    }
    void Label(int x, int y, int width, const std::wstring &value, int size = 14,
               COLORREF color = ink, int weight = FW_NORMAL, UINT align = DT_LEFT) {
        HFONT font = CreateFontW(-std::min(X(size), Y(size)), 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                 OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, 0, L"Segoe UI");
        auto old = SelectObject(dc, font);
        RECT rect{X(x), Y(y), X(x + width), Y(y + size + 8)};
        SetTextColor(dc, color);
        DrawTextW(dc, value.c_str(), -1, &rect, DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | align);
        SelectObject(dc, old);
        DeleteObject(font);
    }
    void Metric(int x, const wchar_t *name, uint32_t value, COLORREF dot) {
        Box(x, 61, 180, 78, white, 12);
        Box(x + 16, 79, 10, 10, dot, 5);
        Label(x + 33, 72, 143, name, 14, muted, FW_SEMIBOLD);
        Label(x + 15, 91, 158, Number(value), 29, ink, FW_BOLD);
    }
    void Row(int x, int y, const wchar_t *name, const std::wstring &value) {
        Label(x, y, 150, name, 14, muted);
        Label(x + 110, y, 130, value, 14, ink, FW_SEMIBOLD, DT_RIGHT);
    }
};

void DrawRanking(Canvas &c) {
    CatKeyCount ranks[CAT_STATS_MAX_RANKS];
    int count = cat_stats_ranking(stats, selectedDate, group, ranks);
    uint32_t total = 0;
    for (int i = 0; i < count; ++i) total += ranks[i].count;
    c.Box(20, 61, 560, 423, white, 12);
    c.Label(38, 73, 310, Tr(L"Key frequency", L"Частота нажатий"), 18, ink, FW_BOLD);
    c.Label(340, 75, 222, Tr(L"Total   ", L"Всего   ") + Number(total), 15, muted, FW_SEMIBOLD, DT_RIGHT);
    if (!count) {
        c.Label(35, 245, 530, Tr(L"No presses in this group", L"В этой группе пока нет нажатий"),
                16, muted, FW_NORMAL, DT_CENTER);
    }
    int columns = std::max(2, (count + 11) / 12);
    int width = 532 / columns;
    for (int i = 0; i < count; ++i) {
        int x = 38 + i % columns * width, y = 110 + i / columns * 30;
        wchar_t name[16] = {};
        MultiByteToWideChar(CP_UTF8, 0, ranks[i].label, -1, name, 16);
        c.Box(x, y, width - 8, 25, paper, 5);
        c.Box(x, y, std::max(3, static_cast<int>((width - 8) * (double)ranks[i].count / ranks[0].count)),
              25, RGB(255, 220, 184), 5);
        c.Label(x + 7, y + 1, width - 22, name, 14, ink, FW_BOLD);
        c.Label(x + 7, y + 1, width - 22, Number(ranks[i].count), 14, ink, FW_NORMAL, DT_RIGHT);
    }
}

void DrawReport(Canvas &c) {
    const auto &r = report;
    c.Box(0, 0, 600, 560, paper);
    DrawIconEx(c.dc, c.X(20), c.Y(14), catIcon, c.X(34), c.Y(34), 0, nullptr, DI_NORMAL);
    c.Label(63, 17, 185, Tr(L"Cat diary", L"Дневник котика"), 20, ink, FW_BOLD);
    SetViewportOrgEx(c.dc, 0, c.Y(40), nullptr);
    const auto hint = group ? Tr(L"Base labels without modifiers", L"По раскладке без модификаторов")
                            : Tr(L"Local counts only. No typed text.", L"Только локальные счётчики, без текста");
    c.Label(136, 490, 310, storageError ? Tr(L"Cannot save history", L"Ошибка сохранения") : hint,
            13, muted, FW_NORMAL, DT_CENTER);
    if (group) {
        DrawRanking(c);
        return;
    }
    c.Metric(20, Tr(L"Key presses", L"Нажатия клавиш"), r.keys, ginger);
    c.Metric(210, Tr(L"Mouse clicks", L"Клики мыши"), r.clicks, teal);
    c.Metric(400, Tr(L"Active minutes", L"Активные минуты"), r.active_minutes, ink);

    c.Box(20, 150, 560, 170, white, 12);
    c.Label(38, 161, 160, Tr(L"By hour", L"По часам"), 17, ink, FW_BOLD);
    const int h = hover < 0 ? r.peak_hour : hover;
    if (h >= 0) {
        auto label = (hover < 0 ? Tr(L"Peak  ", L"Пик  ") : L"") + TimeLabel(h * 60) +
                     L"   ·   " + Tr(L"Keys  ", L"Клавиши  ") + Number(r.hours[h].keys) +
                     L"   ·   " + Tr(L"Clicks  ", L"Клики  ") + Number(r.hours[h].clicks);
        c.Label(155, 163, 407, label, 14, muted, FW_NORMAL, DT_RIGHT);
    } else {
        c.Label(180, 163, 382, Tr(L"No keys or clicks yet", L"Пока нет нажатий и кликов"), 14, muted, FW_NORMAL, DT_RIGHT);
    }
    uint32_t top = 1;
    if (r.peak_hour >= 0) top = std::max(1u, r.hours[r.peak_hour].keys + r.hours[r.peak_hour].clicks);
    for (int y : {200, 242, 284}) c.Box(36, y, 528, 1, line);
    for (int i = 0; i < 24; ++i) {
        int x = 36 + i * 22;
        auto bucket = r.hours[i];
        if (i == hover) c.Box(x, 194, 22, 94, paper, 4);
        int height = static_cast<int>(std::round(84.0 * (bucket.keys + bucket.clicks) / top));
        int keys = static_cast<int>(std::round(84.0 * bucket.keys / top));
        if (bucket.keys) keys = std::max(2, keys);
        if (bucket.clicks) height = std::max(keys + 2, height);
        if (keys) c.Box(x + 4, 284 - keys, 14, keys, ginger, 2);
        if (bucket.clicks) c.Box(x + 4, 284 - height, 14, height - keys, teal, 2);
        if (i % 3 == 0 || i == 23)
            c.Label(x - 9, 288, 40, TimeLabel(i * 60).substr(0, 2), 12, muted, FW_NORMAL, DT_CENTER);
    }

    c.Box(20, 331, 275, 153, white, 12);
    c.Label(38, 341, 230, Tr(L"Typing", L"Клавиатура"), 17, ink, FW_BOLD);
    const auto minute = Tr(L" min", L" мин");
    c.Row(38, 372, Tr(L"Best minute", L"Лучшая минута"),
          r.peak_keys ? TimeLabel(r.peak_minute) + L"   ·   " + Number(r.peak_keys) : L"—");
    c.Row(38, 399, Tr(L"Longest active run", L"Активность подряд"), Number(r.longest_run) + minute);
    c.Row(38, 426, Tr(L"Left / right paw", L"Лапки  Л / П"), Number(r.left_paw) + L" / " + Number(r.keys - r.left_paw));
    c.Box(38, 458, 239, 7, r.keys ? ink : line, 3);
    if (r.keys && r.left_paw)
        c.Box(38, 458, static_cast<int>(239.0 * r.left_paw / r.keys), 7, ginger, 3);

    c.Box(305, 331, 275, 153, white, 12);
    c.Label(323, 341, 232, Tr(L"Mouse & cat", L"Мышка и котик"), 17, ink, FW_BOLD);
    c.Row(323, 372, Tr(L"Left / right", L"Левая / правая"), Number(r.left) + L" / " + Number(r.right));
    c.Row(323, 396, Tr(L"Middle button", L"Средняя кнопка"), Number(r.middle));
    c.Row(323, 420, Tr(L"Scroll events", L"Прокрутки"), Number(r.scrolls));
    c.Row(323, 444, Tr(L"Head pats", L"Поглаживания"), Number(r.pets));
}

void Paint(HWND hwnd) {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(hwnd, &ps);
    RECT client;
    GetClientRect(hwnd, &client);
    HDC buffer = CreateCompatibleDC(dc);
    HBITMAP image = CreateCompatibleBitmap(dc, client.right, client.bottom);
    auto old = SelectObject(buffer, image);
    SelectObject(buffer, GetStockObject(NULL_PEN));
    SelectObject(buffer, GetStockObject(DC_BRUSH));
    SetBkMode(buffer, TRANSPARENT);
    Canvas canvas{buffer, client.right / 600.0, client.bottom / 560.0};
    DrawReport(canvas);
    SetViewportOrgEx(buffer, 0, 0, nullptr);
    BitBlt(dc, 0, 0, client.right, client.bottom, buffer, 0, 0, SRCCOPY);
    SelectObject(buffer, old);
    DeleteObject(image);
    DeleteDC(buffer);
    EndPaint(hwnd, &ps);
}

INT_PTR CALLBACK StatsDialog(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_INITDIALOG:
        window = hwnd;
        SetWindowTextW(hwnd, Tr(L"Daily statistics", L"Статистика по дням"));
        SendMessageW(hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(catIcon));
        SetDlgItemTextW(hwnd, IDC_TODAY, Tr(L"Today", L"Сегодня"));
        SetDlgItemTextW(hwnd, IDC_OVERVIEW, Tr(L"Overview", L"Обзор"));
        SetDlgItemTextW(hwnd, IDC_LETTERS, Tr(L"Letters", L"Буквы"));
        SetDlgItemTextW(hwnd, IDC_SYMBOLS, Tr(L"Digits and symbols", L"Цифры и знаки"));
        SetDlgItemTextW(hwnd, IDC_CONTROLS, Tr(L"Special keys", L"Служебные"));
        SetDlgItemTextW(hwnd, IDC_PAUSE, Tr(L"Pause", L"На паузе"));
        SetDlgItemTextW(hwnd, IDC_CLEAR, Tr(L"Clear history…", L"Очистить…"));
        CheckDlgButton(hwnd, IDC_PAUSE, paused ? BST_CHECKED : BST_UNCHECKED);
        group = 0;
        CheckRadioButton(hwnd, IDC_OVERVIEW, IDC_CONTROLS, IDC_OVERVIEW);
        LoadDates();
        SetTimer(hwnd, 1, 1000, nullptr);
        return TRUE;
    case WM_COMMAND:
        if (LOWORD(wParam) >= IDC_OVERVIEW && LOWORD(wParam) <= IDC_CONTROLS) {
            group = LOWORD(wParam) - IDC_OVERVIEW;
            InvalidateRect(hwnd, nullptr, FALSE);
            return TRUE;
        }
        switch (LOWORD(wParam)) {
        case IDC_PAUSE:
            paused = IsDlgButtonChecked(hwnd, IDC_PAUSE) == BST_CHECKED;
            cat_stats_set_paused(stats, paused);
            RegSetKeyValueW(HKEY_CURRENT_USER, kPath, kPaused, REG_DWORD, &paused, sizeof(paused));
            SaveStatistics();
            break;
        case IDC_CLEAR:
            if (MessageBoxW(hwnd, Tr(L"Delete statistics for all days? This cannot be undone.",
                                    L"Удалить статистику за все дни? Восстановить её не получится."),
                            Tr(L"Clear history", L"Очистка истории"), MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) == IDYES) {
                LSTATUS status = RegDeleteKeyValueW(HKEY_CURRENT_USER, kPath, kHistory);
                if (status == ERROR_SUCCESS || status == ERROR_FILE_NOT_FOUND) {
                    cat_stats_clear(stats);
                    storageError = false;
                    LoadDates();
                } else {
                    MessageBoxW(hwnd, Tr(L"Cannot delete history", L"Не удалось удалить историю"),
                                L"The Working Cat", MB_ICONERROR);
                }
            }
            break;
        case IDC_PREVIOUS: SelectDay(selected + 1); break;
        case IDC_NEXT: SelectDay(selected - 1); break;
        case IDC_TODAY: SelectDay(0); break;
        case IDC_DATE:
            if (HIWORD(wParam) == CBN_SELCHANGE)
                SelectDay(static_cast<int>(SendDlgItemMessageW(hwnd, IDC_DATE, CB_GETCURSEL, 0, 0)));
            break;
        case IDCANCEL: DestroyWindow(hwnd); break;
        default: return FALSE;
        }
        return TRUE;
    case WM_TIMER:
        if (today != cat_stats_today()) {
            LoadDates(selected ? selectedDate : 0);
        } else if (!selected && !IsIconic(hwnd)) {
            CatReport updated = cat_stats_report(stats, today);
            if (memcmp(&updated, &report, sizeof(report)) != 0) {
                report = updated;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
        }
        return TRUE;
    case WM_MOUSEMOVE: {
        RECT client;
        GetClientRect(hwnd, &client);
        int x = MulDiv(GET_X_LPARAM(lParam), 600, client.right) - 36;
        int y = MulDiv(GET_Y_LPARAM(lParam), 560, client.bottom) - 40;
        if (group) return FALSE;
        int hour = x >= 0 && x < 528 && y >= 194 && y <= 288 ? x / 22 : -1;
        if (hour != hover) {
            hover = hour;
            TRACKMOUSEEVENT track{sizeof(track), TME_LEAVE, hwnd, 0};
            TrackMouseEvent(&track);
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return TRUE;
    }
    case WM_MOUSELEAVE:
        hover = -1;
        InvalidateRect(hwnd, nullptr, FALSE);
        return TRUE;
    case WM_CTLCOLORSTATIC:
        if (reinterpret_cast<HWND>(lParam) == GetDlgItem(hwnd, IDC_PAUSE)) {
            HDC dc = reinterpret_cast<HDC>(wParam);
            SetBkColor(dc, paper);
            SetDCBrushColor(dc, paper);
            return reinterpret_cast<INT_PTR>(GetStockObject(DC_BRUSH));
        }
        return FALSE;
    case WM_ERASEBKGND: return TRUE;
    case WM_PAINT: Paint(hwnd); return TRUE;
    case WM_CLOSE: DestroyWindow(hwnd); return TRUE;
    case WM_DESTROY:
        window = nullptr;
        hover = -1;
        SaveStatistics();
        return TRUE;
    }
    return FALSE;
}
} // namespace

void StartStatistics(CatState *cat) {
    stats = cat_stats_start(cat);
    DWORD length = sizeof(paused);
    RegGetValueW(HKEY_CURRENT_USER, kPath, kPaused, RRF_RT_REG_DWORD, nullptr, &paused, &length);
    cat_stats_set_paused(stats, paused);
    DWORD size = 0;
    if (RegGetValueW(HKEY_CURRENT_USER, kPath, kHistory, RRF_RT_REG_BINARY, nullptr, nullptr, &size) == ERROR_SUCCESS
        && size && size <= 64 * 1024 * 1024) {
        std::vector<BYTE> bytes(size);
        if (RegGetValueW(HKEY_CURRENT_USER, kPath, kHistory, RRF_RT_REG_BINARY, nullptr, bytes.data(), &size) == ERROR_SUCCESS)
            cat_stats_restore(stats, bytes.data(), size);
    }
}

void SaveStatistics() {
    if (!cat_stats_dirty(stats)) return;
    size_t size;
    const auto *bytes = cat_stats_data(stats, &size);
    storageError = RegSetKeyValueW(HKEY_CURRENT_USER, kPath, kHistory, REG_BINARY, bytes,
                                   static_cast<DWORD>(size)) != ERROR_SUCCESS;
    if (!storageError) cat_stats_saved(stats);
}

void ShowStatistics(HINSTANCE instance, HICON icon, bool russian) {
    ru = russian;
    catIcon = icon;
    if (!window) CreateDialogW(instance, MAKEINTRESOURCEW(IDD_STATS), nullptr, StatsDialog);
    if (window) {
        ShowWindow(window, SW_RESTORE);
        SetForegroundWindow(window);
    }
}

bool HandleStatisticsMessage(MSG *message) {
    return window && IsDialogMessageW(window, message);
}
