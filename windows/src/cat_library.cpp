#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include "cat_library.h"
#include "resource.h"

#include <algorithm>
#include <cwctype>
#include <string>
#include <vector>

namespace {
constexpr wchar_t kPath[] = L"Software\\TheWorkingCat";
constexpr wchar_t kLibrary[] = L"SavedCatsV2"; // V1: trial builds with other figures and styles
constexpr int kMaxName = 48;
struct SavedCat {
    wchar_t name[kMaxName + 2];
    CatLook look;
};
using Cats = std::vector<SavedCat>;

bool ReadCats(Cats &cats) {
    DWORD size = 0;
    LSTATUS result = RegGetValueW(HKEY_CURRENT_USER, kPath, kLibrary, RRF_RT_REG_BINARY, nullptr, nullptr, &size);
    if (result == ERROR_FILE_NOT_FOUND || result == ERROR_PATH_NOT_FOUND) return true;
    if (result != ERROR_SUCCESS || size % sizeof(SavedCat) || size > 16 * 1024 * 1024) return false;
    cats.resize(size / sizeof(SavedCat));
    if (size && RegGetValueW(HKEY_CURRENT_USER, kPath, kLibrary, RRF_RT_REG_BINARY, nullptr,
                            cats.data(), &size) != ERROR_SUCCESS) return false;
    for (const auto &cat : cats) {
        if (!cat.name[0] || cat.name[kMaxName] || !cat_look_valid(&cat.look)) return false;
    }
    return true;
}

bool WriteCats(const Cats &cats) {
    size_t bytes = cats.size() * sizeof(SavedCat);
    return bytes <= 16 * 1024 * 1024 && RegSetKeyValueW(HKEY_CURRENT_USER, kPath, kLibrary, REG_BINARY,
                                                        cats.data(), static_cast<DWORD>(bytes)) == ERROR_SUCCESS;
}

struct Library {
    bool ru;
    CatLook *current;
    Cats cats;
    int selected = 0;
    int editing = -1; // -1 saves the current cat, otherwise rename this entry

    const wchar_t *Tr(const wchar_t *en, const wchar_t *rus) const { return ru ? rus : en; }

    int Find(const std::wstring &name) const {
        for (int i = 0; i < static_cast<int>(cats.size()); ++i)
            if (CompareStringOrdinal(cats[i].name, -1, name.c_str(), -1, TRUE) == CSTR_EQUAL) return i;
        return -1;
    }

    bool Commit(HWND owner, Cats next, int index) {
        if (!WriteCats(next)) {
            MessageBoxW(owner, Tr(L"Could not save your cats.", L"Не удалось сохранить библиотеку."),
                        L"The Working Cat", MB_ICONERROR);
            return false;
        }
        cats.swap(next);
        selected = index;
        return true;
    }

