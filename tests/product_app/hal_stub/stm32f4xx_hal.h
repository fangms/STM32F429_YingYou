#ifndef HWTEST_IO_HAL_STUB_H
#define HWTEST_IO_HAL_STUB_H
#include <stdint.h>
typedef enum { HAL_OK, HAL_ERROR, HAL_BUSY, HAL_TIMEOUT } HAL_StatusTypeDef;
typedef enum { GPIO_PIN_RESET, GPIO_PIN_SET } GPIO_PinState;
typedef struct { uint32_t ODR, IDR; } GPIO_TypeDef;
extern GPIO_TypeDef test_gpio[9];
#define GPIOA (&test_gpio[0])
#define GPIOB (&test_gpio[1])
#define GPIOC (&test_gpio[2])
#define GPIOD (&test_gpio[3])
#define GPIOE (&test_gpio[4])
#define GPIOF (&test_gpio[5])
#define GPIOG (&test_gpio[6])
#define GPIOH (&test_gpio[7])
#define GPIOI (&test_gpio[8])
#define GPIO_PIN_0 1u
#define GPIO_PIN_1 2u
#define GPIO_PIN_2 4u
#define GPIO_PIN_3 8u
#define GPIO_PIN_4 16u
#define GPIO_PIN_5 32u
#define GPIO_PIN_6 64u
#define GPIO_PIN_7 128u
#define GPIO_PIN_8 256u
#define GPIO_PIN_9 512u
#define GPIO_PIN_10 1024u
#define GPIO_PIN_11 2048u
#define GPIO_PIN_12 4096u
#define GPIO_PIN_13 8192u
#define GPIO_PIN_14 16384u
#define GPIO_PIN_15 32768u
#define GPIO_MODE_IT_RISING 1u
#define GPIO_NOPULL 0u
typedef struct { uint32_t Pin, Mode, Pull; } GPIO_InitTypeDef;
typedef struct { volatile uint32_t SR, DR, CR1, CR3; } USART_TypeDef;
typedef struct { USART_TypeDef *Instance; struct { uint32_t BaudRate, WordLength, Parity; } Init; } UART_HandleTypeDef;
typedef struct { struct { uint32_t ScanConvMode, ContinuousConvMode, NbrOfConversion; } Init; } ADC_HandleTypeDef;
typedef struct { uint32_t Channel, Rank, SamplingTime; } ADC_ChannelConfTypeDef;
typedef struct { unsigned unused; } SPI_HandleTypeDef;
typedef struct { volatile uint32_t PR; } EXTI_TypeDef;
typedef struct { uint32_t CSR, CFGR, DCKCFGR; } RCC_TypeDef;
extern EXTI_TypeDef test_exti;
extern RCC_TypeDef test_rcc;
#define EXTI (&test_exti)
#define RCC (&test_rcc)
#define __HAL_RCC_CLEAR_RESET_FLAGS() (RCC->CSR=0u)
#define SET_BIT(r,b) ((r)|=(b))
#define CLEAR_BIT(r,b) ((r)&=~(b))
#define __DMB() __asm__ volatile("" ::: "memory")
#define USART_SR_PE 1u
#define USART_SR_FE 2u
#define USART_SR_NE 4u
#define USART_SR_ORE 8u
#define USART_SR_RXNE 32u
#define USART_CR1_RXNEIE 32u
#define USART_CR1_PEIE 256u
#define USART_CR3_EIE 1u
#define UART_PARITY_NONE 0u
#define UART_PARITY_ODD 3u
#define UART_PARITY_EVEN 2u
#define UART_WORDLENGTH_8B 8u
#define UART_WORDLENGTH_9B 9u
#define DISABLE 0u
#define ADC_CHANNEL_0 0u
#define ADC_CHANNEL_1 1u
#define ADC_SAMPLETIME_144CYCLES 144u
typedef enum { UART5_IRQn, UART7_IRQn, USART1_IRQn, USART2_IRQn, USART3_IRQn, EXTI1_IRQn, TIM7_IRQn } IRQn_Type;
uint32_t HAL_GetTick(void);
void HAL_GPIO_WritePin(GPIO_TypeDef *,uint16_t,GPIO_PinState);
GPIO_PinState HAL_GPIO_ReadPin(GPIO_TypeDef *,uint16_t);
void HAL_GPIO_Init(GPIO_TypeDef *,GPIO_InitTypeDef *);
void HAL_NVIC_ClearPendingIRQ(IRQn_Type);
void HAL_NVIC_SetPriority(IRQn_Type,uint32_t,uint32_t);
void HAL_NVIC_EnableIRQ(IRQn_Type);
HAL_StatusTypeDef HAL_UART_Init(UART_HandleTypeDef *);
HAL_StatusTypeDef HAL_UART_Transmit(UART_HandleTypeDef *,uint8_t *,uint16_t,uint32_t);
HAL_StatusTypeDef HAL_ADC_Init(ADC_HandleTypeDef *);
HAL_StatusTypeDef HAL_ADC_ConfigChannel(ADC_HandleTypeDef *,ADC_ChannelConfTypeDef *);
HAL_StatusTypeDef HAL_ADC_Start(ADC_HandleTypeDef *);
HAL_StatusTypeDef HAL_ADC_PollForConversion(ADC_HandleTypeDef *,uint32_t);
uint32_t HAL_ADC_GetValue(ADC_HandleTypeDef *);
HAL_StatusTypeDef HAL_ADC_Stop(ADC_HandleTypeDef *);
HAL_StatusTypeDef HAL_SPI_Transmit(SPI_HandleTypeDef *,uint8_t *,uint16_t,uint32_t);
HAL_StatusTypeDef HAL_SPI_Receive(SPI_HandleTypeDef *,uint8_t *,uint16_t,uint32_t);

typedef struct {uint32_t CR1,PSC,ARR,EGR,SR,DIER,CNT;} TIM_TypeDef;
typedef struct {uint32_t KR,PR,RLR,SR;} IWDG_TypeDef;
extern TIM_TypeDef test_tim7;
extern IWDG_TypeDef test_iwdg;
#define TIM7 (&test_tim7)
#define IWDG (&test_iwdg)
#define RCC_CFGR_PPRE1_Pos 10u
#define RCC_CFGR_PPRE1 (7u<<10u)
#define RCC_DCKCFGR_TIMPRE (1u<<24u)
#define TIM_CR1_CEN 1u
#define TIM_CR1_URS 4u
#define TIM_EGR_UG 1u
#define TIM_DIER_UIE 1u
#define TIM_SR_UIF 1u
#define ADC_CHANNEL_6 6u
#define __HAL_RCC_TIM7_CLK_ENABLE() ((void)0)
#define __HAL_RCC_TIM7_FORCE_RESET() ((void)0)
#define __HAL_RCC_TIM7_RELEASE_RESET() ((void)0)
static inline uint32_t __get_PRIMASK(void){return 0u;}
static inline void __disable_irq(void){}
static inline void __set_PRIMASK(uint32_t p){(void)p;}
void HAL_GPIO_TogglePin(GPIO_TypeDef *,uint16_t);
uint32_t HAL_RCC_GetPCLK1Freq(void);
uint32_t HAL_RCC_GetHCLKFreq(void);

#endif
