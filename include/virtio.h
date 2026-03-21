#pragma once
#include "kalloc.h"
#include "pci.h"
#include "stddef.h"
#include "utils.h"
#include "block-device.h"

#define VIRTIO_PCI_VENDOR_ID 0x1af4
#define VIRTIO_PCI_DEVICE_ID 0x1000

#define VIRTIO_PCI_NETWORK_CARD_DEVICE_ID    0x1000
#define VIRTIO_PCI_BLOCK_DEVICE_ID           0x1001
#define VIRTIO_PCI_MEM_BALLOONING_DEVICE_ID  0x1002
#define VIRTIO_PCI_CONSOLE_DEVICE_ID         0x1003
#define VIRTIO_PCI_SCSI_HOST_DEVICE_ID       0x1004
#define VIRTIO_PCI_ENTROPY_SOURCE_DEVICE_ID  0x1005
#define VIRTIO_PCI_9P_TRANSPORT_DEVICE_ID    0x1009

#define VIRTQ_DESC_F_NEXT   1 
/* This marks a buffer as device write-only (otherwise device read-only). */ 
#define VIRTQ_DESC_F_WRITE     2 
/* This means the buffer contains a list of buffer descriptors. */ 
#define VIRTQ_DESC_F_INDIRECT   4 

#define VIRTIO_BLK_T_IN   0
#define VIRTIO_BLK_T_OUT  1

#define VIRTIO_BLK_REQ_HEADER_SIZE 16
#define VIRTIO_BLK_REQ_FOOTER_SIZE 1

typedef struct VirtIOBlkReq  {
    uint32_t type;
    uint32_t reserved;
    uint64_t sector;
    uint8_t status;
} __attribute__((packed)) VirtIOBlkReq;

typedef enum VirtIODeviceType
{
    VIRTIO_DEVICE_TYPE_NETWORK_CARD = 1,
    VIRTIO_DEVICE_TYPE_BLOCK = 2,
    VIRTIO_DEVICE_TYPE_MEM_BALLOONING = 3,
    VIRTIO_DEVICE_TYPE_CONSOLE = 4,
    VIRTIO_DEVICE_TYPE_SCSI_HOST = 5,
    VIRTIO_DEVICE_TYPE_ENTROPY_SOURCE = 6,
    VIRTIO_DEVICE_TYPE_TRANSPORT = 7,
} VirtIODeviceType;

typedef enum VirtioPCICapType {
    VIRTIO_PCI_CAP_COMMON_CFG   = 1,  // Common configuration
    VIRTIO_PCI_CAP_NOTIFY_CFG   = 2,  // Notifications
    VIRTIO_PCI_CAP_ISR_CFG      = 3,  // ISR Status
    VIRTIO_PCI_CAP_DEVICE_CFG   = 4,  // Device-specific configuration
    VIRTIO_PCI_CAP_PCI_CFG      = 5   // PCI configuration access
} VirtioPCICapType;

typedef struct __attribute__((packed)) VirtIOPciCapabilitiesNodeData { 
    uint8_t type;        /* Identifies the structure. */ 
    uint8_t bar;         /* Where to find it. */ 
    uint8_t padding[3];  /* Pad to full dword. */ 
    uint32_t offset;     /* Offset within bar. */ 
    uint32_t length;     /* Length of the structure, in bytes. */
    uint8_t data[];
} VirtIOPciCapabilitiesNodeData;

typedef struct VirtIOPciCommonConfig { 
    /* About the whole device. */ 
    uint32_t deviceFeatureSelect;    /* read-write */ 
    uint32_t deviceFeature;          /* read-only for driver */ 
    uint32_t driverFeatureSelect;    /* read-write */ 
    uint32_t driverFeature;          /* read-write */ 
    uint16_t configMsixVector;       /* read-write */ 
    uint16_t numQueues;              /* read-only for driver */ 
    uint8_t deviceStatus;            /* read-write */ 
    uint8_t configGeneration;        /* read-only for driver */ 

    /* About a specific virtqueue. */ 
    uint16_t queueSelect;            /* read-write */ 
    uint16_t queueSize;              /* read-write */ 
    uint16_t queueMsixVector;        /* read-write */ 
    uint16_t queueEnable;            /* read-write */ 
    uint16_t queueNotifyOff;         /* read-only for driver */ 
    uint64_t queueDesc;              /* read-write */ 
    uint64_t queueDriver;            /* read-write */ 
    uint64_t queueDevice;            /* read-write */ 
    uint16_t queueNotifyData;        /* read-only for driver */ 
    uint16_t queueReset;             /* read-write */ 
} VirtIOPciCommonConfig;

