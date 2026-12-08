// COMPILE CHECK ONLY. Force-included by tools/mingw/toolchain.cmake.
//
// GCC does not support MSVC structured exception handling, so __try/__except/__finally
// are mapped to C++ try/catch. The result compiles and links, but hardware faults such as
// access violations are NOT caught, and __finally blocks run only when a C++ exception is
// thrown. A binary built this way crashes the game on the first faulting Native call.
// Use it for the test host only; release builds must use MSVC.
#pragma once
#ifdef __cplusplus
#undef __try
#undef __except
#undef __finally
#define __try try
#define __except(filter) catch (...)
#define __finally catch (...)
#endif
