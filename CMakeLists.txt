cmake_minimum_required(VERSION 3.10)

include(ExternalProject)
set (EXTERNAL_PROJECT_INSTALL_DIR ${CMAKE_BINARY_DIR}/external/ CACHE INTERNAL "")

ExternalProject_Add(
    FCL
    SOURCE_DIR ${CMAKE_SOURCE_DIR}/FCL/
    CMAKE_ARGS -DCMAKE_INSTALL_PREFIX=${EXTERNAL_PROJECT_INSTALL_DIR}/FCL
    BUILD_ALWAYS TRUE
    TEST_BEFORE_INSTALL TRUE
)

include(ProcessorCount)
ProcessorCount(NUM_PROCS)

add_subdirectory(external)
project(TauCeti
    LANGUAGES C CXX ASM)

include_directories(include)
add_executable(TauCeti
    src/trap.S
    src/trampoline.S
    src/entry.c
    src/utils.c
    src/kalloc.c
    src/exceptions.c
    src/mmu.c
    src/devicetree.c
    src/pci.c
    src/bochs-display.c
    src/printf.c
    src/cpuinfo.c
    src/scheduler.c
    src/process.c
    src/virtio.c
    src/block-device.c
    src/vfs.c
    src/ext2.c
    src/devfs.c
    src/vfs_test.c
    src/ext2_loader.c
    src/syscall.c
)

add_dependencies(TauCeti
    limine
    qemu
    FCL
)

target_include_directories(TauCeti
    PRIVATE ${CMAKE_BINARY_DIR}/external/FCL/include
    PRIVATE ${CMAKE_BINARY_DIR}/external/limine/include
)

SET(CMAKE_EXPORT_COMPILE_COMMANDS TRUE CACHE INTERNAL "")
SET(CMAKE_SHARED_LIBRARY_LINK_C_FLAGS "" CACHE INTERNAL "")

add_definitions(-DLIMINE_API_REVISION=2)

target_compile_options(TauCeti PRIVATE 
    $<$<COMPILE_LANGUAGE:C>:-Wall -Werror -O0 -g -fno-pic -no-pie -fno-omit-frame-pointer -ggdb -gdwarf-2 -MD -mcmodel=medany -ffreestanding -fno-common -nostdlib -mno-relax>
    $<$<COMPILE_LANGUAGE:ASM>: -fno-pic>
)
target_link_options(TauCeti
    PRIVATE -O0 -z max-page-size=4096 -fno-pic -no-pie -ffreestanding -fno-stack-protector -nostdlib -mcmodel=medany -T ${CMAKE_SOURCE_DIR}/src/kernel.lds
)
target_link_libraries(TauCeti PRIVATE gcc)
set_target_properties(TauCeti PROPERTIES LINK_DEPENDS ${CMAKE_SOURCE_DIR}/src/kernel.lds)

add_custom_target(TauCetiIso
    ALL
    COMMAND mkdir -p ${CMAKE_BINARY_DIR}/iso_root
    COMMAND mkdir -p ${CMAKE_BINARY_DIR}/iso_root/boot
    COMMAND mkdir -p ${CMAKE_BINARY_DIR}/iso_root/boot/limine
    COMMAND cp -v ${CMAKE_BINARY_DIR}/TauCeti ${CMAKE_BINARY_DIR}/iso_root/boot
    COMMAND cp -v ${CMAKE_SOURCE_DIR}/bootcfg/background.png ${CMAKE_BINARY_DIR}/iso_root/boot/
    
    COMMAND cp -v ${CMAKE_SOURCE_DIR}/bootcfg/limine.conf ${CMAKE_BINARY_DIR}/iso_root/boot/limine/
    COMMAND cp -v ${limine_SOURCE_DIR}/limine-uefi-cd.bin ${CMAKE_BINARY_DIR}/iso_root/boot/limine/

    COMMAND mkdir -p ${CMAKE_BINARY_DIR}/iso_root/EFI/BOOT
    COMMAND cp -v ${limine_SOURCE_DIR}/BOOTRISCV64.EFI iso_root/EFI/BOOT/

    COMMAND xorriso -as mkisofs -R -r -J 
            -hfsplus -apm-block-size 2048 
            --efi-boot boot/limine/limine-uefi-cd.bin 
            -efi-boot-part --efi-boot-image --protective-msdos-label 
            iso_root -o TauCeti.iso

    DEPENDS TauCeti
)

