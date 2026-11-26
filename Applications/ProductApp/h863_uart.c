#include "h863_uart.h"
#include "main.h"
#include <string.h>
extern UART_HandleTypeDef huart1;
#define DMA_BYTES 8192u
#define RX_BYTES 32768u
#define TX_SLOTS 16u
#define TX_BYTES 512u
/* Ordinary .bss at 0x20000000, never CCM or the display's external SDRAM. */
static uint8_t dma_rx[DMA_BYTES],rx[RX_BYTES];
static volatile uint32_t head,tail,tx_head,tx_tail;
static volatile bool lost,recover,tx_busy;
static volatile unsigned urgent,active_urgent;
static uint32_t dma_position,retry_at,tx_at;
static volatile H863UARTStats stats;
static struct {char data[TX_BYTES];const char *borrowed;uint16_t length;} tx[TX_SLOTS];
static bool Start(void)
{
  dma_position=0u;
  return HAL_UARTEx_ReceiveToIdle_DMA(&huart1,dma_rx,DMA_BYTES)==HAL_OK;
}
void H863UART_DiscardAfterPause(void)
{
  /* Single-bank Flash programming can stall instruction fetch and ISR delivery.
     Do not concatenate an unobservable DMA lap with a pre-save partial line. */
  uint32_t saved=__get_PRIMASK();__disable_irq();
  tail=head;lost=true;recover=true;retry_at=HAL_GetTick()-100u;
  __set_PRIMASK(saved);
}
void H863UART_Init(void)
{
  head=tail=tx_head=tx_tail=0u;urgent=active_urgent=0u;lost=tx_busy=false;stats=(H863UARTStats){0};
  /* EN retains the generated level until its electrical polarity is verified. */
  recover=!Start();retry_at=HAL_GetTick();
}
static void Harvest(void)
{
  /* Read the current hardware position, not a possibly stale HT/TC Size argument.
     USART/DMA have equal preemption priority, so only one producer runs here. */
  uint32_t position=(DMA_BYTES-__HAL_DMA_GET_COUNTER(huart1.hdmarx))%DMA_BYTES;
  uint32_t count=(position+DMA_BYTES-dma_position)%DMA_BYTES;
  stats.rx_bytes+=count;
  for(uint32_t i=0;i<count;++i){
    uint8_t byte=dma_rx[dma_position];dma_position=(dma_position+1u)%DMA_BYTES;
    if(head-tail>=RX_BYTES){++stats.rx_drops;lost=true;continue;}
    rx[head%RX_BYTES]=byte;__DMB();++head;
  }
}
void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *uart,uint16_t size)
{(void)size;if(uart==&huart1&&!recover)Harvest();}
void HAL_UART_TxCpltCallback(UART_HandleTypeDef *uart)
{if(uart==&huart1&&tx_busy){if(active_urgent)active_urgent=0u;else ++tx_tail;__DMB();tx_busy=false;}}
void HAL_UART_ErrorCallback(UART_HandleTypeDef *uart)
{
  if(uart!=&huart1)return;
  ++stats.rx_errors;lost=true;recover=true;
  /* UART receive errors must not discard or resend an unrelated TX frame. */
}
bool H863UART_Send(void *context,const char *data,size_t n)
{
  (void)context;
  if(!n||n>2048u)return false;
  uint32_t saved=__get_PRIMASK();__disable_irq();
  if(n==16u&&!memcmp(data,"AT+OTAENABLE=0\r\n",16u)){urgent|=1u;__set_PRIMASK(saved);return true;}
  if(n==13u&&!memcmp(data,"AT+OTAERR=1\r\n",13u)){urgent|=2u;__set_PRIMASK(saved);return true;}
  if(tx_head-tx_tail>=TX_SLOTS){++stats.tx_drops;__set_PRIMASK(saved);return false;}
  unsigned slot=tx_head%TX_SLOTS;
  /* Only the immutable external configuration exceeds TX_BYTES. It is borrowed
     through completion; ordinary stack-built replies are always copied. */
  tx[slot].borrowed=n>=TX_BYTES?data:NULL;
  if(!tx[slot].borrowed)memcpy(tx[slot].data,data,n);
  tx[slot].length=(uint16_t)n;__DMB();++tx_head;__set_PRIMASK(saved);return true;
}
void H863UART_Poll(void)
{
  uint32_t now=HAL_GetTick();
  if(tx_busy&&now-tx_at>=1000u){
    uint32_t saved=__get_PRIMASK();__disable_irq();
    if(tx_busy){
      (void)HAL_UART_AbortTransmit(&huart1);++stats.tx_errors;
      if(active_urgent)urgent|=active_urgent;else ++tx_tail;
      active_urgent=0u;tx_busy=false;urgent|=4u; /* delimit a possible partial AT line */
    }
    __set_PRIMASK(saved);
  }
  if(recover&&now-retry_at>=100u){
    retry_at=now;
    (void)HAL_UART_AbortReceive(&huart1);
    uint32_t saved=__get_PRIMASK();__disable_irq();
    tail=head;lost=true;recover=false;
    if(!Start())recover=true;else ++stats.recoveries;
    __set_PRIMASK(saved);
  }
  if(!tx_busy&&(urgent||tx_tail!=tx_head)){
    unsigned slot=tx_tail%TX_SLOTS;
    const char *data;uint16_t length;
    active_urgent=(urgent&4u)?4u:((urgent&1u)?1u:((urgent&2u)?2u:0u));
    if(active_urgent){urgent&=~active_urgent;data=active_urgent==1u?"AT+OTAENABLE=0\r\n":(active_urgent==2u?"AT+OTAERR=1\r\n":"\r\n");length=(uint16_t)strlen(data);}
    else {data=tx[slot].borrowed?tx[slot].borrowed:tx[slot].data;length=tx[slot].length;}
    tx_at=now;tx_busy=true;
    HAL_StatusTypeDef result=HAL_UART_Transmit_IT(&huart1,(uint8_t *)(uintptr_t)data,length);
    if(result!=HAL_OK){
      tx_busy=false;
      if(active_urgent){urgent|=active_urgent;active_urgent=0u;}
      else if(result!=HAL_BUSY){++stats.tx_errors;++tx_tail;}
    }
  }
}
size_t H863UART_Read(uint8_t *buffer,size_t capacity,bool *gap)
{
  uint32_t saved=__get_PRIMASK();__disable_irq();
  *gap=lost;
  if(lost){tail=head;lost=false;}
  __set_PRIMASK(saved);
  size_t n=0u;
  while(n<capacity&&tail!=head){buffer[n++]=rx[tail%RX_BYTES];__DMB();++tail;}
  return n;
}
H863UARTStats H863UART_Stats(void)
{uint32_t saved=__get_PRIMASK();__disable_irq();H863UARTStats result=stats;__set_PRIMASK(saved);return result;}
