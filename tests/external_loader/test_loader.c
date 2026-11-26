#include "loader.h"
#include "nor_model.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
static NorModel model;
static bool hw_ok=true,buffer_ok=true;
bool LoaderHW_Init(NorBus *bus){*bus=NorModel_Bus(&model);return hw_ok;}
uint32_t LoaderHW_Clock(void){return model.now;}
bool LoaderHW_Expired(uint32_t start,uint32_t ms){return model.now-start>=ms;}
void LoaderHW_Poll(void){NorModel_Tick(&model,model.now+1u);}
bool LoaderHW_BufferValid(const void *p,uint32_t n){return buffer_ok&&p!=NULL&&n!=0u;}
static void Reset(void){NorModel_Init(&model);hw_ok=buffer_ok=true;assert(Init()==1);}
int main(void)
{
  uint8_t data[8192],readback[8192];
  for(unsigned i=0;i<sizeof data;++i)data[i]=(uint8_t)((i*73u)^(i>>8u)^0xA5u);
  uint32_t address=LOADER_BASE+0xE04000u;
  assert(!Write(address,1u,data)&&LoaderStatus[0]==LOADER_NOT_READY);
  Reset();memset(model.memory+0xE03000u,0xA5u,4096u);memset(model.memory+0xE06000u,0x5Au,4096u);
  assert(SectorErase(address,address+8191u)==1&&model.erases==2u);
  assert(Write(address,sizeof data,data)==1&&model.programs==32u);
  assert(Read(address,sizeof data,(uint16_t *)readback)==1&&!memcmp(data,readback,sizeof data));
  assert(model.memory[0xE03FFFu]==0xA5u&&model.memory[0xE06000u]==0x5Au);
  assert(SectorErase(address+3u,address+4093u)==1&&model.erases==3u);
  assert(Write(address+3u,4000u,data)==1); /* Splits unaligned starts/pages. */
  assert(Read(address+3u,4000u,(uint16_t *)readback)==1&&!memcmp(data,readback,4000u));
  unsigned mutations=model.mutations;
  const uint32_t invalid[]={0u,LOADER_BASE-1u,LOADER_BASE+SPI_NOR_CAPACITY,UINT32_MAX};
  for(unsigned i=0;i<4u;++i){
    assert(!Write(invalid[i],1u,data));assert(!Read(invalid[i],1u,(uint16_t *)readback));
    assert(!SectorErase(invalid[i],invalid[i]));
  }
  assert(!Read(address,0u,(uint16_t *)readback)&&!Write(address,0u,data));
  assert(!Write(LOADER_BASE+SPI_NOR_CAPACITY-1u,2u,data));
  assert(!SectorErase(address+4096u,address));
  assert(!Read(address,1u,NULL)&&!Write(address,1u,NULL));
  buffer_ok=false;assert(!Read(address,1u,(uint16_t *)readback)&&!Write(address,1u,data));buffer_ok=true;
  assert(model.mutations==mutations);
  Reset();assert(SectorErase(LOADER_BASE+SPI_NOR_CAPACITY-1u,LOADER_BASE+SPI_NOR_CAPACITY-1u));
  assert(Write(LOADER_BASE+SPI_NOR_CAPACITY-1u,1u,data));
  Reset();model.sr1|=4u;assert(!SectorErase(address,address)&&LoaderStatus[0]==LOADER_PROTECTION&&model.mutations==0u);
  model.sr1&=(uint8_t)~4u;model.sr2|=0x40u;assert(!Write(address,1u,data)&&model.mutations==0u);
  Reset();model.deny_wel=true;assert(!Write(address,1u,data)&&model.mutations==0u);
  Reset();model.memory[0xE04000u]=0u;data[0]=255u;
  assert(!Write(address,1u,data)&&LoaderStatus[0]==LOADER_MISMATCH&&LoaderStatus[1]==address);
  Reset();model.corrupt=true;model.corrupt_address=0xE04003u;
  assert(!SectorErase(address,address)&&LoaderStatus[0]==LOADER_MISMATCH&&LoaderStatus[1]==address+3u);
  for(unsigned failure=0u;failure<30u;++failure){
    Reset();model.fail_call=model.calls+failure;(void)Write(address,300u,data);assert(!model.selected);
  }
  Reset();model.stuck=true;assert(!Write(address,1u,data)&&LoaderStatus[0]==LOADER_TIMEOUT);
  Reset();model.stuck=true;assert(!SectorErase(address,address)&&LoaderStatus[0]==LOADER_TIMEOUT);
  Reset();NorModel_Tick(&model,UINT32_MAX-50u);model.stuck=true;
  assert(!Write(address,1u,data)&&LoaderStatus[0]==LOADER_TIMEOUT); /* timer wrap */
  NorModel_Init(&model);model.id[0]=0u;assert(!Init()&&LoaderStatus[0]==LOADER_ID);
  NorModel_Init(&model);hw_ok=false;assert(!Init()&&LoaderStatus[0]==LOADER_HW);hw_ok=true;
  Reset();SpiNor other;SpiNor_Init(&other,NorModel_Bus(&model));assert(SpiNor_Probe(&other)==NOR_OK);
  assert(SpiNor_Erase4K(&other,0xE04000u)==NOR_OK);assert(Init()==1); /* existing busy */
  assert(model.violations==0u);
  puts("PASS actual loader ABI: init/read/write/erase, page splits, inclusive sectors, exact readback, last byte, range/buffer rejection, guards, protection, WEL, IO failure/CS release, busy/init/timeout/wrap");
}
