#include "product_app.h"
#include "product_io.h"
#include "product_ui.h"
#include "product_store.h"
#include "product_h863.h"
#include "product_tds.h"
#include "product_voice.h"
#include "product_graphics.h"
#include "product_display.h"
#include "product_screen_policy.h"
#include "board_sdram.h"
#include "board_ssd2828.h"
#include "debug_log.h"
#include "firmware_version.h"
#include "main.h"

extern SDRAM_HandleTypeDef hsdram1;
extern LTDC_HandleTypeDef hltdc;
BoardSDRAM_Status ProductMemory_Quick(volatile uint16_t *,size_t,size_t,BoardSDRAM_Report *);
#define FRAME_BYTES DISPLAY_NATIVE_FRAME_BYTES
static volatile uint16_t *const frames[]={
  (volatile uint16_t *)BOARD_SDRAM_BASE_ADDRESS,
  (volatile uint16_t *)(BOARD_SDRAM_BASE_ADDRESS+FRAME_BYTES)};
static AppControl control;
static AppView view;
static AppScreenPolicy screen;
static bool watchdog_ready;
static uint32_t log_at,notice_at;
static uint32_t draw_last_ms,draw_max_ms;

void ProductApp_EmergencyStop(void){AppIO_Safe();}
static void ProductService(void){AppH863_Service();AppTDS_Service();AppVoice_Service();}
static void StoreService(void){AppIO_Safe();AppIO_WatchdogFeed();ProductService();}
static void DisplayService(void)
{
  if(!AppDisplay_Ready()){
    uint32_t now=HAL_GetTick();const AppIO *io=AppIO_Update(now,false);
    /* Allow local OFF/ON during long manufacturer waits, without Flash saves
       or recursive rendering. Cycle requests remain blocked by display_ok. */
    AppRequest request=(io->short_keys&1u)!=0u?APP_REQUEST_POWER:APP_REQUEST_NONE;
    if(request!=APP_REQUEST_NONE)view.settings=view.editing=false;
    AppControl_Step(&control,&io->inputs,HAL_GetTick(),request);
    view.inputs=&io->inputs;AppIO_Safe();
  }
  ProductService();
  if(!AppDisplay_Ready())AppIO_Safe();
  AppIO_WatchdogFeed();
}
static bool DrawFrame(unsigned index)
{
  uint32_t begin=HAL_GetTick();
  view.now=begin;
  /* Communication can apply a remote request at a render checkpoint.
     Freeze this frame while the protected control and physical output stay live. */
  AppControl snapshot=control;AppInputs inputs=*view.inputs;AppView frame_view=view;
  if(!AppStore_Writable()&&frame_view.notice==APP_NOTICE_NONE)frame_view.notice=APP_NOTICE_STORAGE;
  if(!AppDisplay_Ready()){
    /* First frame describes the state after display recovery, while live
       control remains locked until VBlank and backlight enable succeed. */
    inputs.display_ok=true;AppControl_Step(&snapshot,&inputs,begin,APP_REQUEST_NONE);
  }
  frame_view.control=&snapshot;frame_view.inputs=&inputs;frame_view.tds=AppTDS_Reading(begin);
  bool drawn=AppUI_Draw(&frame_view,frames[index],FRAME_BYTES);
  draw_last_ms=HAL_GetTick()-begin;
  if(draw_last_ms>draw_max_ms)draw_max_ms=draw_last_ms;
  return drawn;
}
void ProductApp_Init(void (*init_ltdc)(void))
{
  draw_last_ms=draw_max_ms=0u;watchdog_ready=false;
  AppSettings settings;bool restored=AppStore_Load(&settings);
  AppControl_Init(&control,&settings);AppIO_Init();
  const AppIO *io=AppIO_Update(HAL_GetTick(),false);
  AppScreenPolicy_Init(&screen,HAL_GetTick(),io->radar_level,APP_RADAR_ACTIVE_LEVEL);
  view=(AppView){.control=&control,.inputs=&io->inputs,.draft=settings};
  AppH863_Init(&control,&io->inputs);
  AppTDS_Init();
  AppStore_SetService(StoreService);
  AppGfx_SetService(ProductService);
  (void)DebugLog_Printf("[APP][RADAR] PE5 raw=%s active=%d wake=%s; RL5 pull-up can read HIGH without module\r\n",
    io->radar_level?"HIGH":"LOW",APP_RADAR_ACTIVE_LEVEL,settings.radar_wake?"ON":"OFF");
  (void)DebugLog_Printf("[APP][SCREEN] PD13/pin101 LOW=ON HIGH=OFF idle=%lums (0=never)\r\n",
    (unsigned long)AppScreenPolicy_TimeoutMs(settings.auto_sleep));
  (void)DebugLog_Printf("[APP] " H863_FIRMWARE_VERSION " settings=%s target=%lu.%lu duration=%lus minimum=30s care=%lu pressure=%s\r\n",
    restored?"RESTORED":"DEFAULT",(unsigned long)settings.target10/10u,(unsigned long)settings.target10%10u,
    (unsigned long)settings.duration_s,(unsigned long)settings.care,!settings.pressure_enabled?"DISABLED":(APP_PRESSURE_CONFIGURED?"CONFIGURED":"UNCONFIGURED/PUMP-LOCKED"));
  (void)DebugLog_Printf("[APP][FROST] enabled=%lu start<=2C stop>=5C run=180s rest=180s initial parameters\r\n",
    (unsigned long)settings.antifreeze_enabled);
  BoardSDRAM_Report memory={0};uint32_t begin=HAL_GetTick();
  BoardSDRAM_Status status=BoardSDRAM_Initialize(&hsdram1,&memory);
  if(status==BOARD_SDRAM_OK)status=ProductMemory_Quick(frames[0],BOARD_SDRAM_SIZE_BYTES,2u*FRAME_BYTES,&memory);
  (void)DebugLog_Printf("[APP][MEMORY] status=%u phase=%s elapsed=%lums (frame region + sparse addresses)\r\n",
    (unsigned)status,memory.phase,(unsigned long)(HAL_GetTick()-begin));
  AppIO_Safe();
  watchdog_ready=AppIO_WatchdogStart();
  AppDisplay_Init(status==BOARD_SDRAM_OK&&watchdog_ready,init_ltdc,DrawFrame,DisplayService);
  log_at=HAL_GetTick();DebugLog_SetStage("product-app");
  (void)DebugLog_Printf("[APP][BOOT] screen=%s watchdog=%s now=%lums; new requests only\r\n",
    AppDisplay_State(),watchdog_ready?"ON(~6s nominal)":"FAIL/PUMP-LOCKED",(unsigned long)log_at);
}
static void Notice(AppNotice notice,uint32_t now){view.notice=notice;notice_at=now;}
static AppRequest HandleKeys(const AppIO *io,uint32_t now)
{
  unsigned short_keys=io->short_keys,long_keys=io->long_keys;
  if((short_keys&1u)!=0u){view.settings=view.editing=false;return APP_REQUEST_POWER;}
  if((long_keys&1u)!=0u){
    view.settings=view.editing=false;
    if(control.fault!=APP_OK||(control.mode==APP_OFF&&control.frost.phase!=APP_FROST_RUN))Notice(APP_NOTICE_BLOCKED,now);
    return APP_REQUEST_CYCLE;
  }
  if(control.mode==APP_OFF)return APP_REQUEST_NONE;
  if((long_keys&~1u)!=0u)Notice(APP_NOTICE_UNAVAILABLE,now);
  if((short_keys&2u)!=0u){view.settings=!view.settings;view.editing=false;view.selection=0u;view.draft=control.settings;view.notice=APP_NOTICE_NONE;}
  if(!view.settings)return APP_REQUEST_NONE;
  if((short_keys&(4u|8u))!=0u){
    bool up=(short_keys&4u)!=0u;
    if(!view.editing)view.selection=(view.selection+(up?APP_SETTING_COUNT-1u:1u))%APP_SETTING_COUNT;
    else if(view.selection==APP_SETTING_TEMPERATURE){
      if(up&&view.draft.target10<600u)view.draft.target10+=10u;
      if(!up&&view.draft.target10>200u)view.draft.target10-=10u;
    }else if(view.selection==APP_SETTING_DURATION){
      if(up&&view.draft.duration_s<600u)view.draft.duration_s+=30u;
      if(!up&&view.draft.duration_s>30u)view.draft.duration_s-=30u;
    }else if(view.selection==APP_SETTING_LANGUAGE)view.draft.language^=1u;
    else if(view.selection==APP_SETTING_CARE)view.draft.care^=1u;
    else if(view.selection==APP_SETTING_ORIENTATION)view.draft.portrait^=1u;
    else if(view.selection==APP_SETTING_SLEEP)
      view.draft.auto_sleep=(view.draft.auto_sleep+((short_keys&8u)!=0u?1u:APP_SLEEP_COUNT-1u))%APP_SLEEP_COUNT;
    else if(view.selection==APP_SETTING_RADAR)view.draft.radar_wake^=1u;
    else if(view.selection==APP_SETTING_PRESSURE)view.draft.pressure_enabled^=1u;
    else if(view.selection==APP_SETTING_ANTIFREEZE)view.draft.antifreeze_enabled^=1u;
  }
  if((short_keys&16u)!=0u){
    if(view.selection==APP_SETTING_BACK){view.settings=view.editing=false;}
    else if(view.selection==APP_SETTING_VERSION){view.editing=false;view.notice=APP_NOTICE_NONE;}
    else if(AppControl_Pump(&control))Notice(APP_NOTICE_RUNNING,now);
    else if(!view.editing){view.draft=control.settings;view.editing=true;}
    else {
      AppIO_Safe();AppIO_WatchdogFeed();
      AppH863_BeforeStore();
      bool saved=AppStore_Save(&view.draft);
      AppH863_AfterStore();
      AppIO_WatchdogFeed();
      if(saved)control.settings=view.draft;
      else view.draft=control.settings;
      view.editing=false;Notice(saved?APP_NOTICE_SAVED:APP_NOTICE_SAVE_FAILED,HAL_GetTick());
      (void)DebugLog_Printf("[APP][SETTINGS] save=%s language=%lu target10=%lu duration=%lu care=%lu portrait=%lu sleep=%lu radar=%lu pressure_enabled=%lu antifreeze=%lu\r\n",
        saved?"OK":"FAIL",(unsigned long)control.settings.language,(unsigned long)control.settings.target10,(unsigned long)control.settings.duration_s,(unsigned long)control.settings.care,
        (unsigned long)control.settings.portrait,(unsigned long)control.settings.auto_sleep,(unsigned long)control.settings.radar_wake,(unsigned long)control.settings.pressure_enabled,(unsigned long)control.settings.antifreeze_enabled);
    }
  }
  return APP_REQUEST_NONE;
}
static void UpdateDisplay(uint32_t now)
{
  AppDisplay_Update(now);
}
void ProductApp_Update(void)
{
  uint32_t now=HAL_GetTick();const AppIO *io=AppIO_Update(now,AppDisplay_Ready()&&watchdog_ready);
  bool was_awake=screen.awake;
  AppIO key_io=*io;
  AppScreenPolicy_Keys(&screen,now,io->keys_down,AppControl_Pump(&control),&key_io.short_keys,&key_io.long_keys);
  AppRequest request=HandleKeys(&key_io,now);now=HAL_GetTick();
  if(view.notice!=APP_NOTICE_NONE&&now-notice_at>=2500u)view.notice=APP_NOTICE_NONE;
  AppFrostPhase old_frost=control.frost.phase;
  AppMode old_mode=control.mode;AppReason old_fault=control.fault;bool old_pump=AppControl_Pump(&control);
  AppControl_Step(&control,&io->inputs,now,request);
  AppIO_Pump(AppControl_Pump(&control));
  if(old_frost!=control.frost.phase)
    (void)DebugLog_Printf("[APP][FROST] phase=%u ambient10=%ld valid=%u panel_on=%u pump=%u\r\n",
      control.frost.phase,(long)io->inputs.ambient10,io->inputs.ambient_valid,control.mode!=APP_OFF,AppControl_Pump(&control));
  if(old_frost!=control.frost.phase&&
      (control.frost.phase==APP_FROST_RUN||control.frost.phase==APP_FROST_BLOCKED))
    AppScreenPolicy_Activity(&screen,now);
  if(old_mode!=control.mode||old_fault!=control.fault||old_pump!=AppControl_Pump(&control)){
    (void)DebugLog_Printf("[APP][STATE] mode=%u fault=%u reason=%u pump=%u elapsed=%lums\r\n",
      control.mode,control.fault,control.reason,AppControl_Pump(&control),(unsigned long)control.elapsed_ms);
  }
  view.inputs=&io->inputs;view.lora_seen=io->lora_received;view.lora_at=io->lora_last_at;
  if(AppH863_Update(HAL_GetTick())){view.settings=view.editing=false;view.draft=control.settings;}
  if(AppH863_TakeActivity())AppScreenPolicy_Activity(&screen,HAL_GetTick());
  AppIO_Pump(AppControl_Pump(&control));
  AppTDS_Service();AppVoice_Service();
  view.wifi_online=AppH863_Online();view.date=AppH863_Date();
  now=HAL_GetTick();uint32_t events=screen.events;bool settled=screen.settled;
  bool important_fault=control.fault!=APP_OK&&control.fault!=APP_PRESSURE_UNSET;
  if(important_fault&&control.fault!=old_fault)AppScreenPolicy_Activity(&screen,now);
  AppScreenPolicy_Update(&screen,now,io->radar_level,AppScreenPolicy_TimeoutMs(control.settings.auto_sleep),control.settings.radar_wake!=0u);
  if(screen.events!=events||screen.settled!=settled)
    (void)DebugLog_Printf("[APP][RADAR] stable=%s changes=%lu active=%d wake=%s\r\n",screen.level?"HIGH":"LOW",(unsigned long)screen.events,screen.active_level,control.settings.radar_wake?"ON":"OFF");
  AppDisplay_SetAwake(screen.awake);
  if(was_awake!=screen.awake)
    (void)DebugLog_Printf("[APP][SCREEN] %s tick=%lu\r\n",screen.awake?"WAKE":"SLEEP",(unsigned long)now);
  /* LoRa remains an activity icon. H863 uses protected control requests. */
  bool display_was_ready=AppDisplay_Ready();
  UpdateDisplay(now);
  /* Give the user a full timeout after the first/recovered frame is visible. */
  if(!display_was_ready&&AppDisplay_Ready()&&screen.awake)
    AppScreenPolicy_Activity(&screen,HAL_GetTick());
  if(!AppDisplay_Ready())AppIO_Safe();
  now=HAL_GetTick();
  if(now-log_at>=1000u){
    log_at=now;
    (void)DebugLog_Printf("[APP][ALIVE] " H863_FIRMWARE_VERSION " tick=%lu mode=%u fault=%u pump=%u water=%ld raw=%u ambient=%ld raw=%u pressure=%u configured=%u enabled=%lu flow=%u pulses=%lu LoRa_RX=%lu err=%lu draw=%lums draw_max=%lums\r\n",
      (unsigned long)now,control.mode,control.fault,AppControl_Pump(&control),(long)io->inputs.water10,io->inputs.water_raw,
      (long)io->inputs.ambient10,io->inputs.ambient_raw,io->inputs.pressure_raw,APP_PRESSURE_CONFIGURED,(unsigned long)control.settings.pressure_enabled,io->inputs.flow,
      (unsigned long)io->flow_pulses,(unsigned long)io->lora_bytes,(unsigned long)io->lora_errors,(unsigned long)draw_last_ms,(unsigned long)draw_max_ms);
  }
  AppIO_WatchdogFeed();
}
