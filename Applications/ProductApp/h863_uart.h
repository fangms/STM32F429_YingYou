#ifndef H863_UART_H
#define H863_UART_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
typedef struct {uint32_t rx_bytes,rx_errors,rx_drops,tx_errors,tx_drops,recoveries;} H863UARTStats;
void H863UART_Init(void);
void H863UART_Poll(void);
void H863UART_DiscardAfterPause(void);
bool H863UART_Send(void *,const char *,size_t);
size_t H863UART_Read(uint8_t *,size_t,bool *);
H863UARTStats H863UART_Stats(void);
#endif
