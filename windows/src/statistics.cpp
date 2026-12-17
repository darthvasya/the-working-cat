#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include "statistics.h"
#include "diary_views.h"
#include "cat_stats.h"
#include "resource.h"

#include <windowsx.h>
#include <commctrl.h>
#include <shlobj.h>
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace {
using namespace diary;
constexpr wchar_t kPath[] = L"Software\\TheWorkingCat";
constexpr wchar_t kEnabled[] = L"StatsEnabled"; // counting is off until the user turns the diary on
constexpr wchar_t kLegacyHistory[] = L"DailyStatsV1";
CatStats *stats;
HWND window;
HICON catIcon;
bool storageError;
CatState *liveCat;
int tab = IDC_OVERVIEW, awardPage;
bool locked; // the old history can be neither read nor set aside: do not write over it
DWORD enabled;
int today, group, hover = -1;
bool updatingDates;
CatPeriod period;
CatReport report;

// The history file: %LOCALAPPDATA%/TheWorkingCat/diary.bin.
std::wstring DiaryPath(const std::wstring &name) {
    wchar_t folder[MAX_PATH];
    if (FAILED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA | CSIDL_FLAG_CREATE, nullptr, 0, folder))) return {};
    return std::wstring(folder) + L"\\TheWorkingCat" + (name.empty() ? L"" : L"\\" + name);
}

enum class Load { Ok, None, Failed };

// Early builds used the same day records in the registry. Read them only
// when no file exists. Normal saves always use the current snapshot filter.
Load ReadLegacyDiary(std::vector<BYTE> *bytes) {
    DWORD size = 0;
    LSTATUS result = RegGetValueW(HKEY_CURRENT_USER, kPath, kLegacyHistory, RRF_RT_REG_BINARY,
                                  nullptr, nullptr, &size);
    if (result == ERROR_FILE_NOT_FOUND || result == ERROR_PATH_NOT_FOUND) return Load::None;
    if (result != ERROR_SUCCESS || !size || size > 128 * 1024 * 1024) return Load::Failed;
    bytes->resize(size);
    return RegGetValueW(HKEY_CURRENT_USER, kPath, kLegacyHistory, RRF_RT_REG_BINARY,
                        nullptr, bytes->data(), &size) == ERROR_SUCCESS ? Load::Ok : Load::Failed;
}

Load ReadDiary(std::vector<BYTE> *bytes) {
    const std::wstring path = DiaryPath(L"diary.bin");
    if (path.empty()) return Load::Failed;
    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        const DWORD error = GetLastError();
        return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND ? Load::None : Load::Failed;
    }
    LARGE_INTEGER size{};
    bool ok = GetFileSizeEx(file, &size) && size.QuadPart <= 128 * 1024 * 1024;
    if (ok) {
        bytes->resize(static_cast<size_t>(size.QuadPart));
        DWORD read = 0;
        ok = bytes->empty() || (ReadFile(file, bytes->data(), static_cast<DWORD>(bytes->size()), &read, nullptr) &&
                                read == bytes->size());
    }
    CloseHandle(file);
    return ok ? Load::Ok : Load::Failed;
}

