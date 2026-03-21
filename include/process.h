#pragma once
#include "stddef.h"
#include "mmu.h"

#define PROCESS_DEFAULT_STACK_SIZE (16 * KB)
typedef enum ProcessRunState
{
    PROCESS_STATE_RUNNING,
    PROCESS_STATE_BLOCKED,
    PROCESS_STATE_READY,
    PROCESS_STATE_SLEEPING,
} ProcessRunState;

typedef enum ProcessPriority
{
    PROCESS_PRIORITY_LOW = 0,
    PROCESS_PRIORITY_NORMAL = 1,
    PROCESS_PRIORITY_HIGH = 2,
} ProcessPriority;

typedef struct ProcessInfo ProcessInfo;
typedef struct TrapFrame
{
    union {
        struct {
            // User process registers
            uint64_t ra;
            uint64_t sp;
            uint64_t gp;
            uint64_t tp;
            uint64_t t0;
            uint64_t t1;
            uint64_t t2;
            uint64_t fp;
            uint64_t s1;
            uint64_t a0;
            uint64_t a1;
            uint64_t a2;
            uint64_t a3;
            uint64_t a4;
            uint64_t a5;
            uint64_t a6;
            uint64_t a7;
            uint64_t s2;
            uint64_t s3;
            uint64_t s4;
            uint64_t s5;
            uint64_t s6;
            uint64_t s7;
            uint64_t s8;
            uint64_t s9;
            uint64_t s10;
            uint64_t s11;
            uint64_t t3;
            uint64_t t4;
            uint64_t t5;
            uint64_t t6;

            // Additional data
            PAGE *kernelStack;
            void(*syscall)(uint64_t);
            uintptr_t sepcAddress;
            ProcessInfo *process;
        };
        uint8_t padding[PAGE_SZ];
    };
} TrapFrame;

typedef struct ProcessMemRange
{
    uintptr_t startAddress;
    uintptr_t physicalAddress;
    size_t numPages;
    bool writable;
} ProcessMemRange;

typedef struct ProcessMemRangeInfo
{
    ProcessMemRange textRange;
    ProcessMemRange stackRange;
    ProcessMemRange dataRange;
    ProcessMemRange bssRange;
    ProcessMemRange roDataRange;
} ProcessMemRangeInfo;

typedef struct ProcessInfo
{
    ProcessPriority priority;
    ProcessRunState runState;
    size_t pid;
    uintptr_t entryPoint;
    uint64_t wakeTime;
    PageTable *pageTable;
    TrapFrame *trapFrame;
    ProcessMemRangeInfo memRanges;
} ProcessInfo;

void processSetFramebuffer(uintptr_t physAddr, size_t size);
ProcessInfo *createProcess(ProcessMemRangeInfo *processMemoryRanges, uintptr_t entryPoint);
TCStatus tryCreateProcessFromFlatBinary(char *path, ProcessInfo *outProc);
TCStatus tryCreateProcessFromELF(char *path, ProcessInfo *outProc);
void destroyProcess(ProcessInfo *process);