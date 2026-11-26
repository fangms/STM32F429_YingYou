#ifndef PRODUCT_TDS_H
#define PRODUCT_TDS_H
#include "ba111_protocol.h"

/* Leave disabled until actual AA/AC frames or the vendor confirm the checksum.
   Does not suppress raw diagnostics or measurement queries. */
#ifndef APP_TDS_CHECKSUM_CONFIRMED
#define APP_TDS_CHECKSUM_CONFIRMED 0
#endif
void AppTDS_Init(void);
void AppTDS_Service(void);
BA111Reading AppTDS_Reading(uint32_t now);
#endif
