#include "product_io.h"
#include "ntc_calibration.h"
#include "main.h"
#include "debug_log.h"
#include <string.h>
extern ADC_HandleTypeDef hadc1,hadc3;
extern UART_HandleTypeDef huart7;
static AppIO io;
static bool adc1_ready,adc3_ready,watchdog;
static uint32_t sample_at,enabled_at;
static uint16_t pressure_filtered;
static bool pressure_filter_ready;
static const struct {GPIO_TypeDef *port;uint16_t pin;} pins[]={
  {ON_OFF_KEY_GPIO_Port,ON_OFF_KEY_Pin},{SET_KEY_GPIO_Port,SET_KEY_Pin},
  {UP_KEY_GPIO_Port,UP_KEY_Pin},{DN_KEY_GPIO_Port,DN_KEY_Pin},{OK_KEY_GPIO_Port,OK_KEY_Pin}};
static struct {bool candidate,down,long_sent,suppress;uint32_t changed,pressed;} keys[5];
static volatile uint32_t beep_ticks,flow_count,flow_last,flow_burst,lora_bytes,lora_errors,lora_last;
static volatile bool flow_seen,lora_seen;

void AppIO_Safe(void)
{
  HAL_GPIO_WritePin(Water_pump_E_GPIO_Port,Water_pump_E_Pin,GPIO_PIN_RESET);
  HAL_GPIO_WritePin(Valve_EN_GPIO_Port,Valve_EN_Pin,GPIO_PIN_RESET);
}
void AppIO_Pump(bool on)
{HAL_GPIO_WritePin(Water_pump_E_GPIO_Port,Water_pump_E_Pin,on?GPIO_PIN_SET:GPIO_PIN_RESET);}
void TIM7_IRQHandler(void)
{
  if((TIM7->SR&TIM_SR_UIF)==0u)return;
  TIM7->SR=0u;
  if(beep_ticks!=0u){HAL_GPIO_TogglePin(BEEP_GPIO_Port,BEEP_Pin);--beep_ticks;}
  if(beep_ticks==0u){TIM7->CR1&=~TIM_CR1_CEN;HAL_GPIO_WritePin(BEEP_GPIO_Port,BEEP_Pin,GPIO_PIN_RESET);}
}
void AppIO_Beep(void)
{
  uint32_t saved=__get_PRIMASK();__disable_irq();
  beep_ticks=160u;TIM7->CNT=0u;TIM7->SR=0u;TIM7->CR1|=TIM_CR1_CEN;
  __set_PRIMASK(saved);
}
void EXTI1_IRQHandler(void)
{
  if((EXTI->PR&FLOW_IN_Pin)==0u)return;
  EXTI->PR=FLOW_IN_Pin;
  uint32_t now=HAL_GetTick();
  if(now-enabled_at<400u)return; /* Supply settling cannot be a tap event. */
  if(flow_seen && now-flow_last<2u)return;
  flow_burst=(!flow_seen||now-flow_last>=1000u)?1u:(flow_burst<3u?flow_burst+1u:3u);
  flow_last=now;flow_seen=true;++flow_count;
}
void UART7_IRQHandler(void)
{
  uint32_t sr=huart7.Instance->SR;
  if((sr&(USART_SR_RXNE|USART_SR_ORE|USART_SR_NE|USART_SR_FE|USART_SR_PE))==0u)return;
  volatile uint32_t discarded=huart7.Instance->DR;(void)discarded;
  if((sr&(USART_SR_ORE|USART_SR_NE|USART_SR_FE|USART_SR_PE))!=0u){++lora_errors;return;}
  if((sr&USART_SR_RXNE)!=0u){++lora_bytes;lora_last=HAL_GetTick();lora_seen=true;}
}
static bool ADCRead(ADC_HandleTypeDef *adc,uint32_t channel,uint16_t *value)
{
  ADC_ChannelConfTypeDef config={.Channel=channel,.Rank=1u,.SamplingTime=ADC_SAMPLETIME_144CYCLES};
  if(HAL_ADC_ConfigChannel(adc,&config)!=HAL_OK)return false;
  HAL_StatusTypeDef status=HAL_ADC_Start(adc);
  if(status==HAL_OK)status=HAL_ADC_PollForConversion(adc,2u);
  if(status==HAL_OK)*value=(uint16_t)HAL_ADC_GetValue(adc);
  (void)HAL_ADC_Stop(adc);
  return status==HAL_OK;
}
void AppIO_Init(void)
{
  memset(&io,0,sizeof io);memset(keys,0,sizeof keys);
  pressure_filter_ready=false;pressure_filtered=0u;
  AppIO_Safe();enabled_at=HAL_GetTick();sample_at=enabled_at-250u;
  flow_seen=lora_seen=false;flow_count=flow_burst=lora_bytes=lora_errors=0u;
  hadc1.Init.ScanConvMode=DISABLE;hadc1.Init.ContinuousConvMode=DISABLE;hadc1.Init.NbrOfConversion=1u;
  hadc3.Init.ScanConvMode=DISABLE;hadc3.Init.ContinuousConvMode=DISABLE;hadc3.Init.NbrOfConversion=1u;
  adc1_ready=HAL_ADC_Init(&hadc1)==HAL_OK;adc3_ready=HAL_ADC_Init(&hadc3)==HAL_OK;
  for(unsigned i=0;i<5u;++i){
    bool down=HAL_GPIO_ReadPin(pins[i].port,pins[i].pin)==GPIO_PIN_RESET;
    keys[i].candidate=keys[i].down=down;keys[i].suppress=down;keys[i].changed=keys[i].pressed=enabled_at;
  }
  __HAL_RCC_TIM7_CLK_ENABLE();__HAL_RCC_TIM7_FORCE_RESET();__HAL_RCC_TIM7_RELEASE_RESET();
  uint32_t div=(RCC->CFGR&RCC_CFGR_PPRE1)>>RCC_CFGR_PPRE1_Pos;
  uint32_t clock=HAL_RCC_GetPCLK1Freq()*(div<4u?1u:2u);
  if((RCC->DCKCFGR&RCC_DCKCFGR_TIMPRE)!=0u)clock=div<=5u?HAL_RCC_GetHCLKFreq():HAL_RCC_GetPCLK1Freq()*4u;
  TIM7->CR1=TIM_CR1_URS;TIM7->PSC=clock/1000000u-1u;TIM7->ARR=249u;
  TIM7->EGR=TIM_EGR_UG;TIM7->SR=0u;TIM7->DIER=TIM_DIER_UIE;beep_ticks=0u;
  HAL_NVIC_SetPriority(TIM7_IRQn,6u,0u);HAL_NVIC_EnableIRQ(TIM7_IRQn);
  GPIO_InitTypeDef input={.Pin=FLOW_IN_Pin,.Mode=GPIO_MODE_IT_RISING,.Pull=GPIO_NOPULL};
  HAL_GPIO_Init(FLOW_IN_GPIO_Port,&input);EXTI->PR=FLOW_IN_Pin;
  HAL_NVIC_ClearPendingIRQ(EXTI1_IRQn);HAL_NVIC_SetPriority(EXTI1_IRQn,7u,0u);HAL_NVIC_EnableIRQ(EXTI1_IRQn);
  HAL_GPIO_WritePin(FLOW_EN_GPIO_Port,FLOW_EN_Pin,GPIO_PIN_RESET);
  /* Normal transparent receive mode. No configuration query or guessed remote command. */
  HAL_GPIO_WritePin(LoRa_M0_GPIO_Port,LoRa_M0_Pin,GPIO_PIN_RESET);
  HAL_GPIO_WritePin(LoRa_M1_GPIO_Port,LoRa_M1_Pin,GPIO_PIN_RESET);
  volatile uint32_t discard=huart7.Instance->SR;discard=huart7.Instance->DR;(void)discard;
  SET_BIT(huart7.Instance->CR1,USART_CR1_RXNEIE|USART_CR1_PEIE);SET_BIT(huart7.Instance->CR3,USART_CR3_EIE);
  HAL_NVIC_SetPriority(UART7_IRQn,7u,0u);HAL_NVIC_EnableIRQ(UART7_IRQn);
  io.inputs.pressure_configured=APP_PRESSURE_CONFIGURED!=0;
  (void)DebugLog_Printf("[APP][IO] water=JP1/PA0 ambient=JP2/PA1 pressure=PF8 configured=%u LoRa=%lu 8N1 normal RX only\r\n",
    APP_PRESSURE_CONFIGURED,(unsigned long)huart7.Init.BaudRate);
  (void)DebugLog_Printf("[APP][NTC] TABLE=B3950-28 range=-40..120C compensation10 water=%d ambient=%d\r\n",
    NTC_WATER_COMPENSATION10,NTC_AMBIENT_COMPENSATION10);
}
static void ScanKeys(uint32_t now)
{
  io.short_keys=io.long_keys=0u;
  unsigned raw=0u,count=0u;
  for(unsigned i=0;i<5u;++i)if(HAL_GPIO_ReadPin(pins[i].port,pins[i].pin)==GPIO_PIN_RESET){raw|=1u<<i;++count;}
  io.keys_down=raw;
  for(unsigned i=0;i<5u;++i){
    bool down=(raw&(1u<<i))!=0u;
    if(count>1u&&down)keys[i].suppress=true;
    if(down!=keys[i].candidate){keys[i].candidate=down;keys[i].changed=now;}
    if(keys[i].down!=down&&now-keys[i].changed>=30u){
      keys[i].down=down;
      (void)DebugLog_Printf("[APP][KEY] index=%u %s tick=%lu\r\n",i,down?"DOWN":"UP",(unsigned long)now);
      if(down){keys[i].pressed=now;keys[i].long_sent=false;AppIO_Beep();}
      else {
        if(!keys[i].long_sent&&!keys[i].suppress)io.short_keys|=1u<<i;
        keys[i].suppress=false;
      }
    }
    if(keys[i].down&&down&&!keys[i].long_sent&&!keys[i].suppress&&now-keys[i].pressed>=1000u){
      keys[i].long_sent=true;io.long_keys|=1u<<i;
    }
    /* Keep wake swallowing through the debounced release/short event. */
    if(keys[i].down)io.keys_down|=1u<<i;
  }
}
const AppIO *AppIO_Update(uint32_t now,bool display_ok)
{
  ScanKeys(now);io.inputs.display_ok=display_ok;
  io.radar_level=HAL_GPIO_ReadPin(Radar_OUT_GPIO_Port,Radar_OUT_Pin)==GPIO_PIN_SET;
  io.flow_pulses=flow_count;
  io.inputs.flow=flow_seen&&flow_burst>=3u&&now-flow_last<1000u;
  io.lora_bytes=lora_bytes;io.lora_errors=lora_errors;io.lora_last_at=lora_last;io.lora_received=lora_seen;
  if(now-sample_at>=250u){
    sample_at=now;AppInputs *in=&io.inputs;
    in->water_valid=adc1_ready&&ADCRead(&hadc1,ADC_CHANNEL_0,&in->water_raw)&&AppNTC_Convert(in->water_raw,NTC_WATER_COMPENSATION10,&in->water10);
    in->ambient_valid=adc1_ready&&ADCRead(&hadc1,ADC_CHANNEL_1,&in->ambient_raw)&&AppNTC_Convert(in->ambient_raw,NTC_AMBIENT_COMPENSATION10,&in->ambient10);
    bool pressure_read=adc3_ready&&ADCRead(&hadc3,ADC_CHANNEL_6,&in->pressure_raw);
    in->pressure_sample_ok=pressure_read;
    if(pressure_read){
      if(!pressure_filter_ready)pressure_filtered=in->pressure_raw;
      else pressure_filtered=(uint16_t)(((uint32_t)pressure_filtered*3u+in->pressure_raw+2u)/4u);
      pressure_filter_ready=true;in->pressure_display_raw=pressure_filtered;in->pressure_at=HAL_GetTick();
    }else pressure_filter_ready=false;
    in->pressure_valid=in->pressure_configured&&pressure_read&&in->pressure_raw>4u&&in->pressure_raw<4091u;
    if(!in->pressure_valid)in->supply_ok=false;
#if APP_PRESSURE_CONFIGURED
    else if(in->pressure_raw<=APP_PRESSURE_STOP_RAW)in->supply_ok=false;
    else if(in->pressure_raw>=APP_PRESSURE_RECOVER_RAW)in->supply_ok=true;
#endif
    in->sampled=true;in->sampled_at=HAL_GetTick();
  }
  return &io;
}
bool AppIO_WatchdogStart(void)
{
  IWDG->KR=0xCCCCu;IWDG->KR=0x5555u;IWDG->PR=4u;IWDG->RLR=3000u;
  uint32_t start=HAL_GetTick();
  for(unsigned polls=0;IWDG->SR!=0u;++polls)if(HAL_GetTick()-start>100u||polls>2000000u)return false;
  IWDG->KR=0xAAAAu;IWDG->KR=0xCCCCu;watchdog=true;return true;
}
void AppIO_WatchdogFeed(void) {if(watchdog)IWDG->KR=0xAAAAu;}