// Writes a new file next to the old one and swaps them, so a crash never leaves half a history.
bool WriteDiary(const void *bytes, size_t size) {
    const std::wstring folder = DiaryPath(L""), path = DiaryPath(L"diary.bin"), fresh = DiaryPath(L"diary.tmp");
    if (folder.empty()) return false;
    CreateDirectoryW(folder.c_str(), nullptr);
    HANDLE file = CreateFileW(fresh.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    const bool ok = WriteFile(file, bytes, static_cast<DWORD>(size), &written, nullptr) && written == size &&
                    FlushFileBuffers(file);
    CloseHandle(file);
    return ok && MoveFileExW(fresh.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
}

bool SetDiaryAside() {
    SYSTEMTIME t;
    GetLocalTime(&t);
    wchar_t name[64];
    swprintf(name, 64, L"diary-damaged-%04d%02d%02d-%02d%02d%02d.bin", t.wYear, t.wMonth, t.wDay, t.wHour,
             t.wMinute, t.wSecond);
    return MoveFileExW(DiaryPath(L"diary.bin").c_str(), DiaryPath(name).c_str(), 0) != 0;
}

// Deletes everything about the diary, the files set aside too.
bool DeleteDiary() {
    LSTATUS status = RegDeleteKeyValueW(HKEY_CURRENT_USER, kPath, kLegacyHistory);
    if (status != ERROR_SUCCESS && status != ERROR_FILE_NOT_FOUND && status != ERROR_PATH_NOT_FOUND) return false;
    const std::wstring pattern = DiaryPath(L"diary*");
    if (pattern.empty()) return false;
    WIN32_FIND_DATAW found;
    HANDLE search = FindFirstFileW(pattern.c_str(), &found);
    if (search == INVALID_HANDLE_VALUE) {
        const DWORD error = GetLastError();
        return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND;
    }
    bool ok = true;
    do {
        if (!(found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
            ok = DeleteFileW(DiaryPath(found.cFileName).c_str()) && ok;
    } while (FindNextFileW(search, &found));
    FindClose(search);
    return ok;
}

SYSTEMTIME CalendarDate(int date) {
    SYSTEMTIME t{};
    t.wYear = static_cast<WORD>(date / 10000);
    t.wMonth = static_cast<WORD>(date / 100 % 100);
    t.wDay = static_cast<WORD>(date % 100);
    return t;
}

void SelectPeriod(CatPeriod next) {
    period = next;
    hover = -1;
    report = cat_stats_summary(stats, period);
    updatingDates = true;
    const bool day = period.mode == CAT_PERIOD_DAY, all = period.mode == CAT_PERIOD_ALL;
    const bool week = period.mode >= CAT_PERIOD_THIS_WEEK && period.mode <= CAT_PERIOD_WEEK;
    SendDlgItemMessageW(window, IDC_PERIOD, CB_SETCURSEL, period.mode, 0);
    int last = period.mode >= CAT_PERIOD_THIS_YEAR ? today/10000*10000 + 1231 :
               week ? cat_stats_period(stats, CAT_PERIOD_THIS_WEEK, 0, 0, today).last : today;
    SYSTEMTIME bounds[] = {CalendarDate(19000101), CalendarDate(last)};
    for (int id : {IDC_DATE, IDC_END_DATE}) {
        HWND picker = GetDlgItem(window, id);
        SYSTEMTIME value = CalendarDate(id == IDC_DATE ? period.first : period.last);
        DateTime_SetRange(picker, GDTR_MIN | GDTR_MAX, bounds);
        DateTime_SetSystemtime(picker, GDT_VALID, &value);
        EnableWindow(picker, !all);
    }
    ShowWindow(GetDlgItem(window, IDC_END_DATE), day ? SW_HIDE : SW_SHOW);
    RECT field{36, 28, day ? 222 : 122, 43};
    MapDialogRect(window, &field);
    MoveWindow(GetDlgItem(window, IDC_DATE), field.left, field.top, field.right - field.left, field.bottom - field.top, TRUE);
    EnableWindow(GetDlgItem(window, IDC_PREVIOUS), cat_stats_shift(stats, period, -1, today).first != period.first);
    EnableWindow(GetDlgItem(window, IDC_NEXT), cat_stats_shift(stats, period, 1, today).first != period.first);
    EnableWindow(GetDlgItem(window, IDC_TODAY), !day || period.first != today);
    updatingDates = false;
    InvalidateRect(window, nullptr, FALSE);
}

void ChooseMode(int mode) {
    int first = period.first;
    if (mode == CAT_PERIOD_DAY && period.last >= today) first = today;
    auto next = cat_stats_period(stats, mode, first, period.last, today);
    if (mode == CAT_PERIOD_WEEK || mode == CAT_PERIOD_YEAR) next.mode = mode;
    SelectPeriod(next);
}

void DateChanged(int id, int value) {
    if (period.mode == CAT_PERIOD_ALL) return;
    if (period.mode == CAT_PERIOD_RANGE) {
        int first = id == IDC_DATE ? value : std::min(value, period.first);
        int last = id == IDC_END_DATE ? value : std::max(value, period.last);
        SelectPeriod(cat_stats_period(stats, CAT_PERIOD_RANGE, first, last, today));
    } else {
        int mode = period.mode == CAT_PERIOD_DAY ? CAT_PERIOD_DAY :
                   period.mode >= CAT_PERIOD_THIS_YEAR ? CAT_PERIOD_YEAR : CAT_PERIOD_WEEK;
        SelectPeriod(cat_stats_period(stats, mode, value, value, today));
    }
}

void ResetPeriod() {
    today = cat_stats_today();
    SelectPeriod(cat_stats_period(stats, CAT_PERIOD_DAY, today, today, today));
}

void DrawRanking(Canvas &c) {
    CatKeyCount ranks[CAT_STATS_MAX_RANKS];
    int count = cat_stats_period_ranking(stats, period, group, ranks);
    uint64_t total = 0;
    for (int i = 0; i < count; ++i) total += ranks[i].count;
    c.Box(20, 103, 560, 381, white, 12);
    c.Label(340, 66, 222, Tr(L"Total   ", L"Всего   ") + Number(total), 15, muted, FW_SEMIBOLD, DT_RIGHT);
    if (!count) {
        if (report.ranked_days) {
            c.Label(35, 245, 530, Tr(L"No presses in this group", L"В этой группе пока нет нажатий"),
                    16, muted, FW_NORMAL, DT_CENTER);
        } else { // see CAT_STATS_RANKING_MIN
            const auto n = std::to_wstring(CAT_STATS_RANKING_MIN);
            c.Label(35, 232, 530, ru ? L"Рейтинг появится, когда за день набрано " + n + L" символов,"
                                     : L"The ranking appears after " + n + L" characters typed in a day,",
                    16, muted, FW_NORMAL, DT_CENTER);
            c.Label(35, 258, 530, Tr(L"so that it cannot give a password away.", L"чтобы по нему нельзя было узнать пароль."),
                    16, muted, FW_NORMAL, DT_CENTER);
        }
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
    c.Box(0, 0, 600, 600, paper);
    DrawIconEx(c.dc, c.X(20), c.Y(14), catIcon, c.X(34), c.Y(34), 0, nullptr, DI_NORMAL);
    c.Label(63, 17, 185, Tr(L"Cat diary", L"Дневник котика"), 20, ink, FW_BOLD);
    if (period.mode != CAT_PERIOD_DAY)
        c.Label(203, 62, 24, L"–", 15, muted, FW_NORMAL, DT_CENTER);
    const bool ranking = tab == IDC_KEYBOARD;
    const auto days = ranking ? Tr(L"Ranked days  ", L"Дней в рейтинге  ") : Tr(L"Active days  ", L"Активных дней  ");
    c.Label(414, 62, 166, days + Number(ranking ? r.ranked_days : r.active_days), 14, muted, FW_SEMIBOLD, DT_RIGHT);
    SetViewportOrgEx(c.dc, 0, c.Y(80), nullptr);
    const auto hint = !enabled ? Tr(L"The diary is off, nothing is counted", L"Дневник выключен, ничего не считается")
                      : ranking ? Tr(L"Base labels without modifiers", L"По раскладке без модификаторов")
                              : Tr(L"Local counts only. No typed text.", L"Только локальные счётчики, без текста");
    c.Label(156, 490, 286, storageError ? Tr(L"Cannot read or save the history", L"Не удаётся прочитать или сохранить историю") : hint,
            13, muted, FW_NORMAL, DT_CENTER);
    const View view{stats, period, report, cat_capture_look(liveCat), hover};
    switch (tab) {
    case IDC_SPEED: view.Speed(c); return;
    case IDC_KEYBOARD:
        if (group) DrawRanking(c);
        else view.Keyboard(c);
        return;
    case IDC_PATTERNS: view.Patterns(c); return;
    case IDC_AWARDS: view.Awards(c, awardPage); return;
    case IDC_WRAPPED: view.Wrapped(c); return;
    }
    c.Metric(20, Tr(L"Key presses", L"Нажатия клавиш"), r.keys, ginger);
    c.Metric(210, Tr(L"Mouse clicks", L"Клики мыши"), r.clicks, teal);
    c.Metric(400, Tr(L"Active minutes", L"Активные минуты"), r.active_minutes, ink);

    c.Box(20, 150, 560, 170, white, 12);
    const bool hourly = period.first == period.last;
    const bool grouped = r.buckets[0].first != r.buckets[0].last;
    const auto title = hourly ? Tr(L"By hour", L"По часам") : grouped ? Tr(L"By period", L"По периодам")
                                                                     : Tr(L"By day", L"По дням");
    c.Label(38, 161, 130, title, 17, ink, FW_BOLD);
    const int h = hover < 0 ? r.peak_index : hover;
    if (h >= 0) {
        const auto &bar = r.buckets[h];
        const bool years = period.first / 10000 != period.last / 10000;
        auto when = hourly ? TimeLabel(h * 60) : DateLabel(bar.first, years);
        if (bar.last != bar.first) when += L"–" + DateLabel(bar.last, years);
        auto label = (hover < 0 ? Tr(L"Peak  ", L"Пик  ") : L"") + when +
                     L"   ·   " + Tr(L"Keys  ", L"Клавиши  ") + Number(bar.keys) +
                     L"   ·   " + Tr(L"Clicks  ", L"Клики  ") + Number(bar.clicks);
        c.Label(158, 163, 404, label, label.size() > 49 ? 12 : 14, muted, FW_NORMAL, DT_RIGHT);
    } else {
        c.Label(180, 163, 382, Tr(L"No keys or clicks yet", L"Пока нет нажатий и кликов"), 14, muted, FW_NORMAL, DT_RIGHT);
    }
    const auto peak = cat_report_bucket(&r, r.peak_index);
    const double top = std::max(1.0, static_cast<double>(peak.keys + peak.clicks));
    for (int y : {200, 242, 284}) c.Box(36, y, 528, 1, line);
    for (int i = 0; i < r.bucket_count; ++i) {
        int x = 36 + i * 528 / r.bucket_count;
        int width = (i + 1) * 528 / r.bucket_count - (x - 36);
        int barWidth = std::min(42, width * 2 / 3), left = x + (width - barWidth) / 2;
        auto bucket = r.buckets[i];
        if (i == hover) c.Box(x, 194, width, 94, paper, 4);
        int keys = static_cast<int>(std::round(84.0 * bucket.keys / top));
        int clicks = static_cast<int>(std::round(84.0 * bucket.clicks / top));
        if (bucket.keys) keys = std::max(2, keys);
        if (bucket.clicks) clicks = std::max(2, clicks);
        if (keys) c.Box(left, 284 - keys, barWidth, keys, ginger, 2);
        if (clicks) c.Box(left, 284 - keys - clicks, barWidth, clicks, teal, 2);
        int step = hourly ? 3 : (r.bucket_count + 8) / 9;
        if (i % step == 0 || (hourly && i == 23)) {
            auto text = hourly ? TimeLabel(i * 60).substr(0, 2) : DateLabel(bucket.first);
            c.Label(x + width / 2 - 25, 288, 50, text, 12, muted, FW_NORMAL, DT_CENTER);
        }
    }

    c.Box(20, 331, 275, 153, white, 12);
    c.Label(38, 341, 230, Tr(L"Typing", L"Клавиатура"), 17, ink, FW_BOLD);
    const auto minute = Tr(L" min", L" мин");
    const auto best = hourly ? L"" : DateLabel(r.peak_date, period.first / 10000 != period.last / 10000) + L" ";
    c.Row(38, 372, hourly ? Tr(L"Best minute", L"Лучшая минута") : Tr(L"Best min", L"Рекорд/мин"),
          r.peak_keys ? best + TimeLabel(r.peak_minute) + L" · " + Number(r.peak_keys) : L"—");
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
    Canvas canvas{buffer, client.right / 600.0, client.bottom / 600.0};
    DrawReport(canvas);
    SetViewportOrgEx(buffer, 0, 0, nullptr);
    BitBlt(dc, 0, 0, client.right, client.bottom, buffer, 0, 0, SRCCOPY);
    SelectObject(buffer, old);
    DeleteObject(image);
    DeleteDC(buffer);
    EndPaint(hwnd, &ps);
}

bool AgreesToDiary(HWND hwnd) {
    const auto n = std::to_wstring(CAT_STATS_RANKING_MIN);
    const std::wstring text =
        ru ? L"Котик будет считать нажатия, клики, прокрутки и поглаживания за каждый день. Хранятся только итоги, "
             L"в файле на этом компьютере; ни текста, ни порядка нажатий в них нет.\n\n"
             L"Символы паролей тоже попадают в общий счёт, поэтому рейтинг клавиш появляется и сохраняется, "
             L"только когда за день набрано " + n + L" символов.\n\nВести дневник?"
           : L"The cat will count key presses, clicks, scrolls and head pats for every day. Only the totals are "
             L"stored, in a file on this computer; the text and the order of the keys are not.\n\n"
             L"Characters of passwords get into the totals too, so the key ranking appears and is saved only after " +
             n + L" characters typed in a day.\n\nKeep a diary?";
    return MessageBoxW(hwnd, text.c_str(), Tr(L"Cat diary", L"Дневник котика"), MB_YESNO | MB_ICONQUESTION) == IDYES;
}

INT_PTR CALLBACK StatsDialog(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_INITDIALOG:
        window = hwnd;
        SetWindowTextW(hwnd, Tr(L"Cat diary", L"Дневник котика"));
        SendMessageW(hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(catIcon));
        SetDlgItemTextW(hwnd, IDC_TODAY, Tr(L"Today", L"Сегодня"));
        SetDlgItemTextW(hwnd, IDC_OVERVIEW, Tr(L"Overview", L"Обзор"));
        SetDlgItemTextW(hwnd, IDC_SPEED, Tr(L"Speed", L"Скорость"));
        SetDlgItemTextW(hwnd, IDC_KEYBOARD, Tr(L"Keyboard", L"Клавиатура"));
        SetDlgItemTextW(hwnd, IDC_PATTERNS, Tr(L"Patterns", L"Ритм"));
        SetDlgItemTextW(hwnd, IDC_AWARDS, Tr(L"Awards", L"Награды"));
        SetDlgItemTextW(hwnd, IDC_WRAPPED, Tr(L"Wrapped", L"Итоги"));
        SetDlgItemTextW(hwnd, IDC_EXPORT, Tr(L"Save PNG…", L"Сохранить PNG…"));
        for (auto label : {Tr(L"Heatmap", L"Карта клавиш"), Tr(L"Letters", L"Буквы"),
                           Tr(L"Digits and symbols", L"Цифры и знаки"), Tr(L"Special keys", L"Служебные")})
            SendDlgItemMessageW(hwnd, IDC_KEY_VIEW, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label));
        for (auto label : {Tr(L"Milestones", L"Большой путь"), Tr(L"Speed", L"Скорость"),
                           Tr(L"Habits", L"Привычки"), Tr(L"Keyboard", L"Клавиатура"),
                           Tr(L"Mouse & friendship", L"Мышка и дружба")})
            SendDlgItemMessageW(hwnd, IDC_AWARD_VIEW, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label));
        for (int id : {IDC_KEY_VIEW, IDC_AWARD_VIEW})
            SendDlgItemMessageW(hwnd, id, CB_SETCURSEL, 0, 0);
        SetDlgItemTextW(hwnd, IDC_ENABLED, Tr(L"Keep the diary", L"Вести дневник"));
        SetDlgItemTextW(hwnd, IDC_CLEAR, Tr(L"Clear history…", L"Очистить…"));
        CheckDlgButton(hwnd, IDC_ENABLED, enabled ? BST_CHECKED : BST_UNCHECKED);
        for (auto label : {Tr(L"Day", L"День"), Tr(L"This week", L"Текущая неделя"),
                           Tr(L"Last week", L"Прошлая неделя"), Tr(L"Week by date", L"Неделя по дате"),
                           Tr(L"Date range", L"Период"), Tr(L"All time", L"За всё время"),
                           Tr(L"This year", L"Текущий год"), Tr(L"Last year", L"Прошлый год"),
                           Tr(L"Year by date", L"Год по дате")})
            SendDlgItemMessageW(hwnd, IDC_PERIOD, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label));
        for (int id : {IDC_DATE, IDC_END_DATE}) {
            DateTime_SetFormat(GetDlgItem(hwnd, id), L"dd.MM.yyyy");
            DateTime_SetMonthCalStyle(GetDlgItem(hwnd, id), MCS_WEEKNUMBERS);
        }
        tab = IDC_OVERVIEW;
        group = awardPage = 0;
        CheckRadioButton(hwnd, IDC_OVERVIEW, IDC_WRAPPED, tab);
        ResetPeriod();
        SetTimer(hwnd, 1, 1000, nullptr);
        return TRUE;
    case WM_COMMAND:
        if (LOWORD(wParam) >= IDC_OVERVIEW && LOWORD(wParam) <= IDC_WRAPPED) {
            tab = LOWORD(wParam);
            hover = -1;
            ShowWindow(GetDlgItem(hwnd, IDC_KEY_VIEW), tab == IDC_KEYBOARD ? SW_SHOW : SW_HIDE);
            ShowWindow(GetDlgItem(hwnd, IDC_AWARD_VIEW), tab == IDC_AWARDS ? SW_SHOW : SW_HIDE);
            ShowWindow(GetDlgItem(hwnd, IDC_EXPORT), tab == IDC_WRAPPED ? SW_SHOW : SW_HIDE);
            InvalidateRect(hwnd, nullptr, FALSE);
            return TRUE;
        }
        switch (LOWORD(wParam)) {
        case IDC_EXPORT:
            View{stats, period, report, cat_capture_look(liveCat), -1}.Export(hwnd);
            break;
        case IDC_KEY_VIEW:
        case IDC_AWARD_VIEW:
            if (HIWORD(wParam) == CBN_SELCHANGE) {
                int &index = LOWORD(wParam) == IDC_KEY_VIEW ? group : awardPage;
                index = static_cast<int>(SendDlgItemMessageW(hwnd, LOWORD(wParam), CB_GETCURSEL, 0, 0));
                hover = -1;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            break;
        case IDC_ENABLED: {
            DWORD on = IsDlgButtonChecked(hwnd, IDC_ENABLED) == BST_CHECKED;
            if (on && !AgreesToDiary(hwnd)) {
                CheckDlgButton(hwnd, IDC_ENABLED, BST_UNCHECKED);
                break;
            }
            enabled = on;
            cat_stats_set_enabled(stats, enabled);
            RegSetKeyValueW(HKEY_CURRENT_USER, kPath, kEnabled, REG_DWORD, &enabled, sizeof(enabled));
            SaveStatistics();
            InvalidateRect(hwnd, nullptr, FALSE);
            break;
        }
        case IDC_CLEAR:
            if (MessageBoxW(hwnd, Tr(L"Delete statistics for all days? This cannot be undone.",
                                    L"Удалить статистику за все дни? Восстановить её не получится."),
                            Tr(L"Clear history", L"Очистка истории"), MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) == IDYES) {
                if (DeleteDiary()) {
                    cat_stats_clear(stats);
                    locked = storageError = false;
                    ResetPeriod();
                } else {
                    MessageBoxW(hwnd, Tr(L"Cannot delete history", L"Не удалось удалить историю"),
                                L"The Working Cat", MB_ICONERROR);
                }
            }
            break;
        case IDC_PREVIOUS: SelectPeriod(cat_stats_shift(stats, period, -1, today)); break;
        case IDC_NEXT: SelectPeriod(cat_stats_shift(stats, period, 1, today)); break;
        case IDC_TODAY: ResetPeriod(); break;
        case IDC_PERIOD:
            if (HIWORD(wParam) == CBN_SELCHANGE)
                ChooseMode(static_cast<int>(SendDlgItemMessageW(hwnd, IDC_PERIOD, CB_GETCURSEL, 0, 0)));
            break;
        case IDCANCEL: DestroyWindow(hwnd); break;
        default: return FALSE;
        }
        return TRUE;
    case WM_NOTIFY: {
        const auto *header = reinterpret_cast<NMHDR *>(lParam);
        if (header->idFrom != IDC_DATE && header->idFrom != IDC_END_DATE) return FALSE;
        if (header->code == DTN_DROPDOWN) {
            HWND calendar = DateTime_GetMonthCal(header->hwndFrom);
            if (calendar) MonthCal_SetFirstDayOfWeek(calendar, 0); // Monday, like the week presets
        } else if (header->code == DTN_DATETIMECHANGE && !updatingDates && today) {
            const auto &t = reinterpret_cast<NMDATETIMECHANGE *>(lParam)->st;
            DateChanged(static_cast<int>(header->idFrom), t.wYear * 10000 + t.wMonth * 100 + t.wDay);
        }
        return FALSE;
    }
    case WM_TIMER:
        if (today != cat_stats_today()) {
            bool follow = period.mode == CAT_PERIOD_DAY && period.first == today;
            today = cat_stats_today();
            if (follow) ResetPeriod();
            else SelectPeriod(cat_stats_period(stats, period.mode, period.first, period.last, today));
        } else if (period.last >= today && !IsIconic(hwnd)) {
            CatReport updated = cat_stats_summary(stats, period);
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
        int y = MulDiv(GET_Y_LPARAM(lParam), 600, client.bottom) - 80;
        int hour = -1;
        if (tab == IDC_OVERVIEW && x >= 0 && x < 528 && y >= 194 && y <= 288)
            hour = x * report.bucket_count / 528;
        else if (tab == IDC_KEYBOARD && !group) hour = KeyHit(x + 36, y);
        else if (tab == IDC_PATTERNS) hour = PatternHit(x + 36, y);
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
        if (reinterpret_cast<HWND>(lParam) == GetDlgItem(hwnd, IDC_ENABLED)) {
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
    liveCat = cat;
    stats = cat_stats_start(cat);
    DWORD length = sizeof(enabled);
    if (RegGetValueW(HKEY_CURRENT_USER, kPath, kEnabled, RRF_RT_REG_DWORD, nullptr, &enabled, &length) != ERROR_SUCCESS)
        enabled = 0;
    cat_stats_set_enabled(stats, enabled);
    std::vector<BYTE> bytes;
    const Load result = ReadDiary(&bytes);
    if (result == Load::None) {
        const Load legacy = ReadLegacyDiary(&bytes);
        if (legacy != Load::None)
            locked = storageError = legacy != Load::Ok || !cat_stats_restore(stats, bytes.data(), bytes.size());
        return;
    }
    if (result == Load::Ok && cat_stats_restore(stats, bytes.data(), bytes.size())) return;
    // A file that cannot be understood is kept aside, never overwritten.
    locked = storageError = result == Load::Failed || !SetDiaryAside();
}

void SaveStatistics() {
    if (locked || !cat_stats_dirty(stats)) return;
    size_t size;
    const void *bytes = cat_stats_data(stats, &size);
    if (!bytes) return;
    storageError = !WriteDiary(bytes, size);
    if (!storageError) cat_stats_saved(stats);
}

void ShowStatistics(HINSTANCE instance, HICON icon, bool russian) {
    ru = russian;
    catIcon = icon;
    if (!window) {
        INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_DATE_CLASSES};
        InitCommonControlsEx(&controls);
        CreateDialogW(instance, MAKEINTRESOURCEW(IDD_STATS), nullptr, StatsDialog);
    }
    if (window) {
        ShowWindow(window, SW_RESTORE);
        SetForegroundWindow(window);
    }
}

bool HandleStatisticsMessage(MSG *message) {
    return window && IsDialogMessageW(window, message);
}
