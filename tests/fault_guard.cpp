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

void read_bad_with_cleanup(void*) {
    __try {
        g_result = g_read(reinterpret_cast<const void*>(~std::uintptr_t{0}));
    } __finally {
        InterlockedIncrement(&g_cleanup_count);
    }
}

int seh_catches(ReadFn read) {
    __try {
        read(reinterpret_cast<const void*>(~std::uintptr_t{0}));
        return 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 1;
    }
}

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
    if (!seh_catches(g_read)) return 4;

    std::uint32_t code = 0;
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

    fault_guard::unregister_unwind_data();
    VirtualFree(reinterpret_cast<void*>(image), 0, MEM_RELEASE);
    return 0;
}
