#include "product_store.h"
static uint32_t CRC(const uint32_t *words)
{
  uint32_t crc=0xFFFFFFFFu;
  for(unsigned i=0;i<6u;++i) for(unsigned b=0;b<4u;++b) {
    crc^=(words[i]>>(b*8u))&255u;
    for(unsigned bit=0;bit<8u;++bit) crc=(crc>>1)^((crc&1u)?0xEDB88320u:0u);
  }
  return ~crc;
}
void AppRecord_Encode(AppRecord *r,const AppSettings *s,uint32_t sequence)
{
  /* Schema 7 uses bit8=antifreeze DISABLED, bit7=pressure DISABLED.
     Missing legacy bits default ON.
     The 32-byte payload, CRC/commit and external partition format stay fixed. */
  *r=(AppRecord){{APP_RECORD_MAGIC,APP_RECORD_SCHEMA,sequence,s->target10,s->duration_s,
    s->language|(s->care<<1u)|(s->portrait<<2u)|(s->auto_sleep<<3u)|(s->radar_wake<<6u)|((s->pressure_enabled^1u)<<7u)|((s->antifreeze_enabled^1u)<<8u),0u,APP_RECORD_COMMIT}};
  r->words[6]=CRC(r->words);
}
bool AppRecord_Decode(const AppRecord *r,AppSettings *s,uint32_t *sequence)
{
  if(r->words[0]!=APP_RECORD_MAGIC||r->words[7]!=APP_RECORD_COMMIT||r->words[6]!=CRC(r->words))return false;
  uint32_t schema=r->words[1],flags=r->words[5];
  if(schema<1u||schema>APP_RECORD_SCHEMA||flags>(schema==1u?1u:(schema==2u?3u:(schema==3u?15u:(schema==4u?39u:(schema==5u?103u:(schema==6u?231u:487u)))))))return false;
  AppSettings value={r->words[3],r->words[4],flags&1u,schema==1u?0u:(flags>>1u)&1u,
    schema<3u?0u:(flags>>2u)&1u,schema<3u?1u:(flags>>3u)&7u,schema<5u?0u:(flags>>6u)&1u,schema<6u?1u:((flags>>7u)&1u)^1u,schema<7u?1u:((flags>>8u)&1u)^1u};
  if(!AppSettings_Valid(&value))return false;
  *s=value;*sequence=r->words[2];return true;
}
int AppRecord_Select(const AppRecord *a,const AppRecord *b,AppSettings *s,uint32_t *sequence)
{
  AppSettings sa,sb;uint32_t qa=0u,qb=0u;
  bool va=AppRecord_Decode(a,&sa,&qa),vb=AppRecord_Decode(b,&sb,&qb);
  if(!va&&!vb){*s=AppSettings_Default();*sequence=0u;return -1;}
  if(vb&&(!va||(int32_t)(qb-qa)>0)){*s=sb;*sequence=qb;return 1;}
  *s=sa;*sequence=qa;return 0;
}
