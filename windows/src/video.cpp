#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <audiopolicy.h>
#include <mmdeviceapi.h>
#include <powerbase.h>

#include <iterator>
#include <string>

#include "video.h"

namespace {

template <typename T>
class ComPtr {
public:
    ComPtr() = default;
    ~ComPtr() {
        if (pointer_) pointer_->Release();
    }
    ComPtr(const ComPtr &) = delete;
    ComPtr &operator=(const ComPtr &) = delete;
    T *operator->() const { return pointer_; }
    T **out() { return &pointer_; }
    void **outVoid() { return reinterpret_cast<void **>(&pointer_); }

private:
    T *pointer_ = nullptr;
};

// Music alone keeps only the computer awake, not the screen.
bool ScreenIsKeptAwake() {
    ULONG state = 0;
    return CallNtPowerInformation(SystemExecutionState, nullptr, 0, &state, sizeof(state)) == 0 &&
           (state & ES_DISPLAY_REQUIRED) != 0;
}

std::wstring ProgramPath(DWORD process) {
    HANDLE handle = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, process);
    if (!handle) return {};
    wchar_t path[1024];
    DWORD length = static_cast<DWORD>(std::size(path));
    const bool ok = QueryFullProcessImageNameW(handle, 0, path, &length) != 0;
    CloseHandle(handle);
    return ok ? std::wstring(path, length) : std::wstring();
}

// The process whose picture is in the window. Store apps live inside a frame
// that belongs to another process.
DWORD ProcessOf(HWND window) {
    DWORD process = 0;
    GetWindowThreadProcessId(window, &process);
    if (HWND content = FindWindowExW(window, nullptr, L"Windows.UI.Core.CoreWindow", nullptr))
        GetWindowThreadProcessId(content, &process);
    return process;
}

// Browsers play sound in a helper process, so programs are compared, not processes.
bool PlaysSound(const std::wstring &program) {
    ComPtr<IMMDeviceEnumerator> enumerator;
    ComPtr<IMMDeviceCollection> devices;
    UINT deviceCount = 0;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator),
                                enumerator.outVoid())) ||
        FAILED(enumerator->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, devices.out())) ||
        FAILED(devices->GetCount(&deviceCount)))
        return false;
    for (UINT d = 0; d < deviceCount; ++d) {
        ComPtr<IMMDevice> device;
        ComPtr<IAudioSessionManager2> manager;
        ComPtr<IAudioSessionEnumerator> sessions;
        int sessionCount = 0;
        if (FAILED(devices->Item(d, device.out())) ||
            FAILED(device->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, nullptr, manager.outVoid())) ||
            FAILED(manager->GetSessionEnumerator(sessions.out())) || FAILED(sessions->GetCount(&sessionCount)))
            continue;
        for (int s = 0; s < sessionCount; ++s) {
            ComPtr<IAudioSessionControl> session;
            ComPtr<IAudioSessionControl2> details;
            AudioSessionState state = AudioSessionStateInactive;
            DWORD process = 0;
            if (FAILED(sessions->GetSession(s, session.out())) || FAILED(session->GetState(&state)) ||
                state != AudioSessionStateActive ||
                FAILED(session->QueryInterface(__uuidof(IAudioSessionControl2), details.outVoid())) ||
                FAILED(details->GetProcessId(&process)) || process == 0)
                continue;
            if (_wcsicmp(ProgramPath(process).c_str(), program.c_str()) == 0) return true;
        }
    }
    return false;
}

// A window without a title bar over the whole monitor; the desktop itself is not one.
bool FillsScreen(HWND window) {
    wchar_t name[32] = {};
    GetClassNameW(window, name, static_cast<int>(std::size(name)));
    if (wcscmp(name, L"Progman") == 0 || wcscmp(name, L"WorkerW") == 0) return false;
    if ((GetWindowLongPtrW(window, GWL_STYLE) & WS_CAPTION) == WS_CAPTION) return false;
    MONITORINFO monitor{};
    monitor.cbSize = sizeof(monitor);
    RECT r{};
    if (!GetWindowRect(window, &r) ||
        !GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &monitor))
        return false;
    const RECT &m = monitor.rcMonitor;
    return r.left <= m.left && r.top <= m.top && r.right >= m.right && r.bottom >= m.bottom;
}

} // namespace

bool IsWatchingVideo() {
    if (!ScreenIsKeptAwake()) return false;
    const HWND window = GetForegroundWindow();
    if (!window) return false;
    if (FillsScreen(window)) return true;
    const std::wstring program = ProgramPath(ProcessOf(window));
    return !program.empty() && PlaysSound(program);
}
