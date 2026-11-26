#include "product_voice.h"
#include "main.h"
#include "debug_log.h"
#include <stdbool.h>
#include <stdio.h>

extern UART_HandleTypeDef huart2;
#define RX_SIZE 256u
#define LOG_BYTES 24u
static uint8_t rx[RX_SIZE],preview[LOG_BYTES];
static volatile uint32_t head,tail,received,errors,drops;
static uint32_t pending,log_at,last_errors,last_drops;
static unsigned shown;
static bool initialized,servicing;

/* APP owns this IRQ; the separately built HWTEST keeps its own implementation. */
void USART2_IRQHandler(void)
{
  USART_TypeDef *uart=huart2.Instance;uint32_t status=uart->SR;
  if((status&(USART_SR_RXNE|USART_SR_ORE|USART_SR_NE|USART_SR_FE|USART_SR_PE))!=0u){
    uint8_t byte=(uint8_t)uart->DR; /* SR then DR clears F4 RX/error flags. */
    if(status&(USART_SR_ORE|USART_SR_NE|USART_SR_FE|USART_SR_PE))++errors;
    else if(status&USART_SR_RXNE){
      ++received;
      if(head-tail>=RX_SIZE)++drops;
      else {rx[head%RX_SIZE]=byte;__DMB();++head;}
    }
  }
  /* No DR writes, TX interrupts, guessed commands or control actions. */
}
void AppVoice_Init(void)
{
  HAL_NVIC_DisableIRQ(USART2_IRQn);
  initialized=servicing=false;head=tail=received=errors=drops=0u;
  pending=last_errors=last_drops=shown=0u;log_at=HAL_GetTick();
  /* MSP already selected UART_MODE_RX and released PA2 before HAL enables UE.
     Keep a second explicit TE-off guard here; baud/format remain 115200 8N1. */
  huart2.Instance->CR1&=~(USART_CR1_TE|USART_CR1_TXEIE|USART_CR1_TCIE);
  volatile uint32_t discard=huart2.Instance->SR;discard=huart2.Instance->DR;(void)discard;
  huart2.Instance->CR1|=USART_CR1_RE|USART_CR1_RXNEIE|USART_CR1_PEIE;
  huart2.Instance->CR3|=USART_CR3_EIE;
  initialized=true;HAL_NVIC_ClearPendingIRQ(USART2_IRQn);
  HAL_NVIC_SetPriority(USART2_IRQn,7u,0u);HAL_NVIC_EnableIRQ(USART2_IRQn);
  (void)DebugLog_Printf("[VOICE][START] UART2=115200/8N1 RX-only PA2=Hi-Z PA3=RX; passive bytes, no actions\r\n");
}
void AppVoice_Service(void)
{
  if(!initialized||servicing)return;
  servicing=true;
  /* Drain a bounded amount even during noise. Show only the first 24 bytes
     per 100ms; report the omitted count instead of flooding the debug UART. */
  for(unsigned n=0u;n<RX_SIZE&&tail!=head;++n){
    uint8_t byte=rx[tail%RX_SIZE];__DMB();++tail;
    if(shown<LOG_BYTES)preview[shown++]=byte;
    ++pending;
  }
  uint32_t now=HAL_GetTick();
  if(now-log_at>=100u&&(pending||errors!=last_errors||drops!=last_drops)){
    char hex[LOG_BYTES*3u+1u];unsigned used=0u;
    for(unsigned i=0u;i<shown;++i)
      used+=(unsigned)snprintf(hex+used,sizeof hex-used,"%02X ",(unsigned)preview[i]);
    hex[used]=0;
    (void)DebugLog_Printf("[VOICE][RX] hex=%sbytes=%lu omitted=%lu total=%lu errors=%lu drops=%lu\r\n",
      hex,(unsigned long)pending,(unsigned long)(pending-shown),(unsigned long)received,
      (unsigned long)errors,(unsigned long)drops);
    pending=shown=0u;last_errors=errors;last_drops=drops;log_at=now;
  }
  servicing=false;
}
