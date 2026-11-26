#include "hwtest_io.h"
#include "ntc_calibration.h"
#include "main.h"
#include "debug_log.h"
#include "firmware_version.h"
#include <string.h>

extern ADC_HandleTypeDef hadc1;
extern SPI_HandleTypeDef hspi2;
extern UART_HandleTypeDef huart5, huart7, huart1, huart2, huart3;

#define RX_CAPACITY 1024u
#define LORA_ROUNDS 20u
#define LORA_RESPONSE_MS 500u
#define LORA_SETTLE_MS 200u

typedef struct {
  volatile uint16_t head, tail;
  uint8_t data[RX_CAPACITY];
  volatile uint32_t bytes, errors, drops;
} ReceiveQueue;
static ReceiveQueue queues[5];
static UART_HandleTypeDef *const uarts[] = {&huart5, &huart7, &huart1, &huart2, &huart3};
static HWTestIO data;
static HWFlash flash;
static FlashPhase flash_logged_phase;
static FlashResult flash_logged_result;
static FlashRetention flash_logged_retention;
static uint32_t flash_log_tick;
static volatile uint32_t flow_count;
static uint32_t sample_tick, frequency_tick, frequency_count, flow_deadline;
static bool initialized, radar_level, adc_ready;
static bool query_pending;
static uint32_t query_tick;
static struct {
  unsigned phase, used;
  uint8_t frame[10];
  uint32_t deadline, saved_baud, saved_word, saved_parity;
  uint32_t rx_errors, rx_drops;
} lora;

static bool Due(uint32_t now, uint32_t deadline) { return (int32_t)(now - deadline) >= 0; }

static void ReceiveIRQ(unsigned index)
{
  USART_TypeDef *uart = uarts[index]->Instance;
  uint32_t status = uart->SR;
  if ((status & (USART_SR_RXNE | USART_SR_ORE | USART_SR_NE | USART_SR_FE | USART_SR_PE)) == 0u) return;
  uint8_t byte = (uint8_t)uart->DR; /* SR then DR clears RXNE and error conditions. */
  ReceiveQueue *q = &queues[index];
  if ((status & (USART_SR_ORE | USART_SR_NE | USART_SR_FE | USART_SR_PE)) != 0u) {
    ++q->errors;
    return;
  }
  if ((status & USART_SR_RXNE) == 0u) return;
  ++q->bytes;
  uint16_t next = (uint16_t)((q->head + 1u) % RX_CAPACITY);
  if (next == q->tail) { ++q->drops; return; }
  q->data[q->head] = byte;
  __DMB();
  q->head = next;
}

void UART5_IRQHandler(void) { ReceiveIRQ(0u); }
void UART7_IRQHandler(void) { ReceiveIRQ(1u); }
void HWTestIO_USART1_IRQHandler(void) { ReceiveIRQ(2u); }
void USART2_IRQHandler(void) { ReceiveIRQ(3u); }
void USART3_IRQHandler(void) { ReceiveIRQ(4u); }
void EXTI1_IRQHandler(void)
{
  if ((EXTI->PR & FLOW_IN_Pin) != 0u) {
    EXTI->PR = FLOW_IN_Pin;
    ++flow_count;
  }
}

static void EnableReceive(unsigned index)
{
  volatile uint32_t discard = uarts[index]->Instance->SR;
  discard = uarts[index]->Instance->DR;
  (void)discard;
  SET_BIT(uarts[index]->Instance->CR1, USART_CR1_RXNEIE | USART_CR1_PEIE);
  SET_BIT(uarts[index]->Instance->CR3, USART_CR3_EIE);
}

static bool Pop(unsigned index, uint8_t *byte)
{
  ReceiveQueue *q = &queues[index];
  if (q->tail == q->head) return false;
  *byte = q->data[q->tail];
  __DMB();
  q->tail = (uint16_t)((q->tail + 1u) % RX_CAPACITY);
  return true;
}

static bool LoRaUART(uint32_t baud, uint32_t word, uint32_t parity)
{
  CLEAR_BIT(huart7.Instance->CR1, USART_CR1_RXNEIE | USART_CR1_PEIE);
  CLEAR_BIT(huart7.Instance->CR3, USART_CR3_EIE);
  huart7.Init.BaudRate = baud;
  huart7.Init.WordLength = word;
  huart7.Init.Parity = parity;
  HAL_StatusTypeDef status = HAL_UART_Init(&huart7);
  queues[1].tail = queues[1].head;
  EnableReceive(1u);
  return status == HAL_OK;
}

