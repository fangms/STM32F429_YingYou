#include "product_display.h"
#include "product_io.h"
#include "board_ssd2828.h"
#include "board_sdram.h"
#include "display_surface.h"
#include "debug_log.h"
#include "main.h"
#include <stddef.h>

#define MAX_ATTEMPTS 3u
#define RETRY_OFF_MS 200u
#define STABLE_MS 60000u
#define HEALTH_MS 1000u
#define FRAME_MS 200u
#define COMMIT_MS 100u
#define ALARM_MS 30000u
#define NOTE_MS 200u
extern LTDC_HandleTypeDef hltdc;
typedef enum { WAIT_RETRY, WAIT_FRAME, RUNNING, EXHAUSTED } State;
static State state;
static void (*initialize_ltdc)(void),(*service_tasks)(void);
static bool (*draw_frame)(unsigned);
static unsigned attempts,failures,recoveries,front,notes;
static uint32_t queued_at,queued_delay,pending_at,draw_at,stable_at,health_at,group_at,note_at;
static bool pending,had_fault,alarm_started;
static bool light_wanted,lit,force_draw,pending_wake;
static const uintptr_t frames[] = {
  BOARD_SDRAM_BASE_ADDRESS, BOARD_SDRAM_BASE_ADDRESS + DISPLAY_NATIVE_FRAME_BYTES
};

bool AppDisplay_Ready(void) { return state == RUNNING; }
bool AppDisplay_Visible(void) { return state==RUNNING&&lit; }
void AppDisplay_SetAwake(bool awake)
{
  if(light_wanted==awake)return;
  light_wanted=awake;
  if(!awake){
    (void)BoardSSD2828_SetBacklight(false);lit=false;pending_wake=false;
  }else force_draw=true; /* Enable only after a newly rendered VBlank commit. */
}
const char *AppDisplay_State(void)
{
  switch (state) {
    case WAIT_RETRY: return "RETRY-WAIT";
    case WAIT_FRAME: return "FRAME-WAIT";
    case RUNNING: return "READY";
    default: return "FAILED";
  }
}
static void Service(void) { if (service_tasks != NULL) service_tasks(); }
static void Alarm(uint32_t now)
{
  if (state != EXHAUSTED) return;
  if (!alarm_started || now - group_at >= ALARM_MS) {
    alarm_started = true; group_at = note_at = now; notes = 1u;
    AppIO_Beep();
    (void)DebugLog_Printf("[DISPLAY][ALARM] 3-short-beeps repeat=30s attempts=%u failures=%u\r\n", attempts, failures);
  } else if (notes < 3u && now - note_at >= NOTE_MS) {
    note_at = now; ++notes; AppIO_Beep();
  }
}
static void Exhaust(const char *phase)
{
  state = EXHAUSTED;
  (void)DebugLog_Printf("[DISPLAY][EXHAUSTED] phase=%s attempts=%u failures=%u; pump OFF; alarm ON\r\n",phase,attempts,failures);
}
static void Fail(const char *phase, unsigned status, const BoardSSD2828_DisplayReport *report)
{
  /* Invalidate before any service callback can apply a remote pump request. */
  state = WAIT_RETRY; pending = false; had_fault = true; ++failures;
  lit=false;pending_wake=false;
  AppIO_Safe(); Service();
  if (hltdc.Instance != NULL) __HAL_LTDC_DISABLE(&hltdc);
  (void)BoardSSD2828_SetBacklight(false);
  (void)DebugLog_Printf("[DISPLAY][FAIL] phase=%s status=%u attempt=%u/%u failures=%u\r\n",phase,status,attempts,MAX_ATTEMPTS,failures);
  if (report != NULL && report->register_mismatch)
    (void)DebugLog_Printf("[DISPLAY][REGISTER] reg=0x%02X expected=0x%04X actual=0x%04X\r\n",
      (unsigned)report->failed_register,(unsigned)report->expected,(unsigned)report->actual);
  BoardSSD2828_Shutdown();
  queued_at = HAL_GetTick(); queued_delay = RETRY_OFF_MS;
  if (attempts >= MAX_ATTEMPTS) Exhaust(phase);
}
static bool Prepare(void)
{
  hltdc.Instance->ICR = LTDC_ICR_CFUIF | LTDC_ICR_CTERRIF;
  for (unsigned i = 0u; i < 2u; ++i) {
    __HAL_LTDC_LAYER_DISABLE(&hltdc,i);
    LTDC_LayerCfgTypeDef *c = &hltdc.LayerCfg[i];
    c->Alpha0 = 0u; c->Backcolor = (LTDC_ColorTypeDef){0};
    c->BlendingFactor1 = LTDC_BLENDING_FACTOR1_PAxCA;
    c->BlendingFactor2 = LTDC_BLENDING_FACTOR2_PAxCA;
    LTDC_LAYER(&hltdc,i)->DCCR = 0u;
    LTDC_LAYER(&hltdc,i)->BFCR = c->BlendingFactor1 | c->BlendingFactor2;
  }
  hltdc.Instance->BCCR = 0u; __DSB(); hltdc.Instance->SRCR = LTDC_SRCR_VBR;
  for (unsigned poll = 0u; poll < 50u; ++poll) {
    if ((hltdc.Instance->SRCR & LTDC_SRCR_VBR) == 0u) return true;
    HAL_Delay(1u); Service();
  }
  return false;
}
static void Attempt(void)
{
  ++attempts; AppIO_Safe(); Service();
  (void)DebugLog_Printf("[DISPLAY][ATTEMPT] %u/%u tick=%lums\r\n",attempts,MAX_ATTEMPTS,(unsigned long)HAL_GetTick());
  if (hltdc.Instance != NULL) {
    __HAL_LTDC_DISABLE(&hltdc);
    if (HAL_LTDC_DeInit(&hltdc) != HAL_OK) { Fail("ltdc-deinit",1u,NULL); return; }
    /* DeInit disables pins/clock but retains peripheral shadow registers. */
    __HAL_RCC_LTDC_FORCE_RESET();
    __HAL_RCC_LTDC_RELEASE_RESET();
  }
  SSD2828_ProbeReport probe = {0};
  SSD2828_Status status = BoardSSD2828_Probe(&probe);
  if (status != SSD2828_OK) { Fail(probe.phase,(unsigned)status,NULL); return; }
  initialize_ltdc();
  if (!Prepare()) { Fail("ltdc-prepare",1u,NULL); return; }
  BoardSSD2828_DisplayReport panel = {0};
  status = BoardSSD2828_StartPanelDark(true,&panel);
  if (status != SSD2828_OK) { Fail(panel.phase,(unsigned)status,&panel); return; }
  if (!draw_frame(0u)) { Fail("draw-first",1u,NULL); return; }
  if (HAL_LTDC_SetAddress_NoReload(&hltdc,(uint32_t)frames[0],0u) != HAL_OK) {
    Fail("frame-address",1u,NULL); return;
  }
  __HAL_LTDC_LAYER_ENABLE(&hltdc,0u); __DSB(); hltdc.Instance->SRCR = LTDC_SRCR_VBR;
  front = 1u; pending = true; pending_wake=light_wanted;force_draw=false;
  pending_at = draw_at = HAL_GetTick(); state = WAIT_FRAME;
}
void AppDisplay_Init(bool prerequisites_ok, void (*init_ltdc)(void),
                     bool (*draw)(unsigned), void (*service)(void))
{
  initialize_ltdc = init_ltdc; draw_frame = draw; service_tasks = service;
  attempts = failures = recoveries = front = notes = 0u;
  pending = had_fault = alarm_started = false;
  light_wanted=true;lit=force_draw=pending_wake=false;
  queued_at = HAL_GetTick(); queued_delay = 0u; state = WAIT_RETRY;
  BoardSSD2828_SetService(service);
  if (!prerequisites_ok || init_ltdc == NULL || draw == NULL) {
    AppIO_Safe(); Exhaust("memory/watchdog/prerequisite");
  }
}
void AppDisplay_Update(uint32_t now)
{
  if (state == EXHAUSTED) { Alarm(now); return; }
  if (state == WAIT_RETRY) {
    if (now - queued_at >= queued_delay) Attempt();
    return; /* Attempt advances time; never compare its timestamps to old now. */
  }
  if ((hltdc.Instance->ISR & (LTDC_ISR_FUIF | LTDC_ISR_TERRIF)) != 0u) {
    Fail("scan",(unsigned)hltdc.Instance->ISR,NULL); return;
  }
  if (pending) {
    if ((hltdc.Instance->SRCR & LTDC_SRCR_VBR) != 0u) {
      if (now - pending_at >= COMMIT_MS) Fail("vblank-timeout",1u,NULL);
      return;
    }
    front ^= 1u; pending = false;
    if(pending_wake&&light_wanted&&!lit){
      if(!BoardSSD2828_SetBacklight(true)){Fail("backlight",1u,NULL);return;}
      lit=true;
    }
    pending_wake=false;
    if (state == WAIT_FRAME) {
      state = RUNNING; stable_at = health_at = now; alarm_started = false;
      (void)DebugLog_Printf("[APP][FIRST-FRAME] committed=%lums attempt=%u (software evidence)\r\n",(unsigned long)now,attempts);
      if (had_fault) {
        had_fault = false; ++recoveries;
        (void)DebugLog_Printf("[DISPLAY][RECOVERED] count=%u attempts=%u failures=%u; new requests only\r\n",recoveries,attempts,failures);
      }
    }
  }
  if (now - health_at >= HEALTH_MS) {
    health_at = now; BoardSSD2828_DisplayReport report = {0};
    SSD2828_Status status = BoardSSD2828_CheckVideo(&report);
    if (status != SSD2828_OK) {
      (void)DebugLog_Printf("[DISPLAY][HEALTH-RECHECK] status=%u reg=0x%02X expected=0x%04X actual=0x%04X\r\n",
        (unsigned)status,(unsigned)report.failed_register,(unsigned)report.expected,(unsigned)report.actual);
      HAL_Delay(1u); Service();
      status = BoardSSD2828_CheckVideo(&report);
      if (status != SSD2828_OK) { Fail(report.phase,(unsigned)status,&report); return; }
    }
    now = HAL_GetTick();
  }
  if (attempts != 0u && now - stable_at >= STABLE_MS) {
    attempts = 0u;
    (void)DebugLog_Printf("[DISPLAY][STABLE] 60s; retry budget restored; failures=%u recoveries=%u\r\n",failures,recoveries);
  }
  if (!force_draw&&now - draw_at < FRAME_MS) return;
  force_draw=false;
  unsigned back = front ^ 1u;
  if (!draw_frame(back)) { Fail("draw",1u,NULL); return; }
  if (HAL_LTDC_SetAddress_NoReload(&hltdc,(uint32_t)frames[back],0u) != HAL_OK) {
    Fail("frame-address",1u,NULL); return;
  }
  __DSB(); hltdc.Instance->SRCR = LTDC_SRCR_VBR;
  pending_wake=light_wanted&&!lit;
  pending = true; pending_at = draw_at = HAL_GetTick();
}
