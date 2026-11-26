#include "product_control.h"
#include "product_h863.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static AppInputs in;
static AppControl c;
static void Reset(void)
{
  AppSettings settings=AppSettings_Default();AppControl_Init(&c,&settings);
  in=(AppInputs){.sampled=true,.water10=250,.ambient10=100,.water_valid=true,.ambient_valid=true,
    .pressure_configured=true,.pressure_valid=true,.supply_ok=true,.display_ok=true};
}
static void Step(uint32_t now,AppRequest r)
{in.sampled_at=now;AppControl_Step(&c,&in,now,r);}
int main(void)
{
  Reset();assert(c.settings.antifreeze_enabled==1u);
  in.ambient10=21;Step(0u,APP_REQUEST_NONE);assert(!AppControl_Pump(&c));
  in.ambient10=20;Step(1u,APP_REQUEST_NONE);assert(AppControl_Pump(&c)&&c.mode==APP_READY);
  in.ambient10=49;Step(2u,APP_REQUEST_NONE);assert(AppControl_Pump(&c));
  in.ambient10=50;Step(3u,APP_REQUEST_NONE);assert(!AppControl_Pump(&c)&&!c.frost.demand);
  in.ambient10=49;Step(4u,APP_REQUEST_NONE);assert(!AppControl_Pump(&c));
  in.ambient10=20;Step(5u,APP_REQUEST_NONE);assert(AppControl_Pump(&c));
  c.settings.duration_s=30u;Step(30005u,APP_REQUEST_NONE);assert(AppControl_Pump(&c));
  Step(180004u,APP_REQUEST_NONE);assert(AppControl_Pump(&c));
  Step(180005u,APP_REQUEST_NONE);assert(!AppControl_Pump(&c)&&c.frost.phase==APP_FROST_REST);
  in.ambient10=35;Step(360004u,APP_REQUEST_NONE);assert(!AppControl_Pump(&c));
  Step(360005u,APP_REQUEST_NONE);assert(AppControl_Pump(&c));
  Step(360006u,APP_REQUEST_CYCLE);assert(!AppControl_Pump(&c)&&c.frost.phase==APP_FROST_REST);
  Step(360007u,APP_REQUEST_NONE);assert(!AppControl_Pump(&c));
  Step(540006u,APP_REQUEST_NONE);assert(AppControl_Pump(&c));
  c.settings.antifreeze_enabled=0u;Step(540007u,APP_REQUEST_NONE);assert(!AppControl_Pump(&c)&&c.frost.phase==APP_FROST_OFF);
  puts("PASS frost timing: default ON, <=2C/>=5C hysteresis, independent 3min budget, 3min rest, latched cold demand, manual stop rest, disable");
  Reset();Step(0u,APP_REQUEST_POWER);assert(c.mode==APP_OFF);
  in.ambient10=0;Step(1u,APP_REQUEST_NONE);assert(c.mode==APP_OFF&&AppControl_Pump(&c));
  Step(2u,APP_REQUEST_CYCLE);assert(c.mode==APP_OFF&&!AppControl_Pump(&c));
  Step(180001u,APP_REQUEST_NONE);assert(!AppControl_Pump(&c));
  Step(180002u,APP_REQUEST_NONE);assert(AppControl_Pump(&c)&&c.mode==APP_OFF);
  AppH863Model model;AppH863Model_Init(&model,&c,&in);model.now=180002u;
  char reply[384];assert(AppH863_Property(&model,"switch","{\"on\":0}",reply,sizeof reply));
  assert(c.mode==APP_OFF&&!AppControl_Pump(&c)&&c.frost.phase==APP_FROST_REST);
  Reset();in.ambient10=0;Step(0u,APP_REQUEST_CYCLE);assert(c.mode==APP_RUNNING&&c.frost.phase!=APP_FROST_RUN);
  Step(30000u,APP_REQUEST_NONE);assert(AppControl_Pump(&c)&&c.started_at==0u);
  Step(30001u,APP_REQUEST_CYCLE);assert(!AppControl_Pump(&c));
  Step(30002u,APP_REQUEST_NONE);assert(!AppControl_Pump(&c));
  puts("PASS frost integration: panel OFF retains protection, local/cloud explicit OFF stops pump even when panel already OFF, ordinary request owns timer, manual stop cannot restart next tick");
  for(unsigned fault=0u;fault<6u;++fault){
    Reset();in.ambient10=0;Step(0u,APP_REQUEST_NONE);assert(AppControl_Pump(&c));
    if(fault==0u)in.display_ok=false;
    if(fault==1u)in.water_valid=false;
    if(fault==2u)in.pressure_configured=false;
    if(fault==3u)in.pressure_valid=false;
    if(fault==4u)in.supply_ok=false;
    if(fault==5u)in.ambient_valid=false;
    Step(1u,APP_REQUEST_NONE);assert(!AppControl_Pump(&c)&&c.frost.phase==APP_FROST_BLOCKED);
    in.display_ok=in.water_valid=in.pressure_configured=in.pressure_valid=in.supply_ok=in.ambient_valid=true;
    Step(600000u,APP_REQUEST_NONE);assert(!AppControl_Pump(&c));
    in.ambient10=50;Step(600001u,APP_REQUEST_NONE);assert(c.frost.phase==APP_FROST_MONITOR);
    in.ambient10=20;Step(600002u,APP_REQUEST_NONE);assert(AppControl_Pump(&c));
  }
  Reset();in.ambient10=0;in.ambient_valid=false;Step(0u,APP_REQUEST_NONE);assert(!AppControl_Pump(&c));
  Step(1u,APP_REQUEST_CYCLE);assert(AppControl_Pump(&c)&&c.mode==APP_RUNNING); /* Normal operation still available. */
  Reset();in.ambient10=0;in.pressure_configured=false;Step(0u,APP_REQUEST_NONE);assert(!AppControl_Pump(&c));
  c.settings.pressure_enabled=0u;Step(1u,APP_REQUEST_NONE);assert(AppControl_Pump(&c));
  in.sampled_at=1u;AppControl_Step(&c,&in,1002u,APP_REQUEST_NONE);assert(!AppControl_Pump(&c)&&c.frost.phase==APP_FROST_BLOCKED);
  Reset();in.ambient10=0;c.automation_suspended=true;Step(0u,APP_REQUEST_NONE);assert(!AppControl_Pump(&c));
  c.automation_suspended=false;Step(1u,APP_REQUEST_NONE);assert(AppControl_Pump(&c));
  Reset();in.ambient10=0;Step(UINT32_MAX-99u,APP_REQUEST_NONE);assert(AppControl_Pump(&c));
  Step(APP_FROST_RUN_MS-101u,APP_REQUEST_NONE);assert(AppControl_Pump(&c));
  Step(APP_FROST_RUN_MS-100u,APP_REQUEST_NONE);assert(!AppControl_Pump(&c));
  puts("PASS frost guards: display/water/3 pressure/ambient faults, locked recovery, warm-then-cold rearm, ambient fault leaves ordinary available, pressure-only bypass, stale data, store interlock, tick wrap");
}
