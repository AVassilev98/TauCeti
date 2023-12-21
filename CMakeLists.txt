cmake_minimum_required(VERSION 3.2)

include(ProcessorCount)
include(ExternalProject)
cmake_policy(SET CMP0097 NEW)

ProcessorCount(NUM_PROCS)

message(STATUS "qemu requires the following Debian packages: git libglib2.0-dev libfdt-dev libpixman-1-dev zlib1g-dev ninja-build")
ExternalProject_Add(qemu
    GIT_REPOSITORY    https://github.com/qemu/qemu.git   
    GIT_TAG           master
    GIT_SHALLOW       1
    GIT_SUBMODULES    ""
    UPDATE_DISCONNECTED TRUE
    SOURCE_DIR        ${CMAKE_CURRENT_BINARY_DIR}/qemu-src
    BINARY_DIR        ${CMAKE_CURRENT_BINARY_DIR}/qemu-build
    CONFIGURE_COMMAND sh ${CMAKE_CURRENT_BINARY_DIR}/qemu-src/configure --target-list=riscv64-softmmu --enable-debug
    BUILD_COMMAND     make -j${NUM_PROCS}
    UPDATE_COMMAND    "" # Don't update each build
    INSTALL_COMMAND   ""
    TEST_COMMAND      ""
)

message(STATUS "riscv-gnu-toolchain requires the following Debian packages: autoconf automake autotools-dev curl python3 python3-pip libmpc-dev libmpfr-dev libgmp-dev gawk build-essential bison flex texinfo gperf libtool patchutils bc zlib1g-dev libexpat-dev ninja-build git cmake libglib2.0-dev")
ExternalProject_Add(riscv-gnu-toolchain
    GIT_REPOSITORY    https://github.com/riscv-collab/riscv-gnu-toolchain.git
    GIT_TAG           master
    GIT_SHALLOW       1
    GIT_SUBMODULES    ""
    UPDATE_DISCONNECTED TRUE
    SOURCE_DIR        ${CMAKE_CURRENT_BINARY_DIR}/riscv-gnu-toolchain-src
    BINARY_DIR        ${CMAKE_CURRENT_BINARY_DIR}/riscv-gnu-toolchain-build
    CONFIGURE_COMMAND sh ${CMAKE_CURRENT_BINARY_DIR}/riscv-gnu-toolchain-src/configure --prefix=${CMAKE_CURRENT_BINARY_DIR}/riscv-gnu-toolchain-build
    BUILD_COMMAND     make -j${NUM_PROCS}
    UPDATE_COMMAND    "" # Don't update each build
    INSTALL_COMMAND   ""
    TEST_COMMAND      ""
    BUILD_BYPRODUCTS
        ${CMAKE_CURRENT_BINARY_DIR}/riscv-gnu-toolchain-build/bin/riscv64-unknown-elf-as
        ${CMAKE_CURRENT_BINARY_DIR}/riscv-gnu-toolchain-build/bin/riscv64-unknown-elf-gcc
        ${CMAKE_CURRENT_BINARY_DIR}/riscv-gnu-toolchain-build/bin/riscv64-unknown-elf-ld
)

# Nasty hack - create dummy files at generation so CMake doesn't complain that they don't exist yet
file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/riscv-gnu-toolchain-build/bin/)
file(TOUCH          ${CMAKE_CURRENT_BINARY_DIR}/riscv-gnu-toolchain-build/bin/riscv64-unknown-elf-gcc)
file(TOUCH          ${CMAKE_CURRENT_BINARY_DIR}/riscv-gnu-toolchain-build/bin/riscv64-unknown-elf-g++)
file(TOUCH          ${CMAKE_CURRENT_BINARY_DIR}/riscv-gnu-toolchain-build/bin/riscv64-unknown-elf-as)
file(TOUCH          ${CMAKE_CURRENT_BINARY_DIR}/riscv-gnu-toolchain-build/bin/riscv64-unknown-elf-ld)

set(CMAKE_C_COMPILER    ${CMAKE_CURRENT_BINARY_DIR}/riscv-gnu-toolchain-build/bin/riscv64-unknown-elf-gcc CACHE FILEPATH "RISC-V C Compiler")
set(CMAKE_CXX_COMPILER  ${CMAKE_CURRENT_BINARY_DIR}/riscv-gnu-toolchain-build/bin/riscv64-unknown-elf-g++ CACHE FILEPATH "RISC-V C++ Compiler")
set(CMAKE_ASM_COMPILER  ${CMAKE_CURRENT_BINARY_DIR}/riscv-gnu-toolchain-build/bin/riscv64-unknown-elf-as CACHE FILEPATH "RISC-V Assembler")
set(CMAKE_LINKER        ${CMAKE_CURRENT_BINARY_DIR}/riscv-gnu-toolchain-build/bin/riscv64-unknown-elf-ld CACHE FILEPATH "RISC-V Linker")

set(CMAKE_C_COMPILER_WORKS 1 CACHE INTERNAL "")
set(CMAKE_CXX_COMPILER_WORKS 1 CACHE INTERNAL "")

project(TauCeti
    LANGUAGES C ASM)
set(QEMU_BINARY ${CMAKE_CURRENT_BINARY_DIR}/qemu-build/qemu-system-riscv64)

include_directories(include/)
add_executable(TauCeti
    src/entry.s
    src/entry.c
    src/utils.c
    src/kalloc.c
)
SET(CMAKE_SHARED_LIBRARY_LINK_C_FLAGS "" CACHE INTERNAL "")
target_compile_options(TauCeti
    PRIVATE -Wall -Werror -O -fno-omit-frame-pointer -ggdb -gdwarf-2 -MD -mcmodel=medany -ffreestanding -fno-common -nostdlib -mno-relax
)
target_link_options(TauCeti
    PRIVATE -O0 -z max-page-size=4096 -ffreestanding -nostdlib -T ${CMAKE_SOURCE_DIR}/src/kernel.lds
)

add_custom_target(Boot
    COMMAND echo "Launching Qemu"
    COMMAND ${QEMU_BINARY} -machine virt -cpu rv64 -smp 4 -m 128M -nographic -serial mon:stdio -bios none
        -kernel ${CMAKE_BINARY_DIR}/TauCeti
)
add_dependencies(Boot
    TauCeti
)
