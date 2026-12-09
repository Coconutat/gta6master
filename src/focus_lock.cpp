#include "focus_lock.hpp"

#include <Windows.h>
#include <MinHook.h>

#include <array>
#include <atomic>

namespace focus_lock {
namespace {

// Scarlett 1.0.2.1, see analysis/focus-and-weapon-customization-scarlett.md.
constexpr std::uintptr_t kApplyDelta = 0x008DC650;
constexpr std::uintptr_t kFocusVtable = 0x062F8CA0;
constexpr std::uintptr_t kFocusCallback = 0x05B5AB80;
constexpr std::array<std::uint8_t, 25> kEntryBytes{
    0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x48,
    0xC5, 0xF8, 0x29, 0x7C, 0x24, 0x30, 0xC5, 0xF8, 0x29, 0x74, 0x24, 0x20,
    0xC5, 0xF8, 0x57, 0xC0,
};
constexpr std::uintptr_t kNegativeBranch = 0x008DC6D6;
constexpr std::array<std::uint8_t, 22> kNegativeBytes{
    0xFF, 0xC8, 0x0F, 0x98, 0xC1, 0xC5, 0xF8, 0x2E, 0xF0, 0x0F, 0x93,
    0xC2, 0x08, 0xCA, 0x75, 0xDA, 0x89, 0xC0, 0xC5, 0xC0, 0x57, 0xFF,
};

// Windows x64: meter in RCX, signed delta in XMM1, mode in R8D.
using ApplyDelta = void (*)(std::uintptr_t, float, std::uint32_t);
std::uintptr_t g_base{};
std::atomic<ApplyDelta> g_original{};
bool g_hook_enabled{};
std::atomic<bool> g_available{};
std::atomic<bool> g_enabled{};
std::atomic<int> g_request{-1};  // -1 none, 0 off, 1 on
std::atomic<unsigned> g_active_calls{};

template <std::size_t N>
bool matches(std::uintptr_t address, const std::array<std::uint8_t, N>& expected) noexcept {
    std::array<std::uint8_t, N> bytes{};
    SIZE_T length{};
    return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(address),
        bytes.data(), bytes.size(), &length) && length == bytes.size() && bytes == expected;
}

bool is_focus_meter(std::uintptr_t meter) noexcept {
    if (meter < sizeof(std::uintptr_t)) return false;
    // The meter starts at object+8; the derived vtable and callback identify Focus.
#if defined(_MSC_VER)
    __try {
        return *reinterpret_cast<const std::uintptr_t*>(meter - 8) == g_base + kFocusVtable &&
            *reinterpret_cast<const std::uintptr_t*>(meter + 0x18) == g_base + kFocusCallback;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
#else
    std::uintptr_t vtable{}, callback{};
    return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(meter - 8),
        &vtable, sizeof(vtable), nullptr) && vtable == g_base + kFocusVtable &&
        ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(meter + 0x18),
            &callback, sizeof(callback), nullptr) && callback == g_base + kFocusCallback;
#endif
}

void hooked_apply_delta(std::uintptr_t meter, float delta, std::uint32_t mode) {
    g_active_calls.fetch_add(1, std::memory_order_acq_rel);
    // Zero behaves like the original function's zero-delta fast path. Never add charge.
    if (g_enabled.load(std::memory_order_acquire) && delta < 0.0f && is_focus_meter(meter))
        delta = 0.0f;
    g_original.load(std::memory_order_acquire)(meter, delta, mode);
    g_active_calls.fetch_sub(1, std::memory_order_acq_rel);
}

} // namespace

void prepare(std::uintptr_t image_base, std::uintptr_t text_start, std::uintptr_t text_end) noexcept {
    if (!image_base || text_start > image_base + kApplyDelta ||
        text_end < image_base + kNegativeBranch + kNegativeBytes.size() ||
        !matches(image_base + kApplyDelta, kEntryBytes) ||
        !matches(image_base + kNegativeBranch, kNegativeBytes)) return;
    g_base = image_base;
    g_available.store(true, std::memory_order_release);
}

bool available() noexcept { return g_available.load(std::memory_order_acquire); }
bool enabled() noexcept { return g_enabled.load(std::memory_order_acquire); }

bool set_enabled(bool value) noexcept {
    if (!available()) return false;
    // Only the menu thread toggles the switch. Initialization and teardown bracket it.
    if (value && !g_hook_enabled) {
        auto* target = reinterpret_cast<void*>(g_base + kApplyDelta);
        if (!matches(g_base + kApplyDelta, kEntryBytes) ||
            !matches(g_base + kNegativeBranch, kNegativeBytes)) return false;
        void* original{};
        if (MH_CreateHook(target, reinterpret_cast<void*>(&hooked_apply_delta), &original) != MH_OK)
            return false;
        g_original = reinterpret_cast<ApplyDelta>(original);
        if (MH_EnableHook(target) != MH_OK) {
            MH_RemoveHook(target);
            g_original = nullptr;
            return false;
        }
        g_hook_enabled = true;
    }
    g_enabled.store(value, std::memory_order_release);
    return true;
}

bool request_pending(bool& value) noexcept {
    const int request = g_request.load(std::memory_order_acquire);
    if (request < 0) return false;
    value = request != 0;
    return true;
}

void request(bool value) noexcept { g_request.store(value ? 1 : 0, std::memory_order_release); }

bool apply_request() noexcept {
    const int value = g_request.exchange(-1, std::memory_order_acq_rel);
    if (value < 0 || (value == 1) == g_enabled.load(std::memory_order_acquire)) return true;
    return set_enabled(value == 1);
}

bool disable_hook() noexcept {
    g_enabled.store(false, std::memory_order_release);
    g_available.store(false, std::memory_order_release);
    return !g_hook_enabled || MH_DisableHook(reinterpret_cast<void*>(g_base + kApplyDelta)) == MH_OK;
}

bool idle() noexcept { return g_active_calls.load(std::memory_order_acquire) == 0; }

bool remove_hook() noexcept {
    if (g_hook_enabled && MH_RemoveHook(reinterpret_cast<void*>(g_base + kApplyDelta)) != MH_OK)
        return false;
    g_hook_enabled = false;
    g_original = nullptr;
    g_base = 0;
    return true;
}

} // namespace focus_lock
