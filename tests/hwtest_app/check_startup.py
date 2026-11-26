"""Exercise the actual HWTEST application startup with modeled services.
This checks orchestration/failure paths, not execution speed or physical hardware.
"""
from pathlib import Path
import re
import subprocess
import sys

src=Path(sys.argv[1]); out=Path(sys.argv[2]); out.mkdir(parents=True,exist_ok=True)
source=(src/'Applications/HardwareTest/hwtest_app.c').read_text(encoding='utf-8')
source=re.sub(r'^#include[^\n]*\n','',source,flags=re.M)
harness=r'''
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
typedef struct { uint32_t SDCR[2],SDTR[2]; } FMC;
typedef struct { FMC *Instance; } SDRAM_HandleTypeDef;
typedef struct { unsigned unused; } LTDC_HandleTypeDef;
typedef struct { const char *phase; unsigned hal_status; uintptr_t failed_address; unsigned expected,actual; size_t tested_bytes; } BoardSDRAM_Report;
typedef struct { const char *phase; unsigned id_count; uint16_t id[3]; } SSD2828_ProbeReport;
typedef struct { unsigned unused; } BoardSSD2828_DisplayReport;
typedef struct { unsigned unused; } BoardDisplayDiag;
typedef struct { bool memory_full,attached; uint32_t memory_ms; } BoardTest;
typedef enum { BOARD_SDRAM_OK,BOARD_SDRAM_INVALID_BUFFER,BOARD_SDRAM_MEMORY_MISMATCH } BoardSDRAM_Status;
typedef enum { SSD2828_OK,SSD2828_INVALID_ARGUMENT } SSD2828_Status;
#define BOARD_SDRAM_BASE_ADDRESS 0xD0000000u
#define BOARD_SDRAM_SIZE_BYTES 33554432u
#define DISPLAY_TEST_FRAME_BYTES 768000u
static struct { uint32_t IDCODE; } debug_mcu;
static struct { uint32_t MODER,AFR[2],PUPDR,OSPEEDR; } gpioe;
#define DBGMCU (&debug_mcu)
#define GPIOE (&gpioe)
#define SET_KEY_GPIO_Port 1u
#define SET_KEY_Pin 2u
#define GPIO_PIN_RESET 0u
static FMC fmc;
SDRAM_HandleTypeDef hsdram1={&fmc};
LTDC_HandleTypeDef hltdc;
static bool held,fail_display_update;
static unsigned fault,ticks,quick_calls,full_calls,evidence_calls,panel_calls,ltdc_calls;
static unsigned io_init,io_update,test_update,shutdown_calls,disable_calls,diagnose_calls;
static bool startup_memory,startup_bridge,startup_panel;
static uint16_t startup_id;
static char order[256];
static void Call(char c) { size_t n=strlen(order); assert(n+1<sizeof order); order[n]=c;order[n+1]=0; }
static uint32_t HAL_GetTick(void) { return ticks++; }
static unsigned HAL_GPIO_ReadPin(unsigned port,unsigned pin) { assert(port==1 && pin==2);return held?0:1; }
static int DebugLog_Printf(const char *fmt,...) { (void)fmt;return 0; }
static int DebugLog_Write(const char *s) { (void)s;return 0; }
static void DebugLog_SetStage(const char *s) { (void)s; }
static void BoardTest_Init(BoardTest *s,uint32_t t) { (void)t;*s=(BoardTest){0};Call('K'); }
static BoardSDRAM_Status BoardSDRAM_Initialize(SDRAM_HandleTypeDef *s,BoardSDRAM_Report *r)
{ assert(s==&hsdram1);Call('M');r->phase="init";return fault==1?BOARD_SDRAM_INVALID_BUFFER:BOARD_SDRAM_OK; }
static BoardSDRAM_Status BoardSDRAM_TestMemory(volatile uint16_t *p,size_t n,BoardSDRAM_Report *r)
{ assert((uintptr_t)p==BOARD_SDRAM_BASE_ADDRESS && n==BOARD_SDRAM_SIZE_BYTES);++full_calls;Call('F');r->tested_bytes=n;r->phase="full";return fault==2?BOARD_SDRAM_MEMORY_MISMATCH:BOARD_SDRAM_OK; }
static BoardSDRAM_Status HWTestMemory_Quick(volatile uint16_t *p,size_t n,size_t frames,BoardSDRAM_Report *r)
{ assert((uintptr_t)p==BOARD_SDRAM_BASE_ADDRESS && n==BOARD_SDRAM_SIZE_BYTES && frames==1536000u);++quick_calls;Call('Q');r->tested_bytes=frames;r->phase="quick";return fault==2?BOARD_SDRAM_MEMORY_MISMATCH:BOARD_SDRAM_OK; }
static void BoardSDRAM_DiagnoseByteAccess(SDRAM_HandleTypeDef *s,volatile uint16_t *p,size_t n,BoardSDRAM_Report *r)
{ (void)s;(void)p;(void)n;(void)r;++diagnose_calls; }
static SSD2828_Status BoardSSD2828_Probe(SSD2828_ProbeReport *r)
{ Call('B');r->id_count=1;r->id[0]=0x2828;r->phase="probe";return fault==3?SSD2828_INVALID_ARGUMENT:SSD2828_OK; }
static void InitLTDC(void) { ++ltdc_calls;Call('L'); }
static bool BoardDisplayDiag_Prepare(BoardDisplayDiag *d,LTDC_HandleTypeDef *h,volatile uint16_t *p,size_t n)
{ (void)d;assert(h==&hltdc && (uintptr_t)p==BOARD_SDRAM_BASE_ADDRESS && n==768000u);Call('D');return fault!=4; }
static SSD2828_Status BoardSSD2828_CollectPanelEvidence(SSD2828_ProbeReport *r)
{ (void)r;++evidence_calls;Call('E');return fault==5?SSD2828_INVALID_ARGUMENT:SSD2828_OK; }
static SSD2828_Status BoardSSD2828_StartPanel(bool enable,BoardSSD2828_DisplayReport *r)
{ (void)r;assert(enable);++panel_calls;Call('P');return fault==6?SSD2828_INVALID_ARGUMENT:SSD2828_OK; }
static void BoardTest_SetStartup(BoardTest *s,bool mem,bool bridge,uint16_t id,bool panel)
{ (void)s;startup_memory=mem;startup_bridge=bridge;startup_id=id;startup_panel=panel; }
static bool BoardTest_AttachDisplay(BoardTest *s,LTDC_HandleTypeDef *h,volatile uint16_t *a,volatile uint16_t *b,size_t n)
{ assert(h==&hltdc && (uintptr_t)a==BOARD_SDRAM_BASE_ADDRESS && (uintptr_t)b==BOARD_SDRAM_BASE_ADDRESS+768000u && n==768000u);Call('A');s->attached=fault!=7;return s->attached; }
static void BoardSSD2828_Shutdown(void) { ++shutdown_calls;Call('S'); }
#define __HAL_LTDC_DISABLE(h) ((void)(h),++disable_calls)
static void HWTestIO_Init(void) { ++io_init;Call('I'); }
static void HWTestIO_Update(uint32_t t) { (void)t;++io_update;Call('i'); }
static void BoardTest_Update(BoardTest *s,uint32_t t) { (void)t;++test_update;Call('k');if(fail_display_update)s->attached=false; }
'''
harness+=source
harness+=r'''
static void Reset(bool deep,unsigned fail)
{
  held=deep;fault=fail;ticks=0;order[0]=0;fail_display_update=false;
  quick_calls=full_calls=evidence_calls=panel_calls=ltdc_calls=0;
  io_init=io_update=test_update=shutdown_calls=disable_calls=diagnose_calls=0;
  ltdc_scan_active=screen_active=false; deep_startup=false;
  sdram_report=(BoardSDRAM_Report){0}; bridge_report=(SSD2828_ProbeReport){0};
  bridge_status=panel_status=SSD2828_INVALID_ARGUMENT;
}
int main(void)
{
  for(unsigned mode=0;mode<2;++mode) {
    Reset(mode,0); HWTestApp_Init(InitLTDC);
    assert(HWTestApp_DeepStartup()==(bool)mode && board_test.memory_full==(bool)mode);
    assert(quick_calls==!mode && full_calls==mode && evidence_calls==mode && panel_calls==1 && io_init==1);
    assert(strcmp(order,mode?"KMFBLDEPAI":"KMQBLDPAI")==0);
    assert(startup_memory && startup_bridge && startup_panel && startup_id==0x2828 && screen_active);
    HWTestApp_Update(); assert(io_update==1 && test_update==1);
    fail_display_update=true;HWTestApp_Update();assert(shutdown_calls==1 && !screen_active && !ltdc_scan_active);
    HWTestApp_Update();assert(shutdown_calls==1); /* Latched, no repeated shutdown. */
    for(unsigned fail=1;fail<=7;++fail) {
      if(fail==5 && !mode) continue;
      Reset(mode,fail);HWTestApp_Init(InitLTDC);
      assert(io_init==1 && !screen_active);
      if(fail<=2) assert(ltdc_calls==0 && panel_calls==0 && !startup_memory && !startup_panel);
      if(fail==2) assert(diagnose_calls==1);
      if(fail==3) assert(ltdc_calls==0 && panel_calls==0);
      if(fail==4 || fail==5) assert(panel_calls==0 && shutdown_calls==1 && disable_calls==1);
      if(fail>=6) assert(shutdown_calls==1 && disable_calls==1);
      HWTestApp_Update(); assert(io_update==1 && test_update==1);
    }
  }
  puts("PASS actual startup: quick/full key selection, exact memory scope, no default BTA/restart, LTDC before panel, first attach, all service failures, display-loss latch and IO continuation (modeled services; no speed claim)");
}
'''
test=out/'test_startup.c'; test.write_text(harness,encoding='utf-8')
subprocess.run(['cc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-fsanitize=address,undefined',
                '-fno-omit-frame-pointer',str(test),'-o',str(out/'test_startup')],check=True)
subprocess.run([str(out/'test_startup')],check=True)
