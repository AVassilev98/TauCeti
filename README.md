# TauCeti

A minimalist 64-bit RISC-V operating system built from scratch, capable of running Doom in user mode.

## Demo

> **Video:**

[![Doom](https://markdown-videos-api.jorgenkh.no/url?url=https%3A%2F%2Fyoutu.be%2FaLDibXmaqKM)](https://www.youtube.com/watch?v=lUnB_UZnplc)

— Doom running natively in user space on TauCeti OS.

## Features

### Architecture
- **RISC-V 64-bit (RV64)** target with SV48 4-level paging
- **Higher-half kernel** design with HHDM (Higher Half Direct Map)
- **UEFI boot** via the Limine bootloader
- **Multi-core support** (configurable, default 4 cores)
- Runs on **QEMU** RISC-V emulation

### Memory Management
- Frame-based physical memory allocator (pAllocFrame / pFreeFrame)
- SV48 virtual memory with separate user and supervisor address spaces
- Dynamic kernel heap via vmalloc / vfree
- DMA-capable allocation with alignment constraints
- PMP (Physical Memory Protection) support
- Dynamic physical-to-user mapping (mapPhysToUser) for framebuffer and device memory

### Process & Scheduling
- User-mode process execution with full privilege separation
- Process states: RUNNING, BLOCKED, READY, SLEEPING
- Process priorities: LOW, NORMAL, HIGH
- Per-process page tables with context-switch page table swaps
- **Round-robin scheduler** driven by supervisor timer interrupts
- Ring-buffer ready queue with sleep/wake-up logic

### Exception & Interrupt Handling
- Supervisor-level trap handler with direct-mode dispatch
- Timer interrupt support (supervisor time compare register)
- SUM (Supervisor User Memory) bit management for safe user-memory access
- Full trap-frame save/restore on context switch

### Virtual File System (VFS)
- Modular VFS layer with pluggable filesystem drivers
- Superblock, inode, dentry, and open-file abstractions
- **Dentry cache** using an LRU eviction policy
- Per-process file descriptor table (up to 1024 FDs)
- Supported operations: open, close, read, write, lseek, stat, fstat, mkdir, rmdir, readdir, link, unlink, symlink, readlink, rename, ioctl

### Ext2 Filesystem
- Complete ext2 implementation: superblock, block group descriptors, inode table
- Direct, single-indirect, double-indirect, and triple-indirect block addressing
- All file types: regular files, directories, symlinks, character/block devices, FIFOs, sockets
- Bitmap-based block and inode allocation tracking

### Device Filesystem (DevFS)
- In-memory `/dev` filesystem with dynamic device registration
- Built-in devices: `/dev/null`, `/dev/zero`
- Keyboard input via `/dev/keyboard` (backed by the VirtIO keyboard driver)
- ioctl dispatch routed through VFS to per-device handlers

### Device Drivers

| Driver | Description |
|--------|-------------|
| **VirtIO Block** | Full VirtIO spec driver — descriptor tables, available/used rings, interrupt notification |
| **VirtIO Keyboard** | Keyboard event input via virtio-keyboard-pci, exposed through `/dev/keyboard` |
| **PCI Bus** | Device enumeration, BAR mapping (32/64-bit), capability iteration (MSI, MSI-X, PCIe) |
| **Block Device** | Generic IBlockDevice interface with MBR partition table parsing |
| **Bochs Display** | Direct framebuffer pixel access; framebuffer mapped dynamically into user space via `FBIOMAP` ioctl |

### System Calls

| Syscall | Number | Description |
|---------|--------|-------------|
| SYS_EXIT | 0 | Terminate process |
| SYS_WRITE | 1 | Write to file descriptor (stdout/stderr or VFS) |
| SYS_SLEEP | 3 | Sleep for N milliseconds |
| SYS_TICKS | 4 | Read current timer tick count |
| SYS_OPEN | 5 | Open a file |
| SYS_CLOSE | 6 | Close a file descriptor |
| SYS_READ_FILE | 7 | Read from a file |
| SYS_LSEEK | 8 | Seek within a file |
| SYS_IOCTL | 9 | Device control (e.g. `FBIOMAP` to map the framebuffer) |

### Program Loading
- **ELF loader**: 32/64-bit ELF, program header parsing, arbitrary number of LOAD segments
- Automatic allocation and mapping of text, data, BSS, rodata, and stack segments

### User-Space Library
- Inline assembly syscall wrappers (ecall) for RV64
- File I/O: tc_open, tc_close, tc_read_file, tc_lseek, tc_write
- Device control: tc_ioctl (use `FBIOMAP` to map the framebuffer into user space)
- Time: sleep_ms, get_ticks
- Process: tc_exit

### User Programs
- **hello** — minimal framebuffer demo
- **draw** — pixel-drawing graphics demo
- **doom** — id Software's Doom, ported to TauCeti via a custom platform layer (doomgeneric_tauceti.c) with a minimal libc, running fully in user mode

### Device Tree
- Flattened Device Tree (FDT) parsing and hierarchical navigation
- Property types: u32, u64, string, string list, phandle, property-encoded array
- Passed at boot via the Limine bootloader

### Container Library (FCL)
Purpose-built kernel data structures:

- Dynamic arrays, doubly/singly linked lists
- Hash maps and hash sets
- Ring buffers
- Arena and pool allocators
- LRU cache (used for dentry caching)
- Bit vectors

### Build System
- CMake-based build with cross-compilation for RISC-V
- External project integration: Limine, OpenSBI, QEMU
- Bootable UEFI ISO output (TauCeti.iso)
- DWARF-2 debug info with frame pointers for GDB support
- macOS and Linux host support

## Setup

### Linux

Install dependencies via your package manager:

```bash
# Debian/Ubuntu
sudo apt install cmake ninja-build python3 python3-venv \
    xorriso genext2fs util-linux libpixman-1-dev libgtk-3-dev \
    libglib2.0-dev pkg-config curl
```

You also need a RISC-V cross-compiler. The build will fetch and build QEMU automatically as an external project. If you prefer to install QEMU from your package manager, ensure it includes `qemu-system-riscv64`.

### macOS

Install [Homebrew](https://brew.sh), then run the `MacPrereqs` target to install all dependencies:

```bash
cmake -B build
cmake --build build --target MacPrereqs
```

Or install manually:

```bash
brew tap riscv-tools
brew install riscv-tools python3 genext2fs
```

> **Note:** `util-linux` is a Linux package. The macOS build uses a native `mkfs_mac.sh` script instead.

## Building

```bash
cmake -B build
cmake --build build
```

## Running

```bash
cmake --build build --target Boot
```

This launches QEMU with the generated `TauCeti.iso`. On macOS, the display uses Cocoa; on Linux, GTK.

## Debugging

```bash
cmake --build build --target Debug
```

Starts QEMU with a GDB server on port 1234 (`-s -S`). Attach with:

```bash
riscv64-unknown-elf-gdb build/TauCeti
(gdb) target remote :1234
```
