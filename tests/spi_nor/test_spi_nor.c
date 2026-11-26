#include "nor_model.h"
#include "hwtest_flash.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

static NorModel m;
static HWFlash s;
static uint32_t tick;
static void Init(uint32_t start)
{ NorModel_Init(&m); m.strict=true; tick=start; HWFlash_Init(&s,NorModel_Bus(&m),tick); }
static void Step(void)
{
  NorModel_Tick(&m,++tick);
  unsigned before=m.calls;
  HWFlash_Update(&s,tick);
  assert(!m.selected && m.calls-before<=12u); /* Bounded work per cooperative update. */
}
static void UntilIdle(void)
{
  unsigned limit=200000u;
  while (s.info.phase!=FP_IDLE && s.info.result!=FLASH_FAIL && limit--!=0u) Step();
  assert(limit!=0u);
}
static void Boot(void)
{ HWFlash_Init(&s,NorModel_Bus(&m),tick); UntilIdle(); }
static void Until(FlashPhase phase, bool pending)
{
  unsigned limit=200000u;
  while ((s.info.phase!=phase || (pending && !m.pending)) && s.info.result!=FLASH_FAIL && limit--!=0u) Step();
  assert(limit!=0u && s.info.result!=FLASH_FAIL);
}
static void Start(void) { assert(HWFlash_Start(&s,tick)); }
static void Driver(void)
{
  NorModel_Init(&m); SpiNor n; SpiNor_Init(&n,NorModel_Bus(&m));
  assert(SpiNor_Probe(&n)==NOR_OK && n.identified);
  uint8_t data[256]; memset(data,0x55,sizeof data);
  assert(SpiNor_Read(&n,UINT32_MAX,data,1u)==NOR_RANGE);
  assert(SpiNor_Read(&n,0u,data,SIZE_MAX)==NOR_RANGE);
  assert(SpiNor_Read(&n,SPI_NOR_CAPACITY-1u,data,2u)==NOR_RANGE);
  assert(SpiNor_Program(&n,255u,data,2u)==NOR_RANGE);
  assert(SpiNor_Program(&n,0u,NULL,1u)==NOR_RANGE);
  assert(SpiNor_Program(&n,0u,data,0u)==NOR_RANGE);
  assert(SpiNor_Erase4K(&n,1u)==NOR_RANGE);
  assert(SpiNor_Erase4K(&n,SPI_NOR_CAPACITY)==NOR_RANGE);
  for (unsigned bit=2u;bit<=6u;++bit) { m.sr1=(uint8_t)(1u<<bit); assert(SpiNor_Erase4K(&n,0u)==NOR_PROTECTED); }
  m.sr1=0u; m.sr2=0x40u; assert(SpiNor_Program(&n,0u,data,1u)==NOR_PROTECTED);
  m.sr2=0u; m.deny_wel=true; assert(SpiNor_Program(&n,0u,data,1u)==NOR_WEL);
  m.deny_wel=false;
  assert(SpiNor_Program(&n,3u,data,253u)==NOR_OK && m.pending);
  assert(SpiNor_Program(&n,256u,data,256u)==NOR_BUSY);
  NorModel_Tick(&m,10u); assert(SpiNor_Read(&n,0u,data,256u)==NOR_OK);
  assert(data[0]==0xFFu && data[2]==0xFFu && data[3]==0x55u && data[255]==0x55u);
  assert(SpiNor_Erase4K(&n,0u)==NOR_OK); NorModel_Tick(&m,20u);
  assert(m.memory[3]==0xFFu);
  for (unsigned fail=0u;fail<6u;++fail) {
    NorModel_Init(&m); SpiNor_Init(&n,NorModel_Bus(&m)); m.fail_call=fail;
    assert(SpiNor_Probe(&n)==NOR_IO && !m.selected);
  }
  for (unsigned fail=0u;fail<11u;++fail) {
    NorModel_Init(&m); SpiNor_Init(&n,NorModel_Bus(&m)); assert(SpiNor_Probe(&n)==NOR_OK);
    m.fail_call=m.calls+fail;
    assert(SpiNor_Program(&n,0u,data,1u)==NOR_IO && !m.selected);
  }
  NorModel_Init(&m); m.id[0]=0u; SpiNor_Init(&n,NorModel_Bus(&m)); assert(SpiNor_Probe(&n)==NOR_ID);
  puts("PASS driver: JEDEC, every transfer failure releases CS, protection/WEL/WIP, overflow/range/page/sector constraints, actual NOR semantics");
}
static void Normal(void)
{
  Init(UINT32_MAX-100u); UntilIdle();
  assert(s.info.ready && s.info.retention==RET_EMPTY && m.mutations==0u);
  /* Read-only scan is unaffected by navigation stop; double start is rejected. */
  Start(); assert(!HWFlash_Start(&s,tick)); UntilIdle();
  if (s.info.result!=FLASH_PASS) printf("failure %s phase=%u addr=%X\n",s.info.error,s.info.phase,s.info.bad_address);
  assert(s.info.result==FLASH_PASS && s.info.owned && m.erases==265u && m.programs==4226u);
  assert(s.info.crc==0x1D75F03Eu); /* Independent zlib CRC32 of deterministic 1MiB vector. */
  assert(m.violations==0u);
  for (uint32_t k=0u;k<HWFLASH_BASE;++k) assert(m.memory[k]==0xFFu);
  unsigned writes=m.mutations; Boot();
  assert(s.info.retention==RET_PASS && s.info.result==FLASH_NOT_RUN && m.mutations==writes);
  /* Existing data outside the write whitelist survives repeated tests and guards. */
  m.memory[HWFLASH_BASE-1u]=0x12u; m.memory[HWFLASH_PATTERN+HWFLASH_PATTERN_SIZE]=0x34u; m.memory[HWFLASH_PACKAGE-1u]=0x56u;
  Start(); UntilIdle(); assert(s.info.result==FLASH_PASS);
  assert(m.memory[HWFLASH_BASE-1u]==0x12u && m.memory[HWFLASH_PATTERN+HWFLASH_PATTERN_SIZE]==0x34u && m.memory[HWFLASH_PACKAGE-1u]==0x56u);
  writes=m.mutations; m.memory[HWFLASH_PACKAGE+12345u]^=1u; Boot();
  assert(s.info.retention==RET_FAIL && s.info.mismatch && s.info.bad_address==HWFLASH_PACKAGE+12345u && m.mutations==writes);
  puts("PASS engine: four patterns across 256B pages/4KiB sectors, 1MiB byte+CRC verification, repeat, read-only retention, outside-range preservation and first mismatch address");
}
static void Refusals(void)
{
  const uint32_t unknown[]={HWFLASH_BASE,HWFLASH_BASE+32u,HWFLASH_PACKAGE,0xFFFFFFu};
  for (unsigned k=0u;k<sizeof unknown/sizeof unknown[0];++k) {
    Init(0u); m.memory[unknown[k]]=0x11u; UntilIdle();
    assert(s.info.retention==RET_UNKNOWN && !s.info.ready && !HWFlash_Start(&s,tick) && m.mutations==0u);
  }
  Init(0u); m.sr1=0x04u; UntilIdle(); assert(s.info.result==FLASH_FAIL && s.info.transport==NOR_PROTECTED && m.mutations==0u);
  Init(0u); m.id[2]=0x17u; UntilIdle(); assert(s.info.result==FLASH_FAIL && m.mutations==0u);
  Init(0u); m.sr1=1u; UntilIdle(); assert(s.info.result==FLASH_FAIL && tick>=3000u && m.mutations==0u);
  Init(0u); UntilIdle(); Start(); m.deny_wel=true; UntilIdle(); assert(s.info.result==FLASH_FAIL && s.info.transport==NOR_WEL && m.mutations==0u);
  Init(0u); HWFlash_Stop(&s); UntilIdle(); assert(s.info.ready && m.mutations==0u);
  puts("PASS refusals: unknown bytes anywhere in 2MiB, protection, bad capacity/ID, startup busy timeout, rejected WREN, navigation during read-only scan");
}
static void Interruptions(void)
{
  const FlashPhase phases[]={FP_CLAIM_CHECK,FP_INVALID_CHECK,FP_PATTERN_ERASE,FP_PATTERN_WRITE,FP_PACKAGE_ERASE,FP_PACKAGE_WRITE,FP_COMMIT_CHECK};
  for (unsigned k=0u;k<sizeof phases/sizeof phases[0];++k) {
    Init(0u); UntilIdle(); Start(); Until(phases[k],true);
    NorModel_PowerCut(&m,true); unsigned writes=m.mutations; Boot();
    if (phases[k]==FP_CLAIM_CHECK) assert(s.info.retention==RET_UNKNOWN && !s.info.ready);
    else {
      assert(s.info.retention==RET_INCOMPLETE && s.info.ready && s.info.result==FLASH_NOT_RUN);
      assert(m.mutations==writes); Start(); UntilIdle(); assert(s.info.result==FLASH_PASS);
    }
  }
  Init(0u); UntilIdle(); Start(); Until(FP_PACKAGE_WRITE,true);
  HWFlash_Stop(&s); unsigned writes=m.mutations;
  while (s.info.result==FLASH_RUNNING) Step();
  assert(s.info.result==FLASH_STOPPED && !m.pending && s.info.ready && m.mutations==writes);
  Boot(); assert(s.info.retention==RET_INCOMPLETE);
  /* MCU reset without removing NOR power while erase is still in progress. */
  Start(); Until(FP_PACKAGE_ERASE,true); Boot(); assert(s.info.retention==RET_INCOMPLETE);
  /* A formerly valid record must be invalidated before modifying package data. */
  Start(); UntilIdle(); assert(s.info.result==FLASH_PASS);
  Start(); Until(FP_PACKAGE_WRITE,true); NorModel_PowerCut(&m,true); Boot();
  assert(s.info.retention==RET_INCOMPLETE);
  puts("PASS power-loss/cancel: partial owner/record/erase/page/commit, no false PASS, read-only reboot, safe explicit rerun, cancellation waits WIP and MCU-only reset handles busy");
}
static void Failures(void)
{
  Init(0u); UntilIdle(); Start(); Until(FP_PACKAGE_WRITE,false);
  tick=UINT32_MAX-3u; Step(); assert(m.pending); uint32_t issued=tick;
  m.stuck=true; UntilIdle();
  assert(s.info.result==FLASH_FAIL && s.info.waiting && strcmp(s.info.error,"擦写等待超时")==0);
  assert((uint32_t)(tick-issued)==100u); /* The PP deadline actually straddles uint32 wrap. */
  Init(0u); UntilIdle(); Start(); Until(FP_PACKAGE_ERASE,true); m.stuck=true; UntilIdle();
  assert(s.info.result==FLASH_FAIL && strcmp(s.info.error,"擦写等待超时")==0);
  Init(0u); UntilIdle(); Start(); Until(FP_PATTERN_READ,false); m.corrupt=true; m.corrupt_address=HWFLASH_PATTERN+511u; UntilIdle();
  assert(s.info.result==FLASH_FAIL && s.info.bad_address==HWFLASH_PATTERN+511u && s.info.mismatch);
  Init(0u); UntilIdle(); Start(); Until(FP_PACKAGE_WRITE,false); m.fail_accepted_data=true; UntilIdle();
  assert(s.info.result==FLASH_FAIL && s.info.transport==NOR_IO && !m.selected);
  NorModel_PowerCut(&m,true); m.fail_call=UINT_MAX; Boot(); assert(s.info.retention==RET_INCOMPLETE);
  Init(0u); UntilIdle(); Start(); Until(FP_PATTERN_WRITE,false); m.alias=true; UntilIdle();
  assert(s.info.result==FLASH_FAIL && s.info.mismatch);
  puts("PASS fault injection: PP/sector busy timeouts, tick wrap, read corruption, accepted-data SPI failure, address alias, stopped/failed runs never report success");
}
int main(void) { Driver(); Normal(); Refusals(); Interruptions(); Failures(); return 0; }