    void Reload(HWND dialog) const {
        HWND list = GetDlgItem(dialog, IDC_CAT_LIST);
        SendMessageW(list, LB_RESETCONTENT, 0, 0);
        for (const auto &cat : cats) SendMessageW(list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(cat.name));
        if (!cats.empty()) SendMessageW(list, LB_SETCURSEL, selected, 0);
        for (int id : {IDOK, IDC_RENAME_CAT, IDC_DELETE_CAT}) EnableWindow(GetDlgItem(dialog, id), !cats.empty());
        InvalidateRect(GetDlgItem(dialog, IDC_PORTRAIT), nullptr, TRUE);
        SetFocus(cats.empty() ? GetDlgItem(dialog, IDC_SAVE_CAT) : list);
    }
};

// Render an idle copy. Browsing never changes the live cat or captures a key bubble.
void DrawCat(HDC dc, RECT box, const CatLook &look, COLORREF background, int scale) {
    CatState *cat = cat_create(1);
    if (!cat) return;
    cat_apply_look(cat, &look);
    const int w = cat_picture_width(cat) * scale, h = CAT_HEIGHT * scale;
    std::vector<uint8_t> pixels(static_cast<size_t>(w) * h * 4);
    cat_render_scaled(cat, pixels.data(), scale);
    cat_destroy(cat);
    int top = h, bottom = 0;
    for (int i = 0; i < w * h; ++i) {
        auto p = pixels.data() + 4 * i;
        int a = p[3];
        if (a) {
            top = std::min(top, i / w);
            bottom = std::max(bottom, i / w + 1);
        }
        auto mix = [a](int value, int bg) { return static_cast<BYTE>((value * a + bg * (255 - a)) / 255); };
        std::swap(p[0], p[2]);
        p[0] = mix(p[0], GetBValue(background));
        p[1] = mix(p[1], GetGValue(background));
        p[2] = mix(p[2], GetRValue(background));
    }
    if (bottom <= top) return;
    const int height = bottom - top;
    double fit = std::min(double(box.right - box.left) / w, double(box.bottom - box.top) / height);
    int dw = static_cast<int>(w * fit), dh = static_cast<int>(height * fit);
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = w;
    info.bmiHeader.biHeight = -height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    int saved = SaveDC(dc);
    SetStretchBltMode(dc, HALFTONE);
    SetBrushOrgEx(dc, 0, 0, nullptr);
    StretchDIBits(dc, (box.left + box.right - dw) / 2, (box.top + box.bottom - dh) / 2, dw, dh,
                  0, 0, w, height, pixels.data() + top * w * 4, &info, DIB_RGB_COLORS, SRCCOPY);
    RestoreDC(dc, saved);
}

void DrawItem(const Library &lib, const DRAWITEMSTRUCT &item) {
    const bool portrait = item.CtlID == IDC_PORTRAIT;
    const bool selected = !portrait && (item.itemState & ODS_SELECTED);
    const COLORREF bg = portrait ? RGB(250, 246, 239) : selected ? RGB(255, 223, 186) : RGB(255, 255, 255);
    HDC dc = item.hDC;
    RECT rect = item.rcItem;
    int saved = SaveDC(dc);
    SetDCBrushColor(dc, bg);
    FillRect(dc, &rect, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(54, 41, 54));
    const auto index = portrait ? static_cast<UINT>(lib.selected) : item.itemID;
    if (index < lib.cats.size()) {
        auto &cat = lib.cats[index];
        const int h = rect.bottom - rect.top;
        int inset = portrait ? h / 14 : h / 9;
        RECT picture = rect;
        InflateRect(&picture, -inset, -inset);
        if (portrait) {
            picture.bottom -= h / 7;
            rect.top = picture.bottom;
            InflateRect(&rect, -inset, 0);
        } else {
            picture.right = picture.left + h;
            rect.left = picture.right + inset;
            rect.right -= inset;
        }
        DrawCat(dc, picture, cat.look, bg, portrait ? 4 : 1);
        DrawTextW(dc, cat.name, -1, &rect, DT_NOPREFIX | DT_END_ELLIPSIS | DT_SINGLELINE | DT_VCENTER |
                  (portrait ? DT_CENTER : DT_LEFT));
    } else if (portrait) {
        DrawTextW(dc, lib.Tr(L"Save your first cat", L"Сохраните первого котика"), -1, &rect,
                  DT_CENTER | DT_SINGLELINE | DT_VCENTER);
    }
    if (!portrait && (item.itemState & ODS_FOCUS)) DrawFocusRect(dc, &item.rcItem);
    RestoreDC(dc, saved);
}

std::wstring Name(HWND dialog) {
    wchar_t buffer[kMaxName + 1]{};
    GetDlgItemTextW(dialog, IDC_CAT_NAME, buffer, kMaxName + 1);
    std::wstring name(buffer);
    while (!name.empty() && std::iswspace(name.back())) name.pop_back();
    auto first = std::find_if_not(name.begin(), name.end(), [](wchar_t c) { return std::iswspace(c); });
    name.erase(name.begin(), first);
    return name;
}

INT_PTR CALLBACK NameDialog(HWND dialog, UINT msg, WPARAM wparam, LPARAM lparam) {
    if (msg == WM_INITDIALOG) SetWindowLongPtrW(dialog, DWLP_USER, lparam);
    auto *lib = reinterpret_cast<Library *>(GetWindowLongPtrW(dialog, DWLP_USER));
    if (!lib) return FALSE;
    const bool rename = lib->editing >= 0;
    if (msg == WM_INITDIALOG) {
        SetWindowTextW(dialog, rename ? lib->Tr(L"Rename cat", L"Переименовать котика")
                                      : lib->Tr(L"Save cat", L"Сохранить котика"));
        SetDlgItemTextW(dialog, IDC_NAME_LABEL, lib->Tr(L"Cat name", L"Имя котика"));
        SetDlgItemTextW(dialog, IDOK, lib->Tr(L"Save", L"Сохранить"));
        SetDlgItemTextW(dialog, IDCANCEL, lib->Tr(L"Cancel", L"Отмена"));
        SendDlgItemMessageW(dialog, IDC_CAT_NAME, EM_SETLIMITTEXT, kMaxName, 0);
        if (rename) SetDlgItemTextW(dialog, IDC_CAT_NAME, lib->cats[lib->editing].name);
        else {
            std::wstring name;
            int n = 0;
            do { name = lib->Tr(L"Cat ", L"Котик ") + std::to_wstring(++n); } while (lib->Find(name) >= 0);
            SetDlgItemTextW(dialog, IDC_CAT_NAME, name.c_str());
        }
        SendDlgItemMessageW(dialog, IDC_CAT_NAME, EM_SETSEL, 0, -1);
        return TRUE;
    }
    if (msg != WM_COMMAND) return FALSE;
    if (LOWORD(wparam) == IDCANCEL) EndDialog(dialog, IDCANCEL);
    else if (LOWORD(wparam) == IDC_CAT_NAME && HIWORD(wparam) == EN_CHANGE)
        EnableWindow(GetDlgItem(dialog, IDOK), !Name(dialog).empty());
    else if (LOWORD(wparam) == IDOK) {
        auto name = Name(dialog);
        if (name.empty()) return TRUE;
        int match = lib->Find(name);
        if (match >= 0 && match != lib->editing) {
            if (rename) {
                MessageBoxW(dialog, lib->Tr(L"That name is already in use.", L"Это имя уже занято."),
                            L"The Working Cat", MB_ICONINFORMATION);
                return TRUE;
            }
            if (MessageBoxW(dialog, lib->Tr(L"Replace the saved cat with this name?", L"Заменить котика с этим именем?"),
                            name.c_str(), MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES) return TRUE;
        }
        int index = rename ? lib->editing : std::max(0, match);
        Cats next = lib->cats;
        if (!rename && match < 0) next.insert(next.begin(), SavedCat{});
        auto &entry = next[index];
        if (!rename) entry.look = *lib->current;
        std::fill(std::begin(entry.name), std::end(entry.name), L'\0');
        std::copy(name.begin(), name.end(), entry.name);
        if (lib->Commit(dialog, std::move(next), index)) EndDialog(dialog, IDOK);
    } else return FALSE;
    return TRUE;
}

bool EditName(HWND owner, Library *lib, int editing) {
    lib->editing = editing;
    return DialogBoxParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_SAVE_CAT), owner,
                           NameDialog, reinterpret_cast<LPARAM>(lib)) == IDOK;
}

