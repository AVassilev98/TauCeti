#include "cpuinfo.h"
#include "devicetree.h"
#include "stdbool.h"
#include "stddef.h"
#include "utils.h"
#include "printf.h"

static CPUInfo cpuInfo;

CPUInfo *tryCreateCpuInfo(DeviceTree *deviceTree)
{
    CHECK_OR_RETURN_VAL(deviceTree != NULL, NULL, "Passing in nullptr for device tree\n");
    DeviceNode *cpuNode = deviceTreeFindNode(deviceTree, "cpus");
    CHECK_OR_RETURN_VAL(deviceTree != NULL, NULL, "Could not find \"cpus\" node in device tree\n");
    DeviceNodeProperty *prop = deviceNodeFindProperty(cpuNode, "timebase-frequency");
    CHECK_OR_RETURN_VAL(deviceTree != NULL, NULL, "Could not find \"timebase-frequency\" property in cpus node\n");

    cpuInfo.timebase = prop->u32;
    cpuInfo.numCores = 1;
    return &cpuInfo;
}

CPUInfo *getCpuInfo()
{
    return &cpuInfo;
}