set(FILESYSTEM_HASH ${CMAKE_BINARY_DIR}/.fs_hash.stamp)
add_custom_command(
    OUTPUT ${CMAKE_BINARY_DIR}/._fs_hash.stamp
           ${FILESYSTEM_HASH}
    COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/dirhash.sh ${CMAKE_SOURCE_DIR}/filesystem ${FILESYSTEM_HASH}
    COMMENT  "Updating filesystem hash"
)
add_custom_target(always_rebuild_target ALL
    DEPENDS ${CMAKE_BINARY_DIR}/.fs_hash.stamp
    DEPENDS ${CMAKE_BINARY_DIR}/rootfs.img
)

if (${CMAKE_HOST_SYSTEM_NAME} MATCHES "Darwin")
add_custom_target(MacPrereqs
    COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/Mac_Prereqs.sh
    COMMENT "Installing macOS prerequisites via Homebrew"
)
endif()

if (${CMAKE_HOST_SYSTEM_NAME} MATCHES "Darwin")
set (MKFS_SCRIPT ${CMAKE_SOURCE_DIR}/scripts/mkfs_mac.sh)
else()
set (MKFS_SCRIPT ${CMAKE_SOURCE_DIR}/scripts/mkfs.sh)
endif()

add_custom_command(
    OUTPUT ${CMAKE_BINARY_DIR}/rootfs.img
    COMMAND bash ${MKFS_SCRIPT} ${CMAKE_SOURCE_DIR} ${CMAKE_BINARY_DIR}
    DEPENDS ${FILESYSTEM_HASH}
    DEPENDS qemu
    COMMENT  "Building rootfs.img"
)

add_custom_command(
    OUTPUT  ${CMAKE_BINARY_DIR}/ovmf/ovmf-code-riscv64.fd
    COMMAND mkdir -p ${CMAKE_BINARY_DIR}/ovmf
    COMMAND curl -Lo ${CMAKE_BINARY_DIR}/ovmf/ovmf-code-riscv64.fd https://github.com/osdev0/edk2-ovmf-nightly/releases/download/nightly-2025-07-01/ovmf-code-riscv64.fd
    COMMAND dd if=/dev/zero of=${CMAKE_BINARY_DIR}/ovmf/ovmf-code-riscv64.fd bs=1 count=0 seek=33554432 2>/dev/null;; 
)

if (${CMAKE_HOST_SYSTEM_NAME} MATCHES "Darwin")
SET(QEMU_CONFIG_FLAGS 
        -machine virt,acpi=off
        -cpu rv64 
        -device ramfb 
        -device qemu-xhci 
        -device virtio-keyboard-pci
        -device usb-mouse
        -device bochs-display
        -serial mon:stdio
        -display cocoa
        -m 128M
        CACHE INTERNAL "")
else()
SET(QEMU_CONFIG_FLAGS 
        -machine virt,acpi=off
        -cpu rv64 
        -device ramfb 
        -device qemu-xhci 
        -device virtio-keyboard-pci
        -device usb-mouse
        -device bochs-display
        -serial mon:stdio
        -display gtk
        -m 128M
        CACHE INTERNAL "")
endif()

set (BOOT_DEPENDENCIES
    TauCetiIso
    qemu
    ${CMAKE_BINARY_DIR}/rootfs.img
    ${CMAKE_BINARY_DIR}/ovmf/ovmf-code-riscv64.fd
)

set (MACHINE_PARAMETERS
    -drive if=pflash,unit=0,format=raw,file=${CMAKE_BINARY_DIR}/ovmf/ovmf-code-riscv64.fd,readonly=on
    -cdrom ${CMAKE_BINARY_DIR}/TauCeti.iso
    -drive id=rootfs,file=${CMAKE_BINARY_DIR}/rootfs.img,format=raw,if=none,snapshot=on
    -device virtio-blk-pci,drive=rootfs
)
add_custom_target(Boot
    COMMAND echo "Launching Qemu"
    COMMAND ${QEMU_BINARY} ${QEMU_CONFIG_FLAGS} ${MACHINE_PARAMETERS}
    DEPENDS ${BOOT_DEPENDENCIES}
)

add_custom_target(Debug
    COMMAND echo "Launching QEMU GDB Server"
    COMMAND ${QEMU_BINARY} -s -S ${QEMU_CONFIG_FLAGS} ${MACHINE_PARAMETERS}
    DEPENDS ${BOOT_DEPENDENCIES}
)