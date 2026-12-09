#include "focus_lock.hpp"

#include <Windows.h>
#include <MinHook.h>

#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>

namespace {

struct MeterFixture {
    std::uintptr_t vtable;
    float charge;
    std::uintptr_t pad[2];
    std::uintptr_t callback;
};
static_assert(offsetof(MeterFixture, charge) == 8 && offsetof(MeterFixture, callback) == 0x20);

float forwarded_delta{};
std::uint32_t forwarded_mode{};

void apply_test_delta(std::uintptr_t meter, float delta, std::uint32_t mode) {
    forwarded_delta = delta;
    forwarded_mode = mode;
    if (std::isfinite(delta)) *reinterpret_cast<float*>(meter) += delta;
}

// Synthetic executable fixture: verified entry prologue, then a tail call to the
// test meter. The negative-branch fingerprint is checked but is not executed.
constexpr std::array<unsigned char, 25> entry{
    0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x48,
    0xC5, 0xF8, 0x29, 0x7C, 0x24, 0x30, 0xC5, 0xF8, 0x29, 0x74, 0x24, 0x20,
    0xC5, 0xF8, 0x57, 0xC0,
};
constexpr std::array<unsigned char, 21> tail{
    0x48, 0x83, 0xC4, 0x48, 0x5B, 0x5F, 0x5E, 0x41, 0x5E,
    0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xE0,
};
constexpr std::array<unsigned char, 22> branch{
    0xFF, 0xC8, 0x0F, 0x98, 0xC1, 0xC5, 0xF8, 0x2E, 0xF0, 0x0F, 0x93,
    0xC2, 0x08, 0xCA, 0x75, 0xDA, 0x89, 0xC0, 0xC5, 0xC0, 0x57, 0xFF,
};

} // namespace

#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #expr); return 1; } } while (false)

int main() {
    bool requested{};
    CHECK(!focus_lock::request_pending(requested));
    focus_lock::request(true);
    CHECK(focus_lock::request_pending(requested) && requested);
    focus_lock::request(false);
    CHECK(focus_lock::request_pending(requested) && !requested);
    CHECK(focus_lock::apply_request());
    CHECK(!focus_lock::request_pending(requested));

    constexpr std::size_t page_size = 4096;
    auto* code = static_cast<unsigned char*>(VirtualAlloc(nullptr, page_size,
        MEM_COMMIT | MEM_RESERVE | MEM_TOP_DOWN, PAGE_READWRITE));
    CHECK(code);
    const auto start = reinterpret_cast<std::uintptr_t>(code);
    CHECK(start > 0x008DC650);
    const auto base = start - 0x008DC650;
    std::memcpy(code, entry.data(), entry.size());
    std::memcpy(code + entry.size(), tail.data(), tail.size());
    const auto implementation = reinterpret_cast<std::uintptr_t>(&apply_test_delta);
    std::memcpy(code + entry.size() + 11, &implementation, sizeof(implementation));
    focus_lock::prepare(base, start, start + page_size);
    CHECK(!focus_lock::available() && !focus_lock::set_enabled(true));

    std::memcpy(code + 0x86, branch.data(), branch.size());
    DWORD old_protection{};
    CHECK(VirtualProtect(code, page_size, PAGE_EXECUTE_READ, &old_protection));
    CHECK(FlushInstructionCache(GetCurrentProcess(), code, page_size));
    focus_lock::prepare(base, start, start + page_size);
    CHECK(focus_lock::available() && !focus_lock::enabled());
    CHECK(MH_Initialize() == MH_OK);
    CHECK(focus_lock::set_enabled(true) && focus_lock::enabled());

    auto apply = reinterpret_cast<void(*)(std::uintptr_t, float, std::uint32_t)>(code);
    MeterFixture focus{base + 0x062F8CA0, 50.0f, {}, base + 0x05B5AB80};
    const auto meter = reinterpret_cast<std::uintptr_t>(&focus.charge);
    apply(meter, -5.0f, 27);
    CHECK(focus.charge == 50.0f && forwarded_delta == 0.0f && forwarded_mode == 27);
    apply(meter, 3.0f, 0);
    CHECK(focus.charge == 53.0f && forwarded_delta == 3.0f);
    apply(meter, std::numeric_limits<float>::quiet_NaN(), 0);
    CHECK(std::isnan(forwarded_delta));

    focus.vtable = 0;
    apply(meter, -5.0f, 0);
    CHECK(focus.charge == 48.0f);
    focus.vtable = base + 0x062F8CA0;
    focus.callback = 0;
    apply(meter, -5.0f, 0);
    CHECK(focus.charge == 43.0f);
    focus.callback = base + 0x05B5AB80;
    CHECK(focus_lock::set_enabled(false) && !focus_lock::enabled());
    apply(meter, -5.0f, 0);
    CHECK(focus.charge == 38.0f);

    CHECK(focus_lock::set_enabled(true));
    CHECK(focus_lock::disable_hook() && focus_lock::idle() && focus_lock::remove_hook());
    CHECK(!focus_lock::available() && !focus_lock::enabled());
    CHECK(std::memcmp(code, entry.data(), entry.size()) == 0);
    apply(meter, -5.0f, 0);
    CHECK(focus.charge == 33.0f);
    CHECK(MH_Uninitialize() == MH_OK);
    CHECK(VirtualFree(code, 0, MEM_RELEASE));
}
