#ifndef BA111_PROTOCOL_H
#define BA111_PROTOCOL_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define BA111_POLL_MS 2000u
#define BA111_RESPONSE_MS 1000u
#define BA111_MAX_AGE_MS 6000u
typedef enum {
  BA111_WAITING, BA111_UNVERIFIED, BA111_READY, BA111_TIMEOUT,
  BA111_CHECKSUM_ERROR, BA111_DEVICE_ERROR, BA111_UART_ERROR, BA111_RANGE_ERROR
} BA111State;
typedef struct {
  BA111State state;
  uint16_t ppm,temperature_code; /* No NTC: temperature is diagnostic bytes only. */
  uint8_t error;
  bool valid;
  uint32_t at;
} BA111Reading;
typedef struct {
  BA111Reading reading;
  uint8_t frame[6],last_frame[6];
  unsigned used;
  bool pending,checksum_confirmed,last_checksum_ok;
  uint32_t query_at,byte_at;
  uint32_t requests,replies,timeouts,checksum_errors,unsolicited,transport_errors;
} BA111;
typedef bool (*BA111Send)(void *,const uint8_t *,size_t);
void BA111_Init(BA111 *,uint32_t now,bool checksum_confirmed);
void BA111_Update(BA111 *,uint32_t now,BA111Send,void *);
bool BA111_Feed(BA111 *,uint8_t byte,uint32_t now);
void BA111_TransportError(BA111 *,uint32_t now);
BA111Reading BA111_GetReading(const BA111 *,uint32_t now);
#endif
