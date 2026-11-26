#include "ntc_temperature.h"
#include <stddef.h>

/* 来源：用户NTC B3950温度参数表.xlsx，Sheet1!A3:D30，2026-11-20。
 * SHA256: 3bb8645d7ab3244b366d875403e0b7e4afa5acc979fb9724001e7c60e90bc88e
 * 保留原表全部28个ADC/温度点，不从阻值重新计算ADC。
 * 温度单位0.1℃；ADC严格递减，温度间隔不等（含23.5℃）。 */
typedef struct { uint16_t adc; int16_t temperature10; } NTC_Point;
static const NTC_Point points[] = {
  {4085u, -400}, {4074u, -300}, {4056u, -200}, {4025u, -100},
  {3974u,    0}, {3940u,   50}, {3898u,  100}, {3847u,  150},
  {3787u,  200}, {3738u,  235}, {3716u,  250}, {3634u,  300},
  {3540u,  350}, {3434u,  400}, {3317u,  450}, {3189u,  500},
  {3050u,  550}, {2904u,  600}, {2750u,  650}, {2592u,  700},
  {2432u,  750}, {2271u,  800}, {2112u,  850}, {1957u,  900},
  {1807u,  950}, {1663u, 1000}, {1399u, 1100}, {1168u, 1200}
};

NTC_Result NTC_Convert(uint16_t raw, int16_t compensation10, int32_t *temperature10)
{
  if (temperature10 == NULL) return NTC_RESULT_RANGE;
  *temperature10 = 0;
  if (raw > 4095u) return NTC_RESULT_RANGE;
  if (raw <= 4u) return NTC_RESULT_SHORT;
  if (raw >= 4091u) return NTC_RESULT_OPEN;
  size_t cold = 0u, hot = sizeof points / sizeof points[0] - 1u;
  if (raw > points[cold].adc || raw < points[hot].adc) return NTC_RESULT_RANGE;
  while (hot - cold > 1u) {
    size_t middle = cold + (hot - cold) / 2u;
    if (raw > points[middle].adc) hot = middle;
    else cold = middle;
  }
  int32_t span = (int32_t)points[cold].adc - points[hot].adc;
  int32_t delta = (int32_t)points[hot].temperature10 - points[cold].temperature10;
  int32_t numerator = (int32_t)points[cold].temperature10 * span +
                      ((int32_t)points[cold].adc - raw) * delta;
  int32_t value = numerator >= 0 ? (numerator + span / 2) / span :
                                 -((-numerator + span / 2) / span);
  *temperature10 = value + compensation10;
  return NTC_RESULT_OK;
}
