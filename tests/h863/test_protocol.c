#include "h863_protocol.h"
#include "product_h863.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <limits.h>
static H863Protocol p;
static AppH863Model model;
static AppControl control;
static AppInputs in;
static unsigned sent;
static bool blocked;
static char last[2200];
static const char config[]="AT+HILINKCONFIG=TEST-NO-CREDENTIALS\r\n";
static bool Send(void *ctx,const char *s,size_t n)
{(void)ctx;if(blocked)return false;assert(n<sizeof last);memcpy(last,s,n);last[n]=0;assert(!strstr(last,"AT+RESTARTWIFI"));++sent;return true;}
static bool Property(void *ctx,const char *sid,const char *request,char *body,size_t n)
{(void)ctx;return AppH863_Property(&model,sid,request,body,n);}
static void Feed(const char *s,uint32_t now){model.now=now;in.sampled_at=now;H863_Feed(&p,(const uint8_t *)s,strlen(s),now);}
static void Init(uint32_t now)
{
  AppSettings settings=AppSettings_Default();AppControl_Init(&control,&settings);
  in=(AppInputs){.water10=300,.ambient10=200,.sampled=true,.sampled_at=now,.water_valid=true,.ambient_valid=true,.display_ok=true,
    .pressure_configured=true,.pressure_valid=true,.supply_ok=true};
  AppH863Model_Init(&model,&control,&in);H863Callbacks cb={NULL,Send,Property};H863_Init(&p,&cb,config,now);sent=0;last[0]=0;blocked=false;
}
static void Configure(uint32_t now)
{
  Feed("AT+POWERON\r\n",now);H863_Poll(&p,now,false);assert(!strcmp(last,config));
  char line[70];snprintf(line,sizeof line,"AT+HILINKCONFIG=OK,%u\r\n",p.checksum);Feed(line,now);
  assert(p.configured&&!p.over);
}
static void PassiveStartup(void)
{
  Init(0u);
  const uint32_t waiting[]={0u,2999u,3000u,8000u,30000u,60000u,3600000u};
  for(unsigned i=0;i<sizeof waiting/sizeof waiting[0];++i){H863_Poll(&p,waiting[i],true);assert(!sent);}
  assert(!p.config_failures&&!p.config_timeouts);
  Feed("AT+HILINKSTATUS=1\r\nAT+HILINKGETCHAR=switch\r\n",3600001u);
  H863_Poll(&p,3600001u,true);assert(!sent&&!p.configured);
  Init(UINT32_MAX-1000u);H863_Poll(&p,5000u,true);assert(!sent);
  for(unsigned failure=0;failure<3u;++failure){
    Init(0u);Feed("AT+POWERON\r\n",0u);H863_Poll(&p,0u,false);
    assert(sent==1u&&!strcmp(last,config)&&p.config_wait);
    if(failure<2u)Feed(failure==0u?"AT+HILINKCONFIG=FAIL,0\r\n":"AT+HILINKCONFIG=OK,999\r\n",1u);
    else H863_Poll(&p,5000u,false);
    assert(p.config_failures==1u&&p.config_timeouts==(failure==2u?1u:0u));
    unsigned before=sent;
    H863_Poll(&p,60000u,true);H863_Poll(&p,3600000u,true);
    assert(sent==before&&!p.configured&&!p.config_wait&&!p.config_pending);
    assert(p.config_failures==1u&&p.config_timeouts==(failure==2u?1u:0u));
    char late[70];snprintf(late,sizeof late,"AT+HILINKCONFIG=OK,%u\r\n",p.checksum);
    Feed(late,3600001u);H863_Poll(&p,3600001u,true);assert(!p.configured&&sent==before);
    Configure(3600010u);H863_Poll(&p,3600011u,false);
    assert(p.configured&&sent==before+1u);
  }
  Init(0u);blocked=true;Feed("AT+POWERON\r\n",0u);
  H863_Poll(&p,0u,false);H863_Poll(&p,8000u,false);assert(!sent&&p.config_pending);
  blocked=false;H863_Poll(&p,8001u,false);H863_Poll(&p,8002u,false);
  assert(sent==1u&&p.config_wait&&!p.config_pending);
  puts("PASS passive startup: silent wait including tick wrap, POWERON-only CONFIG, FAIL/checksum/timeout wait without TX, fresh POWERON recovery, queued reply retry, no RESTARTWIFI");
}
static void Protocol(void)
{
  Init(0u);const char *power="AT+POWERON\r\n";
  for(size_t i=0;i<strlen(power);++i)H863_Feed(&p,(const uint8_t *)power+i,1u,0u);
  assert(p.powerons==1u);H863_Poll(&p,0u,false);assert(sent==1u);
  Feed("AT+HILINKSTATUS=8\r\nAT+HILINKCONFIG=OK,999\r\n",1u);
  assert(p.router&&!p.cloud&&!p.configured);H863_Poll(&p,1u,false);assert(sent==1u&&p.config_failures==1u);
  Configure(10u);Feed("AT+HILINKSTATUS=1\r\n",11u);assert(p.cloud);
  unsigned before=sent;Feed("AT+HILINKGETCHAR=switch\r\nAT+HILINKGETCHAR=switch,SUCCESS\r\nAT+HILINKPUTCHAR=switch,FAIL\r\n",12u);
  assert(sent==before+1u&&!strcmp(last,"AT+HILINKGETCHAR=switch,{\"on\":1}\r\n"));
  H863_Poll(&p,12u,true);assert(!strcmp(last,"AT+TIME\r\n"));
  H863_Poll(&p,3000u,true);assert(strstr(last,"HILINKREPORT")==NULL);
  Feed("AT+HILINKOVER\r\nAT+TIME=20261120,123456\r\n",3001u);
  H863_Poll(&p,3001u,true); /* OVER can request a fresh time first. */
  H863_Poll(&p,3002u,true);assert(strstr(last,"HILINKREPORT=switch,"));
  before=sent;Feed("AT+HILINKREPORT=switch,SUCCESS\r\n",3003u);assert(sent==before&&!p.report_wait);
  Feed("AT+HILINKSTATUS=10\r\n",3004u);assert(!p.cloud&&!p.router);
  before=sent;Feed("AT+HILINKGETCHAR=workingMode\r\n",3005u);assert(sent==before+1u&&!strcmp(last,"AT+HILINKGETCHAR=workingMode,{}\r\n")&&p.unavailable==1u);
  Feed("AT+OTAENABLE\r\n",3006u);H863_Poll(&p,3006u,false);assert(!strcmp(last,"AT+OTAENABLE=0\r\n"));
  Feed("AT+BLESTATUS=262\r\n",3007u);assert(p.ble==262u);
  Feed("AT+POWERON\r\n",3008u);assert(!p.over&&!p.cloud&&!p.configured&&p.powerons==3u);
  Init(0);Configure(0);blocked=true;Feed("AT+OTAENABLE\r\n",1u);H863_Poll(&p,1u,false);assert(p.tx_errors==1u&&p.ota_pending);blocked=false;
  H863_Poll(&p,2u,false);assert(!p.ota_pending&&!strcmp(last,"AT+OTAENABLE=0\r\n"));
  char huge[1200];memset(huge,'A',sizeof huge);H863_Feed(&p,(uint8_t *)huge,sizeof huge,2u);Feed("\r\nAT+OTAENABLE\r\n",3u);H863_Poll(&p,3u,false);assert(!strcmp(last,"AT+OTAENABLE=0\r\n"));
  H863_LostInput(&p);Feed("AT+HILINKPUTCHAR=switch,{\"on\":0}\r\n",4u);assert(control.mode==APP_READY);
  Feed("AT+HILINKPUTCHAR=switch,{\"on\":0}\r\n",5u);assert(control.mode==APP_OFF);
  Feed("AT+APPDELTEDEVICE\r\n",6u);assert(p.deleted&&!p.configured&&!p.over);
  puts("PASS AT stream/session: fragmented CRLF, interleaved status/config checksum, ACK separation, OVER report gate, unavailable, OTA refusal, loss/oversize recovery");
}
static void Calendar(void)
{
  Init(UINT32_MAX-500u);Feed("AT+TIME=20240228,235959\r\n",UINT32_MAX-500u);
  assert(p.date.valid);H863_Poll(&p,499u,false);assert(p.date.month==2u&&p.date.day==29u&&p.date.second==0u);
  H863_Poll(&p,86400499u,false);assert(p.date.month==3u&&p.date.day==1u);
  H863Date saved=p.date;
  const char *invalid[]={"0","20230229,000000","20261120,240000","20261301,000000","20261120,12345x","19991231,235959","20261120,123456extra"};
  for(unsigned i=0;i<sizeof invalid/sizeof invalid[0];++i){char line[80];snprintf(line,sizeof line,"AT+TIME=%s\r\n",invalid[i]);Feed(line,86400499u);assert(!memcmp(&p.date,&saved,sizeof saved));}
  Feed("AT+TIME=20261231,235959\r\n",86400499u);H863_Poll(&p,86401499u,false);assert(p.date.year==2027u&&p.date.month==1u&&p.date.day==1u);
  puts("PASS Beijing calendar: exact digits, invalid/zero preservation, leap day, year rollover, monotonic tick wrap");
}
static void Control(void)
{
  Init(0);Configure(0);Feed("AT+HILINKPUTCHAR=zeroColdSwitch,{\"on\":1}\r\n",1u);
  assert(control.mode==APP_RUNNING&&strstr(last,"{\"on\":1}"));uint32_t started=control.started_at;
  Feed("AT+HILINKPUTCHAR=zeroColdSwitch,{\"on\":1}\r\n",100u);assert(control.started_at==started&&control.cycles==1u);
  Feed("AT+HILINKPUTCHAR=switch,{\"on\":1}\r\n",200u);assert(control.mode==APP_RUNNING);
  Feed("AT+HILINKPUTCHAR=switch,{\"on\":0}\r\n",300u);assert(control.mode==APP_OFF&&!AppControl_Pump(&control));
  Feed("AT+HILINKPUTCHAR=switch,{\"on\":0}\r\n",400u);assert(control.mode==APP_OFF);
  Feed("AT+HILINKPUTCHAR=zeroColdSwitch,{\"on\":1}\r\n",500u);assert(control.mode==APP_OFF&&strstr(last,"{\"on\":0}"));
  Feed("AT+HILINKPUTCHAR=switch,{\"on\":1}\r\n",600u);assert(control.mode==APP_READY);
  in.pressure_configured=false;Feed("AT+HILINKPUTCHAR=zeroColdSwitch,{\"on\":1}\r\n",700u);assert(control.mode==APP_READY&&control.fault==APP_PRESSURE_UNSET&&!AppControl_Pump(&control));
  Feed("AT+HILINKPUTCHAR=temperature,{\"target\":45}\r\n",800u);assert(control.settings.target10==420u&&strstr(last,"\"target\":42"));
  Feed("AT+HILINKPUTCHAR=OperationTime,{\"OperationTime\":210}\r\n",900u);assert(control.settings.duration_s==180u);
  Feed("AT+HILINKGETCHAR=commonFaultDetection\r\n",901u);assert(strstr(last,"\"code\":4")&&strstr(last,"压力待标定"));
  in.water_valid=false;Feed("AT+HILINKGETCHAR=temperature\r\n",902u);assert(!strstr(last,"current"));
  in.water_valid=true;in.water10=600;Feed("AT+HILINKGETCHAR=temperature\r\n",903u);assert(!strstr(last,"current"));
  int32_t value;assert(H863_IntegerProperty(" { \"on\" : 1 } ","on",&value)&&value==1);
  const char *bad[]={"{\"on\":1,\"x\":0}","{\"on\":true}","{\"on\":1.0}","{\"on\":01}","{\"on\":1}junk","{\"on\":2147483648}","{\"on\":\"1\"}","{\"on\":1,\"on\":0}"};
  for(unsigned i=0;i<sizeof bad/sizeof bad[0];++i)assert(!H863_IntegerProperty(bad[i],"on",&value));
  puts("PASS product mapping: idempotent on/off, duplicate run, off and pressure lock, actual reply, no persistent parameter writes, no invented temperature, strict integer JSON");
}
int main(void){PassiveStartup();Protocol();Calendar();Control();return 0;}
