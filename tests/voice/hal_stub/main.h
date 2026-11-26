#ifndef VOICE_TEST_HAL_H
#define VOICE_TEST_HAL_H
#include <stdint.h>
typedef enum {HAL_OK,HAL_ERROR,HAL_BUSY} HAL_StatusTypeDef;
typedef struct {volatile uint32_t SR,DR,CR1,CR3;} USART_TypeDef;
typedef struct {USART_TypeDef *Instance;} UART_HandleTypeDef;
enum {USART_SR_PE=1,USART_SR_FE=2,USART_SR_NE=4,USART_SR_ORE=8,USART_SR_RXNE=32};
enum {USART_CR1_RE=4,USART_CR1_TE=8,USART_CR1_RXNEIE=32,USART_CR1_TCIE=64,USART_CR1_TXEIE=128,USART_CR1_PEIE=256,USART_CR3_EIE=1};
enum {USART2_IRQn=38};
uint32_t HAL_GetTick(void);
void HAL_NVIC_DisableIRQ(int);
void HAL_NVIC_ClearPendingIRQ(int);
void HAL_NVIC_SetPriority(int,unsigned,unsigned);
void HAL_NVIC_EnableIRQ(int);
#define __DMB() ((void)0)
#endif
