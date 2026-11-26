#include "product_io.h"
#include "ntc_calibration.h"
#include "main.h"
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
GPIO_TypeDef test_gpio[9];EXTI_TypeDef test_exti;RCC_TypeDef test_rcc;
TIM_TypeDef test_tim7;IWDG_TypeDef test_iwdg;
ADC_HandleTypeDef hadc1,hadc3;
static USART_TypeDef uart7;
UART_HandleTypeDef huart7={.Instance=&uart7,.Init={.BaudRate=115200u}};
static uint32_t tick,channel;
static uint16_t water=3716u,ambient=3716u,pressure=2000u;
static bool adc_fail;
uint32_t HAL_GetTick(void){return tick;}
uint32_t HAL_RCC_GetPCLK1Freq(void){return 45000000u;}
uint32_t HAL_RCC_GetHCLKFreq(void){return 180000000u;}
void HAL_GPIO_WritePin(GPIO_TypeDef *p,uint16_t pin,GPIO_PinState state){if(state==GPIO_PIN_SET)p->ODR|=pin;else p->ODR&=~pin;}
GPIO_PinState HAL_GPIO_ReadPin(GPIO_TypeDef *p,uint16_t pin){return (p->IDR&pin)?GPIO_PIN_SET:GPIO_PIN_RESET;}
void HAL_GPIO_TogglePin(GPIO_TypeDef *p,uint16_t pin){p->ODR^=pin;}
void HAL_GPIO_Init(GPIO_TypeDef *p,GPIO_InitTypeDef *i){(void)p;(void)i;}
void HAL_NVIC_ClearPendingIRQ(IRQn_Type i){(void)i;}
void HAL_NVIC_SetPriority(IRQn_Type i,uint32_t a,uint32_t b){(void)i;(void)a;(void)b;}
void HAL_NVIC_EnableIRQ(IRQn_Type i){(void)i;}
HAL_StatusTypeDef HAL_ADC_Init(ADC_HandleTypeDef *a){(void)a;return HAL_OK;}
HAL_StatusTypeDef HAL_ADC_ConfigChannel(ADC_HandleTypeDef *a,ADC_ChannelConfTypeDef *c){(void)a;channel=c->Channel;return HAL_OK;}
HAL_StatusTypeDef HAL_ADC_Start(ADC_HandleTypeDef *a){(void)a;return adc_fail?HAL_ERROR:HAL_OK;}
HAL_StatusTypeDef HAL_ADC_PollForConversion(ADC_HandleTypeDef *a,uint32_t t){(void)a;(void)t;return HAL_OK;}
uint32_t HAL_ADC_GetValue(ADC_HandleTypeDef *a){return a==&hadc3?pressure:(channel==0u?water:ambient);}
HAL_StatusTypeDef HAL_ADC_Stop(ADC_HandleTypeDef *a){(void)a;return HAL_OK;}
HAL_StatusTypeDef DebugLog_Printf(const char *format,...){(void)format;return HAL_OK;}
void TIM7_IRQHandler(void);void EXTI1_IRQHandler(void);void UART7_IRQHandler(void);
static const AppIO *Update(uint32_t now){tick=now;return AppIO_Update(tick,true);}
static void Flow(uint32_t now){tick=now;test_exti.PR=FLOW_IN_Pin;EXTI1_IRQHandler();}
int main(void)
{
  for(unsigned i=0;i<9u;++i)test_gpio[i].IDR=0xFFFFu;
  test_rcc.CFGR=5u<<10u;AppIO_Init();
  const AppIO *io=Update(0u);assert(io->inputs.water_valid&&io->inputs.ambient_valid);
  assert(io->inputs.water10==250+NTC_WATER_COMPENSATION10);
  assert(io->inputs.ambient10==250+NTC_AMBIENT_COMPENSATION10);
  assert(!io->inputs.pressure_configured&&!io->inputs.pressure_valid&&!io->inputs.supply_ok);
  assert(io->inputs.pressure_sample_ok&&io->inputs.pressure_display_raw==2000u&&io->radar_level);
  Radar_OUT_GPIO_Port->IDR&=~Radar_OUT_Pin;io=Update(1u);assert(!io->radar_level);
  assert((FLOW_EN_GPIO_Port->ODR&FLOW_EN_Pin)==0u);
  assert((Water_pump_E_GPIO_Port->ODR&Water_pump_E_Pin)==0u);
  ON_OFF_KEY_GPIO_Port->IDR&=~ON_OFF_KEY_Pin;Update(10u);io=Update(39u);assert(io->short_keys==0u);
  io=Update(40u);assert(io->short_keys==0u);
  ON_OFF_KEY_GPIO_Port->IDR|=ON_OFF_KEY_Pin;io=Update(50u);assert(io->keys_down==1u);
  io=Update(80u);assert(io->short_keys==1u&&io->keys_down==0u);
  io=Update(81u);assert(io->short_keys==0u);
  ON_OFF_KEY_GPIO_Port->IDR&=~ON_OFF_KEY_Pin;Update(100u);Update(130u);
  io=Update(1129u);assert(io->long_keys==0u);io=Update(1130u);assert(io->long_keys==1u);
  io=Update(1131u);assert(io->long_keys==0u);
  ON_OFF_KEY_GPIO_Port->IDR|=ON_OFF_KEY_Pin;Update(1140u);io=Update(1170u);assert(io->short_keys==0u);
  AppIO_Beep();for(unsigned n=0;n<160u;++n){test_tim7.SR|=TIM_SR_UIF;TIM7_IRQHandler();}
  assert((test_tim7.CR1&TIM_CR1_CEN)==0u&&(BEEP_GPIO_Port->ODR&BEEP_Pin)==0u);
  Flow(200u);io=Update(200u);assert(io->flow_pulses==0u);
  Flow(500u);Flow(501u);Flow(700u);io=Update(700u);assert(!io->inputs.flow&&io->flow_pulses==2u);
  Flow(900u);io=Update(900u);assert(io->inputs.flow&&io->flow_pulses==3u);
  io=Update(1900u);assert(!io->inputs.flow);
  uart7.SR=USART_SR_RXNE;uart7.DR=0x41u;tick=2000u;UART7_IRQHandler();
  io=Update(2000u);assert(io->lora_received&&io->lora_bytes==1u&&io->lora_last_at==2000u);
  uart7.SR=USART_SR_RXNE|USART_SR_FE;UART7_IRQHandler();io=Update(2001u);assert(io->lora_bytes==1u&&io->lora_errors==1u);
  water=4095u;io=Update(2500u);assert(!io->inputs.water_valid);
  water=3716u;ambient=0u;io=Update(2750u);assert(io->inputs.water_valid&&!io->inputs.ambient_valid);
  adc_fail=true;io=Update(3000u);assert(!io->inputs.water_valid&&!io->inputs.ambient_valid&&!io->inputs.pressure_sample_ok);
  adc_fail=false;pressure=4095u;io=Update(3250u);assert(io->inputs.pressure_sample_ok&&io->inputs.pressure_display_raw==4095u&&io->inputs.pressure_at==3250u);
  pressure=0u;io=Update(3500u);assert(io->inputs.pressure_sample_ok&&io->inputs.pressure_raw==0u&&io->inputs.pressure_display_raw==3071u);
  adc_fail=true;Update(3750u);adc_fail=false;io=Update(4000u);assert(io->inputs.pressure_sample_ok&&io->inputs.pressure_display_raw==0u);
  AppIO_Pump(true);assert((Water_pump_E_GPIO_Port->ODR&Water_pump_E_Pin)!=0u);AppIO_Safe();assert((Water_pump_E_GPIO_Port->ODR&Water_pump_E_Pin)==0u);
  assert(AppIO_WatchdogStart());assert(test_iwdg.PR==4u&&test_iwdg.RLR==3000u);AppIO_WatchdogFeed();assert(test_iwdg.KR==0xAAAAu);
  puts("PASS real product IO: key debounce/long/short, timed beep, flow settling/glitch/qualification/timeout, LoRa RX/error, ADC faults, safe outputs, watchdog configuration");
  printf("PASS APP NTC routing: compensation10 water=%d ambient=%d; raw ADC unchanged\n",NTC_WATER_COMPENSATION10,NTC_AMBIENT_COMPENSATION10);
  return 0;
}