static void LoRaFinish(HWTestResult result)
{
  data.lora.errors += queues[1].errors - lora.rx_errors + queues[1].drops - lora.rx_drops;
  if (result == HWTEST_PASS && data.lora.errors != 0u) result = HWTEST_FAIL;
  uint32_t baud = lora.saved_baud, word = lora.saved_word, parity = lora.saved_parity;
  if (data.lora.config_valid) {
    static const uint32_t baudrates[] = {1200u,2400u,4800u,9600u,19200u,38400u,57600u,115200u};
    uint8_t format = (uint8_t)((data.lora.config[3] >> 3u) & 3u);
    baud = baudrates[data.lora.config[3] >> 5u];
    parity = format == 1u ? UART_PARITY_ODD : format == 2u ? UART_PARITY_EVEN : UART_PARITY_NONE;
    word = parity == UART_PARITY_NONE ? UART_WORDLENGTH_8B : UART_WORDLENGTH_9B;
  }
  HAL_GPIO_WritePin(LoRa_M0_GPIO_Port, LoRa_M0_Pin | LoRa_M1_Pin, GPIO_PIN_RESET);
  if (!LoRaUART(baud, word, parity)) { ++data.lora.errors; result = HWTEST_FAIL; }
  data.lora.state = result;
  lora.phase = 0u;
  (void)DebugLog_Printf("[HWTEST][U5] result=%s ok=%lu/%lu timeout=%lu errors=%lu mode-request=00 uart=%lu; RF=WAIT-PEER AUX=NOT-CONNECTED\r\n",
    HWTest_ResultName(result), (unsigned long)data.lora.ok, (unsigned long)data.lora.attempts,
    (unsigned long)data.lora.timeouts, (unsigned long)data.lora.errors, (unsigned long)baud);
}

void HWTestIO_StartLoRa(void)
{
  if (!initialized || lora.phase != 0u) return;
  data.lora = (HWTestLoRa){.state=HWTEST_RUNNING};
  lora.saved_baud = huart7.Init.BaudRate;
  lora.saved_word = huart7.Init.WordLength;
  lora.saved_parity = huart7.Init.Parity;
  lora.rx_errors = queues[1].errors;
  lora.rx_drops = queues[1].drops;
  HAL_GPIO_WritePin(LoRa_M1_GPIO_Port, LoRa_M1_Pin, GPIO_PIN_SET);
  HAL_GPIO_WritePin(LoRa_M0_GPIO_Port, LoRa_M0_Pin, GPIO_PIN_RESET);
  if (!LoRaUART(9600u, UART_WORDLENGTH_8B, UART_PARITY_NONE)) {
    ++data.lora.errors;
    LoRaFinish(HWTEST_FAIL);
    return;
  }
  lora.phase = 1u;
  lora.deadline = HAL_GetTick() + LORA_SETTLE_MS;
  (void)DebugLog_Write("[HWTEST][U5] begin 20 read-only rounds; M1/M0=1/0 CFG=9600 8N1; C1 00 07 and C1 80 07; POWER/SET stops\r\n");
}

static bool LoRaRead(uint8_t address, unsigned next_phase, uint32_t tick)
{
  uint8_t request[] = {0xC1u,address,7u};
  queues[1].tail = queues[1].head;
  lora.used = 0u;
  if (HAL_UART_Transmit(&huart7, request, sizeof request, 10u) != HAL_OK) {
    ++data.lora.errors;
    return false;
  }
  lora.phase = next_phase;
  lora.deadline = tick + LORA_RESPONSE_MS;
  return true;
}

static void LoRaNext(uint32_t tick)
{
  lora.phase = data.lora.attempts >= LORA_ROUNDS ? 4u : 1u;
  lora.deadline = tick + (lora.phase == 4u ? LORA_SETTLE_MS : 50u);
}

static void LoRaByte(uint8_t byte, uint32_t tick)
{
  if (lora.phase != 2u && lora.phase != 3u) return;
  if (lora.used == 0u && byte != 0xC1u) return;
  lora.frame[lora.used++] = byte;
  if (lora.used != sizeof lora.frame) return;
  uint8_t decoded[7];
  unsigned phase = lora.phase;
  if (!HWTest_LoRaFrame(lora.frame, sizeof lora.frame, phase == 2u ? 0u : 0x80u, decoded)) {
    ++data.lora.errors;
    LoRaNext(tick);
    return;
  }
  if (phase == 2u) {
    if (data.lora.config_valid && memcmp(data.lora.config,decoded,7u) != 0) {
      ++data.lora.errors;
      LoRaNext(tick);
      return;
    }
    memcpy(data.lora.config,decoded,7u);
    data.lora.config_valid = true;
    if (!LoRaRead(0x80u,3u,tick)) LoRaNext(tick);
  } else {
    if (data.lora.product_valid && memcmp(data.lora.product,decoded,7u) != 0) ++data.lora.errors;
    else {
      memcpy(data.lora.product,decoded,7u);
      data.lora.product_valid = true;
      ++data.lora.ok;
    }
    LoRaNext(tick);
  }
}

static void UpdateLoRa(uint32_t tick)
{
  if (lora.phase == 0u || !Due(tick,lora.deadline)) return;
  if (lora.phase == 1u) {
    ++data.lora.attempts;
    if (!LoRaRead(0u,2u,tick)) LoRaNext(tick);
  } else if (lora.phase == 2u || lora.phase == 3u) {
    ++data.lora.timeouts;
    LoRaNext(tick);
  } else {
    if (data.lora.config_valid) {
      const uint8_t *c = data.lora.config;
      (void)DebugLog_Printf("[HWTEST][U5] CFG=%02X %02X %02X %02X %02X %02X %02X PID=%02X %02X %02X %02X %02X %02X %02X\r\n",
        c[0],c[1],c[2],c[3],c[4],c[5],c[6],data.lora.product[0],data.lora.product[1],
        data.lora.product[2],data.lora.product[3],data.lora.product[4],data.lora.product[5],data.lora.product[6]);
    }
    LoRaFinish(data.lora.ok == LORA_ROUNDS && data.lora.errors == 0u && data.lora.timeouts == 0u ? HWTEST_PASS : HWTEST_FAIL);
  }
}

static void FlowOff(void)
{
  HAL_GPIO_WritePin(FLOW_EN_GPIO_Port, FLOW_EN_Pin, GPIO_PIN_SET);
  data.flow_power = false;
  data.flow_remaining_ms = 0u;
}

void HWTestIO_Stop(void)
{
  if (!initialized) return;
  FlowOff();
  HWFlash_Stop(&flash);
  HAL_GPIO_WritePin(Water_pump_E_GPIO_Port,Water_pump_E_Pin,GPIO_PIN_RESET);
  HAL_GPIO_WritePin(Valve_EN_GPIO_Port,Valve_EN_Pin,GPIO_PIN_RESET);
  if (lora.phase != 0u) LoRaFinish(HWTEST_STOPPED);
}

void HWTestIO_ToggleFlow(uint32_t tick)
{
  if (!initialized) return;
  if (data.flow_power) FlowOff();
  else {
    HAL_GPIO_WritePin(FLOW_EN_GPIO_Port,FLOW_EN_Pin,GPIO_PIN_RESET);
    data.flow_power = true;
    flow_deadline = tick + 30000u;
    data.flow_remaining_ms = 30000u;
  }
  (void)DebugLog_Printf("[HWTEST][FLOW] power-command=%s timeout=30s; pulses are EXTI rising edges, not calibrated volume\r\n", data.flow_power ? "ON" : "OFF");
}

