"""Run the real USART2 MSP branch in APP/HWTEST modes; verify HAL call order."""
from pathlib import Path
import subprocess,sys
repo=Path(sys.argv[1]);out=Path(sys.argv[2])
msp=(repo/'Core/Src/stm32f4xx_hal_msp.c').read_text()
branch=msp.split('else if(huart->Instance==USART2)',1)[1].split('else if(huart->Instance==USART3)',1)[0]
hal=(repo/'Drivers/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_uart.c').read_text()
init=hal.split('HAL_StatusTypeDef HAL_UART_Init(',1)[1].split('HAL_StatusTypeDef HAL_HalfDuplex_Init(',1)[0]
assert init.index('HAL_UART_MspInit(huart)')<init.index('UART_SetConfig(huart)')<init.index('__HAL_UART_ENABLE(huart)')
main=(repo/'Core/Src/main.c').read_text()
voice_call=main.split('/* USER CODE BEGIN USART2_Init 2 */',1)[1].split('/* USER CODE END USART2_Init 2 */',1)[0]
assert '#if defined(H863_APP)' in voice_call and 'AppVoice_Init();' in voice_call
assert main.index('MX_USART2_UART_Init();')<main.index('ProductApp_Init(MX_LTDC_Init);')
code=r'''
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
typedef struct {unsigned Mode;} UART_InitTypeDef;
typedef struct {unsigned Instance;UART_InitTypeDef Init;} UART_HandleTypeDef;
typedef struct {unsigned Pin,Mode,Pull,Speed,Alternate;} GPIO_InitTypeDef;
enum {USART2=2,GPIOA=1,GPIO_PIN_2=4,GPIO_PIN_3=8,GPIO_MODE_AF_PP=2,GPIO_MODE_ANALOG=3,GPIO_NOPULL=0,GPIO_SPEED_FREQ_VERY_HIGH=3,GPIO_AF7_USART2=7,UART_MODE_RX=1,UART_MODE_TX_RX=3};
static unsigned pin2,pin3;
#define __HAL_RCC_USART2_CLK_ENABLE() ((void)0)
#define __HAL_RCC_GPIOA_CLK_ENABLE() ((void)0)
static void HAL_GPIO_Init(unsigned port,GPIO_InitTypeDef *g)
{
  assert(port==GPIOA&&g->Pull==GPIO_NOPULL);
  if(g->Pin&GPIO_PIN_2)pin2=g->Mode;
  if(g->Pin&GPIO_PIN_3)pin3=g->Mode;
}
static void ActualMSP(UART_HandleTypeDef *huart)
{
  (void)huart;
  GPIO_InitTypeDef GPIO_InitStruct={0};
'''+branch+r'''
}
int main(void)
{
  UART_HandleTypeDef h={USART2,{UART_MODE_TX_RX}};ActualMSP(&h);
#if defined(H863_APP)
  assert(h.Init.Mode==UART_MODE_RX&&pin2==GPIO_MODE_ANALOG&&pin3==GPIO_MODE_AF_PP);
#else
  assert(h.Init.Mode==UART_MODE_TX_RX&&pin2==GPIO_MODE_AF_PP&&pin3==GPIO_MODE_AF_PP);
#endif
  return 0;
}
'''
source=out/'actual_msp.c';source.write_text(code)
for kind in ['APP','HWTEST']:
    exe=out/('msp_'+kind)
    subprocess.run(['cc','-std=c11','-Wall','-Wextra','-Werror','-DH863_'+kind+'=1',str(source),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
print('PASS real USART2 MSP: APP RX-only/PA2 Hi-Z before HAL UART_SetConfig/UE; HWTEST unchanged; capture enabled before APP startup')
