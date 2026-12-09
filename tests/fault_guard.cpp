// Checks that a hardware fault in a function with registered unwind data is caught only after
// normal Windows unwinding has run the faulting caller's SEH cleanup.
#include "fault_guard.hpp"

#include <Windows.h>

#include <cstdint>
#include <cstring>

namespace {
// A non-leaf function, like the game's: push rbx; sub rsp, 20h; mov rax, [rcx]; add rsp, 20h;
// pop rbx; ret. Without unwind data Windows takes it for a leaf and cannot unwind past it.
constexpr std::uint8_t kReadThroughArgument[] = {
    0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x01, 0x48, 0x83, 0xC4, 0x20, 0x5B, 0xC3};
using ReadFn = std::uint64_t (*)(const void*);
ReadFn g_read = nullptr;
std::uint64_t g_value = 0x1122334455667788ULL;
std::uint64_t g_result = 0;

void read_good(void*) { g_result = g_read(&g_value); }
volatile LONG g_cleanup_count = 0;
constexpr DWORD kForwardedException = 0xE0424242;
int g_temporary_value = 7;

} // namespace

// Referenced only from the assembly below in GCC builds; keep the compiler from dropping them.
#if defined(_MSC_VER)
#define ASM_REFERENCED
#else
#define ASM_REFERENCED [[gnu::used]]
#endif

// The faulting read and the cleanup stand in for game code: an MSVC-compiled frame with a
// __finally that Windows must run while unwinding past it.
extern "C" ASM_REFERENCED void fault_guard_test_read_bad(void*) {
    g_result = g_read(reinterpret_cast<const void*>(~std::uintptr_t{0}));
}
extern "C" ASM_REFERENCED void fault_guard_test_cleanup(unsigned char, void*) {
    InterlockedIncrement(&g_cleanup_count);
}

extern "C" ASM_REFERENCED void fault_guard_test_forwarded_exception() {
    fault_guard::guarded_with_cleanup([] {
        g_temporary_value = 99;
        RaiseException(kForwardedException, 0, 0, nullptr);
    }, [] { g_temporary_value = 7; });
}

#if defined(_MSC_VER)
int catches_forwarded_exception() {
    __try {
        fault_guard_test_forwarded_exception();
        return 0;
    } __except (GetExceptionCode() == kForwardedException ?
            EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH) {
        return 1;
    }
}

extern "C" void read_bad_with_cleanup(void* argument) {
    __try {
        fault_guard_test_read_bad(argument);
    } __finally {
        fault_guard_test_cleanup(0, nullptr);
    }
}
#else
// GCC cannot write __finally, so this is the frame MSVC would emit for the function above:
// a scope-table entry with no jump target is a termination handler, run by RtlUnwindEx.
// @unwind sets UNW_FLAG_UHANDLER, without which Windows skips the frame while unwinding.
extern "C" void read_bad_with_cleanup(void* argument);
extern "C" int catches_forwarded_exception();
extern "C" ASM_REFERENCED LONG fault_guard_test_forward_filter(EXCEPTION_POINTERS* pointers, void*) {
    return pointers->ExceptionRecord->ExceptionCode == kForwardedException ?
        EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH;
}
asm(R"(
    .text
    .p2align 4
    .globl read_bad_with_cleanup
    .def read_bad_with_cleanup; .scl 2; .type 32; .endef
    .seh_proc read_bad_with_cleanup
read_bad_with_cleanup:
    subq $40, %rsp
    .seh_stackalloc 40
    .seh_endprologue
.Lcleanup_try_begin:
    callq fault_guard_test_read_bad
    nop
.Lcleanup_try_end:
    xorl %ecx, %ecx
    xorl %edx, %edx
    callq fault_guard_test_cleanup
    addq $40, %rsp
    ret
    .seh_handler __C_specific_handler, @except, @unwind
    .seh_handlerdata
    .long 1
    .rva .Lcleanup_try_begin, .Lcleanup_try_end, fault_guard_test_cleanup
    .long 0
    .text
    .seh_endproc

    .p2align 4
    .globl catches_forwarded_exception
    .def catches_forwarded_exception; .scl 2; .type 32; .endef
    .seh_proc catches_forwarded_exception
catches_forwarded_exception:
    subq $40, %rsp
    .seh_stackalloc 40
    .seh_endprologue
.Lforward_try_begin:
    callq fault_guard_test_forwarded_exception
    nop
.Lforward_try_end:
    xorl %eax, %eax
    addq $40, %rsp
    ret
.Lforward_landing:
    movl $1, %eax
    addq $40, %rsp
    ret
    .seh_handler __C_specific_handler, @except
    .seh_handlerdata
    .long 1
    .rva .Lforward_try_begin, .Lforward_try_end, fault_guard_test_forward_filter, .Lforward_landing
    .text
    .seh_endproc
)");
#endif

