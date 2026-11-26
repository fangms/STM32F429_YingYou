#include "main.h"
#include "h863_uart.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static DMA_HandleTypeDef dma;
UART_HandleTypeDef huart1={&dma};
static uint32_t now,mask,position;
static uint8_t *memory;
static unsigned capacity,starts,aborts,transmits;
static bool fail_rx,fail_tx,busy_tx;
static char wire[2200];static const uint8_t *active;static unsigned active_length;
uint32_t HAL_GetTick(void){return now;}
uint32_t __get_PRIMASK(void){return mask;}
void __disable_irq(void){mask=1u;}
void __set_PRIMASK(uint32_t value){mask=value;}
HAL_StatusTypeDef HAL_UARTEx_ReceiveToIdle_DMA(UART_HandleTypeDef *u,uint8_t *buffer,uint16_t n)
{assert(u==&huart1);++starts;if(fail_rx)return HAL_ERROR;memory=buffer;capacity=n;position=0u;dma.counter=n;return HAL_OK;}
HAL_StatusTypeDef HAL_UART_AbortReceive(UART_HandleTypeDef *u){assert(u==&huart1);++aborts;return HAL_OK;}
HAL_StatusTypeDef HAL_UART_AbortTransmit(UART_HandleTypeDef *u){assert(u==&huart1);return HAL_OK;}
HAL_StatusTypeDef HAL_UART_Transmit_IT(UART_HandleTypeDef *u,uint8_t *bytes,uint16_t n)
{
  assert(u==&huart1&&n<sizeof wire);if(busy_tx)return HAL_BUSY;if(fail_tx)return HAL_ERROR;
  active=bytes;active_length=n;memcpy(wire,bytes,n);wire[n]=0;++transmits;return HAL_OK;
}
static void Done(void)
{assert(!memcmp(wire,active,active_length));HAL_UART_TxCpltCallback(&huart1);}
static void Inject(unsigned n,unsigned offset,bool idle)
{
  for(unsigned i=0;i<n;++i){memory[position]=(uint8_t)(offset+i);position=(position+1u)%capacity;}
  dma.counter=position?capacity-position:capacity;
  if(idle)HAL_UARTEx_RxEventCallback(&huart1,(uint16_t)position);
}
int main(void)
{
  H863UART_Init();assert(starts==1u&&capacity==8192u);
  uint8_t buffer[5000];bool gap;
  Inject(4000u,0,true);size_t n=H863UART_Read(buffer,sizeof buffer,&gap);assert(n==4000u&&!gap);
  for(unsigned i=0;i<n;++i)assert(buffer[i]==(uint8_t)i);
  Inject(4200u,4000u,true);n=H863UART_Read(buffer,sizeof buffer,&gap);assert(n==4200u&&!gap);
  for(unsigned i=0;i<n;++i)assert(buffer[i]==(uint8_t)(i+4000u));
  /* A delayed HT/TC callback must use current NDTR, not its historical Size. */
  HAL_UARTEx_RxEventCallback(&huart1,4096u);assert(H863UART_Read(buffer,sizeof buffer,&gap)==0u);
  Inject(10u,10u,false);HAL_UARTEx_RxEventCallback(&huart1,8192u);assert(H863UART_Read(buffer,sizeof buffer,&gap)==10u);
  for(unsigned i=0;i<9u;++i)Inject(4000u,i*4000u,true);
  assert(H863UART_Stats().rx_drops>0u);assert(H863UART_Read(buffer,sizeof buffer,&gap)==0u&&gap);
  Inject(40u,123u,true);n=H863UART_Read(buffer,sizeof buffer,&gap);assert(n==40u&&!gap&&buffer[0]==123u);
  char line[]="temporary-stack-reply\r\n";assert(H863UART_Send(NULL,line,strlen(line)));line[0]='X';
  busy_tx=true;H863UART_Poll();assert(!transmits);busy_tx=false;H863UART_Poll();assert(transmits==1u&&wire[0]=='t');
  HAL_UART_ErrorCallback(&huart1);assert(H863UART_Stats().rx_errors==1u);
  now=100u;H863UART_Poll();assert(starts==2u&&aborts==1u&&transmits==1u);Done();
  assert(H863UART_Read(buffer,sizeof buffer,&gap)==0u&&gap);
  for(unsigned i=0;i<16u;++i)assert(H863UART_Send(NULL,"q\r\n",3u));
  assert(!H863UART_Send(NULL,"full\r\n",6u));
  assert(H863UART_Send(NULL,"AT+OTAENABLE=0\r\n",16u));
  H863UART_Poll();assert(!strcmp(wire,"AT+OTAENABLE=0\r\n"));Done();
  for(unsigned i=0;i<16u;++i){H863UART_Poll();assert(!strcmp(wire,"q\r\n"));Done();}
  static char config[981];memset(config,'C',980u);config[980]=0;
  assert(H863UART_Send(NULL,config,980u));H863UART_Poll();assert(active==(const uint8_t *)config&&active_length==980u);Done();
  mask=1u;assert(H863UART_Send(NULL,"mask\r\n",6u));assert(mask==1u);mask=0u;
  fail_tx=true;H863UART_Poll();assert(H863UART_Stats().tx_errors==1u);fail_tx=false;
  fail_rx=true;HAL_UART_ErrorCallback(&huart1);now=200u;H863UART_Poll();assert(starts==3u);
  now=250u;H863UART_Poll();assert(starts==3u);fail_rx=false;now=300u;H863UART_Poll();assert(starts==4u&&H863UART_Stats().recoveries==2u);
  Inject(100u,2u,true);H863UART_DiscardAfterPause();H863UART_Poll();assert(starts==5u);
  assert(H863UART_Read(buffer,sizeof buffer,&gap)==0u&&gap);
  assert(H863UART_Send(NULL,"timeout\r\n",9u));H863UART_Poll();now+=1000u;H863UART_Poll();
  assert(!strcmp(wire,"\r\n"));Done();assert(H863UART_Stats().tx_errors==2u);
  puts("PASS actual UART adapter: circular NDTR wrap, stale HT/TC/IDLE deduplication, queue overflow/resync, copied TX lifetime, borrowed immutable config, busy/error/retry, priority OTA under full queue, RX error preserves TX, IRQ mask");
}
