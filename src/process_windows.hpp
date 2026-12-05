#pragma once

#include <windows.h>
#include <filesystem>
#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

namespace process_windows {

struct Target {
    DWORD pid{};
    HWND window{};
    std::wstring path;
    std::wstring process_name;
    std::wstring title;
    LONG64 area{};
};

inline bool has_americas_title(const std::wstring& title) noexcept {
    constexpr std::wstring_view preferred = L"Americas";
    if (title.size() < preferred.size()) return false;
    for (std::size_t offset = 0; offset <= title.size() - preferred.size(); ++offset) {
        if (CompareStringOrdinal(title.data() + offset, static_cast<int>(preferred.size()),
                preferred.data(), static_cast<int>(preferred.size()), TRUE) == CSTR_EQUAL) return true;
    }
    return false;
}

inline std::wstring process_path(HANDLE process) {
    std::wstring path(32768, L'\0');
    DWORD size = static_cast<DWORD>(path.size());
    if (!QueryFullProcessImageNameW(process, 0, path.data(), &size)) return {};
    path.resize(size);
    return path;
}

inline BOOL CALLBACK collect_window(HWND window, LPARAM param) {
    if (!IsWindowVisible(window) || !GetWindowTextLengthW(window) ||
        GetWindow(window, GW_OWNER)) return TRUE;

    DWORD pid{};
    GetWindowThreadProcessId(window, &pid);
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!process) return TRUE;
    const auto path = process_path(process);
    USHORT process_machine{}, native_machine{};
    const bool supported_architecture = IsWow64Process2(process, &process_machine, &native_machine) &&
        process_machine == IMAGE_FILE_MACHINE_UNKNOWN && native_machine == IMAGE_FILE_MACHINE_AMD64;
    CloseHandle(process);
    if (path.empty() || !supported_architecture) return TRUE;

    wchar_t title[512]{};
    GetWindowTextW(window, title, 512);
    RECT bounds{};
    if (!GetClientRect(window, &bounds) || bounds.right <= 0 || bounds.bottom <= 0) return TRUE;
    const auto area = static_cast<LONG64>(bounds.right) * bounds.bottom;
    const auto process_name = std::filesystem::path(path).filename().wstring();
    auto& targets = *reinterpret_cast<std::vector<Target>*>(param);
    for (auto& existing : targets) {
        if (existing.pid != pid) continue;
        const bool preferred = has_americas_title(title);
        const bool existing_preferred = has_americas_title(existing.title);
        if ((preferred && !existing_preferred) ||
            (preferred == existing_preferred && existing.area < area))
            existing = Target{pid, window, path, process_name, title, area};
        return TRUE;
    }
    targets.push_back(Target{pid, window, path, process_name, title, area});
    return TRUE;
}

inline std::vector<Target> find_targets() {
    std::vector<Target> targets;
    EnumWindows(collect_window, reinterpret_cast<LPARAM>(&targets));
    std::stable_sort(targets.begin(), targets.end(), [](const Target& left, const Target& right) {
        const bool left_preferred = has_americas_title(left.title);
        const bool right_preferred = has_americas_title(right.title);
        if (left_preferred != right_preferred) return left_preferred;
        if (left.area != right.area) return left.area > right.area;
        return left.pid < right.pid;
    });
    return targets;
}

} // namespace process_windows
