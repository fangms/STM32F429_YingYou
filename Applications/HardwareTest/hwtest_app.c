#include "hwtest_app.h"
#include "board_test.h"
#include "board_sdram.h"
#include "board_ssd2828.h"
#include "board_display_diag.h"
#include "debug_log.h"
#include "display_config.h"
#include "hwtest_memory.h"
#include "main.h"

extern SDRAM_HandleTypeDef hsdram1;
extern LTDC_HandleTypeDef hltdc;
#define SCREEN_FRAME0 ((volatile uint16_t *)BOARD_SDRAM_BASE_ADDRESS)
#define SCREEN_FRAME1 ((volatile uint16_t *)(BOARD_SDRAM_BASE_ADDRESS + DISPLAY_TEST_FRAME_BYTES))
_Static_assert(2u * DISPLAY_TEST_FRAME_BYTES <= BOARD_SDRAM_SIZE_BYTES, "Two test frames must fit SDRAM");
static BoardSDRAM_Report sdram_report;
static SSD2828_ProbeReport bridge_report;
static SSD2828_Status bridge_status = SSD2828_INVALID_ARGUMENT;
static BoardSSD2828_DisplayReport panel_report;
static SSD2828_Status panel_status = SSD2828_INVALID_ARGUMENT;
static BoardDisplayDiag display_diag;
static BoardTest board_test;
static bool ltdc_scan_active, screen_active;
static bool deep_startup;
bool HWTestApp_DeepStartup(void) { return deep_startup; }

