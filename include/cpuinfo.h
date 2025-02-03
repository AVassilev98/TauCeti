#pragma once
#include "stdint.h"
#include "devicetree.h"

typedef struct
{
    uint32_t numCores;
    uint32_t timebase;
} CPUInfo;

CPUInfo *tryCreateCpuInfo(DeviceTree *deviceTree);
CPUInfo *getCpuInfo();