#include "hwtest_io.h"
#include "nor_model.h"
#define USART1_IRQHandler HWTestIO_USART1_IRQHandler
#include "ntc_calibration.h"
#include "main.h"
#include "debug_log.h"
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

GPIO_TypeDef test_gpio[9];
EXTI_TypeDef test_exti;
RCC_TypeDef test_rcc;
static USART_TypeDef uart_regs[5];
UART_HandleTypeDef huart5,huart7,huart1,huart2,huart3;
ADC_HandleTypeDef hadc1;
SPI_HandleTypeDef hspi2;
static UART_HandleTypeDef *const uarts[]={&huart5,&huart7,&huart1,&huart2,&huart3};
static uint32_t now;
static unsigned query_logs, requests, request_address, adc_channel, adc_reads;
static int adc_fail;
static bool adc_init_fail, uart_init_fail, uart_tx_fail;
static NorModel nor;
void UART5_IRQHandler(void); void UART7_IRQHandler(void);
void USART1_IRQHandler(void); void USART2_IRQHandler(void); void USART3_IRQHandler(void);
void EXTI1_IRQHandler(void);

uint32_t HAL_GetTick(void) { return now; }
void HAL_NVIC_ClearPendingIRQ(IRQn_Type irq) { assert(irq==EXTI1_IRQn); }
void HAL_NVIC_SetPriority(IRQn_Type irq,uint32_t p,uint32_t s) { assert(irq<=EXTI1_IRQn && p==7u && s==0u); }
void HAL_NVIC_EnableIRQ(IRQn_Type irq) { assert(irq<=EXTI1_IRQn); }
void HAL_GPIO_Init(GPIO_TypeDef *p,GPIO_InitTypeDef *c)
{ assert(p==FLOW_IN_GPIO_Port && c->Pin==FLOW_IN_Pin && c->Mode==GPIO_MODE_IT_RISING && c->Pull==GPIO_NOPULL); }
void HAL_GPIO_WritePin(GPIO_TypeDef *p,uint16_t pin,GPIO_PinState state)
{
  assert((p==GPIOC && (pin==LoRa_M0_Pin || pin==LoRa_M1_Pin || pin==(LoRa_M0_Pin|LoRa_M1_Pin))) ||
         (p==FLOW_EN_GPIO_Port && pin==FLOW_EN_Pin) || (p==SPI2_CS_GPIO_Port && pin==SPI2_CS_Pin) ||
         (p==Water_pump_E_GPIO_Port && pin==Water_pump_E_Pin && state==GPIO_PIN_RESET) ||
         (p==Valve_EN_GPIO_Port && pin==Valve_EN_Pin && state==GPIO_PIN_RESET));
  if(p==SPI2_CS_GPIO_Port && pin==SPI2_CS_Pin) NorModel_Select(&nor,state==GPIO_PIN_RESET);
  if(state==GPIO_PIN_SET) p->ODR|=pin; else p->ODR&=~pin;
}
GPIO_PinState HAL_GPIO_ReadPin(GPIO_TypeDef *p,uint16_t pin) { return (p->IDR&pin)?GPIO_PIN_SET:GPIO_PIN_RESET; }
HAL_StatusTypeDef DebugLog_Write(const char *t) { if(strstr(t,"[QUERY]")) ++query_logs; return HAL_OK; }
HAL_StatusTypeDef DebugLog_Printf(const char *format,...)
{
  char text[DEBUG_LOG_BUFFER_SIZE]; va_list args; va_start(args,format);
  int n=vsnprintf(text,sizeof text,format,args); va_end(args);
  assert(n>=0 && (unsigned)n<sizeof text); return HAL_OK;
}
HAL_StatusTypeDef HAL_UART_Init(UART_HandleTypeDef *h)
{ assert(h==&huart7); h->Instance->SR=0u; return uart_init_fail?HAL_ERROR:HAL_OK; }
HAL_StatusTypeDef HAL_UART_Transmit(UART_HandleTypeDef *h,uint8_t *p,uint16_t n,uint32_t timeout)
{
  assert(h==&huart7 && n==3u && p[0]==0xC1u && (p[1]==0u || p[1]==0x80u) && p[2]==7u && timeout==10u);
  assert(huart7.Init.BaudRate==9600u && huart7.Init.WordLength==8u && huart7.Init.Parity==0u);
  assert((GPIOC->ODR&(LoRa_M0_Pin|LoRa_M1_Pin))==LoRa_M1_Pin);
  ++requests; request_address=p[1]; return uart_tx_fail?HAL_TIMEOUT:HAL_OK;
}
HAL_StatusTypeDef HAL_ADC_Init(ADC_HandleTypeDef *h)
{ assert(h==&hadc1 && h->Init.ScanConvMode==DISABLE && h->Init.ContinuousConvMode==DISABLE && h->Init.NbrOfConversion==1u); return adc_init_fail?HAL_ERROR:HAL_OK; }
HAL_StatusTypeDef HAL_ADC_ConfigChannel(ADC_HandleTypeDef *h,ADC_ChannelConfTypeDef *c)
{ assert(h==&hadc1 && c->Channel==adc_reads%2u && c->Rank==1u && c->SamplingTime==144u); adc_channel=c->Channel; ++adc_reads; return HAL_OK; }
HAL_StatusTypeDef HAL_ADC_Start(ADC_HandleTypeDef *h) { assert(h==&hadc1); return HAL_OK; }
HAL_StatusTypeDef HAL_ADC_PollForConversion(ADC_HandleTypeDef *h,uint32_t timeout)
{ assert(h==&hadc1 && timeout==2u); return (int)adc_channel==adc_fail?HAL_TIMEOUT:HAL_OK; }
uint32_t HAL_ADC_GetValue(ADC_HandleTypeDef *h) { assert(h==&hadc1); return adc_channel==0u?3716u:3500u; }
HAL_StatusTypeDef HAL_ADC_Stop(ADC_HandleTypeDef *h) { assert(h==&hadc1); return HAL_OK; }
HAL_StatusTypeDef HAL_SPI_Transmit(SPI_HandleTypeDef *h,uint8_t *p,uint16_t n,uint32_t timeout)
{
  assert(h==&hspi2 && timeout==10u && !(GPIOB->ODR&SPI2_CS_Pin));
  return NorModel_Transmit(&nor,p,n)?HAL_OK:HAL_TIMEOUT;
}
HAL_StatusTypeDef HAL_SPI_Receive(SPI_HandleTypeDef *h,uint8_t *p,uint16_t n,uint32_t timeout)
{
  assert(h==&hspi2 && timeout==10u && !(GPIOB->ODR&SPI2_CS_Pin));
  return NorModel_Receive(&nor,p,n)?HAL_OK:HAL_TIMEOUT;
}

