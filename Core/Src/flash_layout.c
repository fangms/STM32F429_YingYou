#include "flash_layout.h"
#include "spi_nor.h"
const FlashPartition FlashPartitions[FLASH_PART_COUNT]={
  {0x000000u,0x010000u},{0x010000u,0x010000u},{0x020000u,0x020000u},
  {0x040000u,0x040000u},{0x080000u,0x080000u},{0x100000u,0x100000u},
  {0x200000u,0x100000u},{0x300000u,0x100000u},{0x400000u,0x400000u},
  {0x800000u,0x400000u},{0xC00000u,0x200000u},{0xE00000u,0x200000u}};
_Static_assert(FLASH_PART_COUNT==12,"Persistent partition IDs must stay stable");
bool FlashLayout_Valid(void)
{
  uint32_t end=0u;
  for(unsigned i=0;i<FLASH_PART_COUNT;++i){
    const FlashPartition *p=&FlashPartitions[i];
    if(p->offset!=end||p->size==0u||p->offset%SPI_NOR_SECTOR||p->size%SPI_NOR_SECTOR||p->size>SPI_NOR_CAPACITY-end)return false;
    end+=p->size;
  }
  return end==SPI_NOR_CAPACITY;
}
bool FlashLayout_Contains(FlashPartitionId id,uint32_t offset,size_t size)
{
  if((unsigned)id>=FLASH_PART_COUNT||size==0u)return false;
  const FlashPartition *p=&FlashPartitions[id];
  return offset>=p->offset&&offset-p->offset<p->size&&size<=p->size-(offset-p->offset);
}
uint32_t FlashLayout_CRC(void)
{
  uint32_t crc=UINT32_MAX;
  for(unsigned i=0;i<FLASH_PART_COUNT;++i)for(unsigned field=0;field<2u;++field){
    uint32_t n=field?FlashPartitions[i].size:FlashPartitions[i].offset;
    for(unsigned b=0;b<4u;++b){
      crc^=(n>>(8u*b))&255u;
      for(unsigned k=0;k<8u;++k)crc=(crc>>1u)^(0xEDB88320u&(0u-(crc&1u)));
    }
  }
  return ~crc;
}
