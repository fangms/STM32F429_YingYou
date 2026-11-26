#include "ba111_protocol.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static unsigned sent;
static bool send_ok=true;
static bool Send(void *context,const uint8_t *data,size_t n)
{
  assert(context==&sent);assert(n==6u);
  const uint8_t query[]={0xA0,0,0,0,0,0xA0};
  assert(memcmp(data,query,6u)==0);++sent;return send_ok;
}
static void Query(BA111 *p,uint32_t now)
{BA111_Update(p,now,Send,&sent);assert(p->pending);}
static void Frame(BA111 *p,const uint8_t *frame,uint32_t now)
{for(unsigned i=0;i<6u;++i)BA111_Feed(p,frame[i],now+i);}
static void Reading(BA111 *p,uint16_t ppm,uint32_t now)
{
  uint8_t f[]={0xAA,(uint8_t)(ppm>>8),(uint8_t)ppm,0x0A,0x96,0};
  for(unsigned i=0;i<5u;++i)f[5]=(uint8_t)(f[5]+f[i]);
  Frame(p,f,now);
}
int main(void)
{
  BA111 p;BA111_Init(&p,0u,false);assert(BA111_GetReading(&p,0u).state==BA111_WAITING);
  BA111_Update(&p,1999u,Send,&sent);assert(sent==0u);Query(&p,2000u);
  BA111_Update(&p,2500u,Send,&sent);assert(sent==1u);
  BA111_Feed(&p,0x13,2010u);BA111_Feed(&p,0xFF,2011u);Reading(&p,100u,2020u);
  BA111Reading r=BA111_GetReading(&p,2025u);
  assert(r.state==BA111_UNVERIFIED&&!r.valid&&r.ppm==100u&&r.temperature_code==0x0A96u);
  assert(BA111_GetReading(&p,8025u).state==BA111_TIMEOUT);
  uint32_t replies=p.replies;Reading(&p,200u,2030u);
  assert(p.unsolicited==1u&&p.replies==replies&&p.reading.ppm==100u);
  Query(&p,4000u);
  /* Manual's AA 00 64 0A 96 40 has a contradictory checksum; never accept it. */
  const uint8_t manual[]={0xAA,0,0x64,0x0A,0x96,0x40};Frame(&p,manual,4010u);
  assert(p.pending&&p.checksum_errors==1u&&!p.reading.valid&&p.reading.state==BA111_CHECKSUM_ERROR);
  Reading(&p,100u,4030u);assert(!p.pending&&p.reading.state==BA111_UNVERIFIED);
  BA111_Init(&p,0u,true);
  const uint16_t values[]={0u,3000u,3001u,65535u};
  for(unsigned k=0;k<4u;++k){
    Query(&p,(k+1u)*2000u);Reading(&p,values[k],(k+1u)*2000u+10u);
    r=BA111_GetReading(&p,(k+1u)*2000u+16u);
    assert(r.ppm==values[k]&&r.valid==(k<2u));
    assert(r.state==(k<2u?BA111_READY:BA111_RANGE_ERROR));
  }
  for(uint8_t error=1;error<=4u;++error){
    uint32_t now=8000u+error*2000u;Query(&p,now);
    uint8_t f[]={0xAC,error,0,0,0,(uint8_t)(0xAC+error)};Frame(&p,f,now+10u);
    assert(p.reading.state==BA111_DEVICE_ERROR&&!p.reading.valid&&p.reading.error==error);
  }
  BA111_Init(&p,0u,true);Query(&p,2000u);
  BA111_Feed(&p,0xAA,2010u);BA111_Feed(&p,0xAA,2020u);
  Reading(&p,100u,2030u);assert(p.reading.valid&&p.reading.ppm==100u);
  Query(&p,4000u);BA111_Feed(&p,0xAA,4010u);BA111_Feed(&p,0,4011u);
  Reading(&p,200u,4200u);assert(p.reading.valid&&p.reading.ppm==200u);
  Query(&p,6000u);BA111_Update(&p,6999u,Send,&sent);assert(p.pending);
  BA111_Update(&p,7000u,Send,&sent);assert(!p.pending&&p.reading.state==BA111_TIMEOUT);
  Reading(&p,999u,7010u);assert(!p.reading.valid&&p.reading.ppm==200u);
  Query(&p,8000u);BA111_TransportError(&p,8010u);assert(!p.pending&&p.reading.state==BA111_UART_ERROR);
  send_ok=false;BA111_Update(&p,10010u,Send,&sent);assert(!p.pending&&p.reading.state==BA111_UART_ERROR);
  send_ok=true;BA111_Init(&p,UINT32_MAX-1000u,true);Query(&p,999u);Reading(&p,123u,1000u);
  assert(p.reading.valid&&p.reading.ppm==123u);Query(&p,2999u);BA111_Update(&p,3999u,Send,&sent);
  assert(!p.pending&&p.reading.state==BA111_TIMEOUT);
  puts("PASS BA111 protocol: binary query, fragmentation/noise/resync, strict checksum and unverified gate, no NTC inference, bounds, device errors, unsolicited/late replies, timeout/transport and tick wrap");
}
