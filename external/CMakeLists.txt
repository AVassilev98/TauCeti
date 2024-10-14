include(ExternalProject)
include(FetchContent)
include(CMakeForceCompiler)
cmake_policy(SET CMP0097 NEW)

ExternalProject_Add(qemu
    GIT_REPOSITORY    https://github.com/qemu/qemu.git   
    GIT_TAG           46300ebc385c2907548f44a5976e29145f6d6cdb
    GIT_SHALLOW       1
    GIT_SUBMODULES    ""
    UPDATE_DISCONNECTED TRUE
    SOURCE_DIR        ${CMAKE_CURRENT_SOURCE_DIR}/qemu
    BINARY_DIR        ${CMAKE_CURRENT_BINARY_DIR}/qemu
    CONFIGURE_COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/qemu/configure --target-list=riscv64-softmmu --enable-debug
    BUILD_COMMAND     make -j${NUM_PROCS}
    UPDATE_COMMAND    "" # Don't update each build
    INSTALL_COMMAND   ""
    TEST_COMMAND      ""
    )
set(QEMU_BINARY ${CMAKE_CURRENT_BINARY_DIR}/qemu/qemu-system-riscv64 CACHE INTERNAL "")

FetchContent_Populate(
    riscv-gnu-toolchain
    URL               https://github.com/riscv-collab/riscv-gnu-toolchain/releases/download/2024.09.03/riscv64-elf-ubuntu-22.04-gcc-nightly-2024.09.03-nightly.tar.gz #release-2024.09.03
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SOURCE_DIR        ${CMAKE_CURRENT_SOURCE_DIR}/riscv-gnu-toolchain
    CONFIGURE_COMMAND ""
    BUILD_COMMAND     ""
    UPDATE_COMMAND    ""
    INSTALL_COMMAND   ""
    TEST_COMMAND      ""
    )

# Set these otherwise CMake complains that the cross-compiler doesn't work
set(CMAKE_C_COMPILER_WORKS 1 CACHE INTERNAL "")
set(CMAKE_CXX_COMPILER_WORKS 1 CACHE INTERNAL "")

set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_C_COMPILER    ${riscv-gnu-toolchain_SOURCE_DIR}/bin/riscv64-unknown-elf-gcc CACHE FILEPATH "RISC-V C Compiler")
set(CMAKE_CXX_COMPILER  ${riscv-gnu-toolchain_SOURCE_DIR}/bin/riscv64-unknown-elf-g++ CACHE FILEPATH "RISC-V C++ Compiler")
set(CMAKE_ASM_COMPILER  ${riscv-gnu-toolchain_SOURCE_DIR}/bin/riscv64-unknown-elf-as CACHE FILEPATH "RISC-V Assembler")
set(CMAKE_LINKER        ${riscv-gnu-toolchain_SOURCE_DIR}/bin/riscv64-unknown-elf-ld CACHE FILEPATH "RISC-V Linker")