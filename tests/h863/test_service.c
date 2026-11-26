#include "product_h863.h"
#include "h863_uart.h"
#include "product_io.h"
#include "main.h"
#include "debug_log.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
const char *HiLink_Congfig="AT+HILINKCONFIG=TEST-NO-CREDENTIALS\r\n";
static uint32_t tick;
static const char *incoming;
static bool gap,pump;
static unsigned pauses,logs,safes,sent;
static char last[2100];
uint32_t HAL_GetTick(void){return tick;}
void H863UART_Init(void){}
void H863UART_Poll(void){++tick;}
void H863UART_DiscardAfterPause(void){gap=true;++pauses;}
bool H863UART_Send(void *context,const char *s,size_t n)
{(void)context;assert(n<sizeof last);memcpy(last,s,n);last[n]=0;assert(!strstr(last,"AT+RESTARTWIFI"));++sent;return true;}
size_t H863UART_Read(uint8_t *bytes,size_t capacity,bool *lost)
{
  *lost=gap;gap=false;if(!incoming)return 0u;
  size_t n=strlen(incoming);if(n>capacity)n=capacity;
  memcpy(bytes,incoming,n);incoming+=n;if(!*incoming)incoming=NULL;return n;
}
H863UARTStats H863UART_Stats(void){return (H863UARTStats){0};}
void AppIO_Pump(bool on){pump=on;}
void AppIO_Safe(void){pump=false;++safes;}
int DebugLog_Write(const char *s){(void)s;++logs;return 0;}
int DebugLog_Printf(const char *format,...)
{char s[600];va_list args;va_start(args,format);int n=vsnprintf(s,sizeof s,format,args);va_end(args);assert(n>=0&&n<256);++logs;return 0;}
int main(void)
{
  AppControl c;AppSettings settings=AppSettings_Default();AppControl_Init(&c,&settings);
  AppInputs in={.sampled=true,.sampled_at=0,.water10=300,.water_valid=true,.pressure_configured=true,.pressure_valid=true,.supply_ok=true,.display_ok=true};
  AppH863_Init(&c,&in);
  for(unsigned i=0;i<12u;++i){tick+=5000u;in.sampled_at=tick;AppH863_Update(tick);assert(!sent);}
  incoming="AT+POWERON\r\n";AppH863_Service();assert(sent==1u&&strstr(last,"HILINKCONFIG"));
  unsigned checksum=0u;for(const char *s=HiLink_Congfig;*s;++s)checksum=(checksum+(uint8_t)*s)&255u;
  char reply[90];snprintf(reply,sizeof reply,"AT+HILINKCONFIG=OK,%u\r\nAT+HILINKSTATUS=1\r\n",checksum);
  incoming=reply;AppH863_Service();assert(AppH863_Online());
  incoming="AT+TIME=20261120,120000\r\n";AppH863_Update(tick);H863Date d=AppH863_Date();assert(d.valid&&d.day==20u&&d.month==11u);
  for(unsigned i=0;i<200u;++i){tick+=5u;in.sampled_at=tick;AppH863_Update(tick);}
  d=AppH863_Date();assert(d.year==2026u&&d.month==11u&&d.day==20u&&d.hour==12u&&d.minute==0u&&d.second<5u);
  assert(!AppH863_TakeActivity());
  in.sampled_at=tick;incoming="AT+HILINKPUTCHAR=zeroColdSwitch,{\"on\":1}\r\n";
  assert(AppH863_Update(tick)&&c.mode==APP_RUNNING&&pump&&strstr(last,"{\"on\":1}"));
  assert(AppH863_TakeActivity()&&!AppH863_TakeActivity());
  incoming="AT+APPDELTEDEVICE\r\n";AppH863_Update(tick);assert(c.mode==APP_OFF&&!pump&&safes==1u&&!AppH863_Online());
  /* Reconnect after deletion: otherwise the protocol deliberately ignores
     property traffic and the store-busy assertions would be vacuous. */
  incoming="AT+POWERON\r\n";AppH863_Service();
  incoming=reply;AppH863_Service();assert(AppH863_Online());
  AppH863_BeforeStore();assert(c.automation_suspended);in.sampled_at=tick;
  incoming="AT+HILINKPUTCHAR=switch,{\"on\":1}\r\n";AppH863_Service();assert(c.mode==APP_OFF&&!pump);
  incoming="AT+HILINKPUTCHAR=zeroColdSwitch,{\"on\":1}\r\n";AppH863_Service();assert(c.mode==APP_OFF&&!pump);
  incoming="AT+HILINKGETCHAR=temperature\r\n";AppH863_Service();assert(strstr(last,"current"));
  incoming="AT+HILINKPUTCHAR=switch,{\"on\":0}\r\n";AppH863_Service();assert(c.mode==APP_OFF&&!pump);
  incoming="AT+HILINKGETCHAR=tem";AppH863_Service();
  AppH863_AfterStore();assert(pauses==0u&&!c.automation_suspended);
  incoming="perature\r\n";AppH863_Service();assert(strstr(last,"current"));
  incoming="AT+HILINKPUTCHAR=switch,{\"on\":1}\r\n";AppH863_Update(tick);assert(c.mode==APP_READY);
  in.sampled_at=tick;incoming="AT+HILINKPUTCHAR=zeroColdSwitch,{\"on\":1}\r\n";AppH863_Update(tick);assert(c.mode==APP_RUNNING&&pump);
  incoming="AT+HILINKPUTCHAR=switch,{\"on\":0}\r\n";AppH863_Update(tick);assert(c.mode==APP_OFF&&!pump);
  tick+=5000u;AppH863_Update(tick);assert(logs>0u);
  unsigned before=sent;
  /* No pause-induced RX discard remains in external Flash storage. */
  incoming="\r\nAT+POWERON\r\n";AppH863_Service();assert(sent==before+1u);
  tick+=5001u;AppH863_Update(tick);tick+=10000u;AppH863_Update(tick);assert(sent==before+1u);
  incoming="AT+POWERON\r\n";AppH863_Service();assert(sent==before+2u);
  puts("PASS actual APP communications service: passive startup, protected replies/deletion, connected store-busy start rejection with queries/OFF active, partial RX preserved and starts resume after store, logs fit 256-byte logger");
}
