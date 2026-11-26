#include <stdint.h>
#include <stddef.h>
/* Fixed-width equivalent of ST's Dev_Inf.h legacy ABI. Do not pack it. */
struct StorageInfo {
  char name[100];uint16_t type;
  uint32_t base,size,page;uint8_t erased;
  struct {uint32_t count,size;} sectors[10];
};
_Static_assert(offsetof(struct StorageInfo,base)==104u,"StorageInfo ABI");
_Static_assert(offsetof(struct StorageInfo,sectors)==120u,"StorageInfo ABI");
_Static_assert(sizeof(struct StorageInfo)==200u,"StorageInfo ABI");
__attribute__((used,section(".Dev_info")))
const struct StorageInfo StorageInfo={
  "EKO10_SPI2_W25Q128_V0.1",7u,0x90000000u,0x01000000u,256u,0xFFu,
  {{4096u,4096u},{0u,0u}}
};
