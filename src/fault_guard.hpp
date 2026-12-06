#pragma once

#include <cstdint>

// Runs a call so that a CPU fault inside it (an access violation in game code fed a stale or
// half-built entity) makes it return false instead of crashing the process.
//
// Frame-based SEH (__try) cannot do this under runners such as larp: they map the game image
// without registering its unwind data, so Windows cannot walk from the game's frames back to
// ours and treats the fault as unhandled. A vectored handler runs before that walk.
namespace fault_guard {

bool install();   // registers the vectored handler; idempotent
void remove();
[[nodiscard]] bool installed() noexcept;

// Calls fn(argument). Returns false, with the exception code in *code, if it faulted. Without
// install() the call is made unguarded.
bool run(void (*fn)(void*), void* argument, std::uint32_t* code) noexcept;

// Registers the mapped image's own unwind data (its .pdata) with Windows when the runner did
// not, so frame-based __try blocks around direct calls into the game work too. Returns true if
// it registered the table; false if the image has none or Windows already knew it.
bool register_unwind_data(std::uintptr_t image_base);
void unregister_unwind_data();

} // namespace fault_guard
