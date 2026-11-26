#include "hwtest_flash.h"
#include <string.h>

#define RECORD_SIZE 32u
#define TEST_SIZE (SPI_NOR_CAPACITY - HWFLASH_BASE)
#define LAYOUT 0x00010001u
#define SEED 0x71B93D25u
static const uint32_t guard_addresses[] = {HWFLASH_BASE-16u, HWFLASH_PATTERN+HWFLASH_PATTERN_SIZE, HWFLASH_PACKAGE-16u};

static uint32_t CRC(uint32_t crc, const uint8_t *p, size_t size)
{
  while (size-- != 0u) {
    crc ^= *p++;
    for (unsigned i=0u; i<8u; ++i) crc = (crc >> 1u) ^ (0xEDB88320u & (0u-(crc & 1u)));
  }
  return crc;
}
static void Put(uint8_t *p, uint32_t n)
{ for (unsigned i=0u; i<4u; ++i) p[i]=(uint8_t)(n >> (i*8u)); }
static uint32_t Get(const uint8_t *p)
{ return (uint32_t)p[0] | (uint32_t)p[1]<<8u | (uint32_t)p[2]<<16u | (uint32_t)p[3]<<24u; }
static void Record(uint8_t *p, bool owner, uint32_t crc)
{
  Put(p, owner ? 0x4E574F48u : 0x53415048u); /* HOWN / HPAS, explicit LE, no packed structs. */
  Put(p+4u, LAYOUT); Put(p+8u, HWFLASH_PACKAGE); Put(p+12u, HWFLASH_PACKAGE_SIZE);
  Put(p+16u, SEED); Put(p+20u, owner ? TEST_SIZE : crc);
  Put(p+24u, CRC(UINT32_MAX,p,24u)^UINT32_MAX); Put(p+28u, 0x54494D43u);
}
static uint8_t Pattern(uint32_t offset, unsigned pattern)
{
  if (pattern==0u) return 0x00u;
  if (pattern==1u) return 0x55u;
  if (pattern==2u) return 0xAAu;
  uint32_t n=offset ^ SEED;
  n ^= n>>16u; n *= 0x7FEB352Du; n ^= n>>15u; n *= 0x846CA68Bu; n ^= n>>16u;
  return (uint8_t)n;
}
static void Phase(HWFlash *s, FlashPhase phase, uint32_t total)
{ s->info.phase=phase; s->cursor=0u; s->info.done=0u; s->info.total=total; }
static void Fail(HWFlash *s, const char *error)
{
  s->info.error=error; s->info.ready=false; s->info.result=FLASH_FAIL;
  if (s->info.retention==RET_CHECKING) s->info.retention=RET_FAIL;
}
static bool Transport(HWFlash *s, NorResult r)
{
  s->info.transport=r;
  memcpy(s->info.id,s->nor.id,3u);
  s->info.sr1=s->nor.sr1; s->info.sr2=s->nor.sr2;
  if (r==NOR_OK) return true;
  Fail(s,r==NOR_PROTECTED ? "芯片写保护" : r==NOR_ID ? "芯片编号不符" : r==NOR_WEL ? "写使能失败" : "串行总线传输失败");
  return false;
}
static bool Read(HWFlash *s, uint32_t address, size_t size)
{ s->info.bad_address=address; return Transport(s,SpiNor_Read(&s->nor,address,s->buffer,size)); }
static bool Check(HWFlash *s, uint32_t address, uint8_t expected, uint8_t actual)
{
  if (expected==actual) return true;
  s->info.bad_address=address; s->info.expected=expected; s->info.actual=actual; s->info.mismatch=true;
  Fail(s,"回读数据不符"); return false;
}
static bool Allowed(uint32_t address, size_t size)
{
  if (size==0u || address>=SPI_NOR_CAPACITY || size>SPI_NOR_CAPACITY-address) return false;
  return (address>=HWFLASH_OWNER && address+size<=HWFLASH_OWNER+SPI_NOR_SECTOR) ||
    (address>=HWFLASH_RECORD && address+size<=HWFLASH_RECORD+SPI_NOR_SECTOR) ||
    (address>=HWFLASH_PATTERN && address+size<=HWFLASH_PATTERN+HWFLASH_PATTERN_SIZE) ||
    (address>=HWFLASH_PACKAGE && address+size<=SPI_NOR_CAPACITY);
}
static bool Write(HWFlash *s, uint32_t address, size_t size, bool erase, uint32_t tick)
{
  s->info.bad_address=address;
  if (!Allowed(address,erase ? SPI_NOR_SECTOR : size)) { Fail(s,"写入范围错误"); return false; }
  NorResult r=erase ? SpiNor_Erase4K(&s->nor,address) : SpiNor_Program(&s->nor,address,s->buffer,size);
  if (!Transport(s,r)) return false;
  s->info.waiting=true; s->wait_started=tick; s->wait_limit=erase ? 2000u : 100u;
  return true;
}
static void Ready(HWFlash *s)
{ s->info.ready=true; Phase(s,FP_IDLE,0u); }
void HWFlash_Init(HWFlash *s, NorBus bus, uint32_t tick)
{
  memset(s,0,sizeof *s); SpiNor_Init(&s->nor,bus);
  s->started=tick; s->info.retention=RET_CHECKING; s->info.error="无";
  Phase(s,FP_PROBE,0u);
}
bool HWFlash_Start(HWFlash *s, uint32_t tick)
{
  if (!s->info.ready || s->info.result==FLASH_RUNNING) return false;
  s->info.result=FLASH_RUNNING; s->info.ready=false; s->info.error="无";
  s->info.transport=NOR_OK; s->info.mismatch=false; s->info.crc=0u;
  s->started=tick; s->info.elapsed_ms=0u; s->cancel=false; s->pattern=0u;
  Phase(s,FP_GUARDS,sizeof s->guards);
  return true;
}
void HWFlash_Stop(HWFlash *s)
{ if (s->info.result==FLASH_RUNNING) s->cancel=true; }

