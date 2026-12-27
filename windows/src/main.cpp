// The Working Cat for Windows.
//
// A per-pixel-alpha layered window that shows the shared core's picture,
// plus low-level keyboard and mouse hooks that feed the core with what the
// user is doing. Lives in the notification area (tray); no console, no deps.
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef WINVER
#define WINVER 0x0A00
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#include <windows.h>
#include <shellapi.h>
#include <commdlg.h>

#include <algorithm>
#include <iterator>
#include <random>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cwchar>
#include <string>
#include <vector>

#include "cat_core.h"
#include "resource.h"
#include "statistics.h"
#include "cat_library.h"

namespace {

constexpr UINT kTrayMessage = WM_APP + 1;
constexpr UINT_PTR kTimerId = 1;
constexpr UINT_PTR kHeldTimer = 3; // looks for keys whose release was never seen
constexpr UINT kTrayId = 1;
constexpr wchar_t kWindowClass[] = L"TheWorkingCat";
constexpr wchar_t kRegistryPath[] = L"Software\\TheWorkingCat";
constexpr int kScales[] = {2, 3, 4, 5, 6, 8, 10};

enum Command : UINT {
    kCmdScaleBase = 100, // + scale
    kCmdTopmost = 200,
    kCmdCorner = 201,
    kCmdQuit = 202,
    kCmdLeftHanded = 203,
    kCmdKeyboardSimple = 204,
    kCmdKeyboardFull = 205,
    kCmdBubbleBase = 220, // + CAT_BUBBLES_*
    kCmdLetterBase = 230, // + letter size 1..3
    kCmdKeyIcons = 240,
    kCmdDesk = 241,
    kCmdRandomCat = 242,
    kCmdPad = 243,
    kCmdDeskLength = 244, // fine tuning, starting at the desk's length
    kCmdRestBase = 246, // + CAT_REST_*
    kCmdViewAbove = 248,
    kCmdViewPerspective = 249,
    kCmdTuning = 250,
    kCmdStatistics = 251,
    kCmdSaveCat = 252,
    kCmdLibrary = 253,
    kCmdStyleBase = 210, // + CAT_STYLE_*
    kCmdCoatBase = 300,  // + CAT_COAT_*
    kCmdColorBase = 400,   // + part * 20 + choice
    kCmdOutlineBase = 540, // + CAT_OUTLINE_*
    kCmdFigureBase = 560,  // + CAT_BODY_*
};

// Fine tuning ranges: let go of the mouse after 0.1..60 s, fall asleep after 5..3600 s or never (0).
constexpr double kMouseHoldMin = 0.1, kMouseHoldMax = 60.0;
constexpr double kSleepAfterMin = 5.0, kSleepAfterMax = 3600.0;
constexpr int kDeskLengthMin = CAT_DESK_LENGTH_MIN, kDeskLengthMax = CAT_DESK_LENGTH_MAX; // percent
constexpr int kEyeSizeMin = CAT_EYE_SIZE_MIN, kEyeSizeMax = CAT_EYE_SIZE_MAX; // percent

// Colour choices per part, in the core's order (see CAT_PART_* in cat_core.h).
struct ColorPart {
    int count;
    const wchar_t *const *optionsEn, *const *optionsRu;
};
const wchar_t *const kEyesEn[] = {L"Coat's", L"Dark", L"Yellow", L"Green", L"Blue", L"Amber", L"Odd"};
const wchar_t *const kEyesRu[] = {L"По окрасу", L"Тёмные", L"Жёлтые", L"Зелёные", L"Голубые", L"Янтарные", L"Разные"};
const wchar_t *const kWhiskersEn[] = {L"Coat's", L"Dark", L"White", L"Silver", L"Gold", L"None"};
const wchar_t *const kWhiskersRu[] = {L"По окрасу", L"Тёмные", L"Белые", L"Серебристые", L"Золотые", L"Без усов"};
const wchar_t *const kDeskEn[] = {L"Wood", L"Dark wood", L"White", L"Grey", L"Pink", L"Mint"};
const wchar_t *const kDeskRu[] = {L"Дерево", L"Тёмное дерево", L"Белый", L"Серый", L"Розовый", L"Мятный"};
const wchar_t *const kKeyboardEn[] = {L"Slate", L"White", L"Black", L"Pink", L"Mint", L"Retro"};
const wchar_t *const kKeyboardRu[] = {L"Графитовая", L"Белая", L"Чёрная", L"Розовая", L"Мятная", L"Ретро"};
const wchar_t *const kMouseEn[] = {L"Slate", L"White", L"Black", L"Pink", L"Mint", L"Red"};
const wchar_t *const kMouseRu[] = {L"Графитовая", L"Белая", L"Чёрная", L"Розовая", L"Мятная", L"Красная"};
const wchar_t *const kPadEn[] = {L"Blue", L"Red", L"Green", L"Purple", L"Black", L"Pink"};
const wchar_t *const kPadRu[] = {L"Синий", L"Красный", L"Зелёный", L"Фиолетовый", L"Чёрный", L"Розовый"};
const wchar_t *const kLettersEn[] = {L"Automatic", L"Black", L"White", L"Yellow", L"Pink", L"Blue", L"Green", L"Coat's",
                                     L"Custom\u2026"};
const wchar_t *const kLettersRu[] = {L"Авто", L"Чёрные", L"Белые", L"Жёлтые", L"Розовые", L"Голубые", L"Зелёные",
                                     L"Под окрас", L"Свой цвет\u2026"};
static_assert(sizeof(kLettersEn) / sizeof(kLettersEn[0]) == CAT_LETTER_COLORS, "letter colour names");
static_assert(sizeof(kEyesEn) / sizeof(kEyesEn[0]) == CAT_EYE_COLORS, "eye colour names");
static_assert(sizeof(kWhiskersEn) / sizeof(kWhiskersEn[0]) == CAT_WHISKER_COLORS, "whisker colour names");
static_assert(sizeof(kDeskEn) / sizeof(kDeskEn[0]) == CAT_DESK_COLORS, "desk colour names");
static_assert(sizeof(kKeyboardEn) / sizeof(kKeyboardEn[0]) == CAT_KEYBOARD_COLORS, "keyboard colour names");
static_assert(sizeof(kMouseEn) / sizeof(kMouseEn[0]) == CAT_MOUSE_COLORS, "mouse colour names");
static_assert(sizeof(kPadEn) / sizeof(kPadEn[0]) == CAT_PAD_COLORS, "pad colour names");
const ColorPart kColorParts[CAT_PART_COUNT] = {
    {CAT_EYE_COLORS, kEyesEn, kEyesRu},
    {CAT_WHISKER_COLORS, kWhiskersEn, kWhiskersRu},
    {CAT_DESK_COLORS, kDeskEn, kDeskRu},
    {CAT_KEYBOARD_COLORS, kKeyboardEn, kKeyboardRu},
    {CAT_MOUSE_COLORS, kMouseEn, kMouseRu},
    {CAT_PAD_COLORS, kPadEn, kPadRu},
    {CAT_LETTER_COLORS, kLettersEn, kLettersRu},
};

// A key the cat holds down.
struct HeldKey {
    int id;
    DWORD vk;
};

struct App {
    HINSTANCE instance = nullptr;
    HWND hwnd = nullptr;
    CatState *cat = nullptr;
    HHOOK keyboardHook = nullptr;
    HHOOK mouseHook = nullptr;
    HICON iconLarge = nullptr;
    HICON iconSmall = nullptr;
    UINT taskbarCreated = 0;
    bool russian = false;
    int scale = 4;
    bool topmost = true;
    bool leftHanded = false;
    bool fullKeyboard = false;
    int bubbleMode = CAT_BUBBLES_CLOUDS;
    int letterSize = 2;
    bool keyIcons = false;
    bool desk = true;
    bool pad = true;
    int deskLength = 100; // percent
    int eyeSize = 100; // percent
    int rest = CAT_REST_KEYS;
    bool perspective = false;
    int mouseHoldMs = 1500;
    int sleepAfterS = 30; // 0 = never
    int style = CAT_STYLE_PIXEL;
    int coat = CAT_COAT_GINGER;
    int colors[CAT_PART_COUNT] = {};
    DWORD letterRgb = 0xFF8A3D; // the custom letter colour, 0xRRGGBB
    int outline = CAT_OUTLINE_NORMAL;
    int figure = CAT_BODY_CLASSIC;

