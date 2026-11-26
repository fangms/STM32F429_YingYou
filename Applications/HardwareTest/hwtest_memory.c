#include "hwtest_memory.h"
#include "debug_log.h"

static BoardSDRAM_Status Check(BoardSDRAM_Report *r,volatile uint16_t *p,uint16_t expected)
{
  uint16_t value=*p;
  if(value==expected) return BOARD_SDRAM_OK;
  r->failed_address=(uintptr_t)p; r->expected=expected; r->actual=value;
  return BOARD_SDRAM_MEMORY_MISMATCH;
}
static void Phase(BoardSDRAM_Report *r,const char *phase)
{ r->phase=phase; DebugLog_SetStage(phase); }
static uint16_t Pattern(size_t index,unsigned pass)
{ return (uint16_t)(index ^ (index>>16u) ^ (pass==0u?0x5AA5u:0xA55Au)); }

BoardSDRAM_Status HWTestMemory_Quick(volatile uint16_t *m,size_t total_bytes,
                                    size_t frame_bytes,BoardSDRAM_Report *r)
{
  if(r==NULL) return BOARD_SDRAM_INVALID_BUFFER;
  r->tested_bytes=0u; r->failed_address=0u; r->expected=r->actual=0u;
  Phase(r,"quick-validate");
  if(m==NULL || ((uintptr_t)m&1u) || total_bytes<64u || total_bytes>BOARD_SDRAM_SIZE_BYTES ||
     (total_bytes&(total_bytes-1u)) || frame_bytes<64u || frame_bytes>total_bytes || (frame_bytes&1u))
    return BOARD_SDRAM_INVALID_BUFFER;
  Phase(r,"quick-data");
  for(unsigned bit=0u;bit<16u;++bit) for(unsigned invert=0u;invert<2u;++invert) {
    uint16_t value=(uint16_t)((1u<<bit)^(invert?0xFFFFu:0u));
    m[0]=value; __DSB();
    if(Check(r,m,value)!=BOARD_SDRAM_OK) return BOARD_SDRAM_MEMORY_MISMATCH;
  }
  Phase(r,"quick-byte");
  volatile uint8_t *bytes=(volatile uint8_t *)m;
  m[0]=0x5A5Au; __DSB(); bytes[0]=0xA5u; __DSB();
  if(Check(r,m,0x5AA5u)!=BOARD_SDRAM_OK) return BOARD_SDRAM_MEMORY_MISMATCH;
  bytes[1]=0x3Cu; __DSB();
  if(Check(r,m,0x3CA5u)!=BOARD_SDRAM_OK) return BOARD_SDRAM_MEMORY_MISMATCH;
  Phase(r,"quick-address");
  size_t words=total_bytes/2u;
  for(size_t i=1u;i<words;i<<=1u) m[i]=0xAAAAu;
  m[0]=0x5555u; __DSB();
  for(size_t i=1u;i<words;i<<=1u)
    if(Check(r,m+i,0xAAAAu)!=BOARD_SDRAM_OK) return BOARD_SDRAM_MEMORY_MISMATCH;
  m[0]=0xAAAAu;
  for(size_t target=1u;target<words;target<<=1u) {
    m[target]=0x5555u; __DSB();
    if(Check(r,m,0xAAAAu)!=BOARD_SDRAM_OK) return BOARD_SDRAM_MEMORY_MISMATCH;
    for(size_t i=1u;i<words;i<<=1u)
      if(i!=target && Check(r,m+i,0xAAAAu)!=BOARD_SDRAM_OK) return BOARD_SDRAM_MEMORY_MISMATCH;
    m[target]=0xAAAAu;
  }
  Phase(r,"quick-frame");
  for(unsigned pass=0u;pass<2u;++pass) {
    for(size_t i=0u;i<frame_bytes/2u;++i) m[i]=Pattern(i,pass);
    __DSB();
    for(size_t i=0u;i<frame_bytes/2u;++i)
      if(Check(r,m+i,Pattern(i,pass))!=BOARD_SDRAM_OK) return BOARD_SDRAM_MEMORY_MISMATCH;
  }
  r->tested_bytes=frame_bytes;
  Phase(r,"quick-pass");
  return BOARD_SDRAM_OK;
}
