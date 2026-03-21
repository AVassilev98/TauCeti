#include "virtio.h"
#include "block-device.h"
#include "mmu.h"
#include "pci.h"
#include "kalloc.h"
#include "regutils.h"
#include "utils.h"
#include "FCL_memory.h"

#define VIRTIO_DEVICE_STATUS_RESET          0UL
#define VIRTIO_DEVICE_STATUS_ACK            BIT_SET(0)
#define VIRTIO_DEVICE_STATUS_DRIVER         BIT_SET(1)
#define VIRTIO_DEVICE_STATUS_DRIVER_OK      BIT_SET(2)
#define VIRTIO_DEVICE_STATUS_FEATURES_OK    BIT_SET(3)
#define VIRTIO_DEVICE_STATUS_NEEDS_RESET    BIT_SET(6)
#define VIRTIO_DEVICE_STATUS_FAILED         BIT_SET(7)

VirtIODeviceGroup s_deviceList = {};
VirtIODeviceGroup *getVirtIODeviceGroup() { return &s_deviceList; }

static TCStatus virtIOPCIDeviceVirtQueueInit(VirtIODevice *device, uint8_t queueIdx)
{
    CHECK_OR_RETURN_VAL(queueIdx < MAX_NUM_VIRT_IO_QUEUES, STATUS_INVALID_ARG, "Queue select %d out of range\n", queueIdx);
    device->commonConfig->queueSelect = queueIdx;
    MEMBAR();

    VirtIOQueue *queue = &device->queues[queueIdx];
    queue->queueSize = device->commonConfig->queueSize;
    queue->virtIODescriptorTableMemDesc = (MemoryDescriptor){
        .size = queue->queueSize * sizeof(MemoryDescriptor),
        .alignment = PAGE_SZ,
    };
    queue->virtIOAvailQueueMemDesc = (MemoryDescriptor){
        .size = queue->queueSize * sizeof(uint16_t) + sizeof(VirtIOQueueAvailableRing),
        .alignment = PAGE_SZ,
    };
    queue->virtIOUsedQueueMemDesc = (MemoryDescriptor){
        .size = queue->queueSize * sizeof(VirtIOQueueUsedElem) + sizeof(VirtIOQueueUsedRing),
        .alignment = PAGE_SZ,
    };
    queue->headerPoolDesc = (MemoryDescriptor){
        .size = queue->queueSize * sizeof(VirtIOBlkReq),
        .alignment = PAGE_SZ,
    };
    queue->statusPoolDesc = (MemoryDescriptor){
        .size = queue->queueSize * sizeof(uint8_t),
        .alignment = PAGE_SZ,
    };

    
    CHECK_OR_RETURN_VAL(pAllocMemDescriptor(&queue->virtIODescriptorTableMemDesc) == STATUS_OK, STATUS_BAD_ALLOC, "Failed to allocate descriptor table memdesc\n");
    CHECK_OR_RETURN_VAL(pAllocMemDescriptor(&queue->virtIOAvailQueueMemDesc) == STATUS_OK, STATUS_BAD_ALLOC, "Failed to allocate avail queue memdesc\n");
    CHECK_OR_RETURN_VAL(pAllocMemDescriptor(&queue->virtIOUsedQueueMemDesc) == STATUS_OK, STATUS_BAD_ALLOC, "Failed to allocate used queue memdesc\n");
    CHECK_OR_RETURN_VAL(pAllocMemDescriptor(&queue->headerPoolDesc) == STATUS_OK, STATUS_BAD_ALLOC, "Failed to allocate header pool\n");
    CHECK_OR_RETURN_VAL(pAllocMemDescriptor(&queue->statusPoolDesc) == STATUS_OK, STATUS_BAD_ALLOC, "Failed to allocate status pool\n");

    queue->notifyAddr = (uint16_t *)(device->notifyConfig.baseAddr + device->commonConfig->queueNotifyOff * device->notifyConfig.notifyOffMultiplier);
    queue->descriptorTable = (VirtIODescriptor *)queue->virtIODescriptorTableMemDesc.virtualAddr;
    queue->availableRing = (VirtIOQueueAvailableRing *)queue->virtIOAvailQueueMemDesc.virtualAddr;
    *queue->availableRing = (VirtIOQueueAvailableRing) {
        .flags = 0,
        .idx = 0,
    };

    queue->usedRing = (VirtIOQueueUsedRing *)queue->virtIOUsedQueueMemDesc.virtualAddr;
    *queue->usedRing = (VirtIOQueueUsedRing) {
        .flags = 0,
        .idx = 0,
    };

    queue->headerPool = (VirtIOBlkReq *)queue->headerPoolDesc.virtualAddr;
    queue->statusPool = (uint8_t *)queue->statusPoolDesc.virtualAddr;

    queue->lastUsedIndex = 0;
    queue->descriptorFreeIdx = 1;

    device->commonConfig->queueSize     = queue->queueSize;
    device->commonConfig->queueDesc     = queue->virtIODescriptorTableMemDesc.physicalAddr;
    device->commonConfig->queueDriver   = queue->virtIOAvailQueueMemDesc.physicalAddr;
    device->commonConfig->queueDevice   = queue->virtIOUsedQueueMemDesc.physicalAddr;
    device->commonConfig->queueEnable   = 1;
    MEMBAR();

    return STATUS_OK;
}

static TCStatus virtIOBlockDeviceInit(VirtIODevice *virtIODevice)
{
    virtIODevice->commonConfig->deviceStatus = VIRTIO_DEVICE_STATUS_DRIVER;
    MEMBAR();

    virtIODevice->commonConfig->deviceFeatureSelect = 0;
    virtIODevice->commonConfig->driverFeatureSelect = 0;

    virtIODevice->commonConfig->deviceStatus = VIRTIO_DEVICE_STATUS_FEATURES_OK;
    MEMBAR();
    CHECK_OR_RETURN_VAL(virtIODevice->commonConfig->deviceStatus & VIRTIO_DEVICE_STATUS_FEATURES_OK, STATUS_INVALID_STATE, "Feature ack failed!\n");

    VirtIOBlkConfig *blockConfig = (VirtIOBlkConfig *)virtIODevice->deviceConfig;
    printf("Block size: %08x\n", blockConfig->blkSize);
    printf("Capacity: %08x\n", blockConfig->capacity);
    printf("Cylinders: %08x\n", blockConfig->geometry.cylinders);
    printf("Sectors: %08x\n", blockConfig->geometry.sectors);
    printf("Heads: %08x\n", blockConfig->geometry.heads);

    return STATUS_OK;
}

static TCStatus virtIOBlockDeviceRead(VirtIODevice *device, size_t sectorIdx, uint8_t *buf, size_t numSectors);
static TCStatus virtIOBlockDeviceWrite(VirtIODevice *device, size_t sectorIdx, uint8_t *buf, size_t numSectors);
static TCStatus virtIOBlockDeviceFlush(VirtIODevice *device);

static TCStatus virtIOPCIDeviceInit(VirtIODevice *virtIODevice, PCIDevice *pciDevice)
{
    if (!virtIODevice || !pciDevice)
    {
        return STATUS_INVALID_ARG;
    }

    virtIODevice->deviceType = (VirtIODeviceType)(pciDevice->pciConfig->deviceID - VIRTIO_PCI_DEVICE_ID + 1);

    PCIDeviceCapIterator *iterator = pciDeviceGetCapabilityDataIterator(pciDevice);
    while (!pciDeviceCapIteratorEnd(iterator))
    {
        PCICapabilityNode *dataNode = pciDeviceCapIteratorGetData(iterator);
        printf("Type: %d Next: %d Len: %d\n", dataNode->capabilityID, dataNode->next, dataNode->capabilityLen);

        if (dataNode->capabilityID == PCI_CAPABILITY_ID_VENDOR_SPECIFIC)
        {
            VirtIOPciCapabilitiesNodeData *nodeData = (VirtIOPciCapabilitiesNodeData *)dataNode->data;

            printf("NodeData Type: %d, Bar: %d, Length: %d, Offset: %d\n", nodeData->type, nodeData->bar, nodeData->length, nodeData->offset);
            pciControllerDeviceMapBar(pciControllerGet(), pciDevice, nodeData->bar);
            switch (nodeData->type)
            {
                case VIRTIO_PCI_CAP_COMMON_CFG:
                    virtIODevice->commonConfig = (VirtIOPciCommonConfig *)pciDeviceReadBarOffset(pciDevice, nodeData->bar, nodeData->offset);
                    break;
                case VIRTIO_PCI_CAP_NOTIFY_CFG:
                    virtIODevice->notifyConfig.notifyOffMultiplier = *(uint32_t *)nodeData->data;
                    virtIODevice->notifyConfig.baseAddr = (uint8_t *)pciDeviceReadBarOffset(pciDevice, nodeData->bar, nodeData->offset);
                    virtIODevice->notifyConfig.length = nodeData->length;
                    break;
                case VIRTIO_PCI_CAP_ISR_CFG:
                    virtIODevice->isrConfig.baseAddr = (uint8_t *)pciDeviceReadBarOffset(pciDevice, nodeData->bar, nodeData->offset);
                    virtIODevice->notifyConfig.length = nodeData->length;
                    break;
                case VIRTIO_PCI_CAP_DEVICE_CFG:
                    virtIODevice->deviceConfig = (uint8_t *)pciDeviceReadBarOffset(pciDevice, nodeData->bar, nodeData->offset);
                    break;
                default:
                    printf("Ignoring unrecognized PCI CAP type: %08x\n", nodeData->type);
                    break;
            }
        }
        iterator = pciDeviceCapIteratorNext(pciDevice, iterator);
    }

    virtIODevice->commonConfig->deviceStatus = VIRTIO_DEVICE_STATUS_RESET;
    MEMBAR();
    virtIODevice->commonConfig->deviceStatus = VIRTIO_DEVICE_STATUS_ACK;
    MEMBAR();

    switch(virtIODevice->deviceType)
    {
        case VIRTIO_DEVICE_TYPE_BLOCK:
            CHECK_OR_RETURN_VAL(virtIOBlockDeviceInit(virtIODevice) == STATUS_OK, STATUS_INVALID_STATE, "Failed to init block device\n");
            break;
        default:
            printf("VirtIO device type: %08x is not supported!\n", virtIODevice->deviceType);
            virtIODevice->commonConfig->deviceStatus = VIRTIO_DEVICE_STATUS_FAILED;
            MEMBAR();
            return STATUS_UNSUPPORTED;
    }

    virtIODevice->numQueues = virtIODevice->commonConfig->numQueues;
    for (size_t i = 0; i < virtIODevice->numQueues; i++)
    {
        virtIOPCIDeviceVirtQueueInit(virtIODevice, i);
    }

    virtIODevice->commonConfig->deviceStatus = VIRTIO_DEVICE_STATUS_DRIVER_OK;
    MEMBAR();

    MemoryDescriptor memDesc = (MemoryDescriptor){
        .size = PAGE_SZ,
        .alignment = PAGE_SZ,
    };
    CHECK_OR_RETURN_VAL(pAllocMemDescriptor(&memDesc) == STATUS_OK, STATUS_BAD_ALLOC, "Failed to allocate descriptor table memdesc\n");
    uint8_t *buf = (uint8_t *)memDesc.virtualAddr;
    *buf = 0xAB;
    // virtIOBlockDeviceWrite(virtIODevice, 2096, buf, 1);
    // virtIOBlockDeviceFlush(virtIODevice);

    // virtIOBlockDeviceRead(virtIODevice, 2096, buf, 1);
    // virtIOBlockDeviceFlush(virtIODevice);

    return STATUS_OK;
}

TCStatus virtIODeviceGroupInitialize()
{
    VirtIODeviceGroup *deviceList = getVirtIODeviceGroup();
    PCIController *controller = pciControllerGet();
    size_t pciDeviceCount = 0;
    pciControllerFindDevice(controller,VIRTIO_PCI_VENDOR_ID,  VIRTIO_PCI_BLOCK_DEVICE_ID, NULL, &pciDeviceCount);
    PCIDevice *pciDeviceArray = (PCIDevice *)vmalloc(sizeof(PCIDevice *) * pciDeviceCount);
    pciControllerFindDevice(controller,VIRTIO_PCI_VENDOR_ID,  VIRTIO_PCI_BLOCK_DEVICE_ID, &pciDeviceArray, &pciDeviceCount);

    VirtIODevice *virtIODeviceArray = vmalloc(sizeof(VirtIODevice) * pciDeviceCount);
    for (size_t i = 0; i < pciDeviceCount; i++)
    {
        CHECK_OK_OR_CONTINUE(virtIOPCIDeviceInit(&virtIODeviceArray[i], &pciDeviceArray[i]), "Failed to init PCI virtIO device %d\n", i);
        deviceList->virtIODevices[i] = &virtIODeviceArray[i];
        deviceList->deviceCount++;
    }


    return STATUS_OK;
}

static TCStatus virtIODeviceGeometryGet(VirtIODevice *device, BlockDeviceGeometry *geometry)
{
    CHECK_OR_RETURN_VAL(device != NULL, STATUS_INVALID_ARG, "Null device ptr\n");
    CHECK_OR_RETURN_VAL(geometry != NULL, STATUS_INVALID_ARG, "Null geometry ptr\n");

    VirtIOBlkConfig *config = (VirtIOBlkConfig *)device->deviceConfig;
    *geometry = (BlockDeviceGeometry){
        .capacity = config->capacity,
        .sectorSize = 512,
        .numSectors = config->capacity,
        .cylinders = config->geometry.cylinders,
        .heads = config->geometry.heads
    };

    return STATUS_OK;
}

static TCStatus virtIODeviceRequestDescriptor(VirtIODevice *device, uint32_t queueIdx, uint16_t count, uint16_t *desc)
{
    CHECK_OR_RETURN_VAL(device != NULL, STATUS_INVALID_ARG, "Null device!\n");
    CHECK_OR_RETURN_VAL(queueIdx < device->numQueues, STATUS_INVALID_ARG, "Queue index out of bounds!\n");
    VirtIOQueue *queue = &device->queues[queueIdx];
    CHECK_OR_RETURN_VAL(queue->descriptorFreeIdx + count < queue->queueSize, STATUS_RESOURCE_UNAVAILABLE, "Not enough free descriptors!\n");

    *desc = queue->descriptorFreeIdx;
    queue->descriptorFreeIdx += count;
    return STATUS_OK;
}

static TCStatus virtIOBlockDeviceParseDescriptorChain(VirtIODevice *device, uint16_t queueIdx, uint16_t usedIdx)
{
    TCStatus status = STATUS_OK;
    CHECK_OR_RETURN_VAL(device != NULL, STATUS_INVALID_ARG, "Null VirtIO device!\n");
    CHECK_OR_RETURN_VAL(queueIdx < device->numQueues, STATUS_INVALID_ARG, "Queue index out of bounds!\n");

    VirtIOQueue *queue = &device->queues[queueIdx];
    volatile VirtIOQueueUsedElem *usedElem = &queue->usedRing->ring[usedIdx];
    volatile VirtIODescriptor *descriptor = &queue->descriptorTable[usedElem->id];
    BlockDeviceGeometry geometry = {};
    virtIODeviceGeometryGet(device, &geometry);

    VirtIOBlkReq *header = (VirtIOBlkReq *)vaddr((void *)descriptor->addr);
    bool writeReq = header->type & VIRTIO_BLK_T_OUT;
    uint32_t numSectors = 0;
    descriptor = &queue->descriptorTable[descriptor->next];
    while (descriptor->flags & VIRTQ_DESC_F_NEXT)
    {
        numSectors++;
        descriptor = &queue->descriptorTable[descriptor->next];
    }
    VirtIOBlkReq *hdr = (VirtIOBlkReq *)vaddr((void *)queue->descriptorTable[usedElem->id].addr);
    uint8_t *reqStatus = (uint8_t *)vaddr((void *)descriptor->addr);
    if (writeReq)
    {
        CHECK_OR_RETURN_VAL(usedElem->len == 1, STATUS_INVALID_STATE, "Expected %08x bytes written for write request. Actual %08x\n", 1, usedElem->len);
    }
    else
    {
        size_t expectedBytes = numSectors * geometry.sectorSize + 1;
        if (usedElem->len != expectedBytes)
        {
            printf("VirtIO read len mismatch: sector=%llu numSectors=%u expected=%u actual=%u\n",
                   (unsigned long long)hdr->sector, numSectors, (unsigned)expectedBytes, (unsigned)usedElem->len);
            return STATUS_INVALID_STATE;
        }
    }
    if (*reqStatus != 0)
    {
        printf("VirtIO device error: sector=%llu numSectors=%u reqStatus=%u\n",
               (unsigned long long)hdr->sector, numSectors, (unsigned)*reqStatus);
        status = STATUS_INVALID_STATE;
    }
    return status;
}

