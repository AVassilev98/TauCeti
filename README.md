# TauCeti

A minimalist 64-bit RISC-V operating system built from scratch, capable of running Doom in user mode.

## Demo

> **Video:**

[![Doom](https://markdown-videos-api.jorgenkh.no/url?url=https%3A%2F%2Fyoutu.be%2FaLDibXmaqKM)](https://youtu.be/aLDibXmaqKM)

— Doom running natively in user space on TauCeti OS.

## Features

### Architecture
- **RISC-V 64-bit (RV64)** target with SV39 3-level paging
- **Higher-half kernel** design with HHDM (Higher Half Direct Map)
- **UEFI boot** via the Limine bootloader
- **Multi-core support** (configurable, default 4 cores)
- Runs on **QEMU** RISC-V emulation

### Memory Management
- Frame-based physical memory allocator (pAllocFrame / pFreeFrame)
- SV39 virtual memory with separate user and supervisor address spaces
- Dynamic kernel heap via vmalloc / vfree
- DMA-capable allocation with alignment constraints
- PMP (Physical Memory Protection) support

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
- Supported operations: open, close, read, write, lseek, stat, fstat, mkdir, rmdir, readdir, link, unlink, symlink, readlink, rename
- Full POSIX permission bits (rwx user/group/other), setuid, setgid, sticky

### Ext2 Filesystem
- Complete ext2 implementation: superblock, block group descriptors, inode table
- Direct, single-indirect, double-indirect, and triple-indirect block addressing
- All file types: regular files, directories, symlinks, character/block devices, FIFOs, sockets
- Bitmap-based block and inode allocation tracking

### Device Drivers

| Driver | Description |
|--------|-------------|
| **VirtIO Block** | Full VirtIO spec driver — descriptor tables, available/used rings, interrupt notification |
| **PCI Bus** | Device enumeration, BAR mapping (32/64-bit), capability iteration (MSI, MSI-X, PCIe) |
| **Block Device** | Generic IBlockDevice interface with MBR partition table parsing |
| **Bochs Display** | Direct framebuffer pixel access for graphics output |

### System Calls

| Syscall | Number | Description |
|---------|--------|-------------|
| SYS_EXIT | 0 | Terminate process |
| SYS_WRITE | 1 | Write to file descriptor |
| SYS_FRAMEBUFFER_INFO | 2 | Query framebuffer geometry |
| SYS_SLEEP | 3 | Sleep for N milliseconds |
| SYS_TICKS | 4 | Read current timer tick count |
| SYS_OPEN | 5 | Open a file |
| SYS_CLOSE | 6 | Close a file descriptor |
| SYS_READ_FILE | 7 | Read from a file |
| SYS_LSEEK | 8 | Seek within a file |

### Program Loading
- **ELF loader**: 32/64-bit ELF, program header parsing, LOAD segment mapping
- **Flat binary loader**: simple alternative for early-stage programs
- Automatic allocation and mapping of text, data, BSS, rodata, and stack segments

### User-Space Library
- Inline assembly syscall wrappers (ecall) for RV64
- File I/O: tc_open, tc_close, tc_read_file, tc_lseek
- Graphics: get_framebuffer_info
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

## Building
```
cmake -B build
cmake --build build
```


Requires a RISC-V cross-compiler toolchain and QEMU with RISC-V support.

## Running
```
sudo cmake --build build --target=Boot
`````

This launches QEMU with the generated TauCeti.iso.