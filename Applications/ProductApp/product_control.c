#include "product_control.h"
#include "ntc_temperature.h"
#include "product_screen_policy.h"
#include <stddef.h>

AppSettings AppSettings_Default(void) { return (AppSettings){420u,180u,0u,0u,0u,1u,0u,1u,1u}; }
bool AppSettings_Valid(const AppSettings *s)
{
  return s!=NULL && s->target10>=200u && s->target10<=600u && s->target10%10u==0u &&
    s->duration_s>=APP_MIN_RUN_MS/1000u && s->duration_s<=APP_MAX_RUN_MS/1000u &&
    s->duration_s%30u==0u && s->language<=1u && s->care<=1u && s->portrait<=1u && s->auto_sleep<APP_SLEEP_COUNT && s->radar_wake<=1u && s->pressure_enabled<=1u && s->antifreeze_enabled<=1u;
}
void AppControl_Init(AppControl *s,const AppSettings *settings)
{
  *s=(AppControl){.settings=AppSettings_Valid(settings)?*settings:AppSettings_Default(),.mode=APP_READY};
}
static AppReason Fault(const AppInputs *in,uint32_t now,bool pressure_enabled)
{
  if(!in->display_ok) return APP_DISPLAY_FAULT;
  if(!in->sampled || now-in->sampled_at>APP_SAMPLE_MAX_AGE_MS || !in->water_valid) return APP_WATER_FAULT;
  /* User-selected pressure bypass never changes raw inputs or other guards. */
  if(!pressure_enabled) return APP_OK;
  if(!in->pressure_configured) return APP_PRESSURE_UNSET;
  if(!in->pressure_valid) return APP_PRESSURE_FAULT;
  if(!in->supply_ok) return APP_NO_WATER;
  return APP_OK;
}
static void Stop(AppControl *s,AppReason reason,uint32_t now)
{
  if(s->mode==APP_RUNNING) s->elapsed_ms=now-s->started_at;
  s->mode=APP_READY;
  s->reason=reason;
}
void AppControl_Step(AppControl *s,const AppInputs *in,uint32_t now,AppRequest request)
{
  /* A long Power / remote pump-OFF stops an active frost cycle, even while
     panel power is OFF. Preserve a complete rest interval before reevaluation. */
  bool frost_stop=request==APP_REQUEST_CYCLE&&s->frost.phase==APP_FROST_RUN;
  bool normal_stop=request==APP_REQUEST_CYCLE&&s->mode==APP_RUNNING;
  if(frost_stop||normal_stop){AppFrost_Pause(&s->frost,now);s->reason=APP_STOP_MANUAL;}
  if(frost_stop)request=APP_REQUEST_NONE;
  AppReason previous=s->fault;
  s->fault=Fault(in,now,s->settings.pressure_enabled!=0u);
  bool ambient_ok=in->sampled&&now-in->sampled_at<=APP_SAMPLE_MAX_AGE_MS&&in->ambient_valid;
  AppFrostPhase previous_frost=s->frost.phase;
  AppFrost_Update(&s->frost,now,s->settings.antifreeze_enabled!=0u,ambient_ok,in->ambient10,
    s->fault==APP_OK&&!s->automation_suspended,s->mode==APP_RUNNING||request==APP_REQUEST_CYCLE||
      (s->mode!=APP_OFF&&in->flow&&s->flow_armed));
  if(previous_frost!=APP_FROST_RUN&&s->frost.phase==APP_FROST_RUN)s->reason=APP_OK;
  /* Frost owns the physical pump until its stop condition. Do not turn an
     active frost cycle into a normal request or reset its timer. */
  if(frost_stop){s->flow_armed=false;return;}
  if(s->fault!=APP_OK || previous!=APP_OK || s->mode==APP_OFF) s->flow_armed=false;
  bool trigger=in->flow && s->flow_armed;
  if(in->flow) s->flow_armed=false;
  else if(s->fault==APP_OK && previous==APP_OK && s->mode!=APP_OFF) s->flow_armed=true;
  if(request==APP_REQUEST_POWER) {
    if(s->mode==APP_OFF) { s->mode=APP_READY;s->reason=APP_OK; }
    else { Stop(s,APP_STOP_MANUAL,now);s->mode=APP_OFF; }
    s->flow_armed=false;
    return;
  }
  if(s->mode==APP_OFF) return;
  if(s->fault!=APP_OK) { Stop(s,s->fault,now);return; }
  if(previous!=APP_OK) { s->reason=APP_OK;trigger=false; }
  if(s->mode==APP_RUNNING) {
    s->elapsed_ms=now-s->started_at;
    if(request==APP_REQUEST_CYCLE) Stop(s,APP_STOP_MANUAL,now);
    else if(s->elapsed_ms>=s->settings.duration_s*1000u) Stop(s,APP_STOP_TIME,now);
    else if(s->elapsed_ms>=APP_MAX_RUN_MS) Stop(s,APP_OVERRUN,now);
    else if(s->elapsed_ms>=APP_MIN_RUN_MS && in->water10>=(int32_t)s->settings.target10)
      Stop(s,APP_STOP_TEMPERATURE,now);
    return; /* Repeated flow requests never reset/extend/requeue a running cycle. */
  }
  if(s->frost.phase==APP_FROST_RUN)return;
  if(request==APP_REQUEST_CYCLE || trigger) {
    s->mode=APP_RUNNING;s->reason=APP_OK;s->started_at=now;s->elapsed_ms=0u;++s->cycles;
    s->flow_armed=false;
  }
}
bool AppControl_Pump(const AppControl *s) { return (s->mode==APP_RUNNING || s->frost.phase==APP_FROST_RUN) && s->fault==APP_OK; }
bool AppNTC_Convert(uint16_t raw,int16_t compensation10,int32_t *temperature10)
{ return NTC_Convert(raw,compensation10,temperature10)==NTC_RESULT_OK; }
