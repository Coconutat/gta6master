#include "fault_guard.hpp"

#include <Windows.h>

namespace fault_guard {
namespace {

int exception_filter(DWORD code, std::uint32_t* result) noexcept {
    if (code != EXCEPTION_ACCESS_VIOLATION && code != EXCEPTION_IN_PAGE_ERROR &&
        code != EXCEPTION_ILLEGAL_INSTRUCTION && code != EXCEPTION_PRIV_INSTRUCTION &&
        code != EXCEPTION_INT_DIVIDE_BY_ZERO) return EXCEPTION_CONTINUE_SEARCH;
    if (result) *result = code;
    return EXCEPTION_EXECUTE_HANDLER;
}

} // namespace

bool run(void (*fn)(void*), void* argument, std::uint32_t* code) noexcept {
    if (!fn) return false;
    __try {
        fn(argument);
        return true;
    } __except (exception_filter(GetExceptionCode(), code)) {
        return false;
    }
}

namespace {
PRUNTIME_FUNCTION g_table = nullptr;
}

bool register_unwind_data(std::uintptr_t image_base) {
    if (g_table || !image_base) return false;
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(image_base);
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(image_base + dos->e_lfanew);
    const auto& entry = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXCEPTION];
    const DWORD count = entry.Size / sizeof(RUNTIME_FUNCTION);
    if (!entry.VirtualAddress || !count) return false;
    auto* table = reinterpret_cast<PRUNTIME_FUNCTION>(image_base + entry.VirtualAddress);
    // Already known to Windows (a runner that registers it, or the real loader): leave it.
    DWORD64 found_base = 0;
    if (RtlLookupFunctionEntry(image_base + table[0].BeginAddress, &found_base, nullptr)) return false;
    if (!RtlAddFunctionTable(table, count, image_base)) return false;
    g_table = table;
    return true;
}

void unregister_unwind_data() {
    if (g_table && RtlDeleteFunctionTable(g_table)) g_table = nullptr;
}

} // namespace fault_guard
