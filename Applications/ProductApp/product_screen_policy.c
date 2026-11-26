#include "product_screen_policy.h"

uint32_t AppScreenPolicy_TimeoutMs(uint32_t option)
{
  static const uint32_t times[]={0u,30000u,60000u,180000u,300000u};
  return option<APP_SLEEP_COUNT?times[option]:APP_SCREEN_IDLE_MS;
}

void AppScreenPolicy_Init(AppScreenPolicy *s,uint32_t now,bool high,int active_level)
{
  *s=(AppScreenPolicy){.activity_at=now,.scan_at=now,.candidate_at=now,
    .active_level=active_level,.awake=true,.level=high,.candidate=high};
}
void AppScreenPolicy_Activity(AppScreenPolicy *s,uint32_t now)
{s->activity_at=now;s->awake=true;}
void AppScreenPolicy_Keys(AppScreenPolicy *s,uint32_t now,unsigned down,bool running,
                          unsigned *short_keys,unsigned *long_keys)
{
  if(down||*short_keys||*long_keys){
    if(!s->awake)s->swallow_keys=true;
    AppScreenPolicy_Activity(s,now);
  }
  if(s->swallow_keys){
    /* Power short remains an immediate OFF/ON operation. A running cycle's
       long-Power STOP also remains immediate. Other wake gestures cannot edit
       settings or start a cycle, including a held key's later long event. */
    *short_keys&=1u;*long_keys&=running?1u:0u;
    if(down==0u)s->swallow_keys=false;
  }
}
void AppScreenPolicy_Update(AppScreenPolicy *s,uint32_t now,bool high,
                            uint32_t timeout_ms,bool radar_enabled)
{
  if(now-s->scan_at>=20u){
    s->scan_at=now;
    if(high!=s->candidate){s->candidate=high;s->candidate_at=now;}
    if((!s->settled||s->level!=s->candidate)&&now-s->candidate_at>=100u){
      if(s->settled)++s->events;
      s->level=s->candidate;s->settled=true;
    }
  }
  bool radar=radar_enabled&&s->active_level>=0&&s->settled&&s->level==(s->active_level!=0);
  /* RL5 pulls PE5 HIGH even without a module. The saved opt-in must gate
     wake AND presence hold; keep raw filtering available for diagnostics. */
  if(timeout_ms==0u||radar){AppScreenPolicy_Activity(s,now);return;}
  if(now-s->activity_at>=timeout_ms)s->awake=false;
}
