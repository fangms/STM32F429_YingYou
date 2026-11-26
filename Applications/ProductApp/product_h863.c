#include "product_h863.h"
#include "h863_uart.h"
#include "product_io.h"
#include "debug_log.h"
#include "main.h"
/* Compile the user's original configuration source directly; no credentials in
   this repository, generated headers, diagnostic logs, or source snapshots. */
extern const char *HiLink_Congfig;
static H863Protocol protocol;
static AppH863Model model;
static bool ready,servicing,changed;
static bool user_activity;
static uint32_t log_at,telemetry_at,previous_lines,previous_unavailable;
static unsigned previous_status,previous_ble;
static bool Property(void *context,const char *sid,const char *request,char *body,size_t n)
{
  (void)context;model.now=HAL_GetTick();
  uint32_t accepted=model.accepted;
  bool result=AppH863_Property(&model,sid,request,body,n);
  if(model.accepted!=accepted)user_activity=true;
  if(request){AppIO_Pump(AppControl_Pump(model.control));changed=true;}
  return result;
}
void AppH863_Init(AppControl *control,const AppInputs *in)
{
  AppH863Model_Init(&model,control,in);
  user_activity=false;
  H863Callbacks cb={.context=NULL,.send=H863UART_Send,.property=Property};
  H863_Init(&protocol,&cb,HiLink_Congfig,HAL_GetTick());
  H863UART_Init();ready=true;previous_status=previous_ble=~0u;telemetry_at=log_at=HAL_GetTick();
  (void)DebugLog_Write("[H863][START] USART1=115200 8N1 RX=circular-DMA TX=IT; EN=unchanged; startup=WAIT_POWERON restart=DISABLED; config=original external source; advanced attributes unavailable\r\n");
}
void AppH863_Service(void)
{
  if(!ready||servicing)return;
  servicing=true;H863UART_Poll();
  uint8_t bytes[256];bool gap;size_t n;
  /* Bound one render checkpoint; repeated checkpoints drain a burst. */
  for(unsigned batch=0;batch<4u;++batch){
    n=H863UART_Read(bytes,sizeof bytes,&gap);
    if(gap)H863_LostInput(&protocol);
    if(n)H863_Feed(&protocol,bytes,n,HAL_GetTick());
    if(n<sizeof bytes)break;
  }
  if(protocol.deleted){
    protocol.deleted=false;model.deleted=true;AppH863_Apply(&model,HAL_GetTick());
    AppIO_Safe();changed=true;user_activity=true;
  }
  /* Active reports belong to the main update. Queries and OTA refusal can be
     serviced here without drawing, parameter writes, or recursive UI work. */
  H863_Poll(&protocol,HAL_GetTick(),false);H863UART_Poll();servicing=false;
}
bool AppH863_Update(uint32_t now)
{
  AppH863_Service();now=HAL_GetTick();model.now=now;
  H863_Poll(&protocol,now,true);
  if(now-log_at>=1000u){
    H863UARTStats stats=H863UART_Stats();log_at=now;
    if(now-telemetry_at>=5000u||protocol.lines!=previous_lines||protocol.status!=previous_status||protocol.ble!=previous_ble||stats.rx_errors||stats.rx_drops){
      telemetry_at=now;
      (void)DebugLog_Printf("[H863][STATE] config=%u over=%u cloud=%u router=%u status=%lu ble=%lu time=%u lines=%lu POWERON=%lu unsupported=%lu rejected=%lu report_fail=%lu\r\n",
        protocol.configured,protocol.over,protocol.cloud,protocol.router,(unsigned long)protocol.status,(unsigned long)protocol.ble,protocol.date.valid,
        (unsigned long)protocol.lines,(unsigned long)protocol.powerons,
        (unsigned long)protocol.unavailable,(unsigned long)model.rejected,(unsigned long)protocol.report_failures);
      (void)DebugLog_Printf("[H863][UART] RX=%lu err=%lu drop=%lu TXerr=%lu TXdrop=%lu recover=%lu parse_err=%lu reply=%lu\r\n",
        (unsigned long)stats.rx_bytes,(unsigned long)stats.rx_errors,(unsigned long)stats.rx_drops,
        (unsigned long)stats.tx_errors,(unsigned long)stats.tx_drops,(unsigned long)stats.recoveries,(unsigned long)protocol.malformed,(unsigned long)protocol.replies);
      (void)DebugLog_Printf("[H863][CONFIG] bytes=%lu checksum_expected=%u checksum_reply=%lu failures=%lu timeouts=%lu wait_poweron=%u restart=DISABLED\r\n",
        (unsigned long)protocol.config_length,protocol.checksum,(unsigned long)protocol.observed_checksum,
        (unsigned long)protocol.config_failures,(unsigned long)protocol.config_timeouts,
        (unsigned)(!protocol.configured&&!protocol.config_pending&&!protocol.config_wait));
    }
    if(protocol.unavailable!=previous_unavailable)(void)DebugLog_Write("[H863][UNAVAILABLE] requested attribute has no defined implementation; empty JSON, no fabricated value; check module FAIL/OVER on hardware\r\n");
    previous_lines=protocol.lines;previous_status=protocol.status;previous_ble=protocol.ble;
    previous_unavailable=protocol.unavailable;
  }
  bool result=changed;changed=false;return result;
}
bool AppH863_Online(void){return ready&&protocol.configured&&protocol.cloud;}
bool AppH863_TakeActivity(void){bool result=user_activity;user_activity=false;return result;}
H863Date AppH863_Date(void){return protocol.date;}
void AppH863_BeforeStore(void){model.store_busy=true;model.control->automation_suspended=true;}
void AppH863_AfterStore(void)
{
  model.store_busy=false;model.control->automation_suspended=false;
  /* SPI NOR writes do not stall internal instruction fetch. Cooperative
     service keeps RX/queries active; do not discard requests already received. */
}
