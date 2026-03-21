#pragma once
#include "vfs.h"
#include "stdint.h"

VFSSuperBlock *mountDevFS(void);
TCStatus devfsRegisterDevice(const char *name, umode_t mode, const VFSFileOpTable *fops);
TCStatus devfsRegisterFramebuffer(uintptr_t physAddr, size_t size,
                                  uint32_t width, uint32_t height,
                                  uint32_t pitch, uint16_t bpp);
TCStatus devfsRegisterKeyboard(void);