    bool dragging = false;
    bool petting = false;
    int modal = 0; // a dialog is open: no menu meanwhile
    std::vector<HeldKey> heldKeys;
    POINT dragOffset{};

    std::vector<uint8_t> pixels;
    HDC memDC = nullptr;
    HBITMAP dib = nullptr;
    HGDIOBJ oldBitmap = nullptr;
    uint32_t *dibBits = nullptr;
    SIZE dibSize{};

    LARGE_INTEGER frequency{};
    LARGE_INTEGER lastTick{};
};

App g;

const wchar_t *Text(const wchar_t *english, const wchar_t *russian) {
    return g.russian ? russian : english;
}

// ------------------------------------------------------------------ settings

DWORD ReadSetting(const wchar_t *name, DWORD fallback) {
    DWORD value = 0;
    DWORD size = sizeof(value);
    if (RegGetValueW(HKEY_CURRENT_USER, kRegistryPath, name, RRF_RT_REG_DWORD, nullptr, &value, &size) ==
        ERROR_SUCCESS) {
        return value;
    }
    return fallback;
}

void WriteSetting(const wchar_t *name, DWORD value) {
    HKEY key = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kRegistryPath, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key,
                        nullptr) == ERROR_SUCCESS) {
        RegSetValueExW(key, name, 0, REG_DWORD, reinterpret_cast<const BYTE *>(&value), sizeof(value));
        RegCloseKey(key);
    }
}

bool IsValidScale(int scale) {
    return std::find(std::begin(kScales), std::end(kScales), scale) != std::end(kScales);
}

int DefaultScale() {
    // About 4 cat pixels per 96-dpi pixel, rounded to the closest offered size.
    const double wanted = 4.0 * GetDpiForSystem() / 96.0;
    int best = kScales[0];
    for (int s : kScales) {
        if (std::fabs(s - wanted) < std::fabs(best - wanted)) best = s;
    }
    return best;
}

SIZE WindowSize() {
    return SIZE{cat_picture_width(g.cat) * g.scale, CAT_HEIGHT * g.scale};
}