static void Init(uint32_t tick)
{
  memset(test_gpio,0,sizeof test_gpio); memset(uart_regs,0,sizeof uart_regs);
  for(unsigned i=0u;i<5u;++i) *uarts[i]=(UART_HandleTypeDef){.Instance=&uart_regs[i],.Init={115200u,8u,0u}};
  now=tick; adc_fail=-1; uart_init_fail=uart_tx_fail=adc_init_fail=false;
  adc_reads=requests=query_logs=0u; test_rcc.CSR=0x12345678u;
  GPIOB->ODR=SPI2_CS_Pin; NorModel_Init(&nor); nor.strict=true;
  HWTestIO_Init();
  assert(HWTestIO_Get()->reset_flags==0x12345678u && test_rcc.CSR==0u);
  assert(!HWTestIO_Get()->flow_power && (GPIOB->ODR&FLOW_EN_Pin));
  for(unsigned i=0u;i<5u;++i) assert(uart_regs[i].CR1&USART_CR1_RXNEIE);
}
static void Update(uint32_t tick) { now=tick; NorModel_Tick(&nor,tick); HWTestIO_Update(tick); }
static void Byte(unsigned index,uint8_t value,uint32_t error)
{
  static void (*const handler[])(void)={UART5_IRQHandler,UART7_IRQHandler,USART1_IRQHandler,USART2_IRQHandler,USART3_IRQHandler};
  uart_regs[index].SR=USART_SR_RXNE|error; uart_regs[index].DR=value; handler[index](); uart_regs[index].SR=0u;
}
static void Reply(bool bad,bool changed)
{
  uint8_t c[]={0xC1u,0u,7u,0u,0u,0u,0x62u,0u,23u,3u};
  uint8_t p[]={0xC1u,0x80u,7u,1u,2u,3u,4u,5u,6u,7u};
  uint8_t *frame=request_address==0u?c:p;
  if(bad) frame[2]=6u;
  if(changed) frame[3]++;
  for(unsigned i=0u;i<10u;++i) Byte(1u,frame[i],0u);
  Update(now);
}
static void RunLoRa(bool rx_fault)
{
  HWTestIO_StartLoRa(); assert(HWTestIO_Get()->lora.state==HWTEST_RUNNING);
  if(rx_fault) Byte(1u,0u,USART_SR_FE);
  Update(now+199u); assert(requests==0u); Update(now+1u);
  for(unsigned i=0u;i<20u;++i) {
    assert(request_address==0u); Reply(false,false);
    assert(request_address==0x80u); Reply(false,false);
    if(i<19u) Update(now+50u);
  }
  assert(HWTestIO_Get()->lora.state==HWTEST_RUNNING);
  Update(now+200u);
  const HWTestLoRa *l=&HWTestIO_Get()->lora;
  assert(l->attempts==20u && l->ok==20u && l->config_valid && l->product_valid && requests==40u);
  assert(l->state==(rx_fault?HWTEST_FAIL:HWTEST_PASS));
  assert(huart7.Init.BaudRate==9600u && !(GPIOC->ODR&(LoRa_M0_Pin|LoRa_M1_Pin)));
}
static void LoRaTests(void)
{
  Init(0u); RunLoRa(false);
  Init(UINT32_MAX-100u); RunLoRa(true); /* Settle and response deadlines cross wrap. */
  Init(0u); HWTestIO_StartLoRa(); Update(200u);
  for(unsigned i=0u;i<20u;++i) { Update(now+500u); if(i<19u) Update(now+50u); }
  Update(now+200u);
  assert(HWTestIO_Get()->lora.state==HWTEST_FAIL && HWTestIO_Get()->lora.timeouts==20u && HWTestIO_Get()->lora.attempts==20u);
  assert(huart7.Init.BaudRate==115200u);
  Init(0u); HWTestIO_StartLoRa(); HWTestIO_Stop();
  assert(HWTestIO_Get()->lora.state==HWTEST_STOPPED && requests==0u && huart7.Init.BaudRate==115200u);
  Init(0u); HWTestIO_StartLoRa(); Update(200u); Reply(false,false); HWTestIO_Stop();
  assert(HWTestIO_Get()->lora.state==HWTEST_STOPPED && huart7.Init.BaudRate==9600u);
  Init(0u); HWTestIO_StartLoRa(); Update(200u); Reply(true,false);
  assert(HWTestIO_Get()->lora.errors==1u && requests==1u);
  Update(now+50u); Reply(false,false); Reply(false,false);
  Update(now+50u); Reply(false,true); assert(HWTestIO_Get()->lora.errors==2u);
  HWTestIO_Stop();
  Init(0u); uart_tx_fail=true; HWTestIO_StartLoRa(); Update(200u);
  assert(HWTestIO_Get()->lora.errors==1u); HWTestIO_Stop();
  Init(0u); uart_init_fail=true; HWTestIO_StartLoRa();
  assert(HWTestIO_Get()->lora.state==HWTEST_FAIL && !(GPIOC->ODR&(LoRa_M0_Pin|LoRa_M1_Pin)));
  puts("PASS actual HWTEST IO/U5: 20 read-only rounds, wrap, RX-error rejection, no-reply timeout, malformed/changed data, TX/init failure, cancel and UART/mode restoration; no RF claim");
}
static void InputsAndQueues(void)
{
  Init(0u); Update(249u); assert(adc_reads==0u); Update(250u);
  assert(adc_reads==2u && HWTestIO_Get()->ntc[0].raw==3716u && HWTestIO_Get()->ntc[1].raw==3500u);
  assert(HWTestIO_Get()->ntc[0].condition==0u && HWTestIO_Get()->ntc[0].temperature10==250+NTC_WATER_COMPENSATION10);
  assert(HWTestIO_Get()->ntc[1].condition==0u && HWTestIO_Get()->ntc[1].temperature10==369+NTC_AMBIENT_COMPENSATION10);
  printf("PASS HWTEST NTC routing: compensation10 water=%d ambient=%d; raw ADC unchanged\n",NTC_WATER_COMPENSATION10,NTC_AMBIENT_COMPENSATION10);
  adc_fail=0; Update(500u);
  assert(!HWTestIO_Get()->ntc[0].valid && HWTestIO_Get()->ntc[0].condition==4u && HWTestIO_Get()->ntc[0].raw==0u && HWTestIO_Get()->ntc[1].valid);
  for(unsigned i=0u;i<1100u;++i) Byte(2u,(uint8_t)i,0u);
  Byte(3u,0u,USART_SR_ORE); Byte(4u,1u,0u);
  for(unsigned i=0u;i<63u;++i) Byte(0u,'?',0u);
  Update(500u);
  assert(HWTestIO_Get()->uart_rx[2]==1100u && HWTestIO_Get()->uart_drops[2]==77u);
  assert(HWTestIO_Get()->uart_errors[3]==1u && HWTestIO_Get()->uart_rx[4]==1u && query_logs==1u);
  const HWTestRxData *rx=&HWTestIO_Get()->rx[2];
  assert(rx->size==48u && rx->omitted==975u && rx->updated_tick==500u);
  for(unsigned i=0u;i<48u;++i) assert(rx->bytes[i]==i);
  Byte(2u,0u,0u); Byte(2u,0xFFu,0u); Byte(2u,'A',0u); Update(501u);
  assert(rx->size==3u && rx->omitted==0u && rx->bytes[0]==0u && rx->bytes[1]==0xFFu && rx->bytes[2]=='A');
  Update(502u); assert(rx->size==3u && rx->updated_tick==501u); /* Quiet retains current content; not history. */
  for(unsigned round=0u;round<5u;++round) {
    for(unsigned i=0u;i<700u;++i) Byte(4u,(uint8_t)(round+i),0u);
    Update(503u+round);
    assert(HWTestIO_Get()->rx[4].size==48u && HWTestIO_Get()->uart_drops[4]==0u);
    for(unsigned i=0u;i<48u;++i) assert(HWTestIO_Get()->rx[4].bytes[i]==(uint8_t)(round+i));
  }
  Byte(0u,'?',0u); Update(749u); assert(query_logs==1u); Update(750u); assert(query_logs==2u);
  for(unsigned i=0u;i<7u;++i) { EXTI->PR=FLOW_IN_Pin; EXTI1_IRQHandler(); }
  GPIOE->IDR=Radar_OUT_Pin; Update(1000u);
  assert(HWTestIO_Get()->flow_pulses==7u && HWTestIO_Get()->flow_millihz==7000u && HWTestIO_Get()->radar_events==1u);
  Init(UINT32_MAX-100u); HWTestIO_ToggleFlow(now);
  Update(now+29999u); assert(HWTestIO_Get()->flow_power && HWTestIO_Get()->flow_remaining_ms==1u);
  Update(now+1u); assert(!HWTestIO_Get()->flow_power && (GPIOB->ODR&FLOW_EN_Pin));
  HWTestIO_ToggleFlow(now); HWTestIO_Stop(); assert(!HWTestIO_Get()->flow_power);
  Init(0u); adc_init_fail=true; HWTestIO_Init(); Update(500u); assert(adc_reads==0u && !HWTestIO_Get()->ntc[0].valid);
  puts("PASS actual HWTEST IO/inputs: sequential ADC and channel timeout, bounded RX/error/drop counters, query flood coalescing, EXTI frequency/radar events, 30s flow cutoff/wrap/stop; loads always OFF");
}
static void FlashTests(void)
{
  Init(0u);
  unsigned limit=200000u;
  while(!HWTestIO_Get()->flash.ready && limit--!=0u) Update(now+1u);
  assert(limit && nor.mutations==0u && HWTestIO_Get()->flash.retention==RET_EMPTY);
  HWTestIO_StartFlash();
  while(HWTestIO_Get()->flash.result==FLASH_RUNNING && limit--!=0u) {
    /* Traffic is serviced while storage progresses; actual HAL CS/SPI bridge is exercised. */
    Byte(2u,'X',0u); Update(now+1u);
    assert(HWTestIO_Get()->rx[2].size==1u && HWTestIO_Get()->rx[2].bytes[0]=='X');
  }
  assert(limit && HWTestIO_Get()->flash.result==FLASH_PASS && nor.mutations>0u);
  unsigned writes=nor.mutations; HWTestIO_Init();
  while(!HWTestIO_Get()->flash.ready && limit--!=0u) Update(now+1u);
  assert(limit && HWTestIO_Get()->flash.retention==RET_PASS && nor.mutations==writes);
  HWTestIO_StartFlash(); Update(now+1u); HWTestIO_Stop(); Update(now+1u);
  assert(HWTestIO_Get()->flash.result==FLASH_STOPPED);
  for(unsigned fail=0u;fail<10u;++fail) {
    Init(0u); nor.fail_call=fail;
    for(unsigned k=0u;k<8u && HWTestIO_Get()->flash.result!=FLASH_FAIL;++k) Update(now+1u);
    assert(HWTestIO_Get()->flash.result==FLASH_FAIL && (GPIOB->ODR&SPI2_CS_Pin));
  }
  Init(0u); nor.id[0]=0u; Update(1u); assert(HWTestIO_Get()->flash.result==FLASH_FAIL);
  puts("PASS actual HWTEST IO/Flash: nonblocking read-only startup, complete erase/program/read pipeline via real HAL bridge, concurrent RX, retention without writes, stop and all probe transfer failures release CS");
}
int main(void) { LoRaTests(); InputsAndQueues(); FlashTests(); return 0; }
