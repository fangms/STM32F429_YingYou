#ifndef PRODUCT_STORE_H
#define PRODUCT_STORE_H
#include "product_control.h"
#define APP_RECORD_WORDS 8u
#define APP_RECORD_SCHEMA 7u
#define APP_RECORD_MAGIC 0x59415031u
#define APP_RECORD_COMMIT 0x434F4D54u
typedef struct { uint32_t words[APP_RECORD_WORDS]; } AppRecord;
void AppRecord_Encode(AppRecord *r,const AppSettings *s,uint32_t sequence);
bool AppRecord_Decode(const AppRecord *r,AppSettings *s,uint32_t *sequence);
int AppRecord_Select(const AppRecord *a,const AppRecord *b,AppSettings *s,uint32_t *sequence);
bool AppStore_Load(AppSettings *settings);
bool AppStore_Save(const AppSettings *settings);
void AppStore_SetService(void (*service)(void));
bool AppStore_Writable(void);
#endif
