#pragma once
#include "stdint.h"

#define MACHINE_HART_ID                                             mhartid

#define SUPERVISOR_ADDRESS_TRANSLATION_PROTECTION                   satp
#define SUPERVISOR_ADDRESS_TRANSLATION_PROTECTION_PPN               43:0
#define SUPERVISOR_ADDRESS_TRANSLATION_PROTECTION_ASID              59:44
#define SUPERVISOR_ADDRESS_TRANSLATION_PROTECTION_MODE              63:60
#define SUPERVISOR_ADDRESS_TRANSLATION_PROTECTION_MODE_BARE         0
#define SUPERVISOR_ADDRESS_TRANSLATION_PROTECTION_MODE_SV32         1
#define SUPERVISOR_ADDRESS_TRANSLATION_PROTECTION_MODE_SV39         8
#define SUPERVISOR_ADDRESS_TRANSLATION_PROTECTION_MODE_SV48         9

#define VIRTUAL_ADDRESS_SV39                                        uint64_t
#define VIRTUAL_ADDRESS_SV39_OFFSET                                 11:0
#define VIRTUAL_ADDRESS_SV39_VPN_PT                                 20:12
#define VIRTUAL_ADDRESS_SV39_VPN_PMD                                29:21
#define VIRTUAL_ADDRESS_SV39_VPN_PGD                                38:30

#define PHYSICAL_ADDRESS_SV39                                       uint64_t
#define PHYSICAL_ADDRESS_SV39_OFFSET                                11:0
#define PHYSICAL_ADDRESS_SV39_PPN_PT                                20:12
#define PHYSICAL_ADDRESS_SV39_PPN_PMD                               29:21
#define PHYSICAL_ADDRESS_SV39_PPN_PGD                               38:30

#define PAGE_TABLE_ENTRY_SV39                                       uint64_t
#define PAGE_TABLE_ENTRY_SV39_VALID                                 0:0
#define PAGE_TABLE_ENTRY_SV39_VALID_YES                             1
#define PAGE_TABLE_ENTRY_SV39_VALID_NO                              0
#define PAGE_TABLE_ENTRY_SV39_READ                                  1:1
#define PAGE_TABLE_ENTRY_SV39_READ_YES                              1
#define PAGE_TABLE_ENTRY_SV39_READ_NO                               0
#define PAGE_TABLE_ENTRY_SV39_WRITE                                 2:2
#define PAGE_TABLE_ENTRY_SV39_WRITE_YES                             1
#define PAGE_TABLE_ENTRY_SV39_WRITE_NO                              0
#define PAGE_TABLE_ENTRY_SV39_EXECUTE                               3:3
#define PAGE_TABLE_ENTRY_SV39_EXECUTE_YES                           1
#define PAGE_TABLE_ENTRY_SV39_EXECUTE_NO                            0
#define PAGE_TABLE_ENTRY_SV39_USER                                  4:4
#define PAGE_TABLE_ENTRY_SV39_USER_YES                              1
#define PAGE_TABLE_ENTRY_SV39_USER_NO                               0
#define PAGE_TABLE_ENTRY_SV39_GLOBAL                                5:5
#define PAGE_TABLE_ENTRY_SV39_GLOBAL_YES                            1
#define PAGE_TABLE_ENTRY_SV39_GLOBAL_NO                             0
#define PAGE_TABLE_ENTRY_SV39_ACCESSED                              6:6
#define PAGE_TABLE_ENTRY_SV39_ACCESSED_YES                          1
#define PAGE_TABLE_ENTRY_SV39_ACCESSED_NO                           0
#define PAGE_TABLE_ENTRY_SV39_DIRTY                                 7:7
#define PAGE_TABLE_ENTRY_SV39_DIRTY_YES                             1
#define PAGE_TABLE_ENTRY_SV39_DIRTY_NO                              0
#define PAGE_TABLE_ENTRY_SV39_RSW                                   9:8
#define PAGE_TABLE_ENTRY_SV39_PPN_PT                                18:10
#define PAGE_TABLE_ENTRY_SV39_PPN_PMD                               27:19
#define PAGE_TABLE_ENTRY_SV39_PPN_PGD                               53:28