static void FlashSelect(void *context, bool active)
{
  (void)context;
  HAL_GPIO_WritePin(SPI2_CS_GPIO_Port,SPI2_CS_Pin,active ? GPIO_PIN_RESET : GPIO_PIN_SET);
}
static bool FlashTransmit(void *context, const uint8_t *bytes, size_t size)
{
  (void)context;
  return size<=256u && HAL_SPI_Transmit(&hspi2,(uint8_t *)bytes,(uint16_t)size,10u)==HAL_OK;
}
static bool FlashReceive(void *context, uint8_t *bytes, size_t size)
{
  (void)context;
  return size<=256u && HAL_SPI_Receive(&hspi2,bytes,(uint16_t)size,10u)==HAL_OK;
}
void HWTestIO_StartFlash(void)
{
  if (!initialized) return;
  bool started=HWFlash_Start(&flash,HAL_GetTick());
  data.flash=flash.info;
  (void)DebugLog_Printf("[HWTEST][FLASH] START=%u range=E00000..FFFFFF; patterns=8KiB package=1MiB; pump/valve=LOCKED\r\n",started);
}
static void UpdateFlash(uint32_t tick)
{
  HWFlash_Update(&flash,tick);
  data.flash=flash.info;
  const HWFlashInfo *f=&data.flash;
  if (f->phase!=flash_logged_phase || f->result!=flash_logged_result || f->retention!=flash_logged_retention ||
      ((f->result==FLASH_RUNNING || f->retention==RET_CHECKING) && (uint32_t)(tick-flash_log_tick)>=2000u)) {
    flash_logged_phase=f->phase; flash_logged_result=f->result; flash_logged_retention=f->retention; flash_log_tick=tick;
    (void)DebugLog_Printf("[HWTEST][FLASH] phase=%s result=%s boot=%s progress=%lu/%lu elapsed=%lums JEDEC=%02X%02X%02X SR=%02X/%02X CRC=%08lX\r\n",
      HWFlash_PhaseName(f->phase),HWFlash_ResultName(f->result),HWFlash_RetentionName(f->retention),
      (unsigned long)f->done,(unsigned long)f->total,(unsigned long)f->elapsed_ms,f->id[0],f->id[1],f->id[2],f->sr1,f->sr2,(unsigned long)f->crc);
    if (f->result==FLASH_FAIL) (void)DebugLog_Printf("[HWTEST][FLASH][FAIL] reason=%s bus=%s address=%06lX mismatch=%u expected=%02X actual=%02X; no automatic retry/write\r\n",
      f->error,SpiNor_ResultName(f->transport),(unsigned long)f->bad_address,f->mismatch,f->expected,f->actual);
  }
}

static bool ReadADC(unsigned channel, uint16_t *raw)
{
  ADC_ChannelConfTypeDef config = {.Channel=channel,.Rank=1u,.SamplingTime=ADC_SAMPLETIME_144CYCLES};
  if (HAL_ADC_ConfigChannel(&hadc1,&config) != HAL_OK) return false;
  HAL_StatusTypeDef status = HAL_ADC_Start(&hadc1);
  if (status == HAL_OK) status = HAL_ADC_PollForConversion(&hadc1,2u);
  if (status == HAL_OK) *raw = (uint16_t)HAL_ADC_GetValue(&hadc1);
  (void)HAL_ADC_Stop(&hadc1);
  return status == HAL_OK;
}

void HWTestIO_Init(void)
{
  static const IRQn_Type irq[] = {UART5_IRQn,UART7_IRQn,USART1_IRQn,USART2_IRQn,USART3_IRQn};
  memset(&data,0,sizeof data);
  memset(queues,0,sizeof queues);
  memset(&lora,0,sizeof lora);
  data.reset_flags = RCC->CSR;
  __HAL_RCC_CLEAR_RESET_FLAGS();
  for (unsigned i=0u;i<2u;++i) data.ntc[i].condition=4u;
  hadc1.Init.ScanConvMode = DISABLE;
  hadc1.Init.ContinuousConvMode = DISABLE;
  hadc1.Init.NbrOfConversion = 1u;
  adc_ready = HAL_ADC_Init(&hadc1) == HAL_OK;
  FlowOff();
  HAL_GPIO_WritePin(Water_pump_E_GPIO_Port,Water_pump_E_Pin,GPIO_PIN_RESET);
  HAL_GPIO_WritePin(Valve_EN_GPIO_Port,Valve_EN_Pin,GPIO_PIN_RESET);
  flow_count = 0u;
  GPIO_InitTypeDef input = {.Pin=FLOW_IN_Pin,.Mode=GPIO_MODE_IT_RISING,.Pull=GPIO_NOPULL};
  HAL_GPIO_Init(FLOW_IN_GPIO_Port,&input);
  EXTI->PR = FLOW_IN_Pin;
  HAL_NVIC_ClearPendingIRQ(EXTI1_IRQn);
  HAL_NVIC_SetPriority(EXTI1_IRQn,7u,0u);
  HAL_NVIC_EnableIRQ(EXTI1_IRQn);
  for (unsigned i=0u;i<5u;++i) {
    EnableReceive(i);
    HAL_NVIC_SetPriority(irq[i],7u,0u);
    HAL_NVIC_EnableIRQ(irq[i]);
  }
  radar_level = HAL_GPIO_ReadPin(Radar_OUT_GPIO_Port,Radar_OUT_Pin) == GPIO_PIN_SET;
  sample_tick = frequency_tick = HAL_GetTick();
  query_tick = sample_tick - 250u;
  query_pending = false;
  frequency_count = 0u;
  HWFlash_Init(&flash,(NorBus){NULL,FlashSelect,FlashTransmit,FlashReceive},sample_tick);
  data.flash=flash.info;
  flash_logged_phase=FP_IDLE; flash_logged_result=FLASH_NOT_RUN; flash_logged_retention=RET_CHECKING; flash_log_tick=sample_tick;
  initialized = true;
  (void)DebugLog_Printf("[HWTEST][IO] NTC=%s reset-CSR=%08lX FLOW=EXTI1/RISING power=OFF; UART5 '?' query; PRESSURE=CHECK-RANGE PUMP/VALVE=LOCKED; RTC/IWDG=NOT-IMPLEMENTED\r\n",
    adc_ready ? "SEQUENTIAL" : "ADC-INIT-FAIL",(unsigned long)data.reset_flags);
  (void)DebugLog_Printf("[HWTEST][NTC] TABLE=B3950-28 range=-40..120C compensation10 water=%d ambient=%d\r\n",
    NTC_WATER_COMPENSATION10,NTC_AMBIENT_COMPENSATION10);
}

