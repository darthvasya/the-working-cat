#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <string>

#include "autostart.h"

namespace {

constexpr wchar_t kRunKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
// Where Task Manager and the Settings app note the programs the user has switched off.
constexpr wchar_t kApprovedKey[] =
    L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run";
constexpr wchar_t kValueName[] = L"TheWorkingCat";

// The quoted path of this very .exe, empty if it is unknown.
std::wstring Command() {
    std::wstring path(MAX_PATH, L'\0');
    for (;;) {
        const DWORD length = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
        if (length == 0) return {};
        if (length < path.size()) {
            path.resize(length);
            return L"\"" + path + L"\"";
        }
        path.resize(path.size() * 2);
    }
}

std::wstring RegisteredCommand() {
    DWORD size = 0;
    if (RegGetValueW(HKEY_CURRENT_USER, kRunKey, kValueName, RRF_RT_REG_SZ, nullptr, nullptr, &size) != ERROR_SUCCESS)
        return {};
    std::wstring text(size / sizeof(wchar_t), L'\0');
    if (RegGetValueW(HKEY_CURRENT_USER, kRunKey, kValueName, RRF_RT_REG_SZ, nullptr, text.data(), &size) !=
        ERROR_SUCCESS)
        return {};
    text.resize(wcslen(text.c_str()));
    return text;
}

bool SwitchedOffInSettings() {
    BYTE state[12] = {};
    DWORD size = sizeof(state);
    // An odd first byte means "off"; no value at all means "on".
    return RegGetValueW(HKEY_CURRENT_USER, kApprovedKey, kValueName, RRF_RT_REG_BINARY, nullptr, state, &size) ==
               ERROR_SUCCESS &&
           (state[0] & 1) != 0;
}

} // namespace

// True only if this copy of the cat really will start: an entry left by a copy
// that has since been moved does not count, and switching it on again repairs it.
bool StartsAtLogin() {
    const std::wstring command = Command();
    return !command.empty() && _wcsicmp(RegisteredCommand().c_str(), command.c_str()) == 0 && !SwitchedOffInSettings();
}

bool SetStartsAtLogin(bool on) {
    if (!on) {
        const LSTATUS status = RegDeleteKeyValueW(HKEY_CURRENT_USER, kRunKey, kValueName);
        return status == ERROR_SUCCESS || status == ERROR_FILE_NOT_FOUND;
    }
    const std::wstring command = Command();
    if (command.empty()) return false;
    if (RegSetKeyValueW(HKEY_CURRENT_USER, kRunKey, kValueName, REG_SZ, command.c_str(),
                        static_cast<DWORD>((command.size() + 1) * sizeof(wchar_t))) != ERROR_SUCCESS)
        return false;
    RegDeleteKeyValueW(HKEY_CURRENT_USER, kApprovedKey, kValueName);
    return StartsAtLogin();
}
