# SPDX-License-Identifier: BSD-2-Clause
#
# The CMake toolchain file of the build for a page: WebAssembly, by the clang in CC and
# LLVM's wasm-ld.  A module has no system under it, as a board has none.
#
# The features named here are in every browser that has the garbage collection which the
# compiler's own module needs; the conversions of a float that no integer holds then
# have a result and end nothing.
#
# The switch is the fastest of the three dispatch strategies there, by richards and
# fannkuch of bench/ in Node.

set(SMLM_DISPATCH_DEFAULT switch)
set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR wasm32)
set(CMAKE_C_COMPILER_TARGET wasm32-unknown-unknown)
set(CMAKE_C_FLAGS_INIT
    "-mbulk-memory -msign-ext -mnontrapping-fptoint -mmutable-globals")
# There is no C library for CMake's probes to link against.
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