void HWTestIO_Update(uint32_t tick)
{
  if (!initialized) return;
  for (unsigned i=0u;i<5u;++i) {
    uint8_t byte;
    for (unsigned count=0u;count<RX_CAPACITY && Pop(i,&byte);++count) {
      /* Keep only this service batch for the screen, never a receive history.
         The IRQ queue is transport between interrupt and main, not a UI log. */
      HWTestRxData *rx=&data.rx[i];
      if(count==0u) { rx->size=0u; rx->omitted=0u; rx->updated_tick=tick; }
      if(rx->size<HWTEST_RX_DISPLAY) rx->bytes[rx->size++]=byte;
      else ++rx->omitted;
      if (i == 1u) LoRaByte(byte,tick);
      if (i == 0u && byte == '?') query_pending = true;
    }
    data.uart_rx[i] = queues[i].bytes;
    data.uart_errors[i] = queues[i].errors;
    data.uart_drops[i] = queues[i].drops;
  }
  /* Coalesce pasted/flooded queries so UART logging cannot starve key scans. */
  if (query_pending && (uint32_t)(tick-query_tick) >= 250u) {
    query_pending = false;
    query_tick = tick;
    (void)DebugLog_Write("[HWTEST][QUERY] H863 " H863_FIRMWARE_VERSION " HWTEST ONLY; Chinese 1+4 manual pages; no product control\r\n");
  }
  UpdateLoRa(tick);
  UpdateFlash(tick);
  data.flow_pulses = flow_count;
  if ((uint32_t)(tick-frequency_tick) >= 1000u) {
    uint64_t frequency = (uint64_t)(data.flow_pulses-frequency_count)*1000000u/(uint32_t)(tick-frequency_tick);
    data.flow_millihz = frequency > UINT32_MAX ? UINT32_MAX : (uint32_t)frequency;
    frequency_count = data.flow_pulses;
    frequency_tick = tick;
  }
  if (data.flow_power) {
    if (Due(tick,flow_deadline)) FlowOff();
    else data.flow_remaining_ms = flow_deadline-tick;
  }
  bool radar = HAL_GPIO_ReadPin(Radar_OUT_GPIO_Port,Radar_OUT_Pin) == GPIO_PIN_SET;
  if (radar != radar_level) { ++data.radar_events; radar_level=radar; }
  if ((uint32_t)(tick-sample_tick) >= 250u) {
    sample_tick = tick;
    for (unsigned i=0u;i<2u;++i) {
      data.ntc[i].raw = 0u;
      data.ntc[i].temperature10 = 0;
      data.ntc[i].valid = adc_ready && ReadADC(i == 0u ? ADC_CHANNEL_0 : ADC_CHANNEL_1,&data.ntc[i].raw);
      data.ntc[i].condition = data.ntc[i].valid ? HWTest_NTCConvert(data.ntc[i].raw,i==0u?NTC_WATER_COMPENSATION10:NTC_AMBIENT_COMPENSATION10,&data.ntc[i].temperature10) : 4u;
    }
  }
}

const HWTestIO *HWTestIO_Get(void) { return &data; }