static TCStatus virtIODeviceQueueWfi(VirtIODevice *device, uint32_t queueIdx, uint16_t *startIdx, uint16_t *numReady)
{
    CHECK_OR_RETURN_VAL(device != NULL, STATUS_INVALID_ARG, "Null device!\n");
    CHECK_OR_RETURN_VAL(queueIdx < device->numQueues, STATUS_INVALID_ARG, "Queue index out of bounds!\n");

    TCStatus status = STATUS_OK;
    VirtIOQueue *queue = &device->queues[queueIdx];

    *startIdx = queue->lastUsedIndex;
    while (queue->lastUsedIndex != queue->availableRing->idx)
    {
        queue->lastUsedIndex = queue->usedRing->idx;
    }
    *numReady = queue->lastUsedIndex - *startIdx;
    queue->descriptorFreeIdx = 0;
    return status;
}

static TCStatus virtIOBlockDeviceFlush(VirtIODevice *device)
{
    MEMBAR();
    *device->queues[0].notifyAddr = 0; // queue index

    uint16_t usedStartIdx = 0;
    uint16_t numUsed = 0;
    CHECK_OR_RETURN_VAL(virtIODeviceQueueWfi(device, 0, &usedStartIdx, &numUsed) == STATUS_OK, STATUS_INVALID_STATE, "Failed to wait for idle!\n");

    for (uint16_t i = 0; i < numUsed; i++)
    {
        uint16_t ringIdx = (usedStartIdx + i) % device->queues[0].queueSize;
        CHECK_OR_RETURN_VAL(virtIOBlockDeviceParseDescriptorChain(device, 0, ringIdx) == STATUS_OK, STATUS_INVALID_STATE, "Descriptor chain parse has an error status\n");
    }

    return STATUS_OK;
}

typedef enum RequestType
{
    VIRTIO_REQ_TYPE_READ,
    VIRTIO_REQ_TYPE_WRITE,
} RequestType;

