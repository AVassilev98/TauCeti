cmake_minimum_required(VERSION 3.2)

include(ProcessorCount)
ProcessorCount(NUM_PROCS)

add_subdirectory(external)
project(TauCeti
    LANGUAGES C CXX ASM)

include_directories(include)
add_executable(TauCeti
    src/entry.s
    src/trap.s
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
)
SET(CMAKE_EXPORT_COMPILE_COMMANDS TRUE CACHE INTERNAL "")
SET(CMAKE_SHARED_LIBRARY_LINK_C_FLAGS "" CACHE INTERNAL "")

add_definitions(-DPHYS_MEM_START=0x80000000)
add_definitions(-DPAGE_OFFSET=0xFFFFFFC000000000)

target_compile_options(TauCeti PRIVATE 
    $<$<COMPILE_LANGUAGE:C>:-Wall -Werror -O0 -g -fno-pic -no-pie -fno-omit-frame-pointer -ggdb -gdwarf-2 -MD -mcmodel=medany -ffreestanding -fno-common -nostdlib -mno-relax>
    $<$<COMPILE_LANGUAGE:ASM>: -fno-pic>
)
target_link_options(TauCeti
    PRIVATE -O0 -z max-page-size=4096 -fno-pic -no-pie -ffreestanding -fno-stack-protector -nostdlib -mcmodel=medany -T ${CMAKE_SOURCE_DIR}/src/kernel.lds
)
set_target_properties(TauCeti PROPERTIES LINK_DEPENDS ${CMAKE_SOURCE_DIR}/src/kernel.lds)

add_custom_target(Boot
    COMMAND echo "Launching Qemu"
    COMMAND ${QEMU_BINARY} -machine virt -cpu rv64 -device bochs-display -smp 1 -m 128M -serial mon:stdio -bios none
        -kernel ${CMAKE_BINARY_DIR}/TauCeti
    DEPENDS TauCeti qemu
)

add_custom_target(Debug
    COMMAND echo "Launching GDB Server"
    COMMAND ${QEMU_BINARY} -s -S -machine virt -cpu rv64 -device bochs-display -smp 1 -m 128M -serial mon:stdio -bios none
        -kernel ${CMAKE_BINARY_DIR}/TauCeti
    DEPENDS TauCeti qemu
)
