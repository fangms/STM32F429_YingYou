/* Legacy ST-LINK Utility external-loader ABI (UM0892 3.9), success=1.
   SPI is not memory mapped: every read goes through SPI2, never *(0x900...).
   Optional Verify/CheckSum/MassErase are deliberately not exported: use Read
   for PC comparison. Write/erase perform their own exact readback checks. */
#include "loader.h"
#include <string.h>

static SpiNor nor;
static bool ready;
volatile uint32_t LoaderStatus[4];
static int Error(uint32_t code,uint32_t address,uint32_t expected,uint32_t actual)
{LoaderStatus[0]=code;LoaderStatus[1]=address;LoaderStatus[2]=expected;LoaderStatus[3]=actual;return 0;}
static bool Range(uint32_t address,uint32_t size)
{return size!=0u&&address>=LOADER_BASE&&address-LOADER_BASE<SPI_NOR_CAPACITY&&size<=SPI_NOR_CAPACITY-(address-LOADER_BASE);}
static int Wait(uint32_t ms)
{
  uint32_t start=LoaderHW_Clock();
  for(unsigned polls=0;polls<200000u;++polls){
    LoaderHW_Poll();
    if(SpiNor_Status(&nor)!=NOR_OK)return Error(LOADER_SPI,0u,0u,0u);
    if((nor.sr1&1u)==0u)return 1;
    if(LoaderHW_Expired(start,ms))break;
  }
  return Error(LOADER_TIMEOUT,0u,0u,nor.sr1);
}
int Init(void)
{
  ready=false;
  for(unsigned i=0;i<4u;++i)LoaderStatus[i]=0u;
  NorBus bus;
  if(!LoaderHW_Init(&bus))return Error(LOADER_HW,0u,0u,0u);
  SpiNor_Init(&nor,bus);
  /* MCU-only reset may leave an earlier NOR erase busy. */
  if(!Wait(1000u))return 0;
  NorResult result=SpiNor_Probe(&nor);
  if(result!=NOR_OK)return Error(result==NOR_ID?LOADER_ID:LOADER_SPI,0u,0xEF4018u,
    ((uint32_t)nor.id[0]<<16u)|((uint32_t)nor.id[1]<<8u)|nor.id[2]);
  ready=true;return 1;
}
static int Check(uint32_t address,uint32_t size,const void *buffer)
{
  if(!ready)return Error(LOADER_NOT_READY,address,0u,0u);
  if(!Range(address,size)||(buffer!=NULL&&!LoaderHW_BufferValid(buffer,size)))
    return Error(LOADER_ADDRESS,address,size,0u);
  return Wait(1000u);
}
int Read(uint32_t address,uint32_t size,uint16_t *buffer)
{
  if(buffer==NULL)return Error(LOADER_ADDRESS,address,size,0u);
  if(!Check(address,size,buffer))return 0;
  if(SpiNor_Read(&nor,address-LOADER_BASE,(uint8_t *)buffer,size)!=NOR_OK)
    return Error(LOADER_SPI,address,0u,0u);
  return 1;
}
static int Compare(uint32_t address,const uint8_t *expected,uint32_t count,bool erased)
{
  uint8_t actual[SPI_NOR_PAGE];
  if(SpiNor_Read(&nor,address-LOADER_BASE,actual,count)!=NOR_OK)
    return Error(LOADER_SPI,address,0u,0u);
  for(uint32_t i=0;i<count;++i){
    uint8_t value=erased?0xFFu:expected[i];
    if(actual[i]!=value)return Error(LOADER_MISMATCH,address+i,value,actual[i]);
  }
  return 1;
}
static int WriteResult(NorResult result,uint32_t address)
{return result==NOR_OK?1:Error(result==NOR_PROTECTED?LOADER_PROTECTION:LOADER_SPI,address,0u,result);}
int Write(uint32_t address,uint32_t size,uint8_t *buffer)
{
  if(buffer==NULL)return Error(LOADER_ADDRESS,address,size,0u);
  if(!Check(address,size,buffer))return 0;
  while(size){
    uint32_t count=SPI_NOR_PAGE-(address%SPI_NOR_PAGE);if(count>size)count=size;
    if(!WriteResult(SpiNor_Program(&nor,address-LOADER_BASE,buffer,count),address)||!Wait(100u))return 0;
    if(!Compare(address,buffer,count,false))return 0;
    address+=count;buffer+=count;size-=count;LoaderHW_Poll();
  }
  return 1;
}
int SectorErase(uint32_t start,uint32_t end)
{
  if(start>end||!Range(start,1u)||!Range(end,1u))return Error(LOADER_ADDRESS,start,end,0u);
  start&=~(SPI_NOR_SECTOR-1u);end&=~(SPI_NOR_SECTOR-1u);
  if(!Check(start,end-start+SPI_NOR_SECTOR,NULL))return 0;
  for(uint32_t address=start;;address+=SPI_NOR_SECTOR){
    if(!WriteResult(SpiNor_Erase4K(&nor,address-LOADER_BASE),address)||!Wait(1000u))return 0;
    for(uint32_t offset=0u;offset<SPI_NOR_SECTOR;offset+=SPI_NOR_PAGE)
      if(!Compare(address+offset,NULL,SPI_NOR_PAGE,true))return 0;
    if(address==end)break;
  }
  return 1;
}
