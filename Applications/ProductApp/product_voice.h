#ifndef PRODUCT_VOICE_H
#define PRODUCT_VOICE_H
/* CI-73T1: passive USART2 RX only. Unknown bytes never control the pump. */
void AppVoice_Init(void);
void AppVoice_Service(void);
#endif
