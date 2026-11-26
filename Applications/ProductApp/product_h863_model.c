#include "product_h863.h"
#include <stdio.h>
#include <string.h>
void AppH863Model_Init(AppH863Model *m,AppControl *c,const AppInputs *in)
{*m=(AppH863Model){.control=c,.inputs=in};}
static unsigned FaultCode(AppReason fault)
{
  switch(fault){
    case APP_NO_WATER:return 1u;case APP_WATER_FAULT:return 2u;
    case APP_PRESSURE_FAULT:return 3u;case APP_PRESSURE_UNSET:return 4u;
    case APP_DISPLAY_FAULT:return 5u;case APP_OVERRUN:return 6u;
    default:return 0u;
  }
}
bool AppH863_Property(void *context,const char *sid,const char *request,char *body,size_t n)
{
  AppH863Model *m=context;AppControl *c=m->control;int32_t value;
  if(request){
    bool on_service=!strcmp(sid,"switch"),cycle_service=!strcmp(sid,"zeroColdSwitch");
    if((on_service||cycle_service)&&H863_IntegerProperty(request,"on",&value)&&value>=0&&value<=1){
      if(m->store_busy&&value==1){++m->rejected;}
      else {
        /* This runs in main context, including cooperative render checkpoints.
           The caller draws from a snapshot and immediately applies the safe output. */
        if(on_service){m->power_pending=true;m->power_on=value!=0;}
        else {m->cycle_pending=true;m->cycle_on=value!=0;}
        ++m->accepted;
        AppH863_Apply(m,m->now);
      }
    }else ++m->rejected;
  }
  if(!strcmp(sid,"switch"))(void)snprintf(body,n,"{\"on\":%u}",c->mode!=APP_OFF);
  else if(!strcmp(sid,"zeroColdSwitch"))(void)snprintf(body,n,"{\"on\":%u}",AppControl_Pump(c));
  else if(!strcmp(sid,"temperature")){
    bool current=m->inputs->sampled&&m->now-m->inputs->sampled_at<=APP_SAMPLE_MAX_AGE_MS&&m->inputs->water_valid&&m->inputs->water10>=0&&m->inputs->water10<=500;
    bool target=c->settings.target10<=500u;
    if(current&&target)(void)snprintf(body,n,"{\"current\":%ld,\"target\":%lu}",(long)((m->inputs->water10+5)/10),(unsigned long)c->settings.target10/10u);
    else if(current)(void)snprintf(body,n,"{\"current\":%ld}",(long)((m->inputs->water10+5)/10));
    else if(target)(void)snprintf(body,n,"{\"target\":%lu}",(unsigned long)c->settings.target10/10u);
    else return false;
  }else if(!strcmp(sid,"OperationTime"))(void)snprintf(body,n,"{\"OperationTime\":%lu}",(unsigned long)c->settings.duration_s);
  else if(!strcmp(sid,"commonFaultDetection")){
    unsigned code=FaultCode(c->fault);
    static const char *const en[]={"","No water supply","Water temperature sensor invalid","Pressure sensor invalid","Pressure calibration required","Display fault","Maximum runtime exceeded"};
    static const char *const zh[]={"","停水保护","水温探头异常","压力传感器异常","压力待标定，禁止启动","显示异常","运行上限保护"};
    (void)snprintf(body,n,"{\"code\":%u,\"status\":%u,\"message\":\"%s\"}",code,code!=0u,c->settings.language?en[code]:zh[code]);
  }else {++m->unavailable;return false;}
  return true;
}
void AppH863_Apply(AppH863Model *m,uint32_t now)
{
  AppControl *c=m->control;
  if(m->deleted){m->power_pending=true;m->power_on=false;m->cycle_pending=false;m->deleted=false;}
  if(m->power_pending){
    if(!m->power_on&&c->frost.phase==APP_FROST_RUN)
      AppControl_Step(c,m->inputs,now,APP_REQUEST_CYCLE);
    if(m->power_on!=(c->mode!=APP_OFF))AppControl_Step(c,m->inputs,now,APP_REQUEST_POWER);
    m->power_pending=false;
  }
  if(m->cycle_pending){
    if(m->cycle_on!=AppControl_Pump(c)){
      if(!m->cycle_on||c->mode!=APP_OFF)AppControl_Step(c,m->inputs,now,APP_REQUEST_CYCLE);
    }
    m->cycle_pending=false;
  }
}
