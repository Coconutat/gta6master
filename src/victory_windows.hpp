#pragma once

#include <windows.h>
#include <filesystem>
#include <string>
#include <vector>

namespace victory_windows {

struct Target {
    DWORD pid{};
    HWND window{};
    std::wstring path;
    std::wstring title;
    LONG64 area{};
};

inline std::wstring process_path(HANDLE process) {
    std::wstring path(32768, L'\0');
    DWORD size = static_cast<DWORD>(path.size());
    if (!QueryFullProcessImageNameW(process, 0, path.data(), &size)) return {};
    path.resize(size);
    return path;
}

inline bool expected_runner(const std::wstring& path) {
    auto name = std::filesystem::path(path).filename().wstring();
    for (auto& c : name) {
        if (c >= L'A' && c <= L'Z') c += L'a' - L'A';
    }
    return name.starts_with(L"victory") && name.ends_with(L".exe");
}

inline BOOL CALLBACK collect_window(HWND window, LPARAM param) {
    if (!IsWindowVisible(window) || !GetWindowTextLengthW(window) ||
        GetWindow(window, GW_OWNER)) return TRUE;

    DWORD pid{};
    GetWindowThreadProcessId(window, &pid);
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!process) return TRUE;
    const auto path = process_path(process);
    CloseHandle(process);
    if (!expected_runner(path)) return TRUE;

    wchar_t title[512]{};
    GetWindowTextW(window, title, 512);
    RECT bounds{};
    if (!GetClientRect(window, &bounds) || bounds.right <= 0 || bounds.bottom <= 0) return TRUE;
    const auto area = static_cast<LONG64>(bounds.right) * bounds.bottom;
    auto& targets = *reinterpret_cast<std::vector<Target>*>(param);
    for (auto& existing : targets) {
        if (existing.pid != pid) continue;
        if (existing.area < area) existing = Target{pid, window, path, title, area};
        return TRUE;
    }
    targets.push_back(Target{pid, window, path, title, area});
    return TRUE;
}

inline std::vector<Target> find_targets() {
    std::vector<Target> targets;
    EnumWindows(collect_window, reinterpret_cast<LPARAM>(&targets));
    return targets;
}

} // namespace victory_windows