static TCStatus virtIOBlockDeviceEnqueueRequest(VirtIODevice *device, size_t sectorIdx, uint8_t *buf, size_t numSectors, RequestType reqType)
{
    CHECK_OR_RETURN_VAL(device != NULL, STATUS_INVALID_ARG, "Device is nullptr\n");
    CHECK_OR_RETURN_VAL(buf != NULL, STATUS_INVALID_ARG, "Output buffer is nullptr\n");
    if (numSectors == 0)
    {
        return STATUS_OK;
    }

    BlockDeviceGeometry geometry = {};
    virtIODeviceGeometryGet(device, &geometry);
    CHECK_OR_RETURN_VAL((uintptr_t)buf % geometry.sectorSize == 0, STATUS_INVALID_ARG, "buffer %p is not aligned to sector size: %08x\n", buf, geometry.sectorSize);
    CHECK_OR_RETURN_VAL(sectorIdx < geometry.numSectors, STATUS_INVALID_ARG, "Requesting a read to a sector which is out of range\n");

    TCStatus status = STATUS_OK;
    size_t descriptorsNeeded = 2 + numSectors;
    uint16_t descriptorIdx = 0;
    CHECK_OR_RETURN_VAL(virtIODeviceRequestDescriptor(device, 0, descriptorsNeeded, &descriptorIdx) == STATUS_OK,
        STATUS_RESOURCE_UNAVAILABLE,
        "Could not allocate enough descriptors\n");

    VirtIOQueue *queue = &device->queues[0];
    uint16_t poolIdx = queue->availableRing->idx % queue->queueSize;
    VirtIOBlkReq *req = &queue->headerPool[poolIdx];
    volatile uint8_t *reqStatus = &queue->statusPool[poolIdx];

    *req = (VirtIOBlkReq){
        .type = reqType == VIRTIO_REQ_TYPE_READ ? VIRTIO_BLK_T_IN : VIRTIO_BLK_T_OUT,
        .reserved = 0,
        .sector = sectorIdx,
    };
    *reqStatus = 0xFF;

    uint16_t descriptorIdxIt = descriptorIdx;
    queue->descriptorTable[descriptorIdxIt] = (VirtIODescriptor){
        .addr = (uint64_t)paddr(req),
        .len = VIRTIO_BLK_REQ_HEADER_SIZE,
        .flags = VIRTQ_DESC_F_NEXT,
        .next = descriptorIdxIt + 1 
    };
    descriptorIdxIt++;
    uint16_t sectorDescriptorFlags = VIRTQ_DESC_F_NEXT;
    sectorDescriptorFlags |= reqType == VIRTIO_REQ_TYPE_READ ? VIRTQ_DESC_F_WRITE : 0;
    for (size_t i = 0; i < numSectors; i++)
    {
        size_t addressOffset = i * geometry.sectorSize;
        queue->descriptorTable[descriptorIdxIt + i] = (VirtIODescriptor){
            .addr = (uint64_t)paddr(buf + addressOffset),
            .len = geometry.sectorSize,
            .flags = sectorDescriptorFlags,
            .next = descriptorIdxIt + i + 1 
        };
    }
    descriptorIdxIt += numSectors;

    queue->descriptorTable[descriptorIdxIt] = (VirtIODescriptor){
        .addr = (uint64_t)paddr((uint8_t *)reqStatus),
        .len = VIRTIO_BLK_REQ_FOOTER_SIZE,
        .flags = VIRTQ_DESC_F_WRITE,
    };

    queue->availableRing->ring[queue->availableRing->idx % queue->queueSize] = descriptorIdx;
    MEMBAR();
    queue->availableRing->idx++;
    MEMBAR();
    return status;

}

static TCStatus virtIOBlockDeviceRead(VirtIODevice *device, size_t sectorIdx, uint8_t *buf, size_t numSectors)
{
    return virtIOBlockDeviceEnqueueRequest(device, sectorIdx, buf, numSectors,VIRTIO_REQ_TYPE_READ);
}

static TCStatus virtIOBlockDeviceWrite(VirtIODevice *device, size_t sectorIdx, uint8_t *buf, size_t numSectors)
{
    return virtIOBlockDeviceEnqueueRequest(device, sectorIdx, buf, numSectors,VIRTIO_REQ_TYPE_WRITE);
}

TCStatus bindVirtIOBlockDevice(IBlockDevice *fnTable, VirtIODevice *device)
{
    CHECK_OR_RETURN_VAL(fnTable != NULL, STATUS_INVALID_ARG, "Cannot bind VirtIO device to null function table\n");

    *fnTable = (IBlockDevice){
        .context        = device,
        .getGeometry    = (TCStatus(*)(void *context, BlockDeviceGeometry *geometry))virtIODeviceGeometryGet,
        .flush          = (TCStatus(*)(void *context))virtIOBlockDeviceFlush,
        .read           = (TCStatus(*)(void *context, size_t sectorIdx, uint8_t *buf, size_t numSectors))virtIOBlockDeviceRead,
        .write          = (TCStatus(*)(void *context, size_t sectorIdx, uint8_t *buf, size_t numSectors))virtIOBlockDeviceWrite,
    };

    return STATUS_OK;
}

