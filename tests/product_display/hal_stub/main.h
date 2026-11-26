#ifndef APP_DISPLAY_TEST_MAIN_H
#define APP_DISPLAY_TEST_MAIN_H
#include "../../display/hal_stub/stm32f4xx_hal.h"
HAL_StatusTypeDef HAL_LTDC_DeInit(LTDC_HandleTypeDef *ltdc);
void TestResetLTDC(void);
#define __HAL_RCC_LTDC_FORCE_RESET() TestResetLTDC()
#define __HAL_RCC_LTDC_RELEASE_RESET() ((void)0)
#endif
