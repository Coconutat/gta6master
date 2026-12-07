#pragma once

#include <cstdint>

// Runs a call under SEH so a hardware fault in the Native handler can be reported to the caller
// after Windows unwinds the game frames and their cleanup handlers.
namespace fault_guard {

// Calls fn(argument). Returns false, with the hardware exception code in *code, if it faulted.
bool run(void (*fn)(void*), void* argument, std::uint32_t* code) noexcept;

// Registers the image's unwind data with Windows when the loader has not already done so.
// Returns true only when this function added the table.
bool register_unwind_data(std::uintptr_t image_base);
void unregister_unwind_data();

} // namespace fault_guard
