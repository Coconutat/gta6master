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

#if defined(_MSC_VER)

void with_cleanup(void (*fn)(void*), void* argument,
                  void (*cleanup)(void*), void* cleanup_argument) {
    __try {
        fn(argument);
    } __finally {
        cleanup(cleanup_argument);
    }
}

bool run(void (*fn)(void*), void* argument, std::uint32_t* code) noexcept {
    if (!fn) return false;
    __try {
        fn(argument);
        return true;
    } __except (exception_filter(GetExceptionCode(), code)) {
        return false;
    }
}

#else

} // namespace fault_guard

// What MSVC generates for run() above, written out for GCC. The trampoline's unwind data
// names __C_specific_handler with one scope-table entry: the call to fn is the protected
// range, fault_guard_seh_filter decides, and the landing pad returns 0. When the filter
// accepts, __C_specific_handler calls RtlUnwindEx, which unwinds the game's frames (running
// their termination handlers) before resuming at the landing pad with this frame's stack.
//
//   int fault_guard_seh_call(void (*fn)(void*), void* argument, std::uint32_t* code);
//
// Frame: 32 bytes of shadow space for the callee, then the code pointer at +32, where the
// filter finds it through the establisher frame (RSP after the prologue). The nop keeps the
// return address inside the protected range, as MSVC does.
extern "C" int fault_guard_seh_call(void (*fn)(void*), void* argument, std::uint32_t* code);
extern "C" void fault_guard_seh_cleanup_call(void (*fn)(void*), void* argument,
                                            void (*cleanup)(void*), void* cleanup_argument);

asm(R"(
    .text
    .p2align 4
    .globl fault_guard_seh_call
    .def fault_guard_seh_call; .scl 2; .type 32; .endef
    .seh_proc fault_guard_seh_call
fault_guard_seh_call:
    subq $40, %rsp
    .seh_stackalloc 40
    .seh_endprologue
    movq %r8, 32(%rsp)
    movq %rcx, %rax
    movq %rdx, %rcx
.Lfault_guard_try_begin:
    callq *%rax
    nop
.Lfault_guard_try_end:
    movl $1, %eax
    addq $40, %rsp
    ret
.Lfault_guard_landing:
    xorl %eax, %eax
    addq $40, %rsp
    ret
    .seh_handler __C_specific_handler, @except
    .seh_handlerdata
    .long 1
    .rva .Lfault_guard_try_begin, .Lfault_guard_try_end, fault_guard_seh_filter, .Lfault_guard_landing
    .text
    .seh_endproc

    .p2align 4
    .globl fault_guard_seh_cleanup_call
    .def fault_guard_seh_cleanup_call; .scl 2; .type 32; .endef
    .seh_proc fault_guard_seh_cleanup_call
fault_guard_seh_cleanup_call:
    subq $56, %rsp
    .seh_stackalloc 56
    .seh_endprologue
    movq %r8, 32(%rsp)
    movq %r9, 40(%rsp)
    movq %rcx, %rax
    movq %rdx, %rcx
.Lfault_guard_cleanup_begin:
    callq *%rax
    nop
.Lfault_guard_cleanup_end:
    movq 40(%rsp), %rcx
    callq *32(%rsp)
    addq $56, %rsp
    ret
    .seh_handler __C_specific_handler, @unwind
    .seh_handlerdata
    .long 1
    .rva .Lfault_guard_cleanup_begin, .Lfault_guard_cleanup_end, fault_guard_seh_cleanup
    .long 0
    .text
    .seh_endproc
)");

extern "C" [[gnu::used]] void fault_guard_seh_cleanup(unsigned char, void* establisher_frame) {
    auto* frame = static_cast<char*>(establisher_frame);
    auto cleanup = *reinterpret_cast<void (**)(void*)>(frame + 32);
    auto* argument = *reinterpret_cast<void**>(frame + 40);
    cleanup(argument);
}

// Called by __C_specific_handler during the search pass, like an __except filter expression.
extern "C" [[gnu::used]] LONG fault_guard_seh_filter(EXCEPTION_POINTERS* pointers,
                                                     void* establisher_frame) noexcept {
    auto* code = *reinterpret_cast<std::uint32_t**>(static_cast<char*>(establisher_frame) + 32);
    return fault_guard::exception_filter(pointers->ExceptionRecord->ExceptionCode, code);
}

namespace fault_guard {

void with_cleanup(void (*fn)(void*), void* argument,
                  void (*cleanup)(void*), void* cleanup_argument) {
    fault_guard_seh_cleanup_call(fn, argument, cleanup, cleanup_argument);
}

bool run(void (*fn)(void*), void* argument, std::uint32_t* code) noexcept {
    if (!fn) return false;
    return fault_guard_seh_call(fn, argument, code) != 0;
}

#endif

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