namespace {

// A minimal mapped "image": headers, the stub at 0x1000, its .pdata at 0x2000 and its unwind
// info at 0x2010 (prolog: push rbx at 0, sub rsp 20h at 1, 5 bytes long).
std::uintptr_t build_image() {
    auto* image = static_cast<std::uint8_t*>(
        VirtualAlloc(nullptr, 0x3000, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
    if (!image) return 0;
    auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(image);
    dos->e_magic = IMAGE_DOS_SIGNATURE;
    dos->e_lfanew = 0x40;
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS64*>(image + 0x40);
    nt->Signature = IMAGE_NT_SIGNATURE;
    nt->OptionalHeader.Magic = IMAGE_NT_OPTIONAL_HDR64_MAGIC;
    nt->OptionalHeader.NumberOfRvaAndSizes = IMAGE_NUMBEROF_DIRECTORY_ENTRIES;
    nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXCEPTION] = {0x2000, sizeof(RUNTIME_FUNCTION)};
    std::memcpy(image + 0x1000, kReadThroughArgument, sizeof(kReadThroughArgument));
    auto* function = reinterpret_cast<RUNTIME_FUNCTION*>(image + 0x2000);
    function->BeginAddress = 0x1000;
    function->EndAddress = 0x1000 + sizeof(kReadThroughArgument);
    function->UnwindData = 0x2010;
    // version 1, no flags; prolog 5; 2 codes; then UWOP_ALLOC_SMALL 20h at 5, UWOP_PUSH_NONVOL rbx at 1.
    const std::uint8_t unwind[] = {0x01, 0x05, 0x02, 0x00, 0x05, 0x32, 0x01, 0x30};
    std::memcpy(image + 0x2010, unwind, sizeof(unwind));
    FlushInstructionCache(GetCurrentProcess(), image, 0x3000);
    return reinterpret_cast<std::uintptr_t>(image);
}
} // namespace

int main() {
    // A minimal mapped image provides the unwind data Windows needs to cross the faulting stub.
    const auto image = build_image();
    if (!image) return 1;
    if (!fault_guard::register_unwind_data(image)) return 2;
    if (fault_guard::register_unwind_data(image)) return 3;  // only once
    g_read = reinterpret_cast<ReadFn>(image + 0x1000);
    std::uint32_t code = 0;
    if (fault_guard::run(fault_guard_test_read_bad, nullptr, &code)) return 4;
    if (!fault_guard::run(read_good, nullptr, &code) || g_result != g_value) return 5;
    for (int i = 0; i < 3; ++i) {
        code = 0;
        g_result = 0;
        if (fault_guard::run(read_bad_with_cleanup, nullptr, &code)) return 6;
        if (code != EXCEPTION_ACCESS_VIOLATION) return 7;
        if (g_cleanup_count != i + 1) return 8;
    }
    // A normal call still succeeds after repeated unwound faults.
    if (!fault_guard::run(read_good, nullptr, &code) || g_result != g_value) return 9;

    // guarded() passes results through captures and reports faults the same way.
    std::uint64_t local = 0;
    if (!fault_guard::guarded([&] { local = g_read(&g_value); }) || local != g_value) return 10;
    code = 0;
    if (fault_guard::guarded([&] { local = g_read(reinterpret_cast<const void*>(~std::uintptr_t{0})); },
            &code) || code != EXCEPTION_ACCESS_VIOLATION) return 11;

    int cleanup_calls = 0;
    auto cleanup = [&] { g_temporary_value = 7; ++cleanup_calls; };
    if (!fault_guard::guarded_with_cleanup([&] { g_temporary_value = 99; }, cleanup) ||
        g_temporary_value != 7 || cleanup_calls != 1) return 12;
    if (fault_guard::guarded_with_cleanup([&] {
            g_temporary_value = 99;
            fault_guard_test_read_bad(nullptr);
        }, cleanup) || g_temporary_value != 7 || cleanup_calls != 2) return 13;
    if (!catches_forwarded_exception() || g_temporary_value != 7) return 14;
    if (fault_guard::guarded_with_cleanup([] {}, [] { fault_guard_test_read_bad(nullptr); })) return 15;

    fault_guard::unregister_unwind_data();
    VirtualFree(reinterpret_cast<void*>(image), 0, MEM_RELEASE);
    return 0;
}
