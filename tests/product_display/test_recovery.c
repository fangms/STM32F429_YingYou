/* Runs the actual APP entry/update and display manager. No physical pixels or
   real rail voltages are modelled; failures and VBlank are injected here. */
#include "../../Applications/ProductApp/product_app.c"
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static LTDC_TypeDef registers;
LTDC_HandleTypeDef hltdc;
SDRAM_HandleTypeDef hsdram1;
static AppIO test_io;
static uint32_t tick,last_service,max_service_gap,attempt_at[16],beep_at[32];
static unsigned attempts,fail_mask,health_failures,checks,commits,frame_commits,beeps,services;
static unsigned draws,deinits,first_frame_logs,exhausted_logs,recovery_logs;
static bool backlight,pump,stuck_reload,fail_draw,fail_address,memory_ok,watchdog_ok;
static bool remote_cycle,remote_activity,initial_radar;
static unsigned tds_services,voice_services;
static int32_t ambient_test;
static uint32_t voice_last,voice_max_gap;
static uint32_t tds_last,tds_max_gap;
static bool stick_after_draw,deinit_fail;
static void (*board_service)(void),(*gfx_service)(void);
static void (*store_service)(void);
static bool store_writable;
static AppNotice drawn_notice;

uint32_t HAL_GetTick(void){return tick;}
void HAL_Delay(uint32_t ms)
{
  tick+=ms;
  if(!stuck_reload && (registers.SRCR&LTDC_SRCR_VBR)!=0u){
    registers.SRCR=0u;++commits;if(hltdc.address!=0u)++frame_commits;
  }
  if(registers.ICR){registers.ISR&=~registers.ICR;registers.ICR=0u;}
}
static void BoardWait(unsigned ms)
{for(unsigned i=0;i<ms;++i){HAL_Delay(1u);if(board_service)board_service();}}
void BoardSSD2828_SetService(void (*service)(void)){board_service=service;}
bool BoardSSD2828_SetBacklight(bool on)
{
  if(on){assert(frame_commits!=0u && registers.SRCR==0u);if(!AppDisplay_Ready())assert(!pump);}
  backlight=on;return true;
}
void BoardSSD2828_Shutdown(void){backlight=false;}
SSD2828_Status BoardSSD2828_Probe(SSD2828_ProbeReport *r)
{
  assert(!backlight&&!pump && (registers.GCR&LTDC_GCR_LTDCEN)==0u);
  assert(attempts<16u);attempt_at[attempts++]=tick;
  *r=(SSD2828_ProbeReport){.phase="probe"};BoardWait(30u);
  return SSD2828_OK;
}
SSD2828_Status BoardSSD2828_StartPanelDark(bool scan,BoardSSD2828_DisplayReport *r)
{
  assert(scan&&!backlight&&!pump);
  *r=(BoardSSD2828_DisplayReport){.phase="video-registers"};
  if((fail_mask&(1u<<(attempts-1u)))!=0u)return SSD2828_REGISTER_MISMATCH;
  BoardWait(1800u);r->video_enabled=true;r->commands_sent=true;return SSD2828_OK;
}
SSD2828_Status BoardSSD2828_StartPanel(bool scan,BoardSSD2828_DisplayReport *r)
{
  SSD2828_Status s=BoardSSD2828_StartPanelDark(scan,r);
  if(s==SSD2828_OK)BoardSSD2828_SetBacklight(true);
  return s;
}
SSD2828_Status BoardSSD2828_CheckVideo(BoardSSD2828_DisplayReport *r)
{
  ++checks;*r=(BoardSSD2828_DisplayReport){.phase="video-health"};
  if(health_failures){--health_failures;return SSD2828_REGISTER_MISMATCH;}
  return SSD2828_OK;
}
HAL_StatusTypeDef HAL_LTDC_DeInit(LTDC_HandleTypeDef *ltdc)
{assert(ltdc==&hltdc);++deinits;return deinit_fail?HAL_ERROR:HAL_OK;}
void TestResetLTDC(void){memset(&registers,0,sizeof registers);hltdc.address=0u;}
static void InitLTDC(void)
{hltdc.Instance=&registers;registers.GCR=LTDC_GCR_LTDCEN;}
HAL_StatusTypeDef HAL_LTDC_SetAddress_NoReload(LTDC_HandleTypeDef *ltdc,uint32_t address,uint32_t layer)
{assert(ltdc==&hltdc&&layer==0u);ltdc->address=address;return fail_address?HAL_ERROR:HAL_OK;}
BoardSDRAM_Status BoardSDRAM_Initialize(SDRAM_HandleTypeDef *s,BoardSDRAM_Report *r)
{(void)s;r->phase="memory";return memory_ok?BOARD_SDRAM_OK:BOARD_SDRAM_MEMORY_MISMATCH;}
BoardSDRAM_Status ProductMemory_Quick(volatile uint16_t *p,size_t n,size_t frames_n,BoardSDRAM_Report *r)
{(void)p;(void)n;(void)frames_n;(void)r;return BOARD_SDRAM_OK;}
bool AppStore_Load(AppSettings *s){*s=AppSettings_Default();return true;}
bool AppStore_Save(const AppSettings *s){(void)s;return true;}
bool AppStore_Writable(void){return store_writable;}
void AppStore_SetService(void (*service)(void)){store_service=service;}
void AppH863_BeforeStore(void){}
void AppIO_Init(void){memset(&test_io,0,sizeof test_io);test_io.radar_level=initial_radar;}
const AppIO *AppIO_Update(uint32_t now,bool display_ok)
{
  test_io.inputs=(AppInputs){.sampled=true,.sampled_at=now,.water10=250,.ambient10=ambient_test,
    .water_valid=true,.ambient_valid=true,.pressure_configured=true,
    .pressure_valid=true,.supply_ok=true,.display_ok=display_ok};
  return &test_io;
}
void AppIO_Safe(void){pump=false;}
void AppIO_Pump(bool on){pump=on;}
void AppIO_Beep(void){assert(beeps<32u);beep_at[beeps++]=tick;}
bool AppIO_WatchdogStart(void){return watchdog_ok;}
void AppIO_WatchdogFeed(void){}
void AppH863_Init(AppControl *c,const AppInputs *in){(void)c;(void)in;}
void AppH863_Service(void)
{
  uint32_t gap=tick-last_service;if(gap>max_service_gap)max_service_gap=gap;
  last_service=tick;++services;
  /* A real protected remote request during reinitialization must stay off. */
  if(remote_cycle&&!AppDisplay_Ready()){
    AppControl_Step(&control,&test_io.inputs,tick,APP_REQUEST_CYCLE);
    pump=AppControl_Pump(&control);assert(!pump);
  }
}
bool AppH863_Update(uint32_t now){(void)now;AppH863_Service();return false;}
bool AppH863_Online(void){return true;}
H863Date AppH863_Date(void){return (H863Date){0};}
void AppH863_AfterStore(void){}
bool AppH863_TakeActivity(void){bool result=remote_activity;remote_activity=false;return result;}
void AppVoice_Service(void)
{uint32_t gap=tick-voice_last;if(gap>voice_max_gap)voice_max_gap=gap;voice_last=tick;++voice_services;}
void AppTDS_Init(void){}
void AppTDS_Service(void)
{uint32_t gap=tick-tds_last;if(gap>tds_max_gap)tds_max_gap=gap;tds_last=tick;++tds_services;}
BA111Reading AppTDS_Reading(uint32_t now)
{return (BA111Reading){.state=BA111_UNVERIFIED,.ppm=(uint16_t)(tds_services%3001u),.at=now};}
void AppGfx_SetService(void (*service)(void)){gfx_service=service;}
bool AppUI_Draw(const AppView *v,volatile uint16_t *pixels,size_t n)
{
  (void)n;++draws;BA111Reading snapshot=v->tds;drawn_notice=v->notice;
  if(backlight){assert((uintptr_t)pixels!=hltdc.address);assert(registers.SRCR==0u);}
  for(unsigned i=0;i<70u;++i){HAL_Delay(1u);if(gfx_service)gfx_service();}
  assert(v->tds.ppm==snapshot.ppm&&v->tds.at==snapshot.at);
  if(stick_after_draw)stuck_reload=true;
  return !fail_draw;
}
HAL_StatusTypeDef DebugLog_Printf(const char *format,...)
{
  char s[512];va_list args;va_start(args,format);int n=vsnprintf(s,sizeof s,format,args);va_end(args);
  assert(n>=0 && n<256);
  if(strstr(s,"[APP][FIRST-FRAME]"))++first_frame_logs;
  if(strstr(s,"[DISPLAY][EXHAUSTED]"))++exhausted_logs;
  if(strstr(s,"[DISPLAY][RECOVERED]"))++recovery_logs;
  return HAL_OK;
}
HAL_StatusTypeDef DebugLog_Write(const char *s){(void)s;return HAL_OK;}
void DebugLog_SetStage(const char *s){(void)s;}
static void Reset(uint32_t start)
{
  memset(&registers,0,sizeof registers);memset(&hltdc,0,sizeof hltdc);
  attempts=fail_mask=health_failures=checks=commits=frame_commits=beeps=services=draws=deinits=0u;
  first_frame_logs=exhausted_logs=recovery_logs=0u;
  tick=last_service=start;max_service_gap=0u;
  backlight=pump=stuck_reload=fail_draw=fail_address=remote_cycle=remote_activity=false;
  stick_after_draw=deinit_fail=initial_radar=false;
  memory_ok=watchdog_ok=true;board_service=gfx_service=NULL;
  store_writable=true;store_service=NULL;drawn_notice=APP_NOTICE_NONE;
  ambient_test=220;tds_services=voice_services=0u;tds_last=voice_last=start;tds_max_gap=voice_max_gap=0u;
}
static void Step(unsigned ms){HAL_Delay(ms);ProductApp_Update();}
static void Run(unsigned ms){uint32_t start=tick;while(tick-start<ms)Step(5u);}
static void Boot(void){ProductApp_Init(InitLTDC);}
int main(void)
{
  Reset(0u);store_writable=false;Boot();Run(2500u);
  assert(backlight&&drawn_notice==APP_NOTICE_STORAGE&&view.notice==APP_NOTICE_NONE&&store_service);
  unsigned old_services=services,old_tds=tds_services,old_voice=voice_services;pump=true;store_service();
  assert(!pump&&services>old_services&&tds_services>old_tds&&voice_services>old_voice);
  view.notice=APP_NOTICE_SAVE_FAILED;notice_at=tick;Run(250u);
  assert(drawn_notice==APP_NOTICE_SAVE_FAILED);Run(3000u);assert(drawn_notice==APP_NOTICE_STORAGE);
  store_writable=true;Run(250u);assert(drawn_notice==APP_NOTICE_NONE);
  puts("PASS actual APP storage integration: persistent readonly notice without mutating transient notices, fault clears, registered cooperative service keeps pump safe and H863/TDS/voice alive");
  Reset(0u);Boot();Run(35000u);assert(!backlight&&!pump);
  ambient_test=0;Run(300u);assert(backlight&&pump&&control.mode==APP_READY&&control.frost.phase==APP_FROST_RUN);
  test_io.short_keys=1u;Step(5u);test_io.short_keys=0u;
  assert(control.mode==APP_OFF&&pump);
  test_io.long_keys=1u;Step(5u);test_io.long_keys=0u;
  assert(control.mode==APP_OFF&&!pump&&control.frost.phase==APP_FROST_REST);
  Run(100u);assert(!pump);
  puts("PASS actual APP frost: cold start wakes sleeping display, panel OFF retains pump, long Power stops frost while OFF with no immediate restart");
  /* Real application path: boot with unconnected/pulled-HIGH PE5. */
  Reset(0u);initial_radar=true;Boot();Run(2500u);
  assert(backlight&&control.settings.radar_wake==0u&&test_io.radar_level);
  Run(35000u);assert(!backlight&&!pump&&AppDisplay_Ready()&&!screen.awake&&screen.level);
  control.settings.radar_wake=1u;Run(300u);assert(backlight&&screen.awake);
  Run(35000u);assert(backlight);
  test_io.radar_level=false;Run(150u);Run(30000u);assert(!backlight);
  control.settings.radar_wake=0u;test_io.radar_level=true;Run(400u);assert(!backlight);
  remote_activity=true;Run(300u);assert(backlight);Run(30000u);assert(!backlight);
  puts("PASS actual APP disconnected radar: HIGH cannot hold/wake by default; enable presence/absence, disable, remote wake and timeout");
  Reset(0u);Boot();assert(!backlight);Run(2500u);
  assert(backlight&&attempts==1u&&first_frame_logs==1u&&beeps==0u);
  assert(!pump&&max_service_gap<100u);

  /* Actual APP idle/wake path with a confirmed radar level, not compile defaults. */
  screen.active_level=1;screen.activity_at=tick-APP_SCREEN_IDLE_MS;Step(5u);
  assert(!backlight&&AppDisplay_Ready()&&!AppDisplay_Visible()&&!screen.awake);
  unsigned before_draws=draws;
  test_io.keys_down=2u;Step(5u);assert(screen.awake&&!view.settings);
  Run(250u);assert(backlight&&draws>before_draws&&attempts==1u);
  test_io.keys_down=0u;test_io.short_keys=2u;Step(5u);assert(!view.settings);
  test_io.short_keys=0u;Step(5u);test_io.short_keys=2u;Step(5u);assert(view.settings);
  test_io.short_keys=0u;
  screen.activity_at=tick-APP_SCREEN_IDLE_MS;Step(5u);assert(!backlight);
  remote_activity=true;Step(5u);Run(250u);assert(backlight&&screen.awake);

  /* A frame queued while asleep cannot turn on light on wake. A fresh frame
     must be drawn and committed first, even if a prior VBlank is outstanding. */
  AppDisplay_SetAwake(false);HAL_Delay(250u);AppDisplay_Update(tick);
  assert(registers.SRCR!=0u);before_draws=draws;AppDisplay_SetAwake(true);
  HAL_Delay(5u);AppDisplay_Update(tick);assert(!backlight&&draws>before_draws);
  HAL_Delay(5u);AppDisplay_Update(tick);assert(backlight);
  AppDisplay_SetAwake(false);registers.ISR=LTDC_ISR_FUIF;AppDisplay_Update(tick);
  assert(!backlight);
  uint32_t retry_begin=tick;
  while(tick-retry_begin<2500u){HAL_Delay(5u);AppDisplay_Update(tick);}
  assert(AppDisplay_Ready()&&!backlight&&attempts==2u);
  AppDisplay_SetAwake(true);HAL_Delay(5u);AppDisplay_Update(tick);
  HAL_Delay(5u);AppDisplay_Update(tick);assert(backlight);

  Reset(0u);fail_mask=3u;Boot();remote_cycle=true;Run(3500u);remote_cycle=false;
  assert(backlight&&attempts==3u&&first_frame_logs==1u&&recovery_logs==1u);
  assert(attempt_at[1]-attempt_at[0]>=200u && attempt_at[2]-attempt_at[1]>=200u);
  assert(!pump&&beeps==0u&&max_service_gap<100u&&tds_services>0u&&tds_max_gap<100u&&voice_services>0u&&voice_max_gap<100u);
  control.mode=APP_RUNNING;control.fault=APP_OK;pump=true;
  registers.ISR=LTDC_ISR_FUIF;Step(5u);assert(!pump&&!backlight);
  Run(500u);assert(attempts==3u&&exhausted_logs==1u&&beeps==3u);
  Run(30000u);assert(attempts==3u&&beeps==6u);
  assert(beep_at[1]-beep_at[0]>=200u&&beep_at[3]-beep_at[0]>=30000u);

  Reset(0u);fail_mask=~0u;Boot();Run(2000u);
  assert(attempts==3u&&!backlight&&beeps==3u&&exhausted_logs==1u);
  Run(5000u);assert(attempts==3u);

  Reset(0u);Boot();Run(2500u);Run(61000u);
  remote_activity=true;health_failures=1u;Run(1100u);assert(backlight&&attempts==1u);
  control.mode=APP_RUNNING;control.fault=APP_OK;control.started_at=tick;pump=true;
  remote_cycle=true;health_failures=2u;Run(3500u);remote_cycle=false;
  assert(backlight&&attempts==2u&&!pump&&control.mode==APP_READY&&recovery_logs==1u&&deinits>=1u);

  Reset(0u);Boot();Run(2500u);
  assert(tick-screen.activity_at<1000u); /* Full idle period after first frame. */
  control.mode=APP_RUNNING;control.fault=APP_OK;control.started_at=tick;pump=true;
  screen.activity_at=tick-APP_SCREEN_IDLE_MS;Step(5u);
  assert(!backlight&&pump&&AppDisplay_Ready()); /* Screen sleep is not power off. */
  control.settings.radar_wake=1u;test_io.radar_level=true;Run(150u);Run(250u);
  assert(backlight&&pump&&screen.awake&&control.mode==APP_RUNNING);
  test_io.radar_level=false;Run(150u);Run(30000u);
  assert(!backlight&&pump); /* Confirmed absence allows idle timer again. */

  Reset(UINT32_MAX-500u);fail_mask=1u;Boot();Run(3000u);
  assert(backlight&&attempts==2u&&recovery_logs==1u);

  Reset(0u);stuck_reload=true;Boot();Run(2000u);
  assert(attempts==3u&&!backlight&&first_frame_logs==0u&&beeps==3u);
  Reset(0u);stick_after_draw=true;Boot();Run(4000u);
  assert(!backlight&&first_frame_logs==0u&&beeps==3u);
  Reset(0u);Boot();Run(2500u);deinit_fail=true;registers.ISR=LTDC_ISR_TERRIF;
  Run(1500u);assert(!backlight&&deinits==2u&&beeps==3u);
  Reset(0u);fail_draw=true;Boot();Run(7000u);assert(attempts==3u&&!backlight);
  Reset(0u);fail_address=true;Boot();Run(7000u);assert(attempts==3u&&!backlight);

  Reset(0u);memory_ok=false;Boot();Run(1000u);assert(attempts==0u&&draws==0u&&beeps==3u&&!pump);
  Reset(0u);watchdog_ok=false;Boot();Run(1000u);assert(attempts==0u&&draws==0u&&beeps==3u&&!pump);
  puts("PASS actual APP/display: bounded startup/runtime recovery, committed frame before backlight, diagnostics and beep cadence, stable budget, health recheck, wraparound, protected requests and cooperative service, memory/watchdog lockouts");
}
