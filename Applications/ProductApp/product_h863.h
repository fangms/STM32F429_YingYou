#ifndef PRODUCT_H863_H
#define PRODUCT_H863_H
#include "h863_protocol.h"
#include "product_control.h"
typedef struct {
  AppControl *control;
  const AppInputs *inputs;
  bool power_pending,power_on,cycle_pending,cycle_on,deleted,store_busy;
  uint32_t accepted,rejected,unavailable,now;
} AppH863Model;
void AppH863Model_Init(AppH863Model *,AppControl *,const AppInputs *);
bool AppH863_Property(void *,const char *,const char *,char *,size_t);
void AppH863_Apply(AppH863Model *,uint32_t);
void AppH863_Init(AppControl *,const AppInputs *);
void AppH863_Service(void);
void AppH863_BeforeStore(void);
void AppH863_AfterStore(void);
bool AppH863_Update(uint32_t); /* true when a remote request changed UI context */
bool AppH863_Online(void);
bool AppH863_TakeActivity(void);
H863Date AppH863_Date(void);
#endif
