#include "main.h"
#include "product_tds.h"
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
static USART_TypeDef registers;
UART_HandleTypeDef huart3={.Instance=&registers};
static uint32_t tick,primask;
static bool irq,init_ok=true;
static unsigned timeouts,errors,received,queries;
void USART3_IRQHandler(void);
uint32_t HAL_GetTick(void){return tick;}
uint32_t __get_PRIMASK(void){return primask;}
void __disable_irq(void){primask=1u;}
void __set_PRIMASK(uint32_t value){primask=value;}
HAL_StatusTypeDef HAL_UART_Init(UART_HandleTypeDef *u)
{
  assert(u==&huart3&&u->Init.BaudRate==9600u&&u->Init.WordLength==8u);
  assert(u->Init.StopBits==1u&&u->Init.Parity==0u&&u->Init.Mode==3u);
  assert(u->Init.HwFlowCtl==0u&&u->Init.OverSampling==16u);return init_ok?HAL_OK:HAL_ERROR;
}
void HAL_NVIC_DisableIRQ(int n){assert(n==USART3_IRQn);irq=false;}
void HAL_NVIC_ClearPendingIRQ(int n){assert(n==USART3_IRQn);}
void HAL_NVIC_SetPriority(int n,unsigned p,unsigned sub){assert(n==USART3_IRQn&&p==7u&&sub==0u);}
void HAL_NVIC_EnableIRQ(int n){assert(n==USART3_IRQn);irq=true;}
HAL_StatusTypeDef DebugLog_Printf(const char *format,...)
{
  char line[512];va_list args;va_start(args,format);int n=vsnprintf(line,sizeof line,format,args);va_end(args);
  assert(n>=0&&n<256);
  if(strstr(line,"[TIMEOUT]"))++timeouts;
  if(strstr(line,"[UART]"))++errors;
  if(strstr(line,"[RX]"))++received;
  if(strstr(line,"[TX]"))++queries;
  return HAL_OK;
}
static void Reset(void)
{
  tick=primask=0u;memset(&registers,0,sizeof registers);init_ok=true;
  timeouts=errors=received=queries=0u;AppTDS_Init();assert(irq);
  assert((registers.CR1&(USART_CR1_RXNEIE|USART_CR1_PEIE))==(USART_CR1_RXNEIE|USART_CR1_PEIE));
  assert(registers.CR3&USART_CR3_EIE);
}
static void ServiceAt(uint32_t now){tick=now;AppTDS_Service();}
static void DrainTX(void)
{
  const uint8_t query[]={0xA0,0,0,0,0,0xA0};
  for(unsigned i=0;i<6u;++i){
    assert(registers.CR1&USART_CR1_TXEIE);
    /* TXE and TC can both be set on the first empty transmit. */
    registers.SR=USART_SR_TXE|USART_SR_TC;USART3_IRQHandler();assert(registers.DR==query[i]);
  }
  assert(!(registers.CR1&USART_CR1_TXEIE));assert(registers.CR1&USART_CR1_TCIE);
  registers.SR=USART_SR_TC;USART3_IRQHandler();assert(!(registers.CR1&USART_CR1_TCIE));registers.SR=0u;
}
static void Byte(uint8_t value,uint32_t flags)
{assert(irq);registers.SR=USART_SR_RXNE|flags;registers.DR=value;USART3_IRQHandler();registers.SR=0u;}
static void Reply(void)
{
  const uint8_t f[]={0xAA,0,0x64,0x0A,0x96,0xAE};
  for(unsigned i=0;i<6u;++i){Byte(f[i],0u);tick+=2u;AppTDS_Service();}
}
int main(void)
{
  Reset();ServiceAt(1999u);assert(queries==0u);primask=1u;ServiceAt(2000u);assert(primask==1u);primask=0u;
  assert(queries==1u);DrainTX();Reply();BA111Reading r=AppTDS_Reading(tick);
  assert(r.ppm==100u&&r.temperature_code==0x0A96u&&r.valid==(APP_TDS_CHECKSUM_CONFIRMED!=0));
  assert(r.state==(APP_TDS_CHECKSUM_CONFIRMED?BA111_READY:BA111_UNVERIFIED));
  assert(received==1u);
  /* Ring storage crosses its modulo boundary repeatedly. */
  for(unsigned i=2u;i<=30u;++i){ServiceAt(i*2000u);DrainTX();Reply();assert(AppTDS_Reading(tick).ppm==100u);}
  ServiceAt(62000u);DrainTX();Byte(0xAA,USART_SR_ORE);AppTDS_Service();
  assert(errors==1u&&!AppTDS_Reading(tick).valid&&AppTDS_Reading(tick).state==BA111_UART_ERROR);
  ServiceAt(64000u);DrainTX();Reply();assert(AppTDS_Reading(tick).state!=BA111_UART_ERROR);
  ServiceAt(66000u);DrainTX();for(unsigned i=0;i<80u;++i)Byte((uint8_t)i,0u);AppTDS_Service();
  assert(errors==2u&&AppTDS_Reading(tick).state==BA111_UART_ERROR);
  ServiceAt(68000u);DrainTX();Reply();assert(AppTDS_Reading(tick).state!=BA111_UART_ERROR);
  ServiceAt(70000u);assert(registers.CR1&USART_CR1_TXEIE);ServiceAt(70100u);
  assert(errors==3u&&!(registers.CR1&(USART_CR1_TXEIE|USART_CR1_TCIE)));
  ServiceAt(72100u);DrainTX();ServiceAt(73100u);assert(timeouts==1u&&AppTDS_Reading(tick).state==BA111_TIMEOUT);
  Reset();init_ok=false;AppTDS_Init();assert(!irq);ServiceAt(5000u);
  assert(queries==0u&&AppTDS_Reading(tick).state==BA111_UART_ERROR);
  puts("PASS actual BA111 UART: 9600 8N1, six binary bytes/TC, fragmented RX/ring wrap, error/overflow recovery, bounded TX timeout, init failure and IRQ-mask preservation");
}