INT_PTR CALLBACK LibraryDialog(HWND dialog, UINT msg, WPARAM wparam, LPARAM lparam) {
    if (msg == WM_INITDIALOG) SetWindowLongPtrW(dialog, DWLP_USER, lparam);
    auto *lib = reinterpret_cast<Library *>(GetWindowLongPtrW(dialog, DWLP_USER));
    if (!lib) return FALSE;
    switch (msg) {
    case WM_INITDIALOG: {
        SetWindowTextW(dialog, lib->Tr(L"Saved cats", L"Библиотека котиков"));
        SetDlgItemTextW(dialog, IDC_SAVE_CAT, lib->Tr(L"Save current…", L"Сохранить котика…"));
        SetDlgItemTextW(dialog, IDC_RENAME_CAT, lib->Tr(L"Rename…", L"Переименовать…"));
        SetDlgItemTextW(dialog, IDC_DELETE_CAT, lib->Tr(L"Delete…", L"Удалить…"));
        SetDlgItemTextW(dialog, IDOK, lib->Tr(L"Apply", L"Применить"));
        SetDlgItemTextW(dialog, IDCANCEL, lib->Tr(L"Close", L"Закрыть"));
        RECT row{0, 0, 0, 32};
        MapDialogRect(dialog, &row);
        SendDlgItemMessageW(dialog, IDC_CAT_LIST, LB_SETITEMHEIGHT, 0, row.bottom);
        lib->Reload(dialog);
        return FALSE;
    }
    case WM_DRAWITEM:
        DrawItem(*lib, *reinterpret_cast<DRAWITEMSTRUCT *>(lparam));
        return TRUE;
    case WM_COMMAND:
        switch (LOWORD(wparam)) {
        case IDCANCEL: EndDialog(dialog, IDCANCEL); break;
        case IDC_SAVE_CAT:
        case IDC_RENAME_CAT:
            if (EditName(dialog, lib, LOWORD(wparam) == IDC_SAVE_CAT ? -1 : lib->selected)) lib->Reload(dialog);
            break;
        case IDC_DELETE_CAT:
            if (!lib->cats.empty() &&
                MessageBoxW(dialog, lib->Tr(L"Delete this saved cat?", L"Удалить этого котика из библиотеки?"),
                            lib->cats[lib->selected].name, MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) == IDYES) {
                Cats next = lib->cats;
                next.erase(next.begin() + lib->selected);
                int index = std::max(0, std::min(lib->selected, static_cast<int>(next.size()) - 1));
                if (lib->Commit(dialog, std::move(next), index)) lib->Reload(dialog);
            }
            break;
        case IDC_CAT_LIST:
            if (HIWORD(wparam) == LBN_SELCHANGE) {
                int index = static_cast<int>(SendDlgItemMessageW(dialog, IDC_CAT_LIST, LB_GETCURSEL, 0, 0));
                if (index >= 0) lib->selected = index;
                InvalidateRect(GetDlgItem(dialog, IDC_PORTRAIT), nullptr, FALSE);
            }
            if (HIWORD(wparam) != LBN_DBLCLK) break;
            [[fallthrough]];
        case IDOK:
            if (!lib->cats.empty()) {
                *lib->current = lib->cats[lib->selected].look;
                EndDialog(dialog, IDOK);
            }
            break;
        default: return FALSE;
        }
        return TRUE;
    }
    return FALSE;
}
} // namespace

bool ShowCatLibrary(HWND owner, bool russian, bool saveOnly, CatLook *look) {
    Library lib{russian, look, {}};
    if (!ReadCats(lib.cats)) {
        MessageBoxW(owner, lib.Tr(L"Cannot read the saved cats.", L"Не удалось прочитать библиотеку котиков."),
                    L"The Working Cat", MB_ICONERROR);
        return false;
    }
    if (saveOnly) {
        EditName(owner, &lib, -1);
        return false;
    }
    return DialogBoxParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_LIBRARY), owner,
                           LibraryDialog, reinterpret_cast<LPARAM>(&lib)) == IDOK;
}
