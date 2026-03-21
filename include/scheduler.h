#pragma once
#include "process.h"

void schedule();
void initScheduler();
void schedulerAddProcess(ProcessInfo *process);
ProcessInfo *schedulerGetCurrentProcess();
void schedulerTerminateCurrentProcess(void);
