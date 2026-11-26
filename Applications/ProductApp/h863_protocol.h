#ifndef H863_PROTOCOL_H
#define H863_PROTOCOL_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define H863_LINE_MAX 1024u
#define H863_PAYLOAD_MAX 384u
#define H863_SERVICE_COUNT 5u
typedef struct { unsigned year,month,day,hour,minute,second; bool valid; } H863Date;
typedef bool (*H863Send)(void *,const char *,size_t);
typedef bool (*H863Property)(void *,const char *,const char *,char *,size_t);
typedef struct {
  void *context;
  H863Send send;
  H863Property property; /* NULL request means GET; PUT must return actual state. */
} H863Callbacks;
typedef struct {
  H863Callbacks cb;
  const char *config;
  size_t config_length,used;
  char line[H863_LINE_MAX];
  bool cr,discard,configured,over,cloud,router,deleted;
  bool config_pending,config_wait;
  bool time_pending,time_wait,report_wait;
  bool ota_pending,ota_error_pending;
  unsigned checksum,status,ble,report_index,report_retries;
  uint32_t config_failures,config_timeouts,observed_checksum;
  uint32_t config_at,time_at,report_at,clock_at,clock_remainder;
  uint32_t lines,malformed,unavailable,tx_errors,replies,report_failures,powerons;
  H863Date date;
  char reported[H863_SERVICE_COUNT][H863_PAYLOAD_MAX];
  char report_payload[H863_PAYLOAD_MAX];
} H863Protocol;
void H863_Init(H863Protocol *,const H863Callbacks *,const char *,uint32_t);
void H863_Feed(H863Protocol *,const uint8_t *,size_t,uint32_t);
void H863_LostInput(H863Protocol *);
void H863_Poll(H863Protocol *,uint32_t,bool);
bool H863_IntegerProperty(const char *,const char *,int32_t *);
const char *H863_Service(unsigned);
#endif