POINT CornerPosition() {
    RECT work{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    const SIZE size = WindowSize();
    const int margin = 6 * g.scale;
    return POINT{work.right - size.cx - margin, work.bottom - size.cy - margin};
}

void SavePosition() {
    RECT r{};
    if (!GetWindowRect(g.hwnd, &r)) return;
    WriteSetting(L"X", static_cast<DWORD>(r.left));
    WriteSetting(L"Y", static_cast<DWORD>(r.top));
    WriteSetting(L"HasPosition", 1);
}

// ------------------------------------------------------------------ keyboard layout

struct KeyPosition {
    float x;                     // centre of the key in key units on the core's 15-unit layout (see cat_core.h)
    int row;                     // CAT_ROW_*
    const char *label = nullptr; // bubble name when the core's own name does not fit
};

// Scan codes (set 1) follow the physical layout, so positions are easy to derive.
KeyPosition PositionForScanCode(DWORD sc, bool extended) {
    if (extended) {
        switch (sc) {
        case 0x1C: return {13.875f, CAT_ROW_HOME};          // numpad enter
        case 0x35: return {11.75f, CAT_ROW_BOTTOM};         // numpad /
        case 0x1D: return {11.5f, CAT_ROW_SPACE};           // right ctrl
        case 0x38: return {10.375f, CAT_ROW_SPACE};         // right alt
        case 0x5B: return {2.5f, CAT_ROW_SPACE};            // left win
        case 0x5C: return {11.5f, CAT_ROW_SPACE, "WIN"};    // right win
        case 0x5D: return {11.5f, CAT_ROW_SPACE, "MENU"};   // menu
        case 0x4B: return {CAT_X_ARROW_LEFT, CAT_ROW_SPACE};
        case 0x48: return {CAT_X_ARROW_UP, CAT_ROW_SPACE};
        case 0x50: return {CAT_X_ARROW_DOWN, CAT_ROW_SPACE};
        case 0x4D: return {CAT_X_ARROW_RIGHT, CAT_ROW_SPACE};
        case 0x53: return {14.0f, CAT_ROW_NUMBER, "DEL"};
        case 0x52: return {14.25f, CAT_ROW_FUNCTION, "INS"};
        case 0x47: return {14.25f, CAT_ROW_FUNCTION, "HOME"};
        case 0x4F: return {14.25f, CAT_ROW_FUNCTION, "END"};
        case 0x49: return {14.25f, CAT_ROW_FUNCTION, "PGUP"};
        case 0x51: return {14.25f, CAT_ROW_FUNCTION, "PGDN"};
        default: return {14.25f, CAT_ROW_FUNCTION};
        }
    }
    switch (sc) { // keypad (without the extended flag): press the twin key on the main block
    case 0x47: return {7.5f, CAT_ROW_NUMBER};
    case 0x48: return {8.5f, CAT_ROW_NUMBER};
    case 0x49: return {9.5f, CAT_ROW_NUMBER};
    case 0x4A: return {11.5f, CAT_ROW_NUMBER};  // -
    case 0x4B: return {4.5f, CAT_ROW_NUMBER};
    case 0x4C: return {5.5f, CAT_ROW_NUMBER};
    case 0x4D: return {6.5f, CAT_ROW_NUMBER};
    case 0x4E: return {12.5f, CAT_ROW_NUMBER, "+"};
    case 0x4F: return {1.5f, CAT_ROW_NUMBER};
    case 0x50: return {2.5f, CAT_ROW_NUMBER};
    case 0x51: return {3.5f, CAT_ROW_NUMBER};
    case 0x52: return {10.5f, CAT_ROW_NUMBER};  // 0
    case 0x53: return {10.75f, CAT_ROW_BOTTOM}; // .
    case 0x37: return {8.5f, CAT_ROW_NUMBER, "*"};
    default: break;
    }
    if (sc == 0x01) return {0.75f, CAT_ROW_FUNCTION};                                      // esc
    if (sc >= 0x3B && sc <= 0x44) return {float(sc - 0x3B) + 2.0f, CAT_ROW_FUNCTION};      // F1 .. F10
    if (sc == 0x57 || sc == 0x58) return {float(sc - 0x57) + 12.0f, CAT_ROW_FUNCTION};     // F11, F12
    if (sc == 0x29) return {0.5f, CAT_ROW_NUMBER};                                         // `
    if (sc >= 0x02 && sc <= 0x0D) return {float(sc - 0x02) + 1.5f, CAT_ROW_NUMBER};        // 1 .. =
    if (sc == 0x0E) return {14.0f, CAT_ROW_NUMBER};                                        // backspace
    if (sc == 0x0F) return {0.75f, CAT_ROW_TOP};                                           // tab
    if (sc >= 0x10 && sc <= 0x1B) return {float(sc - 0x10) + 2.0f, CAT_ROW_TOP};           // q .. ]
    if (sc == 0x2B) return {14.25f, CAT_ROW_TOP};                                          // backslash
    if (sc == 0x3A) return {0.875f, CAT_ROW_HOME};                                         // caps lock
    if (sc >= 0x1E && sc <= 0x28) return {float(sc - 0x1E) + 2.25f, CAT_ROW_HOME};         // a .. '
    if (sc == 0x1C) return {13.875f, CAT_ROW_HOME};                                        // enter
    if (sc == 0x2A || sc == 0x56) return {1.125f, CAT_ROW_BOTTOM};                         // left shift, ISO extra key
    if (sc >= 0x2C && sc <= 0x35) return {float(sc - 0x2C) + 2.75f, CAT_ROW_BOTTOM};       // z .. /
    if (sc == 0x36) return {13.625f, CAT_ROW_BOTTOM};                                      // right shift
    if (sc == 0x1D) return {1.5f, CAT_ROW_SPACE};                                          // left ctrl
    if (sc == 0x38) return {3.625f, CAT_ROW_SPACE};                                        // left alt
    if (sc == 0x39) return {7.0f, CAT_ROW_SPACE};                                          // space
    return {14.25f, CAT_ROW_FUNCTION};                                                     // everything else
}

// ------------------------------------------------------------------ hooks

// What the key types in the keyboard layout of the window in front (no modifiers),
// as UTF-8, so the bubbles show Russian letters with the Russian layout. Empty for
// spaces, control keys and dead keys.
std::string LayoutCharacter(const KBDLLHOOKSTRUCT *info) {
    const HKL layout = GetKeyboardLayout(GetWindowThreadProcessId(GetForegroundWindow(), nullptr));
    BYTE state[256] = {};
    wchar_t text[8] = {};
    // Flag 0x4: do not change the keyboard state (dead keys keep working in the app).
    const int n = ToUnicodeEx(info->vkCode, info->scanCode, state, text, 8, 0x4, layout);
    if (n != 1 || text[0] <= 0x20 || (text[0] >= 0x7F && text[0] < 0xA0)) return {};
    char utf8[8] = {};
    const int length = WideCharToMultiByte(CP_UTF8, 0, text, 1, utf8, sizeof(utf8), nullptr, nullptr);
    return length > 0 ? std::string(utf8, static_cast<size_t>(length)) : std::string();
}

LRESULT CALLBACK KeyboardHook(int code, WPARAM wParam, LPARAM lParam) {
    if (code == HC_ACTION && g.cat) {
        const auto *info = reinterpret_cast<const KBDLLHOOKSTRUCT *>(lParam);
        const bool down = wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN;
        // Not keys: text sent as characters, and the extra Ctrl and Shift that
        // Windows makes up for AltGr and for the arrow block.
        if (info->vkCode == VK_PACKET || (info->scanCode & 0x200u)) return CallNextHookEx(nullptr, code, wParam, lParam);
        const bool extended = (info->flags & LLKHF_EXTENDED) != 0;
        const KeyPosition pos = PositionForScanCode(info->scanCode, extended);
        const int id = info->scanCode ? static_cast<int>(info->scanCode | (extended ? 0x100u : 0u))
                                      : static_cast<int>(0x1000u | info->vkCode);
        const std::string typed = down && !pos.label ? LayoutCharacter(info) : std::string();
        cat_key_named(g.cat, id, down ? 1 : 0, pos.x, pos.row, pos.label ? pos.label : (typed.empty() ? nullptr : typed.c_str()));
        const auto held = std::find_if(g.heldKeys.begin(), g.heldKeys.end(), [id](const HeldKey &key) { return key.id == id; });
        if (down && held == g.heldKeys.end()) g.heldKeys.push_back({id, info->vkCode});
        else if (!down && held != g.heldKeys.end()) g.heldKeys.erase(held);
    }
    return CallNextHookEx(nullptr, code, wParam, lParam);
}

// Windows keeps key events from the hook on the lock screen, at a UAC prompt and
// in windows run as administrator, so a release can be missed (Win+L): a key that
// is no longer down is let go, or the cat's paw would stay on it.
void ReleaseLostKeys() {
    for (size_t i = g.heldKeys.size(); i-- > 0;) {
        if (GetAsyncKeyState(static_cast<int>(g.heldKeys[i].vk)) & 0x8000) continue;
        cat_key(g.cat, g.heldKeys[i].id, 0, 0.0f, CAT_ROW_HOME);
        g.heldKeys.erase(g.heldKeys.begin() + static_cast<std::ptrdiff_t>(i));
    }
}

LRESULT CALLBACK MouseHook(int code, WPARAM wParam, LPARAM lParam) {
    if (code == HC_ACTION && g.cat) {
        const auto *info = reinterpret_cast<const MSLLHOOKSTRUCT *>(lParam);
        switch (wParam) {
        case WM_LBUTTONDOWN: cat_mouse_button(g.cat, CAT_BUTTON_LEFT, 1); break;
        case WM_LBUTTONUP: cat_mouse_button(g.cat, CAT_BUTTON_LEFT, 0); break;
        case WM_RBUTTONDOWN: cat_mouse_button(g.cat, CAT_BUTTON_RIGHT, 1); break;
        case WM_RBUTTONUP: cat_mouse_button(g.cat, CAT_BUTTON_RIGHT, 0); break;
        case WM_MBUTTONDOWN: cat_mouse_button(g.cat, CAT_BUTTON_MIDDLE, 1); break;
        case WM_MBUTTONUP: cat_mouse_button(g.cat, CAT_BUTTON_MIDDLE, 0); break;
        case WM_MOUSEWHEEL:
        case WM_MOUSEHWHEEL:
            cat_scroll(g.cat, static_cast<float>(GET_WHEEL_DELTA_WPARAM(info->mouseData)) / WHEEL_DELTA);
            break;
        default: break;
        }
    }
    return CallNextHookEx(nullptr, code, wParam, lParam);
}

// ------------------------------------------------------------------ drawing

bool EnsureBitmap() {
    const SIZE size = WindowSize();
    if (g.dib && g.dibSize.cx == size.cx && g.dibSize.cy == size.cy) return true;
    if (!g.memDC) g.memDC = CreateCompatibleDC(nullptr);
    if (g.dib) {
        SelectObject(g.memDC, g.oldBitmap);
        DeleteObject(g.dib);
        g.dib = nullptr;
    }
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = size.cx;
    info.bmiHeader.biHeight = -size.cy; // top-down rows
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    void *bits = nullptr;
    g.dib = CreateDIBSection(g.memDC, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!g.dib) return false;
    g.dibBits = static_cast<uint32_t *>(bits);
    g.oldBitmap = SelectObject(g.memDC, g.dib);
    g.dibSize = size;
    return true;
}

void Render() {
    if (!EnsureBitmap()) return;
    SIZE size = WindowSize();
    g.pixels.resize(static_cast<size_t>(size.cx) * size.cy * 4);
    cat_render_scaled(g.cat, g.pixels.data(), g.scale); // already at window size
    for (int y = 0; y < size.cy; ++y) {
        const uint8_t *row = g.pixels.data() + static_cast<size_t>(y) * size.cx * 4;
        uint32_t *out = g.dibBits + static_cast<size_t>(y) * size.cx;
        for (int x = 0; x < size.cx; ++x) {
            const uint8_t *p = row + x * 4;
            const uint32_t a = p[3];
            const uint32_t r = p[0] * a / 255, gr = p[1] * a / 255, b = p[2] * a / 255; // premultiplied
            out[x] = (a << 24) | (r << 16) | (gr << 8) | b;
        }
    }
    POINT source{0, 0};
    BLENDFUNCTION blend{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    UpdateLayeredWindow(g.hwnd, nullptr, nullptr, &size, g.memDC, &source, 0, &blend, ULW_ALPHA);
}

void Tick() {
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    const double dt = static_cast<double>(now.QuadPart - g.lastTick.QuadPart) / g.frequency.QuadPart;
    g.lastTick = now;

    POINT cursor;
    if (GetCursorPos(&cursor)) {
        MONITORINFO monitor{};
        monitor.cbSize = sizeof(monitor);
        if (GetMonitorInfoW(MonitorFromPoint(cursor, MONITOR_DEFAULTTONEAREST), &monitor)) {
            const RECT &r = monitor.rcMonitor;
            cat_mouse_move(g.cat, static_cast<float>(cursor.x - r.left) / std::max<LONG>(1, r.right - r.left),
                           static_cast<float>(cursor.y - r.top) / std::max<LONG>(1, r.bottom - r.top));
        }
        RECT window{};
        GetWindowRect(g.hwnd, &window);
        float faceInCatX = 0.0f, faceInCatY = 0.0f;
        cat_face_position(g.cat, &faceInCatX, &faceInCatY);
        const float faceX = window.left + faceInCatX * g.scale;
        const float faceY = window.top + faceInCatY * g.scale;
        const float dpiScale = std::max(1u, GetDpiForWindow(g.hwnd)) / 96.0f;
        cat_look_at(g.cat, (cursor.x - faceX) / dpiScale, (cursor.y - faceY) / dpiScale);
    }
    if (cat_tick(g.cat, dt)) Render();
}

// ------------------------------------------------------------------ window management

void ApplyTopmost() {
    SetWindowPos(g.hwnd, g.topmost ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

void MoveToCorner() {
    const POINT corner = CornerPosition();
    SetWindowPos(g.hwnd, nullptr, corner.x, corner.y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    SavePosition();
}

void EnsureOnScreen() {
    RECT r{};
    GetWindowRect(g.hwnd, &r);
    if (!MonitorFromRect(&r, MONITOR_DEFAULTTONULL)) MoveToCorner();
}

// After the scale or the length of the desk has changed. The cat keeps standing
// on the same spot: same bottom edge and centre.
void FitWindow() {
    RECT r{};
    GetWindowRect(g.hwnd, &r);
    const SIZE size = WindowSize();
    if (r.right - r.left == size.cx && r.bottom - r.top == size.cy) return;
    SetWindowPos(g.hwnd, nullptr, (r.left + r.right) / 2 - size.cx / 2, r.bottom - size.cy, size.cx, size.cy,
                 SWP_NOZORDER | SWP_NOACTIVATE);
    Render();
    SavePosition();
}

void SetScale(int scale) {
    g.scale = scale;
    FitWindow();
    WriteSetting(L"Scale", static_cast<DWORD>(scale));
}

void AddTrayIcon() {
    NOTIFYICONDATAW data{};
    data.cbSize = sizeof(data);
    data.hWnd = g.hwnd;
    data.uID = kTrayId;
    data.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    data.uCallbackMessage = kTrayMessage;
    data.hIcon = g.iconSmall;
    wcscpy_s(data.szTip, L"The Working Cat");
    Shell_NotifyIconW(NIM_ADD, &data);
}

void RemoveTrayIcon() {
    NOTIFYICONDATAW data{};
    data.cbSize = sizeof(data);
    data.hWnd = g.hwnd;
    data.uID = kTrayId;
    Shell_NotifyIconW(NIM_DELETE, &data);
}

void ApplyCatSettings() {
    cat_set_left_handed(g.cat, g.leftHanded ? 1 : 0);
    cat_set_keyboard(g.cat, g.fullKeyboard ? CAT_KEYBOARD_FULL : CAT_KEYBOARD_SIMPLE);
    cat_set_bubbles(g.cat, g.bubbleMode);
    cat_set_letter_size(g.cat, g.letterSize);
    cat_set_key_icons(g.cat, g.keyIcons ? 1 : 0);
    cat_set_style(g.cat, g.style);
    cat_set_coat(g.cat, g.coat);
    for (int part = 0; part < CAT_PART_COUNT; ++part) cat_set_color(g.cat, part, g.colors[part]);
    cat_set_custom_letter_color(g.cat, g.letterRgb);
    cat_set_outline(g.cat, g.outline);
    cat_set_figure(g.cat, g.figure);
    cat_set_desk(g.cat, g.desk ? 1 : 0);
    cat_set_desk_length(g.cat, g.deskLength);
    cat_set_eye_size(g.cat, g.eyeSize);
    cat_set_pad(g.cat, g.pad ? 1 : 0);
    cat_set_perspective(g.cat, g.perspective ? 1 : 0);
    cat_set_rest(g.cat, g.rest);
    cat_set_mouse_hold(g.cat, g.mouseHoldMs / 1000.0);
    cat_set_sleep_after(g.cat, static_cast<double>(g.sleepAfterS));
    if (g.hwnd) FitWindow();
}

const wchar_t *ColorSettingName(int part) {
    static const wchar_t *const names[CAT_PART_COUNT] = {L"Color0", L"Color1", L"Color2", L"Color3",
                                                         L"Color4", L"Color5", L"Color6"};
    return names[part];
}

void RememberEyes() {
    const auto look = cat_capture_look(g.cat);
    WriteSetting(L"IrisLeft", look.iris_left);
    WriteSetting(L"IrisRight", look.iris_right);
}

void RememberAppearance() {
    WriteSetting(L"Style", g.style);
    WriteSetting(L"Body", g.figure);
    WriteSetting(L"Coat", g.coat);
    WriteSetting(L"Outline", g.outline);
    for (int part = 0; part < CAT_PART_COUNT; ++part) WriteSetting(ColorSettingName(part), g.colors[part]);
    WriteSetting(L"LetterRgb", g.letterRgb);
    WriteSetting(L"FullKeyboard", g.fullKeyboard);
    WriteSetting(L"LeftHanded", g.leftHanded);
    WriteSetting(L"Perspective", g.perspective);
    WriteSetting(L"Desk", g.desk);
    WriteSetting(L"DeskLength", g.deskLength);
    WriteSetting(L"EyeSize", g.eyeSize);
    WriteSetting(L"Pad", g.pad);
    WriteSetting(L"Rest", g.rest);
    WriteSetting(L"BubbleMode", g.bubbleMode);
    WriteSetting(L"LetterSize", g.letterSize);
    WriteSetting(L"KeyIcons", g.keyIcons);
    RememberEyes();
}

void UseAppearance(const CatLook &look) {
    if (!cat_apply_look(g.cat, &look)) return;
    g.style = look.style;
    g.figure = look.figure;
    g.coat = look.coat;
    g.outline = look.outline;
    std::copy(std::begin(look.colors), std::end(look.colors), g.colors);
    g.letterRgb = look.letter_rgb;
    g.fullKeyboard = look.full_keyboard != 0;
    g.leftHanded = look.left_handed != 0;
    g.perspective = look.perspective != 0;
    g.desk = look.desk != 0;
    g.deskLength = look.desk_length;
    g.eyeSize = look.eye_size;
    g.pad = look.pad != 0;
    g.rest = look.rest;
    g.bubbleMode = look.bubble_mode;
    g.letterSize = look.letter_size;
    g.keyIcons = look.key_icons != 0;
    RememberAppearance();
    FitWindow();
    Render();
}

// A number the way people write it here: "1.5" or "1,5", no trailing zeros.
void SetNumber(HWND dialog, int id, double value) {
    wchar_t text[32];
    swprintf(text, 32, L"%g", value);
    if (g.russian)
        for (wchar_t *c = text; *c; ++c)
            if (*c == L'.') *c = L',';
    SetDlgItemTextW(dialog, id, text);
}

// Reads a number typed with either a dot or a comma; false if it is not a number.
bool GetNumber(HWND dialog, int id, double *value) {
    wchar_t text[32] = {};
    GetDlgItemTextW(dialog, id, text, 32);
    for (wchar_t *c = text; *c; ++c)
        if (*c == L',') *c = L'.';
    wchar_t *end = nullptr;
    *value = std::wcstod(text, &end);
    while (end && (*end == L' ' || *end == L'\t')) ++end;
    return end != text && end && *end == 0 && std::isfinite(*value);
}

// Fine tuning: the user types their own numbers within the ranges. The parameter
// is the field to start at.
INT_PTR CALLBACK TuningDialog(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam) {
    switch (message) {
    case WM_INITDIALOG:
        SetWindowTextW(dialog, Text(L"Fine tuning", L"Тонкие настройки"));
        SetDlgItemTextW(dialog, IDC_HOLD_LABEL, Text(L"Let go of the mouse after, s", L"Отпускать мышь через, с"));
        SetDlgItemTextW(dialog, IDC_HOLD_RANGE, Text(L"0.1 \u2013 60", L"0,1 \u2013 60"));
        SetDlgItemTextW(dialog, IDC_SLEEP_LABEL, Text(L"Fall asleep after, s", L"Засыпать через, с"));
        SetDlgItemTextW(dialog, IDC_SLEEP_RANGE, Text(L"5 \u2013 3600, 0 = never", L"5 \u2013 3600, 0 \u2014 никогда"));
        SetDlgItemTextW(dialog, IDC_LENGTH_LABEL, Text(L"Desk length, %", L"Длина стола, %"));
        SetDlgItemTextW(dialog, IDC_LENGTH_RANGE, Text(L"60 \u2013 300, 100 = usual", L"60 \u2013 300, обычная \u2014 100"));
        SetDlgItemTextW(dialog, IDC_EYES_LABEL, Text(L"Eye size, %", L"Размер глаз, %"));
        SetDlgItemTextW(dialog, IDC_EYES_RANGE, Text(L"50 \u2013 200, 100 = usual", L"50 \u2013 200, обычный \u2014 100"));
        SetDlgItemTextW(dialog, IDC_HINT, Text(L"Any numbers within the ranges, fractions too.",
                                               L"Любые числа из диапазона, можно дробные."));
        SetDlgItemTextW(dialog, IDCANCEL, Text(L"Cancel", L"Отмена"));
        SetNumber(dialog, IDC_HOLD, g.mouseHoldMs / 1000.0);
        SetNumber(dialog, IDC_SLEEP, static_cast<double>(g.sleepAfterS));
        SetNumber(dialog, IDC_LENGTH, static_cast<double>(g.deskLength));
        SetNumber(dialog, IDC_EYES, static_cast<double>(g.eyeSize));
        SetForegroundWindow(dialog);
        SetFocus(GetDlgItem(dialog, static_cast<int>(lparam)));
        SendDlgItemMessageW(dialog, static_cast<int>(lparam), EM_SETSEL, 0, -1);
        return FALSE; // the focus is already set
    case WM_COMMAND:
        if (LOWORD(wparam) == IDOK) {
            double hold = 0.0, sleep = 0.0, length = 0.0, eyes = 0.0;
            if (!GetNumber(dialog, IDC_HOLD, &hold) || hold < kMouseHoldMin || hold > kMouseHoldMax) {
                MessageBoxW(dialog, Text(L"Let go of the mouse: enter a number from 0.1 to 60.",
                                         L"Отпускать мышь: введите число от 0,1 до 60."),
                            Text(L"Fine tuning", L"Тонкие настройки"), MB_OK | MB_ICONWARNING);
                SetFocus(GetDlgItem(dialog, IDC_HOLD));
                return TRUE;
            }
            if (!GetNumber(dialog, IDC_SLEEP, &sleep) ||
                (sleep != 0.0 && (sleep < kSleepAfterMin || sleep > kSleepAfterMax))) {
                MessageBoxW(dialog, Text(L"Fall asleep: enter 0 (never) or a number from 5 to 3600.",
                                         L"Засыпать: введите 0 (никогда) или число от 5 до 3600."),
                            Text(L"Fine tuning", L"Тонкие настройки"), MB_OK | MB_ICONWARNING);
                SetFocus(GetDlgItem(dialog, IDC_SLEEP));
                return TRUE;
            }
            if (!GetNumber(dialog, IDC_LENGTH, &length) || length < kDeskLengthMin || length > kDeskLengthMax) {
                MessageBoxW(dialog, Text(L"Desk length: enter a number from 60 to 300.",
                                         L"Длина стола: введите число от 60 до 300."),
                            Text(L"Fine tuning", L"Тонкие настройки"), MB_OK | MB_ICONWARNING);
                SetFocus(GetDlgItem(dialog, IDC_LENGTH));
                return TRUE;
            }
            if (!GetNumber(dialog, IDC_EYES, &eyes) || eyes < kEyeSizeMin || eyes > kEyeSizeMax) {
                MessageBoxW(dialog, Text(L"Eye size: enter a number from 50 to 200.",
                                         L"Размер глаз: введите число от 50 до 200."),
                            Text(L"Fine tuning", L"Тонкие настройки"), MB_OK | MB_ICONWARNING);
                SetFocus(GetDlgItem(dialog, IDC_EYES));
                return TRUE;
            }
            g.eyeSize = static_cast<int>(std::lround(eyes));
            g.deskLength = static_cast<int>(std::lround(length));
            g.mouseHoldMs = static_cast<int>(std::lround(hold * 1000.0));
            g.sleepAfterS = static_cast<int>(std::lround(sleep));
            EndDialog(dialog, IDOK);
            return TRUE;
        }
        if (LOWORD(wparam) == IDCANCEL) {
            EndDialog(dialog, IDCANCEL);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

void HandleCommand(UINT command) {
    if (command > kCmdScaleBase && command < kCmdTopmost) {
        const int scale = static_cast<int>(command - kCmdScaleBase);
        if (IsValidScale(scale)) SetScale(scale);
    } else if (command == kCmdTopmost) {
        g.topmost = !g.topmost;
        ApplyTopmost();
        WriteSetting(L"Topmost", g.topmost ? 1 : 0);
    } else if (command == kCmdLeftHanded) {
        g.leftHanded = !g.leftHanded;
        ApplyCatSettings();
        WriteSetting(L"LeftHanded", g.leftHanded ? 1 : 0);
    } else if (command == kCmdKeyboardSimple || command == kCmdKeyboardFull) {
        g.fullKeyboard = command == kCmdKeyboardFull;
        ApplyCatSettings();
        WriteSetting(L"FullKeyboard", g.fullKeyboard ? 1 : 0);
    } else if (command >= kCmdFigureBase && command < kCmdFigureBase + CAT_BODY_COUNT) {
        g.figure = static_cast<int>(command - kCmdFigureBase);
        ApplyCatSettings();
        WriteSetting(L"Body", static_cast<DWORD>(g.figure));
        Render();
    } else if (command >= kCmdOutlineBase && command < kCmdOutlineBase + CAT_OUTLINE_COUNT) {
        g.outline = static_cast<int>(command - kCmdOutlineBase);
        ApplyCatSettings();
        WriteSetting(L"Outline", static_cast<DWORD>(g.outline));
        Render();
    } else if (command >= kCmdColorBase && command < kCmdColorBase + 20 * CAT_PART_COUNT) {
        const int part = static_cast<int>(command - kCmdColorBase) / 20;
        const int choice = static_cast<int>(command - kCmdColorBase) % 20;
        if (part == CAT_PART_LETTERS && choice == CAT_LETTER_CUSTOM) {
            // Any colour for the letters, from the standard colour dialog.
            static COLORREF custom[16] = {};
            CHOOSECOLORW cc{};
            cc.lStructSize = sizeof(cc);
            cc.hwndOwner = g.hwnd;
            cc.rgbResult = RGB((g.letterRgb >> 16) & 0xFF, (g.letterRgb >> 8) & 0xFF, g.letterRgb & 0xFF);
            cc.lpCustColors = custom;
            cc.Flags = CC_FULLOPEN | CC_RGBINIT;
            ++g.modal;
            const BOOL chosen = ChooseColorW(&cc);
            --g.modal;
            if (!chosen) return;
            g.letterRgb = (static_cast<DWORD>(GetRValue(cc.rgbResult)) << 16) |
                          (static_cast<DWORD>(GetGValue(cc.rgbResult)) << 8) | GetBValue(cc.rgbResult);
            WriteSetting(L"LetterRgb", g.letterRgb);
        }
        if (choice < kColorParts[part].count) {
            g.colors[part] = choice;
            ApplyCatSettings();
            if (part == CAT_PART_EYES && choice == CAT_EYE_COLORS - 1) {
                cat_shuffle_odd_eyes(g.cat);
                RememberEyes();
            }
            WriteSetting(ColorSettingName(part), static_cast<DWORD>(choice));
            Render();
        }
    } else if (command >= kCmdCoatBase && command < kCmdCoatBase + CAT_COAT_COUNT) {
        g.coat = static_cast<int>(command - kCmdCoatBase);
        ApplyCatSettings();
        WriteSetting(L"Coat", static_cast<DWORD>(g.coat));
        Render();
    } else if (command >= kCmdStyleBase && command < kCmdStyleBase + CAT_STYLE_COUNT) {
        g.style = static_cast<int>(command - kCmdStyleBase);
        ApplyCatSettings();
        WriteSetting(L"Style", static_cast<DWORD>(g.style));
        Render();
    } else if (command == kCmdTuning || command == kCmdDeskLength) {
        const LPARAM first = command == kCmdDeskLength ? IDC_LENGTH : IDC_HOLD;
        ++g.modal;
        const INT_PTR answer = DialogBoxParamW(g.instance, MAKEINTRESOURCEW(IDD_TUNING), g.hwnd, TuningDialog, first);
        --g.modal;
        if (answer == IDOK) {
            ApplyCatSettings();
            WriteSetting(L"MouseHoldMs", static_cast<DWORD>(g.mouseHoldMs));
            WriteSetting(L"SleepAfterS", static_cast<DWORD>(g.sleepAfterS));
            WriteSetting(L"DeskLength", static_cast<DWORD>(g.deskLength));
            WriteSetting(L"EyeSize", static_cast<DWORD>(g.eyeSize));
            Render();
        }
    } else if (command == kCmdSaveCat || command == kCmdLibrary) {
        CatLook look = cat_capture_look(g.cat);
        ++g.modal;
        const bool chosen = ShowCatLibrary(g.hwnd, g.russian, command == kCmdSaveCat, &look);
        --g.modal;
        if (chosen) UseAppearance(look);
    } else if (command == kCmdRandomCat) {
        // Everything about the cat's looks at random; hand, sizes and timings stay.
        static std::mt19937 rng{std::random_device{}()};
        auto pick = [](int count) { return std::uniform_int_distribution<int>(0, count - 1)(rng); };
        g.style = pick(CAT_STYLE_COUNT);
        g.figure = pick(CAT_BODY_COUNT);
        g.coat = pick(CAT_COAT_COUNT);
        g.outline = pick(CAT_OUTLINE_COUNT);
        for (int part = 0; part < CAT_PART_COUNT; ++part) g.colors[part] = pick(cat_color_count(part));
        g.fullKeyboard = pick(2) == 1;
        g.perspective = pick(2) == 1;
        g.desk = pick(4) != 0;
        g.pad = pick(4) != 0;
        if (g.bubbleMode != CAT_BUBBLES_OFF) // key names switched off stay off
            g.bubbleMode = pick(2) ? CAT_BUBBLES_FLOAT : CAT_BUBBLES_CLOUDS;
        g.letterSize = 1 + pick(3);
        g.keyIcons = pick(2) == 1;
        ApplyCatSettings();
        cat_shuffle_odd_eyes(g.cat);
        RememberAppearance();
        Render();
    } else if (command == kCmdDesk) {
        g.desk = !g.desk;
        ApplyCatSettings();
        WriteSetting(L"Desk", g.desk ? 1 : 0);
        Render();
    } else if (command == kCmdRestBase + CAT_REST_KEYS || command == kCmdRestBase + CAT_REST_MOUSE) {
        g.rest = static_cast<int>(command - kCmdRestBase);
        ApplyCatSettings();
        WriteSetting(L"Rest", static_cast<DWORD>(g.rest));
        Render();
    } else if (command == kCmdViewAbove || command == kCmdViewPerspective) {
        g.perspective = command == kCmdViewPerspective;
        ApplyCatSettings();
        WriteSetting(L"Perspective", g.perspective ? 1 : 0);
        Render();
    } else if (command == kCmdPad) {
        g.pad = !g.pad;
        ApplyCatSettings();
        WriteSetting(L"Pad", g.pad ? 1 : 0);
        Render();
    } else if (command == kCmdKeyIcons) {
        g.keyIcons = !g.keyIcons;
        ApplyCatSettings();
        WriteSetting(L"KeyIcons", g.keyIcons ? 1 : 0);
    } else if (command >= kCmdLetterBase + 1 && command <= kCmdLetterBase + 4) {
        g.letterSize = static_cast<int>(command - kCmdLetterBase);
        ApplyCatSettings();
        WriteSetting(L"LetterSize", static_cast<DWORD>(g.letterSize));
    } else if (command >= kCmdBubbleBase && command <= kCmdBubbleBase + CAT_BUBBLES_FLOAT) {
        g.bubbleMode = static_cast<int>(command - kCmdBubbleBase);
        ApplyCatSettings();
        WriteSetting(L"BubbleMode", static_cast<DWORD>(g.bubbleMode));
    } else if (command == kCmdStatistics) {
        ShowStatistics(g.instance, g.iconLarge, g.russian);
    } else if (command == kCmdCorner) {
        MoveToCorner();
    } else if (command == kCmdQuit) {
        DestroyWindow(g.hwnd);
    }
}

HMENU AddSubmenu(HMENU menu, const wchar_t *title) {
    HMENU submenu = CreatePopupMenu();
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(submenu), title);
    return submenu;
}

void AddItem(HMENU menu, UINT command, const wchar_t *title, bool checked = false) {
    AppendMenuW(menu, MF_STRING | (checked ? MF_CHECKED : MF_UNCHECKED), command, title);
}

void AddSeparator(HMENU menu) { AppendMenuW(menu, MF_SEPARATOR, 0, nullptr); }

// One item per title with commands firstCommand, firstCommand + 1 and so on, ticked at `chosen`.
void AddChoices(HMENU menu, const wchar_t *const *en, const wchar_t *const *ru, int count, int chosen,
                UINT firstCommand) {
    for (int i = 0; i < count; ++i) AddItem(menu, firstCommand + i, Text(en[i], ru[i]), i == chosen);
}

void AddColors(HMENU menu, int part) {
    const ColorPart &cp = kColorParts[part];
    AddChoices(menu, cp.optionsEn, cp.optionsRu, cp.count, g.colors[part], kCmdColorBase + part * 20);
}

// The menu, grouped by what a setting is about: the cat, its workplace, the
// names of keys, the drawing, the window.
void ShowMenu() {
    if (g.modal) return; // its commands would open a second dialog over the first
    static const wchar_t *const stylesEn[] = {L"Pixel", L"Cartoon", L"Pencil sketch"};
    static const wchar_t *const stylesRu[] = {L"Пиксельный", L"Мультяшный", L"Карандаш"};
    static_assert(sizeof(stylesEn) / sizeof(stylesEn[0]) == CAT_STYLE_COUNT, "a name for every style");
    static const wchar_t *const coatsEn[] = {L"Ginger", L"Grey tabby", L"Black", L"Tuxedo",
                                             L"White", L"Siamese", L"Vantablack", L"Calico", L"Street tabby"};
    static const wchar_t *const coatsRu[] = {L"Рыжий", L"Серый полосатый", L"Чёрный", L"Смокинг",
                                             L"Белый", L"Сиамский", L"Ванта-чёрный", L"Трёхцветный",
                                             L"Дворовый"};
    static_assert(sizeof(coatsEn) / sizeof(coatsEn[0]) == CAT_COAT_COUNT, "a name for every coat");
    static_assert(sizeof(coatsRu) / sizeof(coatsRu[0]) == CAT_COAT_COUNT, "a name for every coat");
    static const wchar_t *const outlinesEn[] = {L"Normal", L"Thin", L"Thick", L"Tinted", L"Sticker", L"None"};
    static const wchar_t *const outlinesRu[] = {L"Обычный", L"Тонкий", L"Толстый", L"В цвет", L"Наклейка",
                                                L"Без контура"};
    static_assert(sizeof(outlinesEn) / sizeof(outlinesEn[0]) == CAT_OUTLINE_COUNT, "a name for every outline");
    static const wchar_t *const bubblesEn[] = {L"Off", L"Clouds", L"Flying letters"};
    static const wchar_t *const bubblesRu[] = {L"Выкл", L"Облачка", L"Взлетающие буквы"};
    static_assert(sizeof(bubblesEn) / sizeof(bubblesEn[0]) == CAT_BUBBLES_FLOAT + 1, "a name for every mode");
    static const wchar_t *const sizesEn[] = {L"Small", L"Medium", L"Large", L"Huge"};
    static const wchar_t *const sizesRu[] = {L"Мелкие", L"Средние", L"Крупные", L"Огромные"};
    static const wchar_t *const figuresEn[] = {L"Classic", L"Kitten", L"Slender",
                                               L"Fluffy", L"Upright"};
    static const wchar_t *const figuresRu[] = {L"Классический", L"Котёнок", L"Изящный",
                                               L"Пушистый", L"Как человек"};
    static_assert(sizeof(figuresEn) / sizeof(figuresEn[0]) == CAT_BODY_COUNT, "a name for every figure");
    const wchar_t *show = Text(L"Show", L"Показывать");

    HMENU menu = CreatePopupMenu();
    AddItem(menu, kCmdStatistics, Text(L"Cat diary\u2026", L"Дневник котика\u2026"));
    AddItem(menu, kCmdSaveCat, Text(L"Save cat…", L"Сохранить котика…"));
    AddItem(menu, kCmdLibrary, Text(L"Saved cats…", L"Библиотека котиков…"));
    AddSeparator(menu);

    HMENU catMenu = AddSubmenu(menu, Text(L"Cat", L"Котик"));
    AddChoices(AddSubmenu(catMenu, Text(L"Figure", L"Фигура")), figuresEn, figuresRu, CAT_BODY_COUNT, g.figure,
               kCmdFigureBase);
    AddChoices(AddSubmenu(catMenu, Text(L"Coat", L"Окрас")), coatsEn, coatsRu, CAT_COAT_COUNT, g.coat, kCmdCoatBase);
    AddColors(AddSubmenu(catMenu, Text(L"Eyes", L"Глаза")), CAT_PART_EYES);
    AddColors(AddSubmenu(catMenu, Text(L"Whiskers", L"Усы")), CAT_PART_WHISKERS);
    AddSeparator(catMenu);
    HMENU restMenu = AddSubmenu(catMenu, Text(L"Paws at rest", L"Лапки в покое"));
    AddItem(restMenu, kCmdRestBase + CAT_REST_KEYS, Text(L"Typing: on D and K", L"Печатает: на D и K"),
            g.rest == CAT_REST_KEYS);
    AddItem(restMenu, kCmdRestBase + CAT_REST_MOUSE,
            g.leftHanded ? Text(L"On the mouse and O", L"На мышке и на O") : Text(L"On the mouse and W", L"На мышке и на W"),
            g.rest == CAT_REST_MOUSE);
    AddItem(catMenu, kCmdLeftHanded, Text(L"Left-handed", L"Левша"), g.leftHanded);
    AddSeparator(catMenu);
    AddItem(catMenu, kCmdRandomCat, Text(L"Random cat", L"Случайный котик"));

    HMENU placeMenu = AddSubmenu(menu, Text(L"Workplace", L"Рабочее место"));
    HMENU viewMenu = AddSubmenu(placeMenu, Text(L"View", L"Вид"));
    AddItem(viewMenu, kCmdViewAbove, Text(L"From above", L"Сверху"), !g.perspective);
    AddItem(viewMenu, kCmdViewPerspective, Text(L"In perspective", L"В перспективе"), g.perspective);
    HMENU deskMenu = AddSubmenu(placeMenu, Text(L"Desk", L"Стол"));
    AddItem(deskMenu, kCmdDesk, show, g.desk);
    AddItem(deskMenu, kCmdDeskLength, Text(L"Length\u2026", L"Длина\u2026"));
    AddSeparator(deskMenu);
    AddColors(deskMenu, CAT_PART_DESK);
    HMENU keyboardMenu = AddSubmenu(placeMenu, Text(L"Keyboard", L"Клавиатура"));
    AddItem(keyboardMenu, kCmdKeyboardSimple, Text(L"Simple", L"Упрощённая"), !g.fullKeyboard);
    AddItem(keyboardMenu, kCmdKeyboardFull, Text(L"Full", L"Полная"), g.fullKeyboard);
    AddSeparator(keyboardMenu);
    AddColors(keyboardMenu, CAT_PART_KEYBOARD);
    AddColors(AddSubmenu(placeMenu, Text(L"Mouse", L"Мышка")), CAT_PART_MOUSE);
    HMENU padMenu = AddSubmenu(placeMenu, Text(L"Mouse pad", L"Коврик"));
    AddItem(padMenu, kCmdPad, show, g.pad);
    AddSeparator(padMenu);
    AddColors(padMenu, CAT_PART_PAD);

    HMENU bubbleMenu = AddSubmenu(menu, Text(L"Key names", L"Названия клавиш"));
    AddChoices(bubbleMenu, bubblesEn, bubblesRu, CAT_BUBBLES_FLOAT + 1, g.bubbleMode, kCmdBubbleBase);
    AddSeparator(bubbleMenu);
    AddChoices(AddSubmenu(bubbleMenu, Text(L"Letter size", L"Размер букв")), sizesEn, sizesRu, 4, g.letterSize - 1,
               kCmdLetterBase + 1);
    AddColors(AddSubmenu(bubbleMenu, Text(L"Letter colour", L"Цвет букв")), CAT_PART_LETTERS);
    AddItem(bubbleMenu, kCmdKeyIcons, Text(L"Icons instead of words", L"Значки вместо слов"), g.keyIcons);

    HMENU styleMenu = AddSubmenu(menu, Text(L"Drawing style", L"Стиль рисунка"));
    AddChoices(styleMenu, stylesEn, stylesRu, CAT_STYLE_COUNT, g.style, kCmdStyleBase);
    AddSeparator(styleMenu);
    AddChoices(AddSubmenu(styleMenu, Text(L"Outline", L"Контур")), outlinesEn, outlinesRu, CAT_OUTLINE_COUNT,
               g.outline, kCmdOutlineBase);

    HMENU windowMenu = AddSubmenu(menu, Text(L"Window", L"Окно"));
    HMENU sizeMenu = AddSubmenu(windowMenu, Text(L"Size", L"Размер"));
    for (int s : kScales) {
        wchar_t label[16];
        swprintf(label, 16, L"%d×", s);
        AddItem(sizeMenu, kCmdScaleBase + s, label, s == g.scale);
    }
    AddItem(windowMenu, kCmdTopmost, Text(L"Always on top", L"Поверх всех окон"), g.topmost);
    AddItem(windowMenu, kCmdCorner, Text(L"Move to corner", L"Вернуть в угол"));

    AddItem(menu, kCmdTuning, Text(L"Fine tuning\u2026", L"Тонкие настройки\u2026"));
    AddSeparator(menu);
    AddItem(menu, kCmdQuit, Text(L"Quit", L"Выйти"));

    POINT pt{};
    GetCursorPos(&pt);
    SetForegroundWindow(g.hwnd); // so the menu closes when clicking elsewhere
    const UINT command = static_cast<UINT>(
        TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY, pt.x, pt.y, 0, g.hwnd, nullptr));
    PostMessageW(g.hwnd, WM_NULL, 0, 0);
    DestroyMenu(menu); // also destroys the submenus
    HandleCommand(command);
}

LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (g.taskbarCreated != 0 && msg == g.taskbarCreated) { // Explorer restarted
        AddTrayIcon();
        return 0;
    }
    switch (msg) {
    case WM_TIMER:
        if (wParam == kTimerId) Tick();
        if (wParam == kStatsTimer) SaveStatistics();
        if (wParam == kHeldTimer) ReleaseLostKeys();
        return 0;
    case WM_ENDSESSION:
        if (wParam) SaveStatistics();
        return 0;
    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE; // never steal focus from the user's app
    case WM_LBUTTONDOWN: { // pressing on the top of the head pets the cat, anywhere else drags it
        POINT cursor{};
        RECT r{};
        GetCursorPos(&cursor);
        GetWindowRect(hwnd, &r);
        const float catX = static_cast<float>(cursor.x - r.left) / g.scale;
        const float catY = static_cast<float>(cursor.y - r.top) / g.scale;
        if (cat_head_hit(g.cat, catX, catY)) {
            g.petting = true;
            cat_pet(g.cat, 1);
            SetCapture(hwnd);
            return 0;
        }
        g.dragOffset = POINT{cursor.x - r.left, cursor.y - r.top};
        g.dragging = true;
        SetCapture(hwnd);
        return 0;
    }
    case WM_MOUSEMOVE:
        if (g.dragging) {
            POINT cursor{};
            GetCursorPos(&cursor);
            SetWindowPos(hwnd, nullptr, cursor.x - g.dragOffset.x, cursor.y - g.dragOffset.y, 0, 0,
                         SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        }
        return 0;
    case WM_LBUTTONUP:
        if (g.petting) {
            g.petting = false;
            cat_pet(g.cat, 0);
            ReleaseCapture();
        }
        if (g.dragging) {
            g.dragging = false;
            ReleaseCapture();
            SavePosition();
        }
        return 0;
    case WM_CAPTURECHANGED:
        if (g.dragging) { // the drag was cut short (Alt+Tab): the cat stays where it is
            g.dragging = false;
            SavePosition();
        }
        if (g.petting) {
            g.petting = false;
            cat_pet(g.cat, 0);
        }
        return 0;
    case WM_RBUTTONUP:
        ShowMenu();
        return 0;
    case kTrayMessage:
        switch (LOWORD(lParam)) {
        case WM_LBUTTONUP:
        case WM_RBUTTONUP:
        case WM_CONTEXTMENU: ShowMenu(); break;
        default: break;
        }
        return 0;
    case WM_DISPLAYCHANGE:
        EnsureOnScreen();
        return 0;
    case WM_DESTROY:
        KillTimer(hwnd, kStatsTimer);
        KillTimer(hwnd, kHeldTimer);
        KillTimer(hwnd, kTimerId);
        RemoveTrayIcon();
        PostQuitMessage(0);
        return 0;
    default:
        break;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

HICON LoadCatIcon(int metricX, int metricY) {
    return static_cast<HICON>(LoadImageW(g.instance, MAKEINTRESOURCEW(IDI_CAT), IMAGE_ICON,
                                         GetSystemMetrics(metricX), GetSystemMetrics(metricY), 0));
}

} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    HANDLE mutex = CreateMutexW(nullptr, TRUE, L"Local\\TheWorkingCat.SingleInstance");
    if (GetLastError() == ERROR_ALREADY_EXISTS) return 0; // one cat is enough

    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    g.instance = instance;
    g.russian = PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_RUSSIAN;
    g.cat = cat_create(GetTickCount() | 1u);
    if (!g.cat) return 1;
    QueryPerformanceFrequency(&g.frequency);
    QueryPerformanceCounter(&g.lastTick);
    g.iconLarge = LoadCatIcon(SM_CXICON, SM_CYICON);
    g.iconSmall = LoadCatIcon(SM_CXSMICON, SM_CYSMICON);

    const int savedScale = static_cast<int>(ReadSetting(L"Scale", 0));
    g.scale = IsValidScale(savedScale) ? savedScale : DefaultScale();
    g.topmost = ReadSetting(L"Topmost", 1) != 0;
    g.leftHanded = ReadSetting(L"LeftHanded", 0) != 0;
    g.fullKeyboard = ReadSetting(L"FullKeyboard", 0) != 0;
    // "BubbleMode" replaced the older on/off "Bubbles" switch.
    g.bubbleMode = static_cast<int>(ReadSetting(L"BubbleMode", ReadSetting(L"Bubbles", 1) ? CAT_BUBBLES_CLOUDS : CAT_BUBBLES_OFF));
    if (g.bubbleMode < CAT_BUBBLES_OFF || g.bubbleMode > CAT_BUBBLES_FLOAT) g.bubbleMode = CAT_BUBBLES_CLOUDS;
    g.keyIcons = ReadSetting(L"KeyIcons", 0) != 0;
    g.desk = ReadSetting(L"Desk", 1) != 0;
    g.pad = ReadSetting(L"Pad", 1) != 0;
    g.perspective = ReadSetting(L"Perspective", 0) != 0;
    g.rest = ReadSetting(L"Rest", CAT_REST_KEYS) == CAT_REST_MOUSE ? CAT_REST_MOUSE : CAT_REST_KEYS;
    g.eyeSize = std::clamp(static_cast<int>(ReadSetting(L"EyeSize", 100)), kEyeSizeMin, kEyeSizeMax);
    g.deskLength = std::clamp(static_cast<int>(ReadSetting(L"DeskLength", 100)), kDeskLengthMin, kDeskLengthMax);
    g.mouseHoldMs = std::clamp(static_cast<int>(ReadSetting(L"MouseHoldMs", 1500)), 100, 60000);
    g.sleepAfterS = std::clamp(static_cast<int>(ReadSetting(L"SleepAfterS", 30)), 0, 3600);
    g.letterSize = static_cast<int>(ReadSetting(L"LetterSize", 2));
    if (g.letterSize < 1 || g.letterSize > 4) g.letterSize = 2;
    // "Style" replaced the older "Cartoon" switch.
    g.style = static_cast<int>(ReadSetting(L"Style", ReadSetting(L"Cartoon", 0) ? CAT_STYLE_CARTOON : CAT_STYLE_PIXEL));
    if (g.style < 0 || g.style >= CAT_STYLE_COUNT) g.style = CAT_STYLE_CARTOON; // was neon
    g.coat = static_cast<int>(ReadSetting(L"Coat", CAT_COAT_GINGER));
    if (g.coat < 0 || g.coat >= CAT_COAT_COUNT) g.coat = CAT_COAT_GINGER;
    // "Body" replaced "Figure", which also had a chubby cat (1).
    const int oldFigure = static_cast<int>(ReadSetting(L"Figure", 0));
    g.figure = static_cast<int>(ReadSetting(L"Body", oldFigure >= 2 && oldFigure <= 5 ? oldFigure - 1
                                                                                     : CAT_BODY_CLASSIC));
    if (g.figure < 0 || g.figure >= CAT_BODY_COUNT) g.figure = CAT_BODY_CLASSIC;
    g.outline = static_cast<int>(ReadSetting(L"Outline", CAT_OUTLINE_NORMAL));
    if (g.outline < 0 || g.outline >= CAT_OUTLINE_COUNT) g.outline = CAT_OUTLINE_NORMAL;
    for (int part = 0; part < CAT_PART_COUNT; ++part) {
        const int choice = static_cast<int>(ReadSetting(ColorSettingName(part), 0));
        g.colors[part] = choice >= 0 && choice < kColorParts[part].count ? choice : 0;
    }
    g.letterRgb = ReadSetting(L"LetterRgb", 0xFF8A3D) & 0xFFFFFF;
    cat_set_pc_labels(g.cat, 1);
    ApplyCatSettings();
    if (g.colors[CAT_PART_EYES] == CAT_EYE_COLORS - 1) {
        CatLook look = cat_capture_look(g.cat);
        look.iris_left = ReadSetting(L"IrisLeft", look.iris_left);
        look.iris_right = ReadSetting(L"IrisRight", look.iris_right);
        cat_apply_look(g.cat, &look);
    }

    const SIZE size = WindowSize();
    POINT pos = CornerPosition();
    if (ReadSetting(L"HasPosition", 0)) {
        const POINT saved{static_cast<LONG>(ReadSetting(L"X", 0)), static_cast<LONG>(ReadSetting(L"Y", 0))};
        const RECT r{saved.x, saved.y, saved.x + size.cx, saved.y + size.cy};
        if (MonitorFromRect(&r, MONITOR_DEFAULTTONULL)) pos = saved;
    }

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = g.iconLarge;
    wc.hIconSm = g.iconSmall;
    wc.lpszClassName = kWindowClass;
    if (!RegisterClassExW(&wc)) return 1;

    const DWORD exStyle = WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | (g.topmost ? WS_EX_TOPMOST : 0);
    g.hwnd = CreateWindowExW(exStyle, kWindowClass, L"The Working Cat", WS_POPUP, pos.x, pos.y, size.cx, size.cy,
                             nullptr, nullptr, instance, nullptr);
    if (!g.hwnd) return 1;
    g.taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");

    Render();
    ShowWindow(g.hwnd, SW_SHOWNOACTIVATE);
    AddTrayIcon();

    StartStatistics(g.cat);
    SetTimer(g.hwnd, kStatsTimer, 5 * 60 * 1000, nullptr);
    g.keyboardHook = SetWindowsHookExW(WH_KEYBOARD_LL, KeyboardHook, instance, 0);
    g.mouseHook = SetWindowsHookExW(WH_MOUSE_LL, MouseHook, instance, 0);
    cat_set_keyboard_blocked(g.cat, g.keyboardHook ? 0 : 1);
    SetTimer(g.hwnd, kTimerId, 16, nullptr);
    SetTimer(g.hwnd, kHeldTimer, 1000, nullptr);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (HandleStatisticsMessage(&msg)) continue;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (g.keyboardHook) UnhookWindowsHookEx(g.keyboardHook);
    if (g.mouseHook) UnhookWindowsHookEx(g.mouseHook);
    SaveStatistics();
    if (g.dib) {
        SelectObject(g.memDC, g.oldBitmap);
        DeleteObject(g.dib);
    }
    if (g.memDC) DeleteDC(g.memDC);
    cat_destroy(g.cat);
    if (mutex) CloseHandle(mutex);
    return 0;
}
