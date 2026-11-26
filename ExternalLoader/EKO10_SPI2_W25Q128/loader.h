#ifndef EKO10_EXTERNAL_LOADER_H
#define EKO10_EXTERNAL_LOADER_H
#include "spi_nor.h"
#define LOADER_BASE 0x90000000u
enum { LOADER_OK, LOADER_HW, LOADER_ADDRESS, LOADER_SPI, LOADER_TIMEOUT,
       LOADER_ID, LOADER_PROTECTION, LOADER_MISMATCH, LOADER_NOT_READY };
extern volatile uint32_t LoaderStatus[4]; /* error, virtual address, expected, actual */
int Init(void);
int Read(uint32_t address,uint32_t bytes,uint16_t *buffer);
int Write(uint32_t address,uint32_t bytes,uint8_t *buffer);
int SectorErase(uint32_t start,uint32_t end); /* Both endpoints inclusive. */
/* Platform contract: no IRQ/SysTick or external RAM dependencies. */
bool LoaderHW_Init(NorBus *bus);
uint32_t LoaderHW_Clock(void);
bool LoaderHW_Expired(uint32_t start,uint32_t ms);
void LoaderHW_Poll(void);
bool LoaderHW_BufferValid(const void *buffer,uint32_t bytes);
#endif
