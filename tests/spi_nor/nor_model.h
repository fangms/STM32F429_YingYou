#ifndef NOR_MODEL_H
#define NOR_MODEL_H
#include "spi_nor.h"
typedef struct {
  uint8_t memory[SPI_NOR_CAPACITY], id[3], sr1, sr2;
  bool selected, have_command, pending, stuck, deny_wel, strict, alias, fail_accepted_data;
  uint8_t command, data[256], op_command, op_data[256];
  uint32_t op_address, op_length;
  uint32_t address, length, now, deadline, corrupt_address;
  unsigned calls, fail_call, programs, erases, mutations, violations;
  bool corrupt;
} NorModel;
void NorModel_Init(NorModel *m);
void NorModel_Tick(NorModel *m, uint32_t tick);
void NorModel_PowerCut(NorModel *m, bool partial);
void NorModel_Select(void *context, bool active);
bool NorModel_Transmit(void *context, const uint8_t *data, size_t size);
bool NorModel_Receive(void *context, uint8_t *data, size_t size);
NorBus NorModel_Bus(NorModel *m);
#endif
