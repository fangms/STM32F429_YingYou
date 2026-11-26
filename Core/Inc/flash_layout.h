#ifndef FLASH_LAYOUT_H
#define FLASH_LAYOUT_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#define FLASH_LAYOUT_VERSION 0x00010001u
typedef enum {
  FLASH_PART_MANAGEMENT, FLASH_PART_CALIBRATION, FLASH_PART_SETTINGS,
  FLASH_PART_BUSINESS, FLASH_PART_LOG, FLASH_PART_FACTORY_APP,
  FLASH_PART_PREVIOUS_APP, FLASH_PART_OTA_APP, FLASH_PART_RESOURCE_A,
  FLASH_PART_RESOURCE_B, FLASH_PART_RESERVED, FLASH_PART_HWTEST, FLASH_PART_COUNT
} FlashPartitionId;
typedef struct { uint32_t offset,size; } FlashPartition;
extern const FlashPartition FlashPartitions[FLASH_PART_COUNT];
bool FlashLayout_Valid(void);
bool FlashLayout_Contains(FlashPartitionId id,uint32_t offset,size_t size);
uint32_t FlashLayout_CRC(void);
#endif
