#ifndef PRODUCT_APP_H
#define PRODUCT_APP_H
void ProductApp_Init(void (*init_ltdc)(void));
void ProductApp_Update(void);
void ProductApp_EmergencyStop(void);
#endif
