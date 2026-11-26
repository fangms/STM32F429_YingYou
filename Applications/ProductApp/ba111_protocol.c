#include "ba111_protocol.h"
#include <string.h>

static void Invalidate(BA111 *p,BA111State state)
{p->reading.valid=false;p->reading.state=state;}
static void Expire(BA111 *p,uint32_t now)
{
  if(p->pending&&now-p->query_at>=BA111_RESPONSE_MS){
    p->pending=false;p->used=0u;++p->timeouts;Invalidate(p,BA111_TIMEOUT);
  }
}
void BA111_Init(BA111 *p,uint32_t now,bool confirmed)
{*p=(BA111){.query_at=now,.checksum_confirmed=confirmed};}
void BA111_TransportError(BA111 *p,uint32_t now)
{
  p->pending=false;p->used=0u;p->query_at=now;
  ++p->transport_errors;Invalidate(p,BA111_UART_ERROR);
}
void BA111_Update(BA111 *p,uint32_t now,BA111Send send,void *context)
{
  Expire(p,now);
  if(p->pending||now-p->query_at<BA111_POLL_MS||send==NULL)return;
  static const uint8_t query[]={0xA0u,0u,0u,0u,0u,0xA0u};
  p->query_at=now;p->used=0u;
  if(!send(context,query,sizeof query)){BA111_TransportError(p,now);return;}
  p->pending=true;++p->requests;
}
static void Resync(BA111 *p)
{
  for(unsigned i=1u;i<6u;++i)if(p->frame[i]==0xAAu||p->frame[i]==0xACu){
    p->used=6u-i;memmove(p->frame,p->frame+i,p->used);return;
  }
  p->used=0u;
}
bool BA111_Feed(BA111 *p,uint8_t byte,uint32_t now)
{
  Expire(p,now);
  if(p->used!=0u&&now-p->byte_at>=100u)p->used=0u;
  p->byte_at=now;
  if(p->used==0u&&byte!=0xAAu&&byte!=0xACu)return false;
  p->frame[p->used++]=byte;
  if(p->used!=6u)return false;
  memcpy(p->last_frame,p->frame,6u);
  unsigned sum=0u;for(unsigned i=0u;i<5u;++i)sum+=p->frame[i];
  p->last_checksum_ok=(uint8_t)sum==p->frame[5];
  if(!p->last_checksum_ok){
    ++p->checksum_errors;
    if(p->pending)Invalidate(p,BA111_CHECKSUM_ERROR);
    /* Keep the request open for a clean frame after serial noise. */
    Resync(p);return true;
  }
  p->used=0u;
  if(!p->pending){++p->unsolicited;return true;}
  p->pending=false;++p->replies;
  p->reading.error=0u;
  if(p->last_frame[0]==0xACu){
    p->reading.error=p->last_frame[1];Invalidate(p,BA111_DEVICE_ERROR);return true;
  }
  p->reading.ppm=(uint16_t)((unsigned)p->last_frame[1]*256u+p->last_frame[2]);
  p->reading.temperature_code=(uint16_t)((unsigned)p->last_frame[3]*256u+p->last_frame[4]);
  p->reading.at=now;
  if(p->reading.ppm>3000u){Invalidate(p,BA111_RANGE_ERROR);return true;}
  /* The manual's AA example contradicts its other checksum examples.
     Captured frames must corroborate the rule before enabling user readings. */
  p->reading.valid=p->checksum_confirmed;
  p->reading.state=p->checksum_confirmed?BA111_READY:BA111_UNVERIFIED;
  return true;
}
BA111Reading BA111_GetReading(const BA111 *p,uint32_t now)
{
  BA111Reading reading=p->reading;
  if((reading.state==BA111_READY||reading.state==BA111_UNVERIFIED)&&now-reading.at>=BA111_MAX_AGE_MS){
    reading.valid=false;reading.state=BA111_TIMEOUT;
  }
  return reading;
}
