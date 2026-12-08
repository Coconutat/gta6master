#pragma once

#include <cstdint>

namespace focus_lock {

void prepare(std::uintptr_t image_base, std::uintptr_t text_start, std::uintptr_t text_end) noexcept;
[[nodiscard]] bool available() noexcept;
[[nodiscard]] bool enabled() noexcept;
bool set_enabled(bool value) noexcept;

// Any thread: asks the menu thread, which owns the hook, to switch Infinite Focus.
void request(bool value) noexcept;
// Menu thread: applies a pending request. Returns false only if applying it failed.
bool apply_request() noexcept;

// Called before the shared MinHook runtime is torn down.
bool disable_hook() noexcept;
[[nodiscard]] bool idle() noexcept;
bool remove_hook() noexcept;

} // namespace focus_lock
