#include "product_antifreeze.h"
void AppFrost_Pause(AppFrost *s,uint32_t now)
{s->phase=APP_FROST_REST;s->since=now;}
void AppFrost_Update(AppFrost *s,uint32_t now,bool enabled,bool ambient_valid,int32_t ambient10,bool safe,bool ordinary_running)
{
  if(!enabled){*s=(AppFrost){.phase=APP_FROST_OFF};return;}
  if(s->phase==APP_FROST_OFF)s->phase=APP_FROST_MONITOR;
  if(!ambient_valid||!safe){
    /* A running frost cycle must not silently restart when a fault clears. */
    if(s->phase==APP_FROST_RUN)s->phase=APP_FROST_BLOCKED;
    return;
  }
  if(ambient10>=APP_FROST_STOP10){
    *s=(AppFrost){.phase=APP_FROST_MONITOR};return;
  }
  if(ambient10<=APP_FROST_START10)s->demand=true;
  if(s->phase==APP_FROST_BLOCKED)return;
  if(ordinary_running){
    /* Never double-count/extend a normal cycle or take ownership of its pump. */
    if(s->phase==APP_FROST_RUN)AppFrost_Pause(s,now);
    return;
  }
  if(s->phase==APP_FROST_RUN){
    if(now-s->since>=APP_FROST_RUN_MS)AppFrost_Pause(s,now);
    return;
  }
  if(s->phase==APP_FROST_REST){
    if(now-s->since<APP_FROST_REST_MS)return;
    s->phase=APP_FROST_MONITOR;
  }
  if(s->demand&&s->phase==APP_FROST_MONITOR){s->phase=APP_FROST_RUN;s->since=now;}
}
