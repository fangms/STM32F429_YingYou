#include "nor_model.h"
#include <assert.h>
#include <limits.h>
#include <string.h>

static void Apply(NorModel *m, bool partial)
{
  uint32_t count=m->op_command==0x20u ? 4096u : m->op_length;
  if (partial) count/=2u;
  uint32_t a=m->alias ? m->op_address & ~256u : m->op_address;
  for (uint32_t k=0u;k<count;++k) {
    if (m->op_command==0x20u) m->memory[(a&~4095u)+k]=0xFFu;
    else m->memory[(a&~255u)|((a+k)&255u)] &= m->op_data[k];
  }
  m->pending=false; m->sr1 &= (uint8_t)~3u;
}
void NorModel_Init(NorModel *m)
{
  memset(m,0,sizeof *m); memset(m->memory,0xFF,sizeof m->memory);
  memcpy(m->id,(uint8_t[]){0xEFu,0x40u,0x18u},3u); m->fail_call=UINT_MAX;
}
void NorModel_Tick(NorModel *m, uint32_t tick)
{
  m->now=tick;
  if (m->pending && !m->stuck && (int32_t)(tick-m->deadline)>=0) Apply(m,false);
}
void NorModel_PowerCut(NorModel *m, bool partial)
{
  if (m->pending && partial) Apply(m,true);
  m->pending=false; m->sr1 &= (uint8_t)~3u; m->selected=false;
}
static bool Allowed(uint32_t a, uint32_t n)
{
  return (a>=0xE00000u && a+n<=0xE04000u) || (a>=0xF00000u && a+n<=0x1000000u);
}
void NorModel_Select(void *context, bool active)
{
  NorModel *m=context;
  if (active) {
    assert(!m->selected); m->selected=true; m->have_command=false;
  } else if (m->selected) {
    if (m->have_command && m->command==6u && !m->deny_wel && (m->sr1&1u)==0u) m->sr1 |= 2u;
    if (m->have_command && (m->command==2u || m->command==0x20u) &&
        (m->command==0x20u || m->length!=0u)) {
      assert((m->sr1&3u)==2u && !m->pending);
      assert((m->sr1&0x7Cu)==0u && (m->sr2&0x40u)==0u);
      if (m->strict && !Allowed(m->address,m->command==0x20u ? 4096u : m->length)) ++m->violations;
      assert(m->violations==0u);
      ++m->mutations;
      if (m->command==0x20u) ++m->erases; else ++m->programs;
      m->op_command=m->command; m->op_address=m->address; m->op_length=m->length; memcpy(m->op_data,m->data,sizeof m->op_data);
      m->sr1=(uint8_t)((m->sr1&~2u)|1u); m->pending=true; m->deadline=m->now+(m->command==0x20u ? 5u : 2u);
    }
    m->selected=false;
  }
}
static bool Transfer(NorModel *m)
{ assert(m->selected); return m->calls++ != m->fail_call; }
bool NorModel_Transmit(void *context, const uint8_t *p, size_t size)
{
  NorModel *m=context;
  if (!Transfer(m)) return false;
  if (!m->have_command) {
    assert(size==1u || size==4u);
    assert(p[0]==0x9Fu || p[0]==5u || p[0]==0x35u || p[0]==3u || p[0]==6u || p[0]==2u || p[0]==0x20u);
    /* Status transactions while busy must not overwrite the pending operation. */
    if ((m->sr1&1u)!=0u) assert(p[0]==5u || p[0]==0x35u);
    m->have_command=true;
    m->command=p[0]; m->length=0u;
    if (size==4u) m->address=(uint32_t)p[1]<<16u | (uint32_t)p[2]<<8u | p[3];
  } else {
    assert(m->command==2u && size<=256u);
    memcpy(m->data,p,size); m->length=(uint32_t)size;
    if (m->fail_accepted_data) { m->fail_accepted_data=false; return false; }
  }
  return true;
}
bool NorModel_Receive(void *context, uint8_t *p, size_t size)
{
  NorModel *m=context;
  if (!Transfer(m)) return false;
  /* current opcode is supplied by separate transaction state below */
  uint8_t command=m->command;
  if (command==0x9Fu) { assert(size==3u); memcpy(p,m->id,3u); }
  else if (command==5u) { assert(size==1u); *p=m->sr1; }
  else if (command==0x35u) { assert(size==1u); *p=m->sr2; }
  else {
    assert(command==3u && size<=SPI_NOR_CAPACITY-m->address);
    uint32_t a=m->alias ? m->address & ~256u : m->address;
    memcpy(p,m->memory+a,size);
    if (m->corrupt && m->corrupt_address>=m->address && m->corrupt_address-m->address<size) p[m->corrupt_address-m->address]^=1u;
  }
  return true;
}
NorBus NorModel_Bus(NorModel *m)
{ return (NorBus){m,NorModel_Select,NorModel_Transmit,NorModel_Receive}; }
