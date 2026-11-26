#ifndef TDS_TEST_HAL_H
#define TDS_TEST_HAL_H
#include <stdint.h>
typedef enum {HAL_OK,HAL_ERROR,HAL_BUSY} HAL_StatusTypeDef;
typedef struct {volatile uint32_t SR,DR,CR1,CR3;} USART_TypeDef;
typedef struct {uint32_t BaudRate,WordLength,StopBits,Parity,Mode,HwFlowCtl,OverSampling;} UART_InitTypeDef;
typedef struct {USART_TypeDef *Instance;UART_InitTypeDef Init;} UART_HandleTypeDef;
enum {USART_SR_PE=1,USART_SR_FE=2,USART_SR_NE=4,USART_SR_ORE=8,USART_SR_RXNE=32,USART_SR_TC=64,USART_SR_TXE=128};
enum {USART_CR1_RXNEIE=32,USART_CR1_TCIE=64,USART_CR1_TXEIE=128,USART_CR1_PEIE=256,USART_CR3_EIE=1};
enum {UART_WORDLENGTH_8B=8,UART_STOPBITS_1=1,UART_PARITY_NONE=0,UART_MODE_TX_RX=3,UART_HWCONTROL_NONE=0,UART_OVERSAMPLING_16=16,USART3_IRQn=39};
uint32_t HAL_GetTick(void);
uint32_t __get_PRIMASK(void);
void __disable_irq(void);
void __set_PRIMASK(uint32_t);
#define __DMB() ((void)0)
HAL_StatusTypeDef HAL_UART_Init(UART_HandleTypeDef *);
void HAL_NVIC_DisableIRQ(int);
void HAL_NVIC_ClearPendingIRQ(int);
void HAL_NVIC_SetPriority(int,unsigned,unsigned);
void HAL_NVIC_EnableIRQ(int);
#endif
