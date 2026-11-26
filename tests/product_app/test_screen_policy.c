#include "product_screen_policy.h"
#include <assert.h>
#include <stdio.h>
static void Stable(AppScreenPolicy *s,uint32_t now,bool high)
{for(unsigned i=0;i<=100u;i+=20u)AppScreenPolicy_Update(s,now+i,high,30000u,true);}
int main(void)
{
  AppScreenPolicy s;
  const uint32_t expected[]={0u,30000u,60000u,180000u,300000u};
  for(unsigned option=0;option<APP_SLEEP_COUNT;++option){
    uint32_t ms=AppScreenPolicy_TimeoutMs(option);assert(ms==expected[option]);
    AppScreenPolicy_Init(&s,100u,false,-1);
    if(ms){
      AppScreenPolicy_Update(&s,100u+ms-1u,false,ms,true);assert(s.awake);
      AppScreenPolicy_Update(&s,100u+ms,false,ms,true);assert(!s.awake);
      AppScreenPolicy_Activity(&s,200u+ms);assert(s.awake);
      AppScreenPolicy_Update(&s,200u+2u*ms-1u,false,ms,true);assert(s.awake);
      AppScreenPolicy_Update(&s,200u+2u*ms,false,ms,true);assert(!s.awake);
    }else{AppScreenPolicy_Update(&s,86400000u,false,ms,true);assert(s.awake);}
  }
  for(int polarity=-1;polarity<=1;++polarity){
    bool inactive=polarity==0;
    AppScreenPolicy_Init(&s,0u,inactive,polarity);Stable(&s,20u,inactive);
    AppScreenPolicy_Update(&s,29999u,inactive,30000u,true);assert(s.awake);
    AppScreenPolicy_Update(&s,30000u,inactive,30000u,true);assert(!s.awake);
    AppScreenPolicy_Update(&s,30020u,!inactive,30000u,true);
    AppScreenPolicy_Update(&s,30040u,inactive,30000u,true);assert(!s.awake&&s.events==0u);
    Stable(&s,30100u,!inactive);assert(s.awake==(polarity>=0)&&s.events==1u);
    if(polarity<0)continue;
    AppScreenPolicy_Update(&s,160000u,!inactive,30000u,true);assert(s.awake);
    Stable(&s,160020u,inactive);
    AppScreenPolicy_Update(&s,190120u,inactive,30000u,true);assert(!s.awake);
    AppScreenPolicy_Update(&s,190121u,inactive,0u,true);assert(s.awake);
  }
  /* Reproduce the board's unconnected, pulled-HIGH PE5 with wake disabled. */
  AppScreenPolicy_Init(&s,0u,true,1);
  for(uint32_t now=20u;now<30000u;now+=20u)AppScreenPolicy_Update(&s,now,true,30000u,false);
  assert(s.awake&&s.settled&&s.level);
  AppScreenPolicy_Update(&s,30000u,true,30000u,false);assert(!s.awake);
  AppScreenPolicy_Update(&s,120000u,true,30000u,false);assert(!s.awake);
  for(unsigned i=0u;i<8u;++i){
    bool high=(i&1u)!=0u;
    for(uint32_t t=0u;t<=120u;t+=20u)AppScreenPolicy_Update(&s,130000u+i*200u+t,high,30000u,false);
    assert(!s.awake);
  }
  AppScreenPolicy_Update(&s,140000u,true,30000u,true);assert(s.awake);
  AppScreenPolicy_Update(&s,240000u,true,30000u,true);assert(s.awake);
  /* Disabling by a user operation starts its ordinary idle interval. */
  AppScreenPolicy_Activity(&s,250000u);
  AppScreenPolicy_Update(&s,279999u,true,30000u,false);assert(s.awake);
  AppScreenPolicy_Update(&s,280000u,true,30000u,false);assert(!s.awake);
  AppScreenPolicy_Update(&s,280020u,true,0u,false);assert(s.awake);
  puts("PASS radar opt-in: disconnected HIGH sleeps at 30s; disabled edges cannot wake; enable holds; disable resumes timer; never stays on");
  AppScreenPolicy_Init(&s,UINT32_MAX-15000u,false,-1);
  AppScreenPolicy_Update(&s,14998u,false,30000u,true);assert(s.awake);
  AppScreenPolicy_Update(&s,14999u,false,30000u,true);assert(!s.awake);
  for(unsigned bit=1u;bit<=16u;bit<<=1u){
    AppScreenPolicy_Init(&s,0u,false,-1);s.awake=false;
    unsigned sh=0u,lo=0u;AppScreenPolicy_Keys(&s,60000u,bit,false,&sh,&lo);
    assert(s.awake&&s.swallow_keys);
    lo=bit;AppScreenPolicy_Keys(&s,61000u,bit,false,&sh,&lo);assert(lo==0u);
    sh=bit;lo=0u;AppScreenPolicy_Keys(&s,61020u,0u,false,&sh,&lo);
    assert(sh==(bit&1u)&&!s.swallow_keys);
    sh=bit;AppScreenPolicy_Keys(&s,62000u,0u,false,&sh,&lo);assert(sh==bit);
    AppScreenPolicy_Update(&s,91999u,false,30000u,true);assert(s.awake);
    AppScreenPolicy_Update(&s,92000u,false,30000u,true);assert(!s.awake);
  }
  s.awake=false;unsigned sh=0u,lo=1u;
  AppScreenPolicy_Keys(&s,100000u,1u,true,&sh,&lo);assert(lo==1u);
  puts("PASS screen: five timeouts, exact boundaries/activity/hold, unknown radar sleeps, debounce/both polarities, wrap, wake-first-key/power/stop");
}