void HWTestApp_Init(void (*init_ltdc)(void))
{
  deep_startup=HAL_GPIO_ReadPin(SET_KEY_GPIO_Port,SET_KEY_Pin)==GPIO_PIN_RESET;
  BoardTest_Init(&board_test, HAL_GetTick());
  board_test.memory_full=deep_startup;
  uint32_t memory_start=HAL_GetTick();
  (void)DebugLog_Printf("[BOOT-TIME] mode=%s begin=%lums; hold SET at power-on for full test\r\n",deep_startup?"FULL":"QUICK",(unsigned long)memory_start);
  (void)DebugLog_Printf("[MCU] IDCODE=0x%08lX\r\n", (unsigned long)DBGMCU->IDCODE);
  (void)DebugLog_Printf("[FMC][REG] SDCR1=0x%08lX SDTR1=0x%08lX\r\n",
                       (unsigned long)hsdram1.Instance->SDCR[0],
                       (unsigned long)hsdram1.Instance->SDTR[0]);
  (void)DebugLog_Printf("[GPIOE] MODER=0x%08lX AFRL=0x%08lX PUPDR=0x%08lX OSPEEDR=0x%08lX\r\n",
                       (unsigned long)GPIOE->MODER, (unsigned long)GPIOE->AFR[0],
                       (unsigned long)GPIOE->PUPDR, (unsigned long)GPIOE->OSPEEDR);
  BoardSDRAM_Status sdram_status = BoardSDRAM_Initialize(&hsdram1, &sdram_report);
  if (sdram_status == BOARD_SDRAM_OK)
  {
    if(deep_startup)
      sdram_status = BoardSDRAM_TestMemory((volatile uint16_t *)BOARD_SDRAM_BASE_ADDRESS,
                                          BOARD_SDRAM_SIZE_BYTES, &sdram_report);
    else
      sdram_status = HWTestMemory_Quick((volatile uint16_t *)BOARD_SDRAM_BASE_ADDRESS,
                                       BOARD_SDRAM_SIZE_BYTES,2u*DISPLAY_TEST_FRAME_BYTES,&sdram_report);
  }
  board_test.memory_ms=HAL_GetTick()-memory_start;
  if (sdram_status != BOARD_SDRAM_OK)
  {
    (void)DebugLog_Printf("[FAIL] SDRAM status=%u phase=%s HAL=%u\r\n",
                         (unsigned)sdram_status, sdram_report.phase,
                         (unsigned)sdram_report.hal_status);
    if (sdram_status == BOARD_SDRAM_MEMORY_MISMATCH)
    {
      (void)DebugLog_Printf("[FAIL] addr=0x%08lX expected=0x%04X actual=0x%04X\r\n",
                           (unsigned long)sdram_report.failed_address,
                           (unsigned)sdram_report.expected, (unsigned)sdram_report.actual);
      BoardSDRAM_DiagnoseByteAccess(&hsdram1,
                                    (volatile uint16_t *)BOARD_SDRAM_BASE_ADDRESS,
                                    BOARD_SDRAM_SIZE_BYTES, &sdram_report);
    }
    BoardTest_SetStartup(&board_test, false, false, 0u, false);
    HWTestIO_Init();
    return;
  }
  (void)DebugLog_Printf("[BOOT-TIME] memory=%s bytes=%lu duration=%lums now=%lums; quick is NOT full 32MiB test\r\n",
      deep_startup?"FULL-PASS":"QUICK-PASS",(unsigned long)sdram_report.tested_bytes,
      (unsigned long)board_test.memory_ms,(unsigned long)HAL_GetTick());
  DebugLog_SetStage("remaining-peripheral-init");
  bridge_status = BoardSSD2828_Probe(&bridge_report);
  if (bridge_status == SSD2828_OK)
  {
    DebugLog_SetStage("ltdc-start");
    init_ltdc();
    ltdc_scan_active = true;
    (void)DebugLog_Write("[LTDC] scan=ON PCLK=27100000Hz totals=450x1004 RGB565\r\n");
    if (BoardDisplayDiag_Prepare(&display_diag, &hltdc, SCREEN_FRAME0, DISPLAY_TEST_FRAME_BYTES))
    {
      /* BTA readback + rail restart is a deliberate deep-start diagnostic only. */
      if(deep_startup) bridge_status = BoardSSD2828_CollectPanelEvidence(&bridge_report);
      panel_status = bridge_status;
      if (bridge_status == SSD2828_OK)
        panel_status = BoardSSD2828_StartPanel(true, &panel_report);
      BoardTest_SetStartup(&board_test, true, bridge_status == SSD2828_OK,
                           bridge_report.id_count != 0u ? bridge_report.id[0] : 0u,
                           panel_status == SSD2828_OK);
      if (panel_status == SSD2828_OK)
        screen_active = BoardTest_AttachDisplay(&board_test, &hltdc,
                                                SCREEN_FRAME0, SCREEN_FRAME1, DISPLAY_TEST_FRAME_BYTES);
    }
    if (!screen_active)
    {
      BoardSSD2828_Shutdown();
      __HAL_LTDC_DISABLE(&hltdc);
      ltdc_scan_active = false;
    }
  }
  else
  {
    (void)DebugLog_Printf("[LTDC] scan=OFF bridge-status=%u phase=%s\r\n",
                         (unsigned)bridge_status, bridge_report.phase);
  }
  BoardTest_SetStartup(&board_test, true, bridge_status == SSD2828_OK,
                       bridge_report.id_count != 0u ? bridge_report.id[0] : 0u,
                       panel_status == SSD2828_OK);
  DebugLog_SetStage(screen_active ? "hwtest-dashboard" : "display-failed-hwtest");
  (void)DebugLog_Printf("[BOOT-TIME] screen-init=%s now=%lums mode=%s; visible first frame awaits VBlank\r\n",screen_active?"OK":"FAIL",(unsigned long)HAL_GetTick(),deep_startup?"FULL":"QUICK");
  HWTestIO_Init();
}

void HWTestApp_Update(void)
{
  HWTestIO_Update(HAL_GetTick());
  BoardTest_Update(&board_test, HAL_GetTick());
  if (screen_active && !board_test.attached)
  {
    BoardSSD2828_Shutdown();
    screen_active = ltdc_scan_active = false;
  }
}
