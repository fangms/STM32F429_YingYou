#ifndef SPI_NOR_H
#define SPI_NOR_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define SPI_NOR_CAPACITY 0x1000000u
#define SPI_NOR_PAGE 256u
#define SPI_NOR_SECTOR 4096u
typedef enum { NOR_OK, NOR_IO, NOR_ID, NOR_RANGE, NOR_BUSY, NOR_PROTECTED, NOR_WEL } NorResult;
typedef struct {
  void *context;
  void (*select)(void *context, bool active);
  bool (*transmit)(void *context, const uint8_t *data, size_t size);
  bool (*receive)(void *context, uint8_t *data, size_t size);
} NorBus;
typedef struct { NorBus bus; uint8_t id[3], sr1, sr2; bool identified; } SpiNor;
void SpiNor_Init(SpiNor *nor, NorBus bus);
NorResult SpiNor_Probe(SpiNor *nor);
NorResult SpiNor_Status(SpiNor *nor);
NorResult SpiNor_Read(SpiNor *nor, uint32_t address, uint8_t *data, size_t size);
/* Start only: caller must poll WIP with a deadline before starting the next operation.
   No chip erase, status-register write, automatic unlock, or hidden busy-wait. */
NorResult SpiNor_Program(SpiNor *nor, uint32_t address, const uint8_t *data, size_t size);
NorResult SpiNor_Erase4K(SpiNor *nor, uint32_t address);
const char *SpiNor_ResultName(NorResult result);
#endif
