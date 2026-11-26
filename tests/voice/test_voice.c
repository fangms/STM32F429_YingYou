#include "main.h"
#include "product_voice.h"
#include <assert.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
static USART_TypeDef regs;
UART_HandleTypeDef huart2={&regs};
static uint32_t tick;
static unsigned starts,logs;
static bool irq,recurse;
static char last[256];
void USART2_IRQHandler(void);
uint32_t HAL_GetTick(void){return tick;}
void HAL_NVIC_DisableIRQ(int n){assert(n==USART2_IRQn);irq=false;}
void HAL_NVIC_ClearPendingIRQ(int n){assert(n==USART2_IRQn);}
void HAL_NVIC_SetPriority(int n,unsigned p,unsigned sub){assert(n==USART2_IRQn&&p==7u&&sub==0u);}
void HAL_NVIC_EnableIRQ(int n){assert(n==USART2_IRQn);irq=true;}
HAL_StatusTypeDef DebugLog_Printf(const char *format,...)
{
  va_list args;va_start(args,format);int n=vsnprintf(last,sizeof last,format,args);va_end(args);
  assert(n>0&&n<(int)sizeof last);
  if(strstr(last,"[START]"))++starts;
  else {assert(strstr(last,"[RX]"));++logs;if(recurse)AppVoice_Service();}
  return HAL_OK;
}
static void Byte(uint8_t byte,uint32_t flags)
{
  assert(irq);regs.DR=byte;regs.SR=USART_SR_RXNE|flags;USART2_IRQHandler();
  assert(regs.DR==byte);regs.SR=0u;
  assert(!(regs.CR1&(USART_CR1_TE|USART_CR1_TXEIE|USART_CR1_TCIE)));
}
static void Service(uint32_t now){tick=now;uint32_t dr=regs.DR;AppVoice_Service();assert(regs.DR==dr);}
int main(void)
{
  regs.CR1=USART_CR1_TE|USART_CR1_TXEIE|USART_CR1_TCIE;AppVoice_Init();assert(starts==1u&&irq);
  assert((regs.CR1&(USART_CR1_RE|USART_CR1_RXNEIE|USART_CR1_PEIE))==(USART_CR1_RE|USART_CR1_RXNEIE|USART_CR1_PEIE));
  assert(regs.CR3&USART_CR3_EIE);
  Byte(0xAA,0u);Service(1u);Byte(0x55,0u);Service(99u);assert(logs==0u);
  recurse=true;Service(100u);assert(logs==1u&&strstr(last,"AA 55 ")&&strstr(last,"bytes=2 omitted=0 total=2"));
  Service(200u);assert(logs==1u);
  for(unsigned i=0;i<40u;++i)Byte((uint8_t)i,0u);
  Service(201u);assert(logs==2u&&strstr(last,"bytes=40 omitted=16 total=42"));
  for(unsigned i=0;i<300u;++i)Byte((uint8_t)i,0u);
  Service(301u);assert(strstr(last,"bytes=256 omitted=232 total=342 errors=0 drops=44"));
  Byte(0xFE,USART_SR_ORE);Byte(0xFF,USART_SR_FE|USART_SR_NE);Service(401u);
  assert(strstr(last,"bytes=0 omitted=0 total=342 errors=2 drops=44"));
  /* Many ring wraps and arbitrary bytes; logging is bounded and recovers. */
  for(unsigned i=1;i<=30u;++i){Byte(0u,0u);Byte(0xFF,0u);Service(401u+i*100u);assert(strstr(last,"00 FF "));}
  tick=0xFFFFFFF0u;AppVoice_Init();Byte(0xA5,0u);Service(0x54u);
  assert(strstr(last,"A5 ")&&strstr(last,"total=1 errors=0 drops=0"));
  puts("PASS voice actual RX: no DR writes/TE/TX IRQ, binary fragments, 100ms limit, reentry, overflow/error accounting, recovery, ring/tick wrap, bounded logs; no command/control API");
}
