# Cross-compile gta6master on Linux with MinGW-w64. See tools/mingw-check.sh.
# GCC has no __try/__except; src/fault_guard.cpp provides the same SEH handling for GCC.
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86_64)
set(MINGW_TRIPLE x86_64-w64-mingw32)
set(CMAKE_C_COMPILER ${MINGW_TRIPLE}-gcc)
set(CMAKE_CXX_COMPILER ${MINGW_TRIPLE}-g++)
set(CMAKE_RC_COMPILER ${MINGW_TRIPLE}-windres)
set(CMAKE_FIND_ROOT_PATH /usr/${MINGW_TRIPLE})
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)

set(_mingw_check_dir "${CMAKE_CURRENT_LIST_DIR}")
# include/ maps the mixed-case Windows SDK header names used by the sources to MinGW's.
set(CMAKE_C_FLAGS_INIT "-I${_mingw_check_dir}/include")
set(CMAKE_CXX_FLAGS_INIT "-I${_mingw_check_dir}/include")
# Target-specific fixes are applied after the project's targets exist.
set(CMAKE_PROJECT_INCLUDE "${_mingw_check_dir}/fixups.cmake")