static VirtIODevice  s_kbdDevice        = {};
static bool          s_kbdDeviceReady   = false;
static VirtIOInputEvent *s_kbdEventPool = NULL;
static MemoryDescriptor  s_kbdEventPoolDesc = {};

TCStatus virtIOKeyboardDeviceInit(void)
{
    PCIController *controller = pciControllerGet();

    size_t count = 0;
    pciControllerFindDevice(controller, VIRTIO_PCI_VENDOR_ID,
                            VIRTIO_PCI_INPUT_DEVICE_ID, NULL, &count);
    if (count == 0) {
        printf("virtIO keyboard: no device found\n");
        return STATUS_NOT_FOUND;
    }

    // Allocate array of PCIDevice pointers
    PCIDevice **kbdDevs = vmalloc(sizeof(PCIDevice *) * count);
    CHECK_OR_RETURN_VAL(kbdDevs != NULL, STATUS_BAD_ALLOC,
                        "virtIO keyboard: failed to alloc device ptr array\n");
    pciControllerFindDevice(controller, VIRTIO_PCI_VENDOR_ID,
                            VIRTIO_PCI_INPUT_DEVICE_ID, kbdDevs, &count);

    VirtIODevice *dev = &s_kbdDevice;
    PCIDevice    *pciDev = kbdDevs[0];
    dev->device     = pciDev;
    dev->deviceType = VIRTIO_DEVICE_TYPE_TRANSPORT; // placeholder

    // Parse VirtIO PCI capabilities and map BARs
    PCIDeviceCapIterator *it = pciDeviceGetCapabilityDataIterator(pciDev);
    while (!pciDeviceCapIteratorEnd(it)) {
        PCICapabilityNode *node = pciDeviceCapIteratorGetData(it);
        if (node->capabilityID == PCI_CAPABILITY_ID_VENDOR_SPECIFIC) {
            VirtIOPciCapabilitiesNodeData *cap =
                (VirtIOPciCapabilitiesNodeData *)node->data;
            pciControllerDeviceMapBar(controller, pciDev, cap->bar);
            switch (cap->type) {
                case VIRTIO_PCI_CAP_COMMON_CFG:
                    dev->commonConfig = (VirtIOPciCommonConfig *)
                        pciDeviceReadBarOffset(pciDev, cap->bar, cap->offset);
                    break;
                case VIRTIO_PCI_CAP_NOTIFY_CFG:
                    dev->notifyConfig.notifyOffMultiplier = *(uint32_t *)cap->data;
                    dev->notifyConfig.baseAddr = (uint8_t *)
                        pciDeviceReadBarOffset(pciDev, cap->bar, cap->offset);
                    dev->notifyConfig.length = cap->length;
                    break;
                case VIRTIO_PCI_CAP_ISR_CFG:
                    dev->isrConfig.baseAddr = (volatile uint8_t *)
                        pciDeviceReadBarOffset(pciDev, cap->bar, cap->offset);
                    dev->isrConfig.length = cap->length;
                    break;
                case VIRTIO_PCI_CAP_DEVICE_CFG:
                    dev->deviceConfig = pciDeviceReadBarOffset(pciDev,
                                                               cap->bar,
                                                               cap->offset);
                    break;
                default:
                    break;
            }
        }
        it = pciDeviceCapIteratorNext(pciDev, it);
    }

    CHECK_OR_RETURN_VAL(dev->commonConfig != NULL, STATUS_INVALID_STATE,
                        "virtIO keyboard: no common config found\n");

    // Reset → ACK → DRIVER
    dev->commonConfig->deviceStatus = VIRTIO_DEVICE_STATUS_RESET;
    MEMBAR();
    dev->commonConfig->deviceStatus = VIRTIO_DEVICE_STATUS_ACK
                                    | VIRTIO_DEVICE_STATUS_DRIVER;
    MEMBAR();

    // Negotiate no features for basic input
    dev->commonConfig->deviceFeatureSelect = 0;
    dev->commonConfig->driverFeatureSelect = 0;
    dev->commonConfig->driverFeature       = 0;
    dev->commonConfig->deviceStatus        = VIRTIO_DEVICE_STATUS_ACK
                                           | VIRTIO_DEVICE_STATUS_DRIVER
                                           | VIRTIO_DEVICE_STATUS_FEATURES_OK;
    MEMBAR();
    CHECK_OR_RETURN_VAL(
        dev->commonConfig->deviceStatus & VIRTIO_DEVICE_STATUS_FEATURES_OK,
        STATUS_INVALID_STATE, "virtIO keyboard: FEATURES_OK not set\n");

    // Initialise queue 0 (eventq) using the shared helper
    dev->numQueues = 1;
    CHECK_OR_RETURN_VAL(
        virtIOPCIDeviceVirtQueueInit(dev, 0) == STATUS_OK,
        STATUS_INVALID_STATE, "virtIO keyboard: queue init failed\n");

    VirtIOQueue *q = &dev->queues[0];

    // Allocate a pool of event buffers and hand them all to the device
    s_kbdEventPoolDesc = (MemoryDescriptor){
        .size      = q->queueSize * sizeof(VirtIOInputEvent),
        .alignment = PAGE_SZ,
    };
    CHECK_OR_RETURN_VAL(
        pAllocMemDescriptor(&s_kbdEventPoolDesc) == STATUS_OK,
        STATUS_BAD_ALLOC, "virtIO keyboard: failed to alloc event pool\n");

    s_kbdEventPool = (VirtIOInputEvent *)s_kbdEventPoolDesc.virtualAddr;
    FCL_memset(s_kbdEventPool, 0, q->queueSize * sizeof(VirtIOInputEvent));

    // Populate descriptors and available ring (all device-write buffers)
    for (uint16_t i = 0; i < (uint16_t)q->queueSize; i++) {
        q->descriptorTable[i] = (VirtIODescriptor){
            .addr  = (uint64_t)paddr(&s_kbdEventPool[i]),
            .len   = sizeof(VirtIOInputEvent),
            .flags = VIRTQ_DESC_F_WRITE,
            .next  = 0,
        };
        q->availableRing->ring[i] = i;
    }
    q->availableRing->idx  = (uint16_t)q->queueSize;
    q->descriptorFreeIdx   = (uint16_t)q->queueSize;
    q->lastUsedIndex       = 0;
    MEMBAR();

    dev->commonConfig->deviceStatus = VIRTIO_DEVICE_STATUS_ACK
                                    | VIRTIO_DEVICE_STATUS_DRIVER
                                    | VIRTIO_DEVICE_STATUS_FEATURES_OK
                                    | VIRTIO_DEVICE_STATUS_DRIVER_OK;
    MEMBAR();

    // Kick the eventq so the device knows buffers are ready
    *q->notifyAddr = 0;
    MEMBAR();

    s_kbdDeviceReady = true;
    printf("virtIO keyboard: ready (%zu event slots)\n", q->queueSize);
    return STATUS_OK;
}

size_t virtIOKeyboardRead(VirtIOInputEvent *events, size_t maxCount)
{
    if (!s_kbdDeviceReady || !events || maxCount == 0) { return 0; }

    VirtIOQueue *q     = &s_kbdDevice.queues[0];
    size_t       count = 0;

    while (count < maxCount && q->lastUsedIndex != q->usedRing->idx) {
        uint16_t ringIdx = q->lastUsedIndex % (uint16_t)q->queueSize;
        uint32_t descId  = q->usedRing->ring[ringIdx].id;

        events[count++] = s_kbdEventPool[descId];

        // Recycle the descriptor back into the available ring
        uint16_t availIdx = q->availableRing->idx % (uint16_t)q->queueSize;
        q->availableRing->ring[availIdx] = (uint16_t)descId;
        MEMBAR();
        q->availableRing->idx++;
        MEMBAR();

        q->lastUsedIndex++;
    }

    if (count > 0) {
        // Notify the device that we've refilled the available ring
        *q->notifyAddr = 0;
        MEMBAR();
    }

    return count;
}
