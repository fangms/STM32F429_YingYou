#include "product_store.h"
#include "product_nv.h"
#include "debug_log.h"
#include "main.h"
extern SPI_HandleTypeDef hspi2;
static AppNV store;
static void (*cooperate)(void);
static bool saving;
static void Select(void *context,bool active)
{(void)context;HAL_GPIO_WritePin(SPI2_CS_GPIO_Port,SPI2_CS_Pin,active?GPIO_PIN_RESET:GPIO_PIN_SET);}
static bool Transmit(void *context,const uint8_t *p,size_t size)
{(void)context;return size<=256u&&HAL_SPI_Transmit(&hspi2,(uint8_t *)p,(uint16_t)size,10u)==HAL_OK;}
static bool Receive(void *context,uint8_t *p,size_t size)
{(void)context;return size<=256u&&HAL_SPI_Receive(&hspi2,p,(uint16_t)size,10u)==HAL_OK;}
static uint32_t Now(void *context){(void)context;return HAL_GetTick();}
static void Service(void *context)
{
  (void)context;
  /* Also safe if IWDG is not started. MCU-only resets may leave it running. */
  IWDG->KR=0xAAAAu;
  if(cooperate)cooperate();
}
static void Idle(void *context){(void)context;HAL_Delay(1u);}
static void Legacy(uint32_t address,AppRecord *r)
{
  const volatile uint32_t *p=(const volatile uint32_t *)(uintptr_t)address;
  for(unsigned i=0;i<APP_RECORD_WORDS;++i)r->words[i]=p[i];
}
void AppStore_SetService(void (*service)(void)){cooperate=service;}
bool AppStore_Writable(void){return store.writable;}
bool AppStore_Load(AppSettings *settings)
{
  cooperate=NULL;saving=false;AppRecord a,b;Legacy(0x080C0000u,&a);Legacy(0x080E0000u,&b);
  NorBus bus={.select=Select,.transmit=Transmit,.receive=Receive};
  AppNVHooks hooks={.now=Now,.service=Service,.idle=Idle};
  uint32_t begin=HAL_GetTick();bool restored=AppNV_Open(&store,bus,hooks,&a,&b,settings);
  (void)DebugLog_Printf("[APP][STORE] layout=1.1 backend=SPI2-W25Q128 state=%s source=%s writable=%u recovered=%u elapsed=%lums\r\n",
    AppNV_ResultName(store.result),AppNV_SourceName(store.source),store.writable,store.recovered,(unsigned long)(HAL_GetTick()-begin));
  (void)DebugLog_Printf("[APP][STORE] JEDEC=%02X%02X%02X user=020000..03FFFF seq=%lu record=%06lX legacy=READ-ONLY\r\n",
    store.nor.id[0],store.nor.id[1],store.nor.id[2],(unsigned long)store.sequence,(unsigned long)store.address);
  return restored;
}
bool AppStore_Save(const AppSettings *settings)
{
  if(saving||!AppSettings_Valid(settings)||(Water_pump_E_GPIO_Port->ODR&Water_pump_E_Pin)!=0u)return false;
  saving=true;bool result=AppNV_Save(&store,settings);saving=false;
  (void)DebugLog_Printf("[APP][STORE] save=%s backend=EXTERNAL state=%s seq=%lu record=%06lX\r\n",
    result?"OK":"FAIL",AppNV_ResultName(store.result),(unsigned long)store.sequence,(unsigned long)store.address);
  return result;
}
