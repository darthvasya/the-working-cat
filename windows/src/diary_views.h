#pragma once
#include "cat_stats.h"
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <string>

namespace diary {
inline bool ru;
inline const wchar_t *Tr(const wchar_t *en, const wchar_t *rus) { return ru ? rus : en; }

inline std::wstring Number(uint64_t value) {
    auto s = std::to_wstring(value);
    for (int i = static_cast<int>(s.size()) - 3; i > 0; i -= 3) s.insert(i, ru ? L" " : L",");
    return s;
}

inline std::wstring TimeLabel(int minute) {
    wchar_t result[16];
    swprintf(result, 16, L"%02d:%02d", minute / 60, minute % 60);
    return result;
}

inline std::wstring DateLabel(int date, bool year = false) {
    wchar_t result[16];
    swprintf(result, 16, year ? L"%02d.%02d.%04d" : L"%02d.%02d", date % 100, date / 100 % 100, date / 10000);
    return result;
}

constexpr COLORREF ink = RGB(55, 42, 57), muted = RGB(108, 94, 103), white = RGB(255, 255, 255);
constexpr COLORREF paper = RGB(249, 246, 242), ginger = RGB(242, 137, 67), teal = RGB(36, 159, 150);
constexpr COLORREF line = RGB(234, 229, 226);

// Draw in a 600 x 600 coordinate space, scaled to the dialog's current DPI.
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
    void Metric(int x, const wchar_t *name, uint64_t value, COLORREF dot) {
        Box(x, 61, 180, 78, white, 12);
        Box(x + 16, 79, 10, 10, dot, 5);
        Label(x + 33, 72, 143, name, 14, muted, FW_SEMIBOLD);
        Label(x + 15, 91, 158, Number(value), 29, ink, FW_BOLD);
    }
    void Row(int x, int y, const wchar_t *name, const std::wstring &value) {
        Label(x, y, 150, name, 14, muted);
        Label(x + 85, y, 155, value, value.size() > 19 ? 12 : 14, ink, FW_SEMIBOLD, DT_RIGHT);
    }
};

struct View {
    const CatStats *stats;
    CatPeriod period;
    CatReport report;
    CatLook look;
    int hover;
    void Speed(Canvas &c) const;
    void Keyboard(Canvas &c) const;
    void Patterns(Canvas &c) const;
    void Awards(Canvas &c, int page) const;
    void Wrapped(Canvas &c) const;
    bool WritePNG(const wchar_t *path) const;
    void Export(HWND owner) const;
};
int KeyHit(int x, int y);
int PatternHit(int x, int y);
} // namespace diary
