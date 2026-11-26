#ifndef HWTEST_APP_H
#define HWTEST_APP_H
#include <stdbool.h>
#if !defined(H863_HWTEST)
#error "Hardware test application requires explicit HWTEST build"
#endif
void HWTestApp_Init(void (*init_ltdc)(void));
void HWTestApp_Update(void);
bool HWTestApp_DeepStartup(void);
#endif