typedef struct VirtIOBlkConfig { 
    uint64_t capacity; 
    uint32_t sizeMax; 
    uint32_t segMax; 

    struct VirtIOBlkGeometry { 
        uint16_t cylinders; 
        uint8_t heads; 
        uint8_t sectors; 
    } geometry; 

    uint32_t blkSize; 

    struct VirtIOBlkTopology { 
        // # of logical blocks per physical block (log2) 
        uint8_t physicalBlockExp; 
        // offset of first aligned logical block 
        uint8_t alignmentOffset; 
        // suggested minimum I/O size in blocks 
        uint16_t minIoSize; 
        // optimal (suggested maximum) I/O size in blocks 
        uint32_t optIoSize; 
    } topology; 

    uint8_t writeback; 
    uint8_t unused0[3]; 
    uint32_t maxDiscardSectors; 
    uint32_t maxDiscardSeg; 
    uint32_t discardSectorAlignment; 
    uint32_t maxWriteZeroesSectors; 
    uint32_t maxWriteZeroesSeg; 
    uint8_t writeZeroesMayUnmap; 
    uint8_t unused1[3]; 
} VirtIOBlkConfig;

typedef struct VirtIOQueueDescriptor
{
    uint64_t addr;   // Guest physical address of the buffer
    uint32_t len;    // Length of the buffer
    uint16_t flags;  // Flags (see below)
    uint16_t next;   // Index of the next descriptor in the chain
} VirtIODescriptor;

typedef struct VirtIOQueueAvailableRing {
    uint16_t flags;
    uint16_t idx;
    uint16_t ring[]; // Indexes into the descriptor table
} VirtIOQueueAvailableRing;

typedef struct VirtIOQueueUsedElem
{
    uint32_t id;
    uint32_t len;
} VirtIOQueueUsedElem;
typedef struct VirtIOQueueUsedRing {
    uint16_t flags;
    uint16_t idx;
    VirtIOQueueUsedElem ring[]; // Indexes into the descriptor table
} VirtIOQueueUsedRing;

typedef struct VirtIOQueue
{
    size_t queueSize;

    MemoryDescriptor headerPoolDesc;
    VirtIOBlkReq *headerPool;

    MemoryDescriptor statusPoolDesc;
    volatile uint8_t *statusPool;

    MemoryDescriptor virtIODescriptorTableMemDesc;
    VirtIODescriptor *descriptorTable;

    MemoryDescriptor virtIOAvailQueueMemDesc;
    volatile VirtIOQueueAvailableRing *availableRing;

    MemoryDescriptor virtIOUsedQueueMemDesc;
    volatile VirtIOQueueUsedRing *usedRing;

    uint16_t *notifyAddr;
    uint16_t lastUsedIndex;
    uint16_t descriptorFreeIdx;
} VirtIOQueue;

typedef struct VirtIOPciNotifyConfig
{
    uint8_t *baseAddr;
    uint32_t length;
    uint32_t notifyOffMultiplier;
} VirtIOPciNotifyConfig;

typedef struct VirtIOPciISRConfig
{
    volatile uint8_t *baseAddr;
    uint32_t length;
} VirtIOPciISRConfig;

#define MAX_NUM_VIRT_IO_QUEUES 8
typedef struct VirtIODevice
{
    VirtIODeviceType deviceType;
    PCIDevice *device;
    volatile VirtIOPciCommonConfig *commonConfig;
    VirtIOPciNotifyConfig notifyConfig;
    VirtIOPciISRConfig isrConfig;
    volatile void *deviceConfig;

    size_t numQueues;
    VirtIOQueue queues[MAX_NUM_VIRT_IO_QUEUES];
} VirtIODevice;

#define MAX_VIRT_IO_DEVICES 64
typedef struct VirtIODeviceGroup
{
    VirtIODevice *virtIODevices[MAX_VIRT_IO_DEVICES];
    size_t deviceCount;
} VirtIODeviceGroup;

TCStatus virtIODeviceGroupInitialize();
VirtIODeviceGroup *getVirtIODeviceGroup();
TCStatus bindVirtIOBlockDevice(IBlockDevice *fnTable, VirtIODevice *device);


#define VIRTIO_PCI_INPUT_DEVICE_ID  0x1052u
typedef struct {
    uint16_t type;
    uint16_t code;
    uint32_t value;
} __attribute__((packed)) VirtIOInputEvent;
TCStatus virtIOKeyboardDeviceInit(void);
size_t virtIOKeyboardRead(VirtIOInputEvent *events, size_t maxCount);
