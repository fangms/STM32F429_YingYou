#include "product_nv.h"
#include "flash_layout.h"
#include <string.h>
#define META_MAGIC 0x314C564Eu /* NVL1 */
#define SEAL_MAGIC 0x314D564Eu /* NVM1: external settings are authoritative */
#define SECTOR_MAGIC 0x3153564Eu /* NVS1 */
#define RECORD_MAGIC 0x3152564Eu /* NVR1 */
#define COMMIT 0x54494D43u
#define SETTINGS_BASE 0x020000u
#define SLOTS_PER_SECTOR 63u
enum { EMPTY,OWNED,TORN };
static void Put(uint8_t *p,uint32_t n)
{for(unsigned i=0;i<4u;++i)p[i]=(uint8_t)(n>>(i*8u));}
static uint32_t Get(const uint8_t *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8u|(uint32_t)p[2]<<16u|(uint32_t)p[3]<<24u;}
static uint32_t CRC(const uint8_t *p,size_t size)
{
  uint32_t c=UINT32_MAX;
  while(size--){c^=*p++;for(unsigned k=0;k<8u;++k)c=(c>>1u)^(0xEDB88320u&(0u-(c&1u)));}
  return ~c;
}
static bool Blank(const uint8_t *p,size_t size)
{while(size--)if(*p++!=255u)return false;return true;}
static bool Compatible(const uint8_t *actual,const uint8_t *expected)
{
  /* An interrupted NOR program may leave additional ones, never extra zeroes.
     Completing only such a fixed record needs no destructive sector erase. */
  for(unsigned i=0;i<APP_NV_STRIDE;++i)if((actual[i]&expected[i])!=expected[i])return false;
  return true;
}
static bool Fail(AppNV *s,AppNVResult r)
{s->result=r;s->writable=false;return false;}
static void Service(AppNV *s)
{if(s->hooks.service)s->hooks.service(s->hooks.context);}
static bool Transport(AppNV *s,NorResult r)
{return r==NOR_OK?true:Fail(s,r==NOR_PROTECTED?APP_NV_PROTECTED:APP_NV_IO);}
static bool Wait(AppNV *s,uint32_t limit)
{
  uint32_t begin=s->hooks.now(s->hooks.context);unsigned polls=0u;
  for(;;){
    Service(s);
    if(!Transport(s,SpiNor_Status(&s->nor)))return false;
    if(!(s->nor.sr1&1u))return true;
    if(s->hooks.now(s->hooks.context)-begin>=limit||++polls>limit+10u)return Fail(s,APP_NV_TIMEOUT);
    s->hooks.idle(s->hooks.context);
  }
}
static bool Read(AppNV *s,uint32_t address,uint8_t *p,size_t size)
{
  while(size){size_t n=size>256u?256u:size;
    if(!Transport(s,SpiNor_Read(&s->nor,address,p,n)))return false;
    address+=(uint32_t)n;p+=n;size-=n;Service(s);
  }
  return true;
}
static bool IsBlank(AppNV *s,uint32_t address,size_t size,bool *blank)
{
  uint8_t b[256];*blank=true;
  while(size){size_t n=size>sizeof b?sizeof b:size;
    if(!Read(s,address,b,n))return false;
    if(!Blank(b,n))*blank=false;
    address+=(uint32_t)n;size-=n;
  }
  return true;
}
static bool Allowed(uint32_t address,size_t size)
{
  return FlashLayout_Contains(FLASH_PART_SETTINGS,address,size)||
    (FlashLayout_Contains(FLASH_PART_MANAGEMENT,address,size)&&address<8192u&&size<=8192u-address);
}
static bool Program(AppNV *s,uint32_t address,const uint8_t *p,size_t size)
{
  if(!Allowed(address,size)||size>SPI_NOR_PAGE-address%SPI_NOR_PAGE)return Fail(s,APP_NV_LAYOUT);
  if(!Transport(s,SpiNor_Program(&s->nor,address,p,size))||!Wait(s,100u))return false;
  uint8_t check[APP_NV_STRIDE];
  if(size>sizeof check||!Read(s,address,check,size))return Fail(s,APP_NV_IO);
  return memcmp(check,p,size)==0?true:Fail(s,APP_NV_VERIFY);
}
static bool Erase(AppNV *s,uint32_t address)
{
  if(!FlashLayout_Contains(FLASH_PART_SETTINGS,address,SPI_NOR_SECTOR)||address%SPI_NOR_SECTOR)return Fail(s,APP_NV_LAYOUT);
  if(!Transport(s,SpiNor_Erase4K(&s->nor,address))||!Wait(s,2000u))return false;
  bool blank;return IsBlank(s,address,SPI_NOR_SECTOR,&blank)&&(blank?true:Fail(s,APP_NV_VERIFY));
}
static void Finish(uint8_t *b)
{Put(b+56u,CRC(b,56u));Put(b+60u,COMMIT);}
static bool Complete(const uint8_t *b)
{return Get(b+60u)==COMMIT&&Get(b+56u)==CRC(b,56u);}
static void LayoutRecord(uint8_t *b,bool seal)
{
  memset(b,0,APP_NV_STRIDE);Put(b,seal?SEAL_MAGIC:META_MAGIC);Put(b+4u,1u);
  Put(b+8u,FLASH_LAYOUT_VERSION);Put(b+12u,SPI_NOR_CAPACITY);Put(b+16u,FLASH_PART_COUNT);
  Put(b+20u,FlashLayout_CRC());Put(b+24u,SETTINGS_BASE);Put(b+28u,0x020000u);Finish(b);
}
static void SectorRecord(uint8_t *b,unsigned sector)
{
  memset(b,0,APP_NV_STRIDE);Put(b,SECTOR_MAGIC);Put(b+4u,1u);Put(b+8u,FLASH_LAYOUT_VERSION);
  Put(b+12u,FLASH_PART_SETTINGS);Put(b+16u,SETTINGS_BASE+sector*SPI_NOR_SECTOR);
  Put(b+20u,SPI_NOR_SECTOR);Put(b+24u,APP_NV_STRIDE);Finish(b);
}
static bool CommitRecord(AppNV *s,uint32_t address,const uint8_t *b)
{
  /* Program/read body before issuing the final four-byte commit. No CRC-valid
     partial page is accepted merely because the payload contains its own commit. */
  return Program(s,address,b,60u)&&Program(s,address+60u,b+60u,4u);
}
static bool Future(const uint8_t *b,uint32_t magic)
{return Get(b)==magic&&Complete(b)&&(Get(b+4u)!=1u||Get(b+8u)!=FLASH_LAYOUT_VERSION);}
static bool Redundant(AppNV *s,bool seal,bool create,bool *present,bool *dirty)
{
  uint8_t expect[64],b[2][64];LayoutRecord(expect,seal);*present=false;*dirty=false;
  bool repair[2];unsigned offset=seal?64u:0u;
  for(unsigned i=0;i<2u;++i){
    if(!Read(s,i*SPI_NOR_SECTOR+offset,b[i],64u))return false;
    bool empty=Blank(b[i],64u);
    if(Future(b[i],seal?SEAL_MAGIC:META_MAGIC))return Fail(s,APP_NV_FUTURE);
    if(!memcmp(b[i],expect,64u))*present=true;
    else {
      if(Get(b[i])==(seal?SEAL_MAGIC:META_MAGIC)&&Complete(b[i]))return Fail(s,APP_NV_LAYOUT);
      if(!empty)*dirty=true;
    }
    repair[i]=memcmp(b[i],expect,64u)!=0&&Compatible(b[i],expect);
  }
  if(*dirty)s->recovered=true;
  if(!create)return true;
  for(unsigned i=0;i<2u;++i)if(repair[i]){
    if(!CommitRecord(s,i*SPI_NOR_SECTOR+offset,expect))return false;
    *present=true;
  }
  return *present?true:Fail(s,APP_NV_CORRUPT);
}
static bool Metadata(AppNV *s)
{
  bool present,dirty;
  if(!Redundant(s,false,false,&present,&dirty))return false;
  if(present)return true;
  if(!present){
    bool users_blank;
    if(!IsBlank(s,SETTINGS_BASE,0x020000u,&users_blank))return false;
    if(!users_blank)return Fail(s,APP_NV_UNKNOWN);
    /* Before claiming anything, both management sectors must be blank except
       an interrupted, bit-compatible copy of our fixed layout record. */
    uint8_t expected[64],actual[64];LayoutRecord(expected,false);
    for(unsigned i=0;i<2u;++i){
      bool rest_blank;
      if(!Read(s,i*SPI_NOR_SECTOR,actual,64u)||!IsBlank(s,i*SPI_NOR_SECTOR+64u,SPI_NOR_SECTOR-64u,&rest_blank))return false;
      if(!rest_blank)return Fail(s,APP_NV_UNKNOWN);
      if(!Compatible(actual,expected))return Fail(s,APP_NV_UNKNOWN);
    }
  }
  return Redundant(s,false,true,&present,&dirty);
}
static bool Scan(AppNV *s)
{
  s->have=false;s->sequence=0u;
  uint8_t head[64],expected[64],block[256];
  for(unsigned sector=0u;sector<APP_NV_SECTORS;++sector){
    uint32_t base=SETTINGS_BASE+sector*SPI_NOR_SECTOR;
    s->next[sector]=0u;s->sectors[sector]=EMPTY;
    if(!Read(s,base,head,sizeof head))return false;
    SectorRecord(expected,sector);
    if(memcmp(head,expected,sizeof head)){
      if(Future(head,SECTOR_MAGIC))return Fail(s,APP_NV_FUTURE);
      bool blank;
      if(!IsBlank(s,base,SPI_NOR_SECTOR,&blank))return false;
      s->sectors[sector]=blank?EMPTY:TORN;
      if(!blank)s->recovered=true;
      continue;
    }
    s->sectors[sector]=OWNED;
    for(unsigned slot=0u;slot<SLOTS_PER_SECTOR;){
      unsigned count=SLOTS_PER_SECTOR-slot;if(count>4u)count=4u;
      if(!Read(s,base+64u+slot*64u,block,count*64u))return false;
      for(unsigned j=0;j<count;++j){
        uint8_t *b=block+j*64u;unsigned k=slot+j;
        if(Blank(b,64u))continue;
        s->next[sector]=(uint16_t)(k+1u);
        if(Get(b)==RECORD_MAGIC&&Complete(b)){
          if(Get(b+4u)!=1u||Get(b+8u)!=32u||Get(b+12u)!=FLASH_LAYOUT_VERSION)return Fail(s,APP_NV_FUTURE);
          AppRecord r;for(unsigned w=0;w<APP_RECORD_WORDS;++w)r.words[w]=Get(b+16u+w*4u);
          if(r.words[0]==APP_RECORD_MAGIC&&r.words[1]>APP_RECORD_SCHEMA)return Fail(s,APP_NV_FUTURE);
          AppSettings settings;uint32_t sequence;
          if(AppRecord_Decode(&r,&settings,&sequence)){
            if(!s->have||(int32_t)(sequence-s->sequence)>0){
              s->have=true;s->current=settings;s->sequence=sequence;s->address=base+64u+k*64u;
            }
          }else s->recovered=true;
        }else s->recovered=true;
      }
      slot+=count;
    }
  }
  return true;
}
static bool Same(const AppSettings *a,const AppSettings *b)
{return a->target10==b->target10&&a->duration_s==b->duration_s&&a->language==b->language&&a->care==b->care&&a->portrait==b->portrait&&a->auto_sleep==b->auto_sleep&&a->radar_wake==b->radar_wake&&a->pressure_enabled==b->pressure_enabled&&a->antifreeze_enabled==b->antifreeze_enabled;}
bool AppNV_Save(AppNV *s,const AppSettings *value)
{
  if(!s->writable||!AppSettings_Valid(value))return false;
  if(s->have&&Same(&s->current,value))return true;
  unsigned sector=s->have?(s->address-SETTINGS_BASE)/SPI_NOR_SECTOR:0u;
  if(s->sectors[sector]!=OWNED||s->next[sector]>=SLOTS_PER_SECTOR){
    if(s->have)sector=(sector+1u)%APP_NV_SECTORS;
    uint32_t base=SETTINGS_BASE+sector*SPI_NOR_SECTOR;
    if(s->have&&sector==(s->address-SETTINGS_BASE)/SPI_NOR_SECTOR)return Fail(s,APP_NV_LAYOUT);
    if(s->sectors[sector]!=EMPTY&&!Erase(s,base))return false;
    uint8_t header[64];SectorRecord(header,sector);
    if(!CommitRecord(s,base,header))return false;
    s->sectors[sector]=OWNED;s->next[sector]=0u;
  }
  uint32_t address=SETTINGS_BASE+sector*SPI_NOR_SECTOR+64u+s->next[sector]*64u;
  uint8_t b[64];memset(b,0,sizeof b);Put(b,RECORD_MAGIC);Put(b+4u,1u);Put(b+8u,32u);Put(b+12u,FLASH_LAYOUT_VERSION);
  AppRecord record;AppRecord_Encode(&record,value,s->sequence+1u);
  for(unsigned w=0;w<APP_RECORD_WORDS;++w)Put(b+16u+w*4u,record.words[w]);
  Finish(b);
  if(!CommitRecord(s,address,b))return false;
  ++s->next[sector];s->have=true;s->current=*value;s->sequence+=1u;s->address=address;s->result=APP_NV_OK;
  return true;
}
bool AppNV_Open(AppNV *s,NorBus bus,AppNVHooks hooks,const AppRecord *a,const AppRecord *b,AppSettings *out)
{
  memset(s,0,sizeof *s);s->hooks=hooks;s->current=*out=AppSettings_Default();SpiNor_Init(&s->nor,bus);
  if(!hooks.now||!hooks.idle||!FlashLayout_Valid()){Fail(s,APP_NV_LAYOUT);return false;}
  if(!Wait(s,3000u)||!Transport(s,SpiNor_Probe(&s->nor))||!Metadata(s)||!Scan(s))return false;
  bool sealed,dirty;
  if(!Redundant(s,true,false,&sealed,&dirty))return false;
  if(s->have){
    *out=s->current;s->source=APP_NV_EXTERNAL;
    if((s->nor.sr1&0x7Cu)||(s->nor.sr2&0x40u)){Fail(s,APP_NV_PROTECTED);return true;}
    if(!Redundant(s,false,true,&sealed,&dirty)||!Redundant(s,true,true,&sealed,&dirty))return true;
    s->writable=true;s->result=APP_NV_OK;return true;
  }
  if(sealed||dirty){Fail(s,APP_NV_CORRUPT);return false;}
  AppSettings legacy;uint32_t sequence;
  bool restored=a&&b&&AppRecord_Select(a,b,&legacy,&sequence)>=0;
  if(restored)s->current=*out=legacy;
  s->source=restored?APP_NV_LEGACY:APP_NV_DEFAULT;
  s->writable=true;
  if(!Redundant(s,false,true,&sealed,&dirty)||!AppNV_Save(s,out)||!Redundant(s,true,true,&sealed,&dirty))return restored;
  if(restored)s->source=APP_NV_MIGRATED;
  return restored;
}
const char *AppNV_ResultName(AppNVResult r)
{
  static const char *const names[]={"OK","SPI-IO","BUSY-TIMEOUT","LAYOUT","UNKNOWN-DATA","FUTURE-FORMAT","NO-VALID-RECORD","READBACK","WRITE-PROTECTED"};
  return (unsigned)r<sizeof names/sizeof names[0]?names[r]:"UNKNOWN";
}
const char *AppNV_SourceName(AppNVSource source)
{return source==APP_NV_EXTERNAL?"EXTERNAL":source==APP_NV_MIGRATED?"INTERNAL-MIGRATED":source==APP_NV_LEGACY?"INTERNAL-PENDING":"DEFAULT";}
