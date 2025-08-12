# Toolchain file for cross-compilation

if (${CMAKE_HOST_SYSTEM_NAME} MATCHES "Darwin")
message(STATUS "Mac expects that riscv toolchain is installed with the following commands")
message(STATUS "brew tap riscv-software-src/riscv")
message(STATUS "brew install riscv-tools")
set(RISCV_PREFIX /opt/homebrew/bin/ CACHE INTERNAL "")
else()
set(RISCV_PREFIX ${CMAKE_CURRENT_SOURCE_DIR}/riscv-gnu-toolchain/bin CACHE INTERNAL "")
endif()

# Set these otherwise CMake complains that the cross-compiler doesn't work
set(CMAKE_C_COMPILER_WORKS 1 CACHE INTERNAL "")
set(CMAKE_CXX_COMPILER_WORKS 1 CACHE INTERNAL "")

set(CMAKE_SYSTEM_NAME Generic CACHE INTERNAL "")

set(CMAKE_C_COMPILER    ${RISCV_PREFIX}/riscv64-unknown-elf-gcc CACHE FILEPATH "RISC-V C Compiler" FORCE)
set(CMAKE_CXX_COMPILER  ${RISCV_PREFIX}/riscv64-unknown-elf-g++ CACHE FILEPATH "RISC-V C++ Compiler" FORCE)
set(CMAKE_ASM_COMPILER  ${RISCV_PREFIX}/riscv64-unknown-elf-gcc CACHE FILEPATH "RISC-V Assembler" FORCE)
set(CMAKE_LINKER        ${RISCV_PREFIX}/riscv64-unknown-elf-ld CACHE FILEPATH "RISC-V Linker" FORCE)