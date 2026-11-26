#include "product_nv.h"
#include "flash_layout.h"
#include "nor_model.h"
#include <assert.h>
#include <limits.h>
#include <setjmp.h>
#include <stdio.h>
#include <string.h>
static NorModel model,baseline;
static AppNV store;
static AppSettings value;
static AppRecord legacy[2];
static unsigned services,cut_at;
static bool partial,armed,protect_latest;
static uint32_t latest_address;
static jmp_buf power_loss;
static bool Allowed(uint32_t a,uint32_t n)
{return (a<8192u&&n<=8192u-a)||(a>=0x020000u&&a<0x040000u&&n<=0x040000u-a);}
static void Select(void *context,bool active)
{
  NorModel *m=context;unsigned before=m->mutations;NorModel_Select(m,active);
  if(m->mutations!=before){
    uint32_t size=m->op_command==0x20u?4096u:m->op_length;
    assert(Allowed(m->op_address,size));
    if(protect_latest&&m->op_command==0x20u)assert((m->op_address>>12u)!=(latest_address>>12u));
    if(armed&&m->mutations==cut_at){NorModel_PowerCut(m,partial);longjmp(power_loss,1);}
  }
}
static uint32_t Now(void *context){return ((NorModel *)context)->now;}
static void Service(void *context){assert(!((NorModel *)context)->selected);++services;}
static void Idle(void *context){NorModel *m=context;NorModel_Tick(m,m->now+1u);}
static bool Open(void)
{
  NorBus bus=NorModel_Bus(&model);bus.select=Select;
  return AppNV_Open(&store,bus,(AppNVHooks){&model,Now,Service,Idle},&legacy[0],&legacy[1],&value);
}
static void Reset(void)
{
  NorModel_Init(&model);memset(legacy,255,sizeof legacy);services=0u;armed=false;protect_latest=false;
}
static bool Same(const AppSettings *a,const AppSettings *b)
{return a->target10==b->target10&&a->duration_s==b->duration_s&&a->language==b->language&&a->care==b->care&&a->portrait==b->portrait&&a->auto_sleep==b->auto_sleep&&a->radar_wake==b->radar_wake&&a->pressure_enabled==b->pressure_enabled&&a->antifreeze_enabled==b->antifreeze_enabled;}
static uint32_t CRC(const uint8_t *b,unsigned n)
{
  uint32_t c=~0u;for(unsigned i=0;i<n;++i){c^=b[i];for(unsigned k=0;k<8u;++k)c=(c>>1u)^((c&1u)?0xEDB88320u:0u);}return ~c;
}
static void Put(uint8_t *p,uint32_t v){for(unsigned i=0;i<4u;++i)p[i]=(uint8_t)(v>>(8u*i));}
static void FixCRC(uint32_t a){Put(model.memory+a+56u,CRC(model.memory+a,56u));}
static void LayoutTests(void)
{
  assert(FlashLayout_Valid());uint32_t end=0u;
  for(unsigned i=0;i<FLASH_PART_COUNT;++i){
    FlashPartition p=FlashPartitions[i];assert(p.offset==end&&p.size%4096u==0u);
    assert(FlashLayout_Contains((FlashPartitionId)i,p.offset,p.size));
    assert(!FlashLayout_Contains((FlashPartitionId)i,p.offset,0u));
    assert(!FlashLayout_Contains((FlashPartitionId)i,p.offset,p.size+1u));
    assert(!FlashLayout_Contains((FlashPartitionId)i,p.offset+p.size,1u));
    assert(!FlashLayout_Contains((FlashPartitionId)i,UINT32_MAX,SIZE_MAX));end+=p.size;
  }
  assert(end==SPI_NOR_CAPACITY&&!FlashLayout_Contains(FLASH_PART_COUNT,0u,1u));
  printf("LAYOUT_CRC=%08X\n",FlashLayout_CRC());
}
static void MigrationTests(void)
{
  static const AppRecord fixtures[]={
    {{APP_RECORD_MAGIC,1u,41u,430u,210u,1u,0x7C44C3E9u,APP_RECORD_COMMIT}},
    {{APP_RECORD_MAGIC,2u,42u,440u,240u,3u,0x085ADF6Du,APP_RECORD_COMMIT}},
    {{APP_RECORD_MAGIC,3u,51u,420u,180u,15u,0xB87207B9u,APP_RECORD_COMMIT}},
    {{APP_RECORD_MAGIC,4u,61u,360u,270u,39u,0xA8DD841Au,APP_RECORD_COMMIT}},
    {{APP_RECORD_MAGIC,5u,71u,420u,240u,103u,0x64437609u,APP_RECORD_COMMIT}},
    {{APP_RECORD_MAGIC,6u,81u,420u,240u,231u,0x9305DA82u,APP_RECORD_COMMIT}}};
  for(unsigned i=0;i<7u;++i){
    Reset();AppSettings expect={590u,570u,1u,1u,1u,4u,1u,1u,1u};
    if(i<6u){legacy[1]=fixtures[i];uint32_t q;assert(AppRecord_Decode(&legacy[1],&expect,&q));}
    else AppRecord_Encode(&legacy[1],&expect,80u);
    AppSettings older=AppSettings_Default();AppRecord_Encode(&legacy[0],&older,1u);
    AppRecord copy[2];memcpy(copy,legacy,sizeof copy);
    assert(Open()&&store.writable&&store.source==APP_NV_MIGRATED&&Same(&value,&expect));
    assert(!memcmp(copy,legacy,sizeof copy)&&model.erases==0u&&store.sequence==1u);
    unsigned writes=model.mutations;assert(AppNV_Save(&store,&value)&&model.mutations==writes);
    memset(legacy,255,sizeof legacy);assert(Open()&&store.source==APP_NV_EXTERNAL&&Same(&value,&expect));
    assert(model.mutations==writes);
  }
  Reset();assert(!Open()&&store.writable&&store.have&&store.source==APP_NV_DEFAULT);
  AppSettings def=AppSettings_Default();assert(Same(&def,&value)&&Open()&&store.source==APP_NV_EXTERNAL);
  assert(value.pressure_enabled==1u);value.pressure_enabled=0u;assert(AppNV_Save(&store,&value));
  unsigned writes=model.mutations;assert(Open()&&value.pressure_enabled==0u);
  assert(AppNV_Save(&store,&value)&&model.mutations==writes);
  value.pressure_enabled=1u;assert(AppNV_Save(&store,&value)&&Open()&&value.pressure_enabled==1u);
  value.antifreeze_enabled=0u;assert(AppNV_Save(&store,&value)&&Open()&&value.antifreeze_enabled==0u);
  value.antifreeze_enabled=1u;assert(AppNV_Save(&store,&value)&&Open()&&value.antifreeze_enabled==1u);
  puts("PASS external antifreeze: ON/OFF save and reboot preservation");
  puts("PASS external pressure switch: default ON, save OFF, reopen/reflash, unchanged no-write, save/reopen ON");
  puts("PASS NV migration: fixed schema1-7 fixtures, newest legacy slot, all fields, untouched legacy, blank defaults, external priority/internal reflash, unchanged no-write");
}
static void RotationTests(void)
{
  Reset();assert(!Open()&&store.writable);unsigned erases=model.erases;
  for(unsigned i=1u;i<=2100u;++i){
    latest_address=store.address;protect_latest=true;
    value.target10=value.target10==360u?370u:360u;assert(AppNV_Save(&store,&value));
    if(i==62u)assert(store.address==0x020FC0u&&model.erases==erases);
    if(i==63u)assert(store.address==0x021040u&&model.erases==erases);
  }
  protect_latest=false;assert(model.erases==2u&&store.sequence==2101u);
  AppSettings expect=value;assert(Open()&&Same(&value,&expect)&&store.sequence==2101u);
  uint32_t a=store.address;model.memory[a+20u]^=1u;
  assert(Open()&&store.writable&&store.recovered&&store.sequence==2100u);
  puts("PASS NV rotation: 63 records/sector, 2016-slot full ring, reclamation, never erases latest sector, CRC rollback");
}
static void FaultTests(void)
{
  Reset();assert(!Open()&&store.writable);baseline=model;
  model.sr1|=4u;assert(Open()&&!store.writable&&store.result==APP_NV_PROTECTED);
  assert(model.mutations==baseline.mutations);
  model=baseline;model.sr2|=0x40u;assert(Open()&&!store.writable&&store.result==APP_NV_PROTECTED);
  model=baseline;assert(Open());model.deny_wel=true;value.target10=390u;
  assert(!AppNV_Save(&store,&value)&&!store.writable);model=baseline;assert(Open());
  model.fail_call=model.calls;assert(!AppNV_Save(&store,&(AppSettings){390u,180u,0u,0u,0u,1u,0u,1u,1u})&&!model.selected);
  model=baseline;assert(Open());model.stuck=true;value.target10=390u;
  uint32_t t=model.now;assert(!AppNV_Save(&store,&value)&&store.result==APP_NV_TIMEOUT&&model.now-t<=101u);
  model=baseline;model.now=UINT32_MAX-3u;assert(Open());value.target10=390u;assert(AppNV_Save(&store,&value));
  model=baseline;assert(Open());model.fail_accepted_data=true;value.target10=390u;
  assert(!AppNV_Save(&store,&value)&&!model.selected);
  /* An MCU reset can leave the powered NOR still programming. Open must wait. */
  assert(model.pending);
  assert(Open()&&store.sequence==1u&&store.recovered);
  model=baseline;assert(Open());model.corrupt=true;model.corrupt_address=0x020080u;value.target10=390u;
  assert(!AppNV_Save(&store,&value)&&store.result==APP_NV_VERIFY);
  model=baseline;AppSettings old=AppSettings_Default();old.target10=580u;AppRecord_Encode(&legacy[0],&old,99u);
  memset(model.memory+0x020000u,255,0x020000u);assert(!Open()&&!store.writable&&store.result==APP_NV_CORRUPT);
  model=baseline;Put(model.memory+8u,FLASH_LAYOUT_VERSION+1u);FixCRC(0u);
  assert(!Open()&&!store.writable&&store.result==APP_NV_FUTURE);
  model=baseline;Put(model.memory+20u,0u);FixCRC(0u);
  assert(!Open()&&!store.writable&&store.result==APP_NV_LAYOUT);
  model=baseline;Put(model.memory+0x020044u,2u);FixCRC(0x020040u);
  assert(!Open()&&!store.writable&&store.result==APP_NV_FUTURE);
  model=baseline;Put(model.memory+0x020054u,APP_RECORD_SCHEMA+1u);
  FixCRC(0x020040u);assert(!Open()&&!store.writable&&store.result==APP_NV_FUTURE);
  Reset();model.memory[0x020000u]=0u;assert(!Open()&&!store.writable&&model.mutations==0u);
  Reset();model.memory[0x000080u]=0u;assert(!Open()&&!store.writable&&model.mutations==0u);
  Reset();model.id[0]=0u;assert(!Open()&&!store.writable&&model.mutations==0u);
  Reset();model.sr1=1u;model.stuck=true;t=model.now;
  assert(!Open()&&store.result==APP_NV_TIMEOUT&&model.now-t<=3001u);
  assert(!strcmp(AppNV_ResultName(APP_NV_PROTECTED),"WRITE-PROTECTED"));
  puts("PASS NV faults: protection/WEL/SPI/accepted-transfer loss/readback/WIP timeout/tick wrap, future layout/schema, unknown-data refusal, no stale internal fallback after migration seal");
}
static void CutSave(unsigned seed_count)
{
  Reset();assert(!Open()&&store.writable);
  for(unsigned i=0;i<seed_count;++i){value.target10=value.target10==360u?370u:360u;assert(AppNV_Save(&store,&value));}
  baseline=model;AppSettings before=value,after=value;after.target10=before.target10==390u?400u:390u;after.pressure_enabled=0u;after.antifreeze_enabled=0u;
  unsigned start=model.mutations;assert(AppNV_Save(&store,&after));unsigned end=model.mutations;
  for(unsigned cut=start+1u;cut<=end;++cut)for(unsigned mode=0;mode<2u;++mode){
    model=baseline;assert(Open());armed=true;partial=mode!=0u;cut_at=cut;
    if(setjmp(power_loss)==0){(void)AppNV_Save(&store,&after);assert(!"missing save cut");}
    armed=false;assert(Open()&&store.writable&&(Same(&value,&before)||Same(&value,&after)));
    assert(AppNV_Save(&store,&after));assert(Open()&&Same(&value,&after));
  }
}
static void CutMigration(void)
{
  Reset();AppSettings expect={420u,240u,1u,1u,1u,4u,1u,1u,1u};AppRecord_Encode(&legacy[0],&expect,71u);
  baseline=model;assert(Open());unsigned end=model.mutations;
  for(unsigned cut=1u;cut<=end;++cut)for(unsigned mode=0;mode<2u;++mode){
    model=baseline;armed=true;partial=mode!=0u;cut_at=cut;
    if(setjmp(power_loss)==0){(void)Open();assert(!"missing migration cut");}
    armed=false;assert(Open()&&store.writable&&Same(&value,&expect));
    assert(!memcmp(model.memory,model.memory+4096u,128u));
    assert(Open()&&Same(&value,&expect));
  }
}
int main(void)
{
  LayoutTests();MigrationTests();RotationTests();FaultTests();
  CutSave(0u);CutSave(62u);CutSave(2015u);CutMigration();
  puts("PASS NV power cuts: each program/body/commit/header/sector erase in append, boundary and full-ring reclamation; each first migration mutation; strict write whitelist throughout");
}
