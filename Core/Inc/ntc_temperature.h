#ifndef NTC_TEMPERATURE_H
#define NTC_TEMPERATURE_H
#include <stdint.h>

typedef enum {
  NTC_RESULT_OK = 0,
  NTC_RESULT_SHORT = 1,
  NTC_RESULT_OPEN = 2,
  NTC_RESULT_RANGE = 3
} NTC_Result;

/* 12位ADC原表有效范围1168～4085，对应120～-40℃。
 * 按实际间隔插值，取最近0.1℃后加补偿（正好一半时远离零舍入）。
 * 先检查原始读数，再补偿；表外不外推/钳位，失败输出清零。
 * 返回成功才可显示或用于控制；零输出本身不表示有效0℃。 */
NTC_Result NTC_Convert(uint16_t raw, int16_t compensation10, int32_t *temperature10);
#endif
