#ifndef PRODUCT_NV_H
#define PRODUCT_NV_H
#include "product_store.h"
#include "spi_nor.h"
#define APP_NV_SECTORS 32u
#define APP_NV_STRIDE 64u
typedef enum { APP_NV_OK,APP_NV_IO,APP_NV_TIMEOUT,APP_NV_LAYOUT,APP_NV_UNKNOWN,
  APP_NV_FUTURE,APP_NV_CORRUPT,APP_NV_VERIFY,APP_NV_PROTECTED } AppNVResult;
typedef enum { APP_NV_DEFAULT,APP_NV_MIGRATED,APP_NV_EXTERNAL,APP_NV_LEGACY } AppNVSource;
typedef struct {
  void *context;
  uint32_t (*now)(void *);
  void (*service)(void *);
  void (*idle)(void *);
} AppNVHooks;
typedef struct {
  SpiNor nor;
  AppNVHooks hooks;
  AppNVResult result;
  AppNVSource source;
  AppSettings current;
  uint32_t sequence,address;
  uint16_t next[APP_NV_SECTORS];
  uint8_t sectors[APP_NV_SECTORS];
  bool writable,have,recovered;
} AppNV;
bool AppNV_Open(AppNV *,NorBus,AppNVHooks,const AppRecord *,const AppRecord *,AppSettings *);
bool AppNV_Save(AppNV *,const AppSettings *);
const char *AppNV_ResultName(AppNVResult);
const char *AppNV_SourceName(AppNVSource);
#endif
