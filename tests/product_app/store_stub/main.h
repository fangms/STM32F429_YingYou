#ifndef APP_STORE_TEST_HAL_H
#define APP_STORE_TEST_HAL_H
#include <stdint.h>
typedef enum { HAL_OK, HAL_ERROR } HAL_StatusTypeDef;
typedef enum { GPIO_PIN_RESET, GPIO_PIN_SET } GPIO_PinState;
typedef struct {uint32_t ODR;} GPIO_TypeDef;
typedef struct {unsigned unused;} SPI_HandleTypeDef;
typedef struct {uint32_t KR;} IWDG_TypeDef;
extern GPIO_TypeDef pump,cs;
extern IWDG_TypeDef watchdog;
#define Water_pump_E_GPIO_Port (&pump)
#define Water_pump_E_Pin 1u
#define SPI2_CS_GPIO_Port (&cs)
#define SPI2_CS_Pin 4096u
#define IWDG (&watchdog)
void HAL_GPIO_WritePin(GPIO_TypeDef *,uint16_t,GPIO_PinState);
HAL_StatusTypeDef HAL_SPI_Transmit(SPI_HandleTypeDef *,uint8_t *,uint16_t,uint32_t);
HAL_StatusTypeDef HAL_SPI_Receive(SPI_HandleTypeDef *,uint8_t *,uint16_t,uint32_t);
uint32_t HAL_GetTick(void);
void HAL_Delay(uint32_t);
#endif
