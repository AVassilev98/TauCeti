include(ExternalProject)
include(FetchContent)
include(CMakeForceCompiler)
cmake_policy(SET CMP0097 NEW)

ExternalProject_Add(qemu
    GIT_REPOSITORY    https://github.com/qemu/qemu.git   
    GIT_TAG           v10.0.3
    GIT_SHALLOW       1
    GIT_SUBMODULES    ""
    UPDATE_DISCONNECTED TRUE
    SOURCE_DIR        ${CMAKE_CURRENT_SOURCE_DIR}/qemu
    BINARY_DIR        ${CMAKE_CURRENT_BINARY_DIR}/qemu
    CONFIGURE_COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/qemu/configure --target-list=riscv64-softmmu --enable-debug --enable-gtk --disable-werror --extra-cflags=-Wno-error=discarded-qualifiers
    BUILD_COMMAND     make -j${NUM_PROCS}
    UPDATE_COMMAND    "" # Don't update each build
    INSTALL_COMMAND   ""
    TEST_COMMAND      ""
    )
set(QEMU_BINARY ${CMAKE_CURRENT_BINARY_DIR}/qemu/qemu-system-riscv64 CACHE INTERNAL "")
set(QEMU_IMG ${CMAKE_CURRENT_BINARY_DIR}/qemu/qemu-img CACHE INTERNAL "")

# TODO: Add proper cases for Linux ARM host and Mac x86 host
if (NOT ${CMAKE_HOST_SYSTEM_NAME} MATCHES "Darwin")
message(STATUS "Downloading and extracting riscv toolchain...")
FetchContent_Declare(
    riscv-gnu-toolchain
    URL               https://github.com/riscv-collab/riscv-gnu-toolchain/releases/download/2024.09.03/riscv64-elf-ubuntu-22.04-gcc-nightly-2024.09.03-nightly.tar.gz #release-2024.09.03
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(riscv-gnu-toolchain)
set(TOOLCHAIN_DIR ${riscv-gnu-toolchain_SOURCE_DIR}/bin CACHE INTERNAL "")
endif()

ExternalProject_Add(limine
    GIT_REPOSITORY    https://github.com/limine-bootloader/limine.git
    GIT_TAG           v9.6.0-binary
    GIT_SHALLOW       1
    GIT_SUBMODULES    ""
    UPDATE_DISCONNECTED TRUE
    SOURCE_DIR        ${CMAKE_CURRENT_SOURCE_DIR}/limine
    BINARY_DIR        ${CMAKE_CURRENT_SOURCE_DIR}/limine
    CONFIGURE_COMMAND ""
    BUILD_COMMAND     make
    UPDATE_COMMAND    "" # Don't update each build
    INSTALL_COMMAND   make install PREFIX=${EXTERNAL_PROJECT_INSTALL_DIR}/limine
    TEST_COMMAND      ""
    )
set(limine_SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/limine CACHE INTERNAL "")
set(LIMINE_BINARY ${CMAKE_CURRENT_SOURCE_DIR}/limine/limine CACHE INTERNAL "")
ExternalProject_Add(doomgeneric
    GIT_REPOSITORY    https://github.com/ozkl/doomgeneric.git
    GIT_TAG           master
    GIT_SHALLOW       1
    GIT_SUBMODULES    ""
    UPDATE_DISCONNECTED TRUE
    SOURCE_DIR        ${CMAKE_CURRENT_SOURCE_DIR}/doomgeneric
    CONFIGURE_COMMAND ""
    BUILD_COMMAND     ""
    UPDATE_COMMAND    ""
    INSTALL_COMMAND   ""
    TEST_COMMAND      ""
)
set(DOOMGENERIC_DIR ${CMAKE_CURRENT_SOURCE_DIR}/doomgeneric CACHE INTERNAL "")

set(CMAKE_TOOLCHAIN_FILE ${CMAKE_CURRENT_SOURCE_DIR}/riscv-toolchain.cmake CACHE INTERNAL "")