#include "fault_guard.hpp"

#include <Windows.h>

namespace fault_guard {
namespace {

thread_local CONTEXT* t_resume = nullptr;
thread_local volatile DWORD t_fault_code = 0;
PVOID g_handler = nullptr;

LONG CALLBACK on_fault(EXCEPTION_POINTERS* info) {
    CONTEXT* resume = t_resume;
    if (!resume) return EXCEPTION_CONTINUE_SEARCH;
    const DWORD code = info->ExceptionRecord->ExceptionCode;
    if (code != EXCEPTION_ACCESS_VIOLATION && code != EXCEPTION_IN_PAGE_ERROR &&
        code != EXCEPTION_ILLEGAL_INSTRUCTION && code != EXCEPTION_PRIV_INSTRUCTION &&
        code != EXCEPTION_INT_DIVIDE_BY_ZERO) return EXCEPTION_CONTINUE_SEARCH;
    t_resume = nullptr;
    t_fault_code = code;
    // Resume right after RtlCaptureContext in run(); the faulting frames are abandoned.
    // ponytail: a lock the game took before faulting stays taken; skipping the call is still
    // far better than the certain crash.
    *info->ContextRecord = *resume;
    return EXCEPTION_CONTINUE_EXECUTION;
}

} // namespace

bool install() {
    if (!g_handler) g_handler = AddVectoredExceptionHandler(1, on_fault);
    return g_handler != nullptr;
}

void remove() {
    if (g_handler && RemoveVectoredExceptionHandler(g_handler)) g_handler = nullptr;
}

bool installed() noexcept {
    return g_handler != nullptr;
}

// noinline: the captured context must belong to this frame, alive for the whole call.
__declspec(noinline) bool run(void (*fn)(void*), void* argument, std::uint32_t* code) noexcept {
    if (!g_handler) {
        fn(argument);
        return true;
    }
    CONTEXT resume{};
    t_fault_code = 0;
    RtlCaptureContext(&resume);
    if (t_fault_code != 0) {
        if (code) *code = t_fault_code;
        t_fault_code = 0;
        return false;
    }
    t_resume = &resume;
    fn(argument);
    t_resume = nullptr;
    return true;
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