void HWFlash_Update(HWFlash *s, uint32_t tick)
{
  HWFlashInfo *i=&s->info;
  if (i->result==FLASH_RUNNING) i->elapsed_ms=tick-s->started;
  if (i->result==FLASH_FAIL || i->phase==FP_IDLE) return;
  if (i->waiting) {
    if (!Transport(s,SpiNor_Status(&s->nor))) return;
    if ((s->nor.sr1&1u)!=0u) {
      if ((uint32_t)(tick-s->wait_started)>=s->wait_limit) Fail(s,"擦写等待超时");
      return;
    }
    i->waiting=false;
    return;
  }
  if (s->cancel) { i->result=FLASH_STOPPED; Ready(s); return; }
  uint32_t address=0u, size=256u;
  switch (i->phase) {
    case FP_PROBE:
      /* A MCU-only reset can leave NOR busy. Poll before JEDEC/read commands. */
      if (!Transport(s,SpiNor_Status(&s->nor))) return;
      if ((s->nor.sr1&1u)!=0u) {
        if ((uint32_t)(tick-s->started)>=3000u) Fail(s,"上电等待超时");
        return;
      }
      if (!Transport(s,SpiNor_Probe(&s->nor))) return;
      memcpy(i->id,s->nor.id,3u);
      if ((s->nor.sr1&0x7Cu)!=0u || (s->nor.sr2&0x40u)!=0u) {
        i->transport=NOR_PROTECTED; Fail(s,"芯片写保护"); return;
      }
      Phase(s,FP_OWNER_READ,RECORD_SIZE); return;
    case FP_OWNER_READ: {
      uint8_t owner[RECORD_SIZE]; Record(owner,true,0u);
      if (!Read(s,HWFLASH_OWNER,RECORD_SIZE)) return;
      if (memcmp(owner,s->buffer,RECORD_SIZE)==0) { i->owned=true; Phase(s,FP_RECORD_READ,RECORD_SIZE); return; }
      for (unsigned k=0u;k<RECORD_SIZE;++k) if (s->buffer[k]!=0xFFu) {
        i->retention=RET_UNKNOWN; Fail(s,"已有数据禁止覆盖"); return;
      }
      Phase(s,FP_BLANK_SCAN,TEST_SIZE); return;
    }
    case FP_BLANK_SCAN:
      address=HWFLASH_BASE+s->cursor;
      if (!Read(s,address,size)) return;
      for (unsigned k=0u;k<size;++k) if (s->buffer[k]!=0xFFu) {
        i->bad_address=address+k; i->retention=RET_UNKNOWN; Fail(s,"已有数据禁止覆盖"); return;
      }
      s->cursor+=size; i->done=s->cursor;
      if (s->cursor==TEST_SIZE) { i->retention=RET_EMPTY; Ready(s); }
      return;
    case FP_RECORD_READ: {
      uint8_t record[RECORD_SIZE];
      if (!Read(s,HWFLASH_RECORD,RECORD_SIZE)) return;
      s->stored_crc=Get(s->buffer+20u); Record(record,false,s->stored_crc);
      if (memcmp(record,s->buffer,RECORD_SIZE)!=0) { i->retention=RET_INCOMPLETE; Ready(s); return; }
      s->crc_state=UINT32_MAX; Phase(s,FP_RETENTION,HWFLASH_PACKAGE_SIZE); return;
    }
    case FP_GUARDS: case FP_GUARD_CHECK: {
      unsigned g=s->cursor/16u; address=guard_addresses[g];
      if (!Read(s,address,16u)) return;
      if (i->phase==FP_GUARDS) memcpy(s->guards+s->cursor,s->buffer,16u);
      else for (unsigned k=0u;k<16u;++k) if (!Check(s,address+k,s->guards[s->cursor+k],s->buffer[k])) return;
      s->cursor+=16u; i->done=s->cursor;
      if (s->cursor==sizeof s->guards) Phase(s,i->phase==FP_GUARDS ? (i->owned ? FP_INVALIDATE : FP_CLAIM) : FP_COMMIT,RECORD_SIZE);
      return;
    }
    case FP_CLAIM:
      Record(s->buffer,true,0u);
      if (Write(s,HWFLASH_OWNER,RECORD_SIZE,false,tick)) Phase(s,FP_CLAIM_CHECK,RECORD_SIZE);
      return;
    case FP_CLAIM_CHECK: {
      uint8_t owner[RECORD_SIZE]; Record(owner,true,0u);
      if (!Read(s,HWFLASH_OWNER,RECORD_SIZE)) return;
      for (unsigned k=0u;k<RECORD_SIZE;++k) if (!Check(s,HWFLASH_OWNER+k,owner[k],s->buffer[k])) return;
      i->owned=true; Phase(s,FP_INVALIDATE,SPI_NOR_SECTOR); return;
    }
    case FP_INVALIDATE:
      if (Write(s,HWFLASH_RECORD,0u,true,tick)) Phase(s,FP_INVALID_CHECK,SPI_NOR_SECTOR);
      return;
    case FP_INVALID_CHECK: case FP_PATTERN_BLANK: case FP_PACKAGE_BLANK:
      address=(i->phase==FP_INVALID_CHECK ? HWFLASH_RECORD : i->phase==FP_PATTERN_BLANK ? HWFLASH_PATTERN : HWFLASH_PACKAGE)+s->cursor;
      if (!Read(s,address,size)) return;
      for (unsigned k=0u;k<size;++k) if (!Check(s,address+k,0xFFu,s->buffer[k])) return;
      s->cursor+=size; i->done=s->cursor;
      if (s->cursor==i->total) {
        FlashPhase next=i->phase==FP_INVALID_CHECK ? FP_PATTERN_ERASE : i->phase==FP_PATTERN_BLANK ? FP_PATTERN_WRITE : FP_PACKAGE_WRITE;
        Phase(s,next,next==FP_PACKAGE_WRITE ? HWFLASH_PACKAGE_SIZE : HWFLASH_PATTERN_SIZE);
        if (next==FP_PATTERN_WRITE) s->cursor=3u; /* Deliberately unaligned; preserve first 3/last 7 bytes. */
        if (next==FP_PACKAGE_WRITE) s->crc_state=UINT32_MAX;
      }
      return;
    case FP_PATTERN_ERASE: case FP_PACKAGE_ERASE:
      address=(i->phase==FP_PATTERN_ERASE ? HWFLASH_PATTERN : HWFLASH_PACKAGE)+s->cursor;
      if (!Write(s,address,0u,true,tick)) return;
      s->cursor+=SPI_NOR_SECTOR; i->done=s->cursor;
      if (s->cursor==i->total) Phase(s,i->phase==FP_PATTERN_ERASE ? FP_PATTERN_BLANK : FP_PACKAGE_BLANK,i->total);
      return;
    case FP_PATTERN_WRITE: case FP_PACKAGE_WRITE: {
      bool package=i->phase==FP_PACKAGE_WRITE;
      uint32_t end=package ? HWFLASH_PACKAGE_SIZE : HWFLASH_PATTERN_SIZE-7u;
      address=(package ? HWFLASH_PACKAGE : HWFLASH_PATTERN)+s->cursor;
      size=SPI_NOR_PAGE-address%SPI_NOR_PAGE;
      if (size>end-s->cursor) size=end-s->cursor;
      for (unsigned k=0u;k<size;++k) s->buffer[k]=Pattern(s->cursor+k,package ? 3u : s->pattern);
      if (!Write(s,address,size,false,tick)) return;
      if (package) s->crc_state=CRC(s->crc_state,s->buffer,size);
      s->cursor+=size; i->done=s->cursor;
      if (s->cursor==end) {
        if (package) { s->expected_crc=s->crc_state^UINT32_MAX; s->crc_state=UINT32_MAX; }
        Phase(s,package ? FP_PACKAGE_READ : FP_PATTERN_READ,package ? HWFLASH_PACKAGE_SIZE : HWFLASH_PATTERN_SIZE);
      }
      return;
    }
    case FP_PATTERN_READ: case FP_PACKAGE_READ: case FP_RETENTION: {
      bool pattern=i->phase==FP_PATTERN_READ;
      address=(pattern ? HWFLASH_PATTERN : HWFLASH_PACKAGE)+s->cursor;
      if (!Read(s,address,size)) return;
      for (unsigned k=0u;k<size;++k) {
        uint32_t offset=s->cursor+k;
        uint8_t expected=pattern && (offset<3u || offset>=HWFLASH_PATTERN_SIZE-7u) ? 0xFFu : Pattern(offset,pattern ? s->pattern : 3u);
        if (!Check(s,address+k,expected,s->buffer[k])) { if (!pattern && i->phase==FP_RETENTION) i->retention=RET_FAIL; return; }
      }
      if (!pattern) s->crc_state=CRC(s->crc_state,s->buffer,size);
      s->cursor+=size; i->done=s->cursor;
      if (s->cursor!=i->total) return;
      if (pattern) {
        if (++s->pattern<4u) Phase(s,FP_PATTERN_ERASE,HWFLASH_PATTERN_SIZE);
        else Phase(s,FP_PACKAGE_ERASE,HWFLASH_PACKAGE_SIZE);
      } else {
        i->crc=s->crc_state^UINT32_MAX;
        if (i->crc!=(i->phase==FP_RETENTION ? s->stored_crc : s->expected_crc)) { Fail(s,"数据校验失败"); return; }
        if (i->phase==FP_RETENTION) { i->retention=RET_PASS; Ready(s); }
        else Phase(s,FP_GUARD_CHECK,sizeof s->guards);
      }
      return;
    }
    case FP_COMMIT:
      Record(s->buffer,false,i->crc);
      if (Write(s,HWFLASH_RECORD,RECORD_SIZE,false,tick)) Phase(s,FP_COMMIT_CHECK,RECORD_SIZE);
      return;
    case FP_COMMIT_CHECK: {
      uint8_t record[RECORD_SIZE]; Record(record,false,i->crc);
      if (!Read(s,HWFLASH_RECORD,RECORD_SIZE)) return;
      for (unsigned k=0u;k<RECORD_SIZE;++k) if (!Check(s,HWFLASH_RECORD+k,record[k],s->buffer[k])) return;
      i->result=FLASH_PASS; Ready(s); i->done=i->total=HWFLASH_PACKAGE_SIZE; return;
    }
    case FP_IDLE: return;
  }
}
const char *HWFlash_PhaseName(FlashPhase phase)
{
  static const char *const names[]={"识别芯片","检查测试标记","空白检查","检查完成记录","上电保存核对",
    "等待操作","读取边界","建立测试标记","核对测试标记","清除完成记录","核对记录空白",
    "图案擦除","图案空白核对","图案写入","图案回读",
    "模拟包擦除","模拟包空白核对","模拟包写入","模拟包回读","核对边界","保存完成记录","核对完成记录"};
  return (unsigned)phase<sizeof names/sizeof names[0] ? names[phase] : "未知";
}
const char *HWFlash_RetentionName(FlashRetention retention)
{
  static const char *const names[]={"检查中","空白未测试","断电保存通过","上次测试未完成","已有未知数据","保存检查失败"};
  return (unsigned)retention<sizeof names/sizeof names[0] ? names[retention] : "未知";
}
const char *HWFlash_ResultName(FlashResult result)
{
  static const char *const names[]={"未测试","测试中","通过","失败","已停止"};
  return (unsigned)result<sizeof names/sizeof names[0] ? names[result] : "未知";
}
