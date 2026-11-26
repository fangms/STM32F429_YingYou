#include "loader.h"
#include "stm32f429xx.h"

static bool Flag(uint32_t bit,bool set)
{
  for(unsigned i=0;i<64000u;++i){
    if((SPI2->SR&(SPI_SR_OVR|SPI_SR_MODF))!=0u)return false;
    if(((SPI2->SR&bit)!=0u)==set)return true;
  }
  return false;
}
static bool Byte(uint8_t tx,uint8_t *rx)
{
  if(!Flag(SPI_SR_TXE,true))return false;
  *(__IO uint8_t *)&SPI2->DR=tx;
  if(!Flag(SPI_SR_RXNE,true))return false;
  *rx=*(__IO uint8_t *)&SPI2->DR;
  return Flag(SPI_SR_BSY,false);
}
static void Select(void *context,bool active)
{(void)context;GPIOB->BSRR=active?(1u<<28u):(1u<<12u);__DSB();}
static bool Transmit(void *context,const uint8_t *data,size_t size)
{
  (void)context;uint8_t ignored;
  for(size_t i=0;i<size;++i){if(!Byte(data[i],&ignored))return false;LoaderHW_Poll();}
  return true;
}
static bool Receive(void *context,uint8_t *data,size_t size)
{
  (void)context;
  for(size_t i=0;i<size;++i){if(!Byte(0xFFu,&data[i]))return false;LoaderHW_Poll();}
  return true;
}
uint32_t LoaderHW_Clock(void){return DWT->CYCCNT;}
bool LoaderHW_Expired(uint32_t start,uint32_t ms)
{return (uint32_t)(DWT->CYCCNT-start)>=ms*16000u;}
void LoaderHW_Poll(void){IWDG->KR=0xAAAAu;}
bool LoaderHW_BufferValid(const void *buffer,uint32_t bytes)
{
  uintptr_t address=(uintptr_t)buffer;
  return address>=0x20000000u&&address<0x20030000u&&bytes<=0x20030000u-address;
}
static void OutputLow(GPIO_TypeDef *port,unsigned pin)
{
  port->BSRR=1u<<(pin+16u);
  port->OTYPER&=~(1u<<pin);port->PUPDR&=~(3u<<(pin*2u));
  port->MODER=(port->MODER&~(3u<<(pin*2u)))|(1u<<(pin*2u));
}
bool LoaderHW_Init(NorBus *bus)
{
  __disable_irq();SysTick->CTRL=0u;
  RCC->AHB1ENR|=RCC_AHB1ENR_GPIOBEN|RCC_AHB1ENR_GPIOCEN|RCC_AHB1ENR_DMA1EN|RCC_AHB1ENR_DMA2EN;
  (void)RCC->AHB1ENR;__DSB();
  OutputLow(GPIOC,8u);OutputLow(GPIOC,6u); /* Pump/valve stay OFF. */
  DBGMCU->APB1FZ|=DBGMCU_APB1_FZ_DBG_IWDG_STOP|DBGMCU_APB1_FZ_DBG_WWDG_STOP;
  IWDG->KR=0xAAAAu;
  /* A halted APP can still have DMA writing SRAM. Stop it before loader use. */
  DMA_Stream_TypeDef *streams[]={DMA1_Stream0,DMA1_Stream1,DMA1_Stream2,DMA1_Stream3,
    DMA1_Stream4,DMA1_Stream5,DMA1_Stream6,DMA1_Stream7,DMA2_Stream0,DMA2_Stream1,
    DMA2_Stream2,DMA2_Stream3,DMA2_Stream4,DMA2_Stream5,DMA2_Stream6,DMA2_Stream7};
  for(unsigned i=0;i<16u;++i){
    streams[i]->CR&=~DMA_SxCR_EN;
    unsigned p=0;while((streams[i]->CR&DMA_SxCR_EN)!=0u){if(++p==64000u)return false;}
  }
  if((RCC->APB2ENR&RCC_APB2ENR_LTDCEN)!=0u)LTDC->GCR&=~LTDC_GCR_LTDCEN;
  RCC->CR|=RCC_CR_HSION;
  unsigned polls=0;while((RCC->CR&RCC_CR_HSIRDY)==0u){if(++polls==64000u)return false;}
  RCC->CFGR&=~RCC_CFGR_SW;
  polls=0;while((RCC->CFGR&RCC_CFGR_SWS)!=0u){if(++polls==64000u)return false;}
  RCC->CFGR&=~(RCC_CFGR_HPRE|RCC_CFGR_PPRE1|RCC_CFGR_PPRE2);
  /* HCLK/PCLK1=HSI 16MHz, no HSE/PLL/SDRAM dependence. */
  CoreDebug->DEMCR|=CoreDebug_DEMCR_TRCENA_Msk;
  DWT->CYCCNT=0u;DWT->CTRL|=DWT_CTRL_CYCCNTENA_Msk;__DSB();__ISB();
  polls=0;while(DWT->CYCCNT<16u){if(++polls==64000u)return false;}
  GPIOB->BSRR=1u<<12u;
  GPIOB->OTYPER&=~(15u<<12u);GPIOB->PUPDR&=~(255u<<24u);
  GPIOB->OSPEEDR=(GPIOB->OSPEEDR&~(255u<<24u))|(0xAAu<<24u);
  GPIOB->AFR[1]=(GPIOB->AFR[1]&0x0000FFFFu)|0x55500000u;
  GPIOB->MODER=(GPIOB->MODER&~(255u<<24u))|(0xA9u<<24u);
  RCC->APB1ENR|=RCC_APB1ENR_SPI2EN;(void)RCC->APB1ENR;
  RCC->APB1RSTR|=RCC_APB1RSTR_SPI2RST;RCC->APB1RSTR&=~RCC_APB1RSTR_SPI2RST;
  SPI2->CR2=0u;
  SPI2->CR1=SPI_CR1_MSTR|SPI_CR1_SSM|SPI_CR1_SSI|(3u<<SPI_CR1_BR_Pos); /* /16=1MHz, mode0, 8-bit, MSB. */
  SPI2->CR1|=SPI_CR1_SPE;
  *bus=(NorBus){NULL,Select,Transmit,Receive};return true;
}
