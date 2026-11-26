#define _GNU_SOURCE
#include "product_store.h"
#include "main.h"
#include "nor_model.h"
#include <assert.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <sys/mman.h>
#define BASE 0x080C0000u
#define BYTES 0x40000u
GPIO_TypeDef pump,cs;
IWDG_TypeDef watchdog;
SPI_HandleTypeDef hspi2;
static NorModel model;
static unsigned services,logs;
static char last_log[256];
void HAL_GPIO_WritePin(GPIO_TypeDef *port,uint16_t pin,GPIO_PinState state)
{
  assert(port==&cs&&pin==SPI2_CS_Pin);
  NorModel_Select(&model,state==GPIO_PIN_RESET);
  cs.ODR=state==GPIO_PIN_SET?pin:0u;
}
HAL_StatusTypeDef HAL_SPI_Transmit(SPI_HandleTypeDef *spi,uint8_t *p,uint16_t n,uint32_t timeout)
{assert(spi==&hspi2&&n<=256u&&timeout==10u);return NorModel_Transmit(&model,p,n)?HAL_OK:HAL_ERROR;}
HAL_StatusTypeDef HAL_SPI_Receive(SPI_HandleTypeDef *spi,uint8_t *p,uint16_t n,uint32_t timeout)
{assert(spi==&hspi2&&n<=256u&&timeout==10u);return NorModel_Receive(&model,p,n)?HAL_OK:HAL_ERROR;}
uint32_t HAL_GetTick(void){return model.now;}
void HAL_Delay(uint32_t n){NorModel_Tick(&model,model.now+n);}
int DebugLog_Printf(const char *format,...)
{
  va_list args;va_start(args,format);int n=vsnprintf(last_log,sizeof last_log,format,args);va_end(args);
  assert(n>0&&(unsigned)n<sizeof last_log);++logs;return n;
}
static void Service(void)
{
  assert(!model.selected&&watchdog.KR==0xAAAAu);++services;
  if(services==1u){AppSettings s=AppSettings_Default();assert(!AppStore_Save(&s));}
}
int main(void)
{
  void *p=mmap((void *)(uintptr_t)BASE,BYTES,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE,-1,0);
  assert(p==(void *)(uintptr_t)BASE);memset(p,255,BYTES);
  const AppRecord legacy={{APP_RECORD_MAGIC,4u,61u,360u,270u,39u,0xA8DD841Au,APP_RECORD_COMMIT}};
  memcpy(p,&legacy,sizeof legacy);NorModel_Init(&model);
  AppSettings loaded;assert(AppStore_Load(&loaded)&&AppStore_Writable());
  assert(loaded.target10==360u&&loaded.duration_s==270u&&loaded.language==1u&&loaded.care==1u&&loaded.portrait==1u&&loaded.auto_sleep==4u&&!loaded.radar_wake);
  assert(strstr(last_log,"legacy=READ-ONLY"));
  unsigned writes=model.mutations;
  assert(AppStore_Save(&loaded)&&model.mutations==writes&&strstr(last_log,"backend=EXTERNAL"));
  AppStore_SetService(Service);loaded.radar_wake=1u;
  assert(AppStore_Save(&loaded)&&services>0u&&watchdog.KR==0xAAAAu);
  assert(model.mutations==writes+2u&&model.erases==0u&&!model.selected&&cs.ODR==SPI2_CS_Pin);
  assert(memcmp(p,&legacy,sizeof legacy)==0);
  memset(p,255,BYTES);assert(AppStore_Load(&loaded)&&loaded.radar_wake==1u&&loaded.target10==360u);
  writes=model.mutations;pump.ODR=1u;loaded.radar_wake=0u;
  assert(!AppStore_Save(&loaded)&&model.mutations==writes);pump.ODR=0u;
  loaded.radar_wake=2u;assert(!AppStore_Save(&loaded)&&model.mutations==writes);
  loaded.radar_wake=0u;model.fail_call=model.calls;
  assert(!AppStore_Save(&loaded)&&!AppStore_Writable()&&!model.selected);
  model.fail_call=~0u;assert(AppStore_Load(&loaded)&&loaded.radar_wake==1u);
  model.sr1|=0x04u;assert(AppStore_Load(&loaded)&&loaded.radar_wake==1u&&!AppStore_Writable());
  assert(logs>0u&&munmap(p,BYTES)==0);
  puts("PASS actual SPI2 settings adapter: legacy READ-ONLY, all fields, external persistence after internal erase, no-change/reentry/pump guards, CS release, bounded HAL calls, watchdog/service, faults/readonly");
}
