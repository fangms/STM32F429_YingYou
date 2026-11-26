#ifndef NTC_CALIBRATION_H
#define NTC_CALIBRATION_H

/* 固定温度补偿，单位0.1℃：+12提高1.2℃，-12降低1.2℃。
 * 校正温度 = 原表查表插值温度 + 补偿量。
 * JP1/PA0为出水温度，JP2/PA1为环境温度；两路独立标定。
 * 目前无实测标定数据，均设0。APP显示/停泵和HWTEST使用同一配置。
 * 本参数不进入用户设置或Flash，修改后须重新选择对应固件类型编译。 */
#ifndef NTC_WATER_COMPENSATION10
#define NTC_WATER_COMPENSATION10 0
#endif
#ifndef NTC_AMBIENT_COMPENSATION10
#define NTC_AMBIENT_COMPENSATION10 0
#endif

#if NTC_WATER_COMPENSATION10 < -32768 || NTC_WATER_COMPENSATION10 > 32767 || \
    NTC_AMBIENT_COMPENSATION10 < -32768 || NTC_AMBIENT_COMPENSATION10 > 32767
#error "NTC compensation must fit signed int16 in 0.1 C units"
#endif
#endif
