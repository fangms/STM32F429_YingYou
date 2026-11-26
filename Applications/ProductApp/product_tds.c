#include "product_tds.h"
#include "debug_log.h"
#include "main.h"
#include <string.h>

extern UART_HandleTypeDef huart3;
#define RX_SIZE 64u
static BA111 protocol;
static uint8_t rx[RX_SIZE],tx[6];
static volatile uint32_t head,tail,rx_errors,rx_drops;
static volatile unsigned tx_index;
static volatile bool tx_busy,lost;
static bool initialized,servicing,rx_logged;
static uint32_t tx_at,rx_log_at;

void USART3_IRQHandler(void)
{
  USART_TypeDef *uart=huart3.Instance;uint32_t status=uart->SR;
  if((status&(USART_SR_RXNE|USART_SR_ORE|USART_SR_NE|USART_SR_FE|USART_SR_PE))!=0u){
    uint8_t byte=(uint8_t)uart->DR;
    if((status&(USART_SR_ORE|USART_SR_NE|USART_SR_FE|USART_SR_PE))!=0u){++rx_errors;lost=true;}
    else if((status&USART_SR_RXNE)!=0u){
      if(head-tail>=RX_SIZE){++rx_drops;lost=true;}
      else {rx[head%RX_SIZE]=byte;__DMB();++head;}
    }
  }
  if((status&USART_SR_TXE)!=0u&&(uart->CR1&USART_CR1_TXEIE)!=0u){
    uart->DR=tx[tx_index++];
    if(tx_index==sizeof tx){uart->CR1&=~USART_CR1_TXEIE;uart->CR1|=USART_CR1_TCIE;}
  }else if((status&USART_SR_TC)!=0u&&(uart->CR1&USART_CR1_TCIE)!=0u){
    uart->CR1&=~USART_CR1_TCIE;tx_busy=false;
  }
}
static bool Send(void *context,const uint8_t *bytes,size_t n)
{
  (void)context;
  if(!initialized||n!=sizeof tx)return false;
  uint32_t saved=__get_PRIMASK();__disable_irq();
  if(tx_busy){__set_PRIMASK(saved);return false;}
  memcpy(tx,bytes,n);tx_index=0u;tx_at=HAL_GetTick();tx_busy=true;
  huart3.Instance->CR1|=USART_CR1_TXEIE;__set_PRIMASK(saved);return true;
}
void AppTDS_Init(void)
{
  HAL_NVIC_DisableIRQ(USART3_IRQn);
  initialized=servicing=rx_logged=false;head=tail=rx_errors=rx_drops=0u;
  tx_busy=lost=false;tx_index=0u;rx_log_at=tx_at=HAL_GetTick();
  BA111_Init(&protocol,HAL_GetTick(),APP_TDS_CHECKSUM_CONFIRMED!=0);
  huart3.Init.BaudRate=9600u;huart3.Init.WordLength=UART_WORDLENGTH_8B;
  huart3.Init.StopBits=UART_STOPBITS_1;huart3.Init.Parity=UART_PARITY_NONE;
  huart3.Init.Mode=UART_MODE_TX_RX;huart3.Init.HwFlowCtl=UART_HWCONTROL_NONE;
  huart3.Init.OverSampling=UART_OVERSAMPLING_16;
  if(HAL_UART_Init(&huart3)==HAL_OK){
    volatile uint32_t discard=huart3.Instance->SR;discard=huart3.Instance->DR;(void)discard;
    huart3.Instance->CR1&=~(USART_CR1_TXEIE|USART_CR1_TCIE);
    huart3.Instance->CR1|=USART_CR1_RXNEIE|USART_CR1_PEIE;
    huart3.Instance->CR3|=USART_CR3_EIE;
    initialized=true;HAL_NVIC_ClearPendingIRQ(USART3_IRQn);
    HAL_NVIC_SetPriority(USART3_IRQn,7u,0u);HAL_NVIC_EnableIRQ(USART3_IRQn);
  }else BA111_TransportError(&protocol,HAL_GetTick());
  (void)DebugLog_Printf("[TDS][START] UART3=9600/8N1 init=%u NTC=NONE compensation=OFF checksum_confirmed=%u poll=2000ms timeout=1000ms\r\n",
    (unsigned)initialized,(unsigned)(APP_TDS_CHECKSUM_CONFIRMED!=0));
}
void AppTDS_Service(void)
{
  if(!initialized||servicing)return;
  servicing=true;uint32_t now=HAL_GetTick();
  if(lost||(tx_busy&&now-tx_at>=100u)){
    uint32_t saved=__get_PRIMASK();__disable_irq();
    tail=head;lost=false;
    huart3.Instance->CR1&=~(USART_CR1_TXEIE|USART_CR1_TCIE);tx_busy=false;
    __set_PRIMASK(saved);BA111_TransportError(&protocol,now);
    (void)DebugLog_Printf("[TDS][UART] errors=%lu drops=%lu; reading invalid, retry later\r\n",
      (unsigned long)rx_errors,(unsigned long)rx_drops);
  }
  for(unsigned n=0u;n<RX_SIZE&&tail!=head;++n){
    uint8_t byte=rx[tail%RX_SIZE];__DMB();++tail;
    if(BA111_Feed(&protocol,byte,now)&&(!rx_logged||now-rx_log_at>=500u)){
      rx_logged=true;rx_log_at=now;const uint8_t *f=protocol.last_frame;
      BA111Reading r=BA111_GetReading(&protocol,now);
      (void)DebugLog_Printf("[TDS][RX] %02X %02X %02X %02X %02X %02X sum_ok=%u state=%u candidate=%uppm temp_raw=%u temp_valid=0 valid=%u error=%u\r\n",
        (unsigned)f[0],(unsigned)f[1],(unsigned)f[2],(unsigned)f[3],(unsigned)f[4],(unsigned)f[5],
        (unsigned)protocol.last_checksum_ok,(unsigned)r.state,(unsigned)r.ppm,(unsigned)r.temperature_code,(unsigned)r.valid,(unsigned)r.error);
    }
  }
  uint32_t requests=protocol.requests,timeouts=protocol.timeouts;
  BA111_Update(&protocol,now,Send,NULL);
  if(requests!=protocol.requests)
    (void)DebugLog_Printf("[TDS][TX] A0 00 00 00 00 A0 query=%lu\r\n",(unsigned long)protocol.requests);
  if(timeouts!=protocol.timeouts)
    (void)DebugLog_Printf("[TDS][TIMEOUT] count=%lu checksum_errors=%lu replies=%lu\r\n",
      (unsigned long)protocol.timeouts,(unsigned long)protocol.checksum_errors,(unsigned long)protocol.replies);
  servicing=false;
}
BA111Reading AppTDS_Reading(uint32_t now){return BA111_GetReading(&protocol,now);}
