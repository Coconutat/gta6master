#pragma once

#include <cstdint>

// Runs a call under SEH so a hardware fault in game code can be reported to the caller
// after Windows unwinds the game frames and their cleanup handlers.
//
// MSVC builds use __try/__except. GCC has no SEH keywords, so MinGW builds use a small
// assembly trampoline whose unwind data names __C_specific_handler with the same scope
// table MSVC would emit: identical filtering and unwinding on both compilers.
namespace fault_guard {

// Calls fn(argument). Returns false, with the hardware exception code in *code, if it faulted.
// Only hardware faults are caught (access violation, in-page error, illegal or privileged
// instruction, integer divide by zero); other exceptions continue to outer handlers.
bool run(void (*fn)(void*), void* argument, std::uint32_t* code) noexcept;

// Runs cleanup on normal return and during SEH unwinding, including exceptions run() passes on.
// Cleanup must handle its own faults. Both callbacks and their arguments must remain alive.
void with_cleanup(void (*fn)(void*), void* argument,
                  void (*cleanup)(void*), void* cleanup_argument);

// Calls f() under run(). Pass results out through the lambda's captures.
template<typename F>
bool guarded(F f, std::uint32_t* code = nullptr) noexcept {
    return run([](void* function) { (*static_cast<F*>(function))(); }, &f, code);
}

template<typename F, typename Cleanup>
bool guarded_with_cleanup(F f, Cleanup cleanup, std::uint32_t* code = nullptr) noexcept {
    bool restored = false;
    auto restore = [&] { restored = guarded(cleanup); };
    const bool completed = guarded([&] {
        with_cleanup([](void* function) { (*static_cast<F*>(function))(); }, &f,
            [](void* function) { (*static_cast<decltype(restore)*>(function))(); }, &restore);
    }, code);
    return completed && restored;
}

// Registers the image's unwind data with Windows when the loader has not already done so.
// Returns true only when this function added the table.
bool register_unwind_data(std::uintptr_t image_base);
void unregister_unwind_data();

} // namespace fault_guard
