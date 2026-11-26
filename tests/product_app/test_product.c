#include "product_control.h"
#include "product_store.h"
#include "product_ui.h"
#include "ui_text.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static AppInputs good={.water10=350,.ambient10=220,.water_raw=3500u,.ambient_raw=3750u,
  .pressure_sample_ok=true,.pressure_display_raw=4095u,.sampled=true,.water_valid=true,.ambient_valid=true,.pressure_configured=true,.pressure_valid=true,.supply_ok=true,.display_ok=true};
static void Step(AppControl *s,AppInputs *in,uint32_t now,AppRequest request)
{in->sampled_at=now;AppControl_Step(s,in,now,request);}
static AppControl New(void){AppControl s;AppSettings v=AppSettings_Default();AppControl_Init(&s,&v);return s;}
static void ControlTests(void)
{
  AppControl c=New();AppInputs in=good;in.water10=450;
  Step(&c,&in,10u,APP_REQUEST_CYCLE);assert(AppControl_Pump(&c));
  Step(&c,&in,30009u,APP_REQUEST_NONE);assert(AppControl_Pump(&c));
  Step(&c,&in,30010u,APP_REQUEST_NONE);assert(!AppControl_Pump(&c)&&c.reason==APP_STOP_TEMPERATURE);
  c=New();in=good;Step(&c,&in,0u,APP_REQUEST_NONE);in.flow=true;Step(&c,&in,100u,APP_REQUEST_NONE);assert(AppControl_Pump(&c));
  in.flow=false;Step(&c,&in,1000u,APP_REQUEST_NONE);assert(AppControl_Pump(&c));
  in.flow=true;Step(&c,&in,10000u,APP_REQUEST_NONE);assert(c.started_at==100u&&c.cycles==1u);
  Step(&c,&in,180100u,APP_REQUEST_NONE);assert(!AppControl_Pump(&c)&&c.reason==APP_STOP_TIME);
  Step(&c,&in,180200u,APP_REQUEST_NONE);assert(!AppControl_Pump(&c));
  in.flow=false;Step(&c,&in,180300u,APP_REQUEST_NONE);in.flow=true;Step(&c,&in,180400u,APP_REQUEST_NONE);assert(AppControl_Pump(&c)&&c.cycles==2u);
  in.supply_ok=false;Step(&c,&in,180500u,APP_REQUEST_NONE);assert(!AppControl_Pump(&c)&&c.fault==APP_NO_WATER);
  in.supply_ok=true;Step(&c,&in,180600u,APP_REQUEST_NONE);assert(!AppControl_Pump(&c));
  Step(&c,&in,180700u,APP_REQUEST_NONE);assert(!AppControl_Pump(&c));
  in.flow=false;Step(&c,&in,180800u,APP_REQUEST_NONE);in.flow=true;Step(&c,&in,180900u,APP_REQUEST_NONE);assert(AppControl_Pump(&c));
  in.water_valid=false;Step(&c,&in,181000u,APP_REQUEST_NONE);assert(!AppControl_Pump(&c)&&c.fault==APP_WATER_FAULT);
  in.water_valid=true;in.flow=false;Step(&c,&in,181100u,APP_REQUEST_NONE);assert(!AppControl_Pump(&c));
  Step(&c,&in,181200u,APP_REQUEST_CYCLE);assert(AppControl_Pump(&c));
  in.pressure_valid=false;Step(&c,&in,181300u,APP_REQUEST_NONE);assert(!AppControl_Pump(&c)&&c.fault==APP_PRESSURE_FAULT);
  c=New();in=good;in.pressure_configured=false;Step(&c,&in,1u,APP_REQUEST_CYCLE);assert(!AppControl_Pump(&c)&&c.fault==APP_PRESSURE_UNSET);
  c=New();in=good;in.ambient_valid=false;Step(&c,&in,2u,APP_REQUEST_CYCLE);assert(AppControl_Pump(&c));
  in.sampled_at=2u;AppControl_Step(&c,&in,1003u,APP_REQUEST_NONE);assert(!AppControl_Pump(&c)&&c.fault==APP_WATER_FAULT);
  c=New();in=good;Step(&c,&in,3u,APP_REQUEST_CYCLE);Step(&c,&in,4u,APP_REQUEST_POWER);assert(c.mode==APP_OFF&&!AppControl_Pump(&c));
  in.flow=true;Step(&c,&in,5u,APP_REQUEST_CYCLE);assert(c.mode==APP_OFF);
  Step(&c,&in,6u,APP_REQUEST_POWER);Step(&c,&in,7u,APP_REQUEST_NONE);assert(c.mode==APP_READY);
  Step(&c,&in,8u,APP_REQUEST_CYCLE);assert(AppControl_Pump(&c));
  Step(&c,&in,9u,APP_REQUEST_CYCLE);assert(!AppControl_Pump(&c)&&c.reason==APP_STOP_MANUAL);
  c=New();in=good;Step(&c,&in,0xFFFFF000u,APP_REQUEST_CYCLE);Step(&c,&in,(uint32_t)(0xFFFFF000u+180000u),APP_REQUEST_NONE);assert(c.reason==APP_STOP_TIME);
  c=New();in=good;c.settings.duration_s=600u;Step(&c,&in,0u,APP_REQUEST_CYCLE);Step(&c,&in,600000u,APP_REQUEST_NONE);assert(c.reason==APP_STOP_TIME);
  c=New();in=good;Step(&c,&in,0u,APP_REQUEST_CYCLE);in.display_ok=false;Step(&c,&in,1u,APP_REQUEST_NONE);assert(!AppControl_Pump(&c)&&c.fault==APP_DISPLAY_FAULT);
  int32_t t;assert(AppNTC_Convert(3716u,0,&t)&&t==250);
  assert(AppNTC_Convert(3716u,12,&t)&&t==262);
  assert(!AppNTC_Convert(0u,0,&t)&&!AppNTC_Convert(4095u,0,&t)&&!AppNTC_Convert(65535u,0,&t));
  AppSettings s=AppSettings_Default();s.duration_s=0u;assert(!AppSettings_Valid(&s));
  s=AppSettings_Default();s.language=2u;assert(!AppSettings_Valid(&s));
  s=AppSettings_Default();s.care=2u;assert(!AppSettings_Valid(&s));
  s=AppSettings_Default();s.portrait=2u;assert(!AppSettings_Valid(&s));
  s=AppSettings_Default();s.auto_sleep=5u;assert(!AppSettings_Valid(&s));
  s=AppSettings_Default();assert(s.radar_wake==0u);s.radar_wake=2u;assert(!AppSettings_Valid(&s));
  puts("PASS control: minimum/time, manual/flow, no-flow continuation, repeat/rearm, faults/recovery, off, stale, wrap, NTC");
}
static void PressureSwitchTests(void)
{
  AppControl c=New();AppInputs in=good;
  assert(c.settings.pressure_enabled==1u);
  AppSettings bad=c.settings;bad.pressure_enabled=2u;assert(!AppSettings_Valid(&bad));
  for(unsigned kind=0u;kind<3u;++kind){
    c=New();in=good;
    if(kind==0u)in.pressure_configured=false;
    if(kind==1u)in.pressure_valid=false;
    if(kind==2u)in.supply_ok=false;
    Step(&c,&in,0u,APP_REQUEST_CYCLE);assert(!AppControl_Pump(&c));
    c.settings.pressure_enabled=0u;
    Step(&c,&in,1u,APP_REQUEST_NONE);assert(!AppControl_Pump(&c));
    Step(&c,&in,2u,APP_REQUEST_CYCLE);assert(AppControl_Pump(&c));
    /* Bypass is not a fabricated valid input. Re-enable immediately blocks. */
    c.settings.pressure_enabled=1u;
    Step(&c,&in,3u,APP_REQUEST_NONE);assert(!AppControl_Pump(&c));
    c.settings.pressure_enabled=0u;in.flow=true;
    Step(&c,&in,4u,APP_REQUEST_NONE);assert(!AppControl_Pump(&c));
    in.flow=false;Step(&c,&in,5u,APP_REQUEST_NONE);
    in.flow=true;Step(&c,&in,6u,APP_REQUEST_NONE);assert(AppControl_Pump(&c));
  }
  for(unsigned fault=0u;fault<4u;++fault){
    c=New();c.settings.pressure_enabled=0u;in=good;
    in.pressure_configured=in.pressure_valid=in.supply_ok=false;
    Step(&c,&in,0u,APP_REQUEST_CYCLE);assert(AppControl_Pump(&c));
    if(fault==0u)in.display_ok=false;
    if(fault==1u)in.water_valid=false;
    if(fault==2u)in.sampled=false;
    if(fault==3u)in.sampled_at=0u;
    AppControl_Step(&c,&in,1001u,APP_REQUEST_NONE);
    assert(!AppControl_Pump(&c));
  }
  c=New();c.settings.pressure_enabled=0u;in=good;in.pressure_configured=false;
  Step(&c,&in,0u,APP_REQUEST_CYCLE);Step(&c,&in,180000u,APP_REQUEST_NONE);
  assert(!AppControl_Pump(&c)&&c.reason==APP_STOP_TIME);
  c=New();c.settings.pressure_enabled=0u;in.water10=450;
  Step(&c,&in,0u,APP_REQUEST_CYCLE);Step(&c,&in,30000u,APP_REQUEST_NONE);
  assert(!AppControl_Pump(&c)&&c.reason==APP_STOP_TEMPERATURE);
  puts("PASS pressure switch: default ON, invalid setting, 3 pressure faults bypassed only on OFF, no automatic resume, flow rearm, display/water/stale/time/temperature guards preserved");
}
static void RecordTests(void)
{
  AppSettings old=AppSettings_Default(),next={430u,210u,1u,1u,1u,0u,0u,1u,1u},decoded;uint32_t q;
  AppRecord a,b;AppRecord_Encode(&a,&old,12u);AppRecord_Encode(&b,&next,13u);
  assert(AppRecord_Select(&a,&b,&decoded,&q)==1&&q==13u&&decoded.language==1u&&decoded.care==1u);
  for(unsigned written=0u;written<APP_RECORD_WORDS;++written){
    AppRecord torn;memset(&torn,255,sizeof torn);
    memcpy(torn.words,b.words,written*sizeof(uint32_t));
    assert(AppRecord_Select(&a,&torn,&decoded,&q)==0&&q==12u);
  }
  for(unsigned i=0;i<APP_RECORD_WORDS;++i){AppRecord corrupt=b;corrupt.words[i]^=1u;assert(!AppRecord_Decode(&corrupt,&decoded,&q));}
  AppRecord_Encode(&a,&old,0xFFFFFFFFu);AppRecord_Encode(&b,&next,0u);
  assert(AppRecord_Select(&a,&b,&decoded,&q)==1&&q==0u);
  memset(&a,255,sizeof a);memset(&b,255,sizeof b);
  assert(AppRecord_Select(&a,&b,&decoded,&q)==-1&&decoded.target10==420u);
  /* Literal schema-1 fixture generated by the V0.2 layout, with an external CRC oracle. */
  AppRecord legacy={{APP_RECORD_MAGIC,1u,41u,430u,210u,1u,0x7C44C3E9u,APP_RECORD_COMMIT}};
  assert(AppRecord_Decode(&legacy,&decoded,&q)&&q==41u&&decoded.target10==430u&&decoded.duration_s==210u&&decoded.language==1u&&decoded.care==0u);
  for(unsigned lang=0;lang<2u;++lang)for(unsigned care=0;care<2u;++care){
    next.language=lang;next.care=care;AppRecord_Encode(&b,&next,42u);
    assert(b.words[1]==APP_RECORD_SCHEMA&&AppRecord_Decode(&b,&decoded,&q));
    assert(decoded.language==lang&&decoded.care==care&&decoded.target10==430u);
    assert(AppRecord_Select(&legacy,&b,&decoded,&q)==1&&decoded.care==care);
    for(unsigned written=0u;written<APP_RECORD_WORDS;++written){
      AppRecord torn;memset(&torn,255,sizeof torn);memcpy(torn.words,b.words,written*sizeof(uint32_t));
      assert(AppRecord_Select(&legacy,&torn,&decoded,&q)==0&&q==41u&&decoded.care==0u);
    }
  }
  AppRecord schema2={{APP_RECORD_MAGIC,2u,42u,440u,240u,3u,0x085ADF6Du,APP_RECORD_COMMIT}};
  assert(AppRecord_Decode(&schema2,&decoded,&q)&&decoded.care==1u&&decoded.language==1u&&decoded.portrait==0u&&decoded.auto_sleep==1u);
  AppRecord schema3_0={{APP_RECORD_MAGIC,3u,51u,420u,180u,0u,0xE01117EFu,APP_RECORD_COMMIT}};
  assert(AppRecord_Decode(&schema3_0,&decoded,&q)&&decoded.auto_sleep==0u);
  AppRecord schema3_8={{APP_RECORD_MAGIC,3u,51u,420u,180u,8u,0x25A53F00u,APP_RECORD_COMMIT}};
  assert(AppRecord_Decode(&schema3_8,&decoded,&q)&&decoded.auto_sleep==1u);
  AppRecord schema3_15={{APP_RECORD_MAGIC,3u,51u,420u,180u,15u,0xB87207B9u,APP_RECORD_COMMIT}};
  assert(AppRecord_Decode(&schema3_15,&decoded,&q)&&decoded.auto_sleep==1u);
  /* V0.7 schema-4 fixed fixtures; CRC independently checked with zlib. */
  AppRecord schema4={{APP_RECORD_MAGIC,4u,61u,360u,270u,39u,0xA8DD841Au,APP_RECORD_COMMIT}};
  assert(AppRecord_Decode(&schema4,&decoded,&q)&&q==61u&&decoded.target10==360u&&decoded.duration_s==270u&&decoded.language==1u&&decoded.care==1u&&decoded.portrait==1u&&decoded.auto_sleep==4u&&decoded.radar_wake==0u);
  AppRecord schema4_never={{APP_RECORD_MAGIC,4u,61u,360u,270u,0u,0x9538139Du,APP_RECORD_COMMIT}};
  assert(AppRecord_Decode(&schema4_never,&decoded,&q)&&decoded.auto_sleep==0u&&decoded.radar_wake==0u);
  for(unsigned portrait=0;portrait<2u;++portrait)for(unsigned sleep=0;sleep<5u;++sleep)for(unsigned radar=0;radar<2u;++radar){
    next.portrait=portrait;next.auto_sleep=sleep;next.radar_wake=radar;AppRecord_Encode(&b,&next,62u);
    assert(AppRecord_Decode(&b,&decoded,&q)&&decoded.portrait==portrait&&decoded.auto_sleep==sleep&&decoded.radar_wake==radar);
    for(unsigned written=0u;written<APP_RECORD_WORDS;++written){
      AppRecord torn;memset(&torn,255,sizeof torn);memcpy(torn.words,b.words,written*sizeof(uint32_t));
      assert(AppRecord_Select(&schema4,&torn,&decoded,&q)==0&&q==61u&&decoded.radar_wake==0u&&decoded.auto_sleep==4u);
    }
  }
  AppRecord schema5={{APP_RECORD_MAGIC,5u,71u,420u,240u,103u,0x64437609u,APP_RECORD_COMMIT}};
  assert(AppRecord_Decode(&schema5,&decoded,&q)&&decoded.pressure_enabled==1u&&decoded.radar_wake==1u&&decoded.auto_sleep==4u);
  for(unsigned enabled=0u;enabled<2u;++enabled){
    next.pressure_enabled=enabled;AppRecord_Encode(&b,&next,72u);
    assert(AppRecord_Decode(&b,&decoded,&q)&&decoded.pressure_enabled==enabled);
    assert(decoded.radar_wake==next.radar_wake&&decoded.auto_sleep==next.auto_sleep);
  }
  assert(AppRecord_Decode(&legacy,&decoded,&q)&&decoded.pressure_enabled==1u);
  assert(AppRecord_Decode(&schema2,&decoded,&q)&&decoded.pressure_enabled==1u);
  assert(AppRecord_Decode(&schema3_15,&decoded,&q)&&decoded.pressure_enabled==1u);
  assert(AppRecord_Decode(&schema4,&decoded,&q)&&decoded.pressure_enabled==1u);
  AppRecord schema6={{APP_RECORD_MAGIC,6u,81u,420u,240u,231u,0x9305DA82u,APP_RECORD_COMMIT}};
  assert(AppRecord_Decode(&schema6,&decoded,&q)&&decoded.antifreeze_enabled==1u&&decoded.pressure_enabled==0u);
  for(unsigned enabled=0u;enabled<2u;++enabled){
    next.antifreeze_enabled=enabled;AppRecord_Encode(&b,&next,82u);
    assert(AppRecord_Decode(&b,&decoded,&q)&&decoded.antifreeze_enabled==enabled&&decoded.pressure_enabled==next.pressure_enabled);
  }
  AppSettings invalid=AppSettings_Default();invalid.antifreeze_enabled=2u;assert(!AppSettings_Valid(&invalid));
  puts("PASS schema7: literal schema6 pressure OFF retained, antifreeze defaults ON; ON/OFF roundtrip and invalid guard");
  puts("PASS schema6: literal schemas1-5 default pressure ON, ON/OFF round-trip without losing radar/sleep/orientation");
  puts("PASS settings schema5: legacy V0.7 retains settings/radar OFF; all timeout/orientation/radar combinations; torn migration retains old slot");
  puts("PASS records: schema-1 migration/default standard, schema-2 care/language, migration torn words, CRC, torn writes before every word/commit, newest-slot and sequence wrap, default recovery");
}
static void Image(const AppView *v,uint16_t *frame,const char *name)
{
  assert(AppUI_Draw(v,frame,DISPLAY_NATIVE_FRAME_BYTES));
  DisplaySurface s;assert(DisplaySurface_Init(&s,frame,DISPLAY_NATIVE_FRAME_BYTES,v->control->settings.portrait?DISPLAY_ROTATION_0:DISPLAY_ROTATION_CW90));
  FILE *f=fopen(name,"wb");assert(f!=NULL);fprintf(f,"P6\n%u %u\n255\n",s.width,s.height);
  for(unsigned y=0;y<s.height;++y)for(unsigned x=0;x<s.width;++x){
    uint16_t p=frame[DisplaySurface_Index(&s,x,y)];
    unsigned char rgb[]={(unsigned char)(((p>>11)&31u)*255u/31u),(unsigned char)(((p>>5)&63u)*255u/63u),(unsigned char)((p&31u)*255u/31u)};
    assert(fwrite(rgb,1u,3u,f)==3u);
  }
  assert(fclose(f)==0);
}
static void UITests(void)
{
  const size_t words=DISPLAY_NATIVE_FRAME_BYTES/2u;
  uint16_t *allocation=malloc((words+2u)*2u);assert(allocation);allocation[0]=0x1234u;allocation[words+1u]=0x5678u;
  uint16_t *frame=allocation+1;AppControl c=New();AppInputs in=good;
  AppView v={.control=&c,.inputs=&in,.draft=c.settings,.now=750u,
    .date={2026u,11u,20u,23u,59u,59u,true},.wifi_online=true};
  for(unsigned portrait=0;portrait<2u;++portrait)for(unsigned care=0;care<2u;++care)for(unsigned lang=0;lang<2u;++lang){
    c.settings.portrait=portrait;c.settings.care=care;c.settings.language=lang;v.draft=c.settings;
    /* Check the actual rendered data, not just formatting helpers. */
    in=good;in.pressure_at=v.now;c.mode=APP_READY;c.fault=APP_OK;
    v.tds=(BA111Reading){.state=BA111_WAITING};
    assert(AppUI_Draw(&v,frame,DISPLAY_NATIVE_FRAME_BYTES));
    uint16_t *empty=malloc(DISPLAY_NATIVE_FRAME_BYTES);assert(empty);memcpy(empty,frame,DISPLAY_NATIVE_FRAME_BYTES);
    v.tds=(BA111Reading){.state=BA111_UNVERIFIED,.ppm=128u,.at=v.now};
    assert(AppUI_Draw(&v,frame,DISPLAY_NATIVE_FRAME_BYTES)&&memcmp(empty,frame,DISPLAY_NATIVE_FRAME_BYTES)!=0);
    uint16_t *numeric=malloc(DISPLAY_NATIVE_FRAME_BYTES);assert(numeric);memcpy(numeric,frame,DISPLAY_NATIVE_FRAME_BYTES);
    v.tds.state=BA111_READY;v.tds.valid=true;
    assert(AppUI_Draw(&v,frame,DISPLAY_NATIVE_FRAME_BYTES)&&memcmp(numeric,frame,DISPLAY_NATIVE_FRAME_BYTES)==0);
    v.tds.valid=false;assert(AppUI_Draw(&v,frame,DISPLAY_NATIVE_FRAME_BYTES)&&memcmp(empty,frame,DISPLAY_NATIVE_FRAME_BYTES)==0);
    v.tds.state=BA111_UNVERIFIED;v.tds.ppm=3001u;
    assert(AppUI_Draw(&v,frame,DISPLAY_NATIVE_FRAME_BYTES)&&memcmp(empty,frame,DISPLAY_NATIVE_FRAME_BYTES)==0);
    v.tds.ppm=128u;v.tds.at=v.now-BA111_MAX_AGE_MS;
    assert(AppUI_Draw(&v,frame,DISPLAY_NATIVE_FRAME_BYTES)&&memcmp(empty,frame,DISPLAY_NATIVE_FRAME_BYTES)==0);
    v.tds=(BA111Reading){.state=BA111_WAITING};in.pressure_sample_ok=false;
    assert(AppUI_Draw(&v,frame,DISPLAY_NATIVE_FRAME_BYTES));memcpy(empty,frame,DISPLAY_NATIVE_FRAME_BYTES);
    in.pressure_sample_ok=true;in.pressure_at=v.now-APP_SAMPLE_MAX_AGE_MS-1u;
    assert(AppUI_Draw(&v,frame,DISPLAY_NATIVE_FRAME_BYTES)&&memcmp(empty,frame,DISPLAY_NATIVE_FRAME_BYTES)==0);
    in.pressure_at=v.now;in.pressure_display_raw=0u;
    assert(AppUI_Draw(&v,frame,DISPLAY_NATIVE_FRAME_BYTES)&&memcmp(empty,frame,DISPLAY_NATIVE_FRAME_BYTES)!=0);
    free(empty);free(numeric);in=good;in.pressure_at=v.now;
    for(unsigned reason=0;reason<=APP_OVERRUN;++reason){
      c.mode=APP_READY;c.fault=(AppReason)reason;
      assert(AppUI_Draw(&v,frame,DISPLAY_NATIVE_FRAME_BYTES));
    }
    c.fault=APP_OK;c.mode=APP_RUNNING;c.elapsed_ms=75000u;
    char name[90];snprintf(name,sizeof name,"running_%s_%s_%s.ppm",portrait?"portrait":"landscape",lang?"en":"zh",care?"care":"standard");Image(&v,frame,name);
    c.elapsed_ms=1000u;assert(AppUI_Draw(&v,frame,DISPLAY_NATIVE_FRAME_BYTES));
    c.elapsed_ms=75000u;
    c.mode=APP_READY;c.fault=APP_PRESSURE_UNSET;in.pressure_configured=false;
    snprintf(name,sizeof name,"unconfigured_%s_%s_%s.ppm",portrait?"portrait":"landscape",lang?"en":"zh",care?"care":"standard");Image(&v,frame,name);
    c.settings.pressure_enabled=0u;c.fault=APP_OK;
    snprintf(name,sizeof name,"pressure_off_%s_%s_%s.ppm",portrait?"portrait":"landscape",lang?"en":"zh",care?"care":"standard");Image(&v,frame,name);
    v.settings=true;v.draft=c.settings;v.selection=APP_SETTING_PRESSURE;
    snprintf(name,sizeof name,"pressure_setting_%s_%s_%s.ppm",portrait?"portrait":"landscape",lang?"en":"zh",care?"care":"standard");Image(&v,frame,name);
    v.editing=true;
    snprintf(name,sizeof name,"pressure_edit_%s_%s_%s.ppm",portrait?"portrait":"landscape",lang?"en":"zh",care?"care":"standard");Image(&v,frame,name);
    v.editing=false;v.settings=false;c.settings.pressure_enabled=1u;v.draft=c.settings;
    in.pressure_configured=true;c.fault=APP_OK;
    snprintf(name,sizeof name,"standby_%s_%s_%s.ppm",portrait?"portrait":"landscape",lang?"en":"zh",care?"care":"standard");Image(&v,frame,name);
    in.supply_ok=false;c.fault=APP_NO_WATER;
    snprintf(name,sizeof name,"no_water_%s_%s_%s.ppm",portrait?"portrait":"landscape",lang?"en":"zh",care?"care":"standard");Image(&v,frame,name);
    in.supply_ok=true;c.fault=APP_OK;in.water10=-400;
    snprintf(name,sizeof name,"negative_%s_%s_%s.ppm",portrait?"portrait":"landscape",lang?"en":"zh",care?"care":"standard");Image(&v,frame,name);in.water10=1250;
    snprintf(name,sizeof name,"high_temp_%s_%s_%s.ppm",portrait?"portrait":"landscape",lang?"en":"zh",care?"care":"standard");Image(&v,frame,name);in.water_valid=false;c.fault=APP_WATER_FAULT;
    snprintf(name,sizeof name,"no_sensor_%s_%s_%s.ppm",portrait?"portrait":"landscape",lang?"en":"zh",care?"care":"standard");Image(&v,frame,name);
    in=good;c.fault=APP_OK;in.ambient_valid=false;assert(AppUI_Draw(&v,frame,DISPLAY_NATIVE_FRAME_BYTES));in=good;
    for(unsigned notice=0u;notice<=APP_NOTICE_STORAGE;++notice){v.notice=(AppNotice)notice;assert(AppUI_Draw(&v,frame,DISPLAY_NATIVE_FRAME_BYTES));}
    v.notice=APP_NOTICE_NONE;
    v.notice=APP_NOTICE_STORAGE;
    snprintf(name,sizeof name,"storage_%s_%s_%s.ppm",portrait?"portrait":"landscape",lang?"en":"zh",care?"care":"standard");Image(&v,frame,name);
    v.notice=APP_NOTICE_NONE;
    for(unsigned state=BA111_WAITING;state<=BA111_RANGE_ERROR;++state){
      v.tds=(BA111Reading){.state=(BA111State)state,.ppm=3000u,.at=v.now,.valid=state==BA111_READY};
      for(unsigned mode=APP_READY;mode<=APP_RUNNING;++mode){
        c.mode=(AppMode)mode;c.elapsed_ms=599999u;
        for(unsigned fault=APP_OK;fault<=APP_OVERRUN;++fault){
          c.fault=(AppReason)fault;assert(AppUI_Draw(&v,frame,DISPLAY_NATIVE_FRAME_BYTES));
        }
      }
      c.mode=APP_READY;c.fault=APP_PRESSURE_UNSET;
      snprintf(name,sizeof name,"tds_state%u_%s_%s_%s.ppm",state,portrait?"portrait":"landscape",lang?"en":"zh",care?"care":"standard");Image(&v,frame,name);
    }
    v.tds=(BA111Reading){.state=BA111_UNVERIFIED};c.mode=APP_READY;c.fault=APP_OK;
    for(unsigned phase=APP_FROST_MONITOR;phase<=APP_FROST_BLOCKED;++phase){
      in=good;in.sampled_at=v.now;in.pressure_at=v.now;c.fault=APP_OK;c.mode=APP_READY;c.frost.phase=(AppFrostPhase)phase;c.frost.since=v.now;
      snprintf(name,sizeof name,"frost_%u_%s_%s_%s.ppm",phase,portrait?"portrait":"landscape",lang?"en":"zh",care?"care":"standard");Image(&v,frame,name);
      c.mode=APP_OFF;
      snprintf(name,sizeof name,"frost_off_%u_%s_%s_%s.ppm",phase,portrait?"portrait":"landscape",lang?"en":"zh",care?"care":"standard");Image(&v,frame,name);
    }
    c.frost=(AppFrost){0};c.mode=APP_READY;
    v.settings=true;
    for(unsigned item=0;item<APP_SETTING_COUNT;++item){v.selection=item;v.editing=(item%2u)!=0u;assert(AppUI_Draw(&v,frame,DISPLAY_NATIVE_FRAME_BYTES));}
    v.selection=0u;v.editing=false;snprintf(name,sizeof name,"settings_%s_%s_%s.ppm",portrait?"portrait":"landscape",lang?"en":"zh",care?"care":"standard");Image(&v,frame,name);
    v.selection=2u;snprintf(name,sizeof name,"language_%s_%s_%s.ppm",portrait?"portrait":"landscape",lang?"en":"zh",care?"care":"standard");Image(&v,frame,name);
    v.selection=3u;v.editing=false;snprintf(name,sizeof name,"care_option_%s_%s_%s.ppm",portrait?"portrait":"landscape",lang?"en":"zh",care?"care":"standard");Image(&v,frame,name);
    for(unsigned sleep=0u;sleep<5u;++sleep){
      v.draft.auto_sleep=sleep;v.selection=APP_SETTING_SLEEP;
      snprintf(name,sizeof name,"sleep%u_%s_%s_%s.ppm",sleep,portrait?"portrait":"landscape",lang?"en":"zh",care?"care":"standard");Image(&v,frame,name);
    }
    for(unsigned radar=0u;radar<2u;++radar)for(unsigned edit=0u;edit<2u;++edit){
      v.draft.radar_wake=radar;v.selection=APP_SETTING_RADAR;v.editing=edit!=0u;
      snprintf(name,sizeof name,"radar%u_edit%u_%s_%s_%s.ppm",radar,edit,portrait?"portrait":"landscape",lang?"en":"zh",care?"care":"standard");Image(&v,frame,name);
    }
    v.editing=false;v.draft=c.settings;
    v.selection=APP_SETTING_VERSION;snprintf(name,sizeof name,"version_%s_%s_%s.ppm",portrait?"portrait":"landscape",lang?"en":"zh",care?"care":"standard");Image(&v,frame,name);
    v.selection=APP_SETTING_BACK;snprintf(name,sizeof name,"back_%s_%s_%s.ppm",portrait?"portrait":"landscape",lang?"en":"zh",care?"care":"standard");Image(&v,frame,name);
    v.selection=1u;v.editing=true;snprintf(name,sizeof name,"editing_%s_%s_%s.ppm",portrait?"portrait":"landscape",lang?"en":"zh",care?"care":"standard");Image(&v,frame,name);
    for(unsigned item=0u;item<APP_SETTING_COUNT;++item)for(unsigned edit=0u;edit<2u;++edit)for(unsigned notice=0u;notice<=APP_NOTICE_STORAGE;++notice){
      v.selection=item;v.editing=edit!=0u;v.notice=(AppNotice)notice;assert(AppUI_Draw(&v,frame,DISPLAY_NATIVE_FRAME_BYTES));
    }
    v.selection=3u;v.editing=true;v.draft.care^=1u;
    snprintf(name,sizeof name,"care_edit_%s_%s_%s.ppm",portrait?"portrait":"landscape",lang?"en":"zh",care?"care":"standard");Image(&v,frame,name);v.draft=c.settings;
    v.notice=APP_NOTICE_NONE;v.editing=false;
    v.settings=false;c.mode=APP_OFF;snprintf(name,sizeof name,"off_%s_%s_%s.ppm",portrait?"portrait":"landscape",lang?"en":"zh",care?"care":"standard");Image(&v,frame,name);
    c.mode=APP_READY;
    v.tds=(BA111Reading){.state=BA111_WAITING};
    in.pressure_at=v.now;v.lora_seen=false;assert(AppUI_Draw(&v,frame,DISPLAY_NATIVE_FRAME_BYTES));
    uint16_t *before=malloc(DISPLAY_NATIVE_FRAME_BYTES);assert(before);memcpy(before,frame,DISPLAY_NATIVE_FRAME_BYTES);
    v.lora_seen=true;v.lora_at=v.now;assert(AppUI_Draw(&v,frame,DISPLAY_NATIVE_FRAME_BYTES));
    DisplaySurface surface;assert(DisplaySurface_Init(&surface,frame,DISPLAY_NATIVE_FRAME_BYTES,portrait?DISPLAY_ROTATION_0:DISPLAY_ROTATION_CW90));
    unsigned changed=0u;
    for(unsigned y=0;y<surface.height;++y)for(unsigned x=0;x<surface.width;++x){
      size_t offset=DisplaySurface_Index(&surface,x,y);
      if(frame[offset]!=before[offset]){++changed;unsigned ix=portrait?(care?280u:282u):442u,iy=portrait?(care?132u:134u):(care?13u:25u),size=portrait?(care?48u:44u):(care?56u:48u);assert(x>=ix&&x<ix+size&&y>=iy&&y<iy+size);}
    }
    assert(changed>0u);v.now+=1000u;in.pressure_at=v.now;assert(AppUI_Draw(&v,frame,DISPLAY_NATIVE_FRAME_BYTES));
    assert(memcmp(before,frame,DISPLAY_NATIVE_FRAME_BYTES)==0);v.lora_seen=false;
    v.wifi_online=false;assert(AppUI_Draw(&v,frame,DISPLAY_NATIVE_FRAME_BYTES));
    changed=0u;
    for(unsigned y=0;y<surface.height;++y)for(unsigned x=0;x<surface.width;++x){
      size_t offset=DisplaySurface_Index(&surface,x,y);
      if(frame[offset]!=before[offset]){++changed;unsigned ix=portrait?(care?332u:334u):522u,iy=portrait?(care?132u:134u):(care?13u:25u),size=portrait?(care?48u:44u):(care?56u:48u);assert(x>=ix&&x<ix+size&&y>=iy&&y<iy+size);}
    }
    assert(changed>0u);v.wifi_online=true;
    v.date.valid=false;assert(AppUI_Draw(&v,frame,DISPLAY_NATIVE_FRAME_BYTES));v.date.valid=true;
    free(before);
  }
  assert(allocation[0]==0x1234u&&allocation[words+1u]==0x5678u);free(allocation);
  assert(!AppUI_Draw(NULL,NULL,0u));
  puts("PASS actual C UI: 8 orientation/language/text combinations, all faults/settings/notices, numeric-only TDS gates and expiry, pressure freshness/zero, temperature extremes, canaries, LoRa-only icon and timeout");
}
int main(void){ControlTests();PressureSwitchTests();RecordTests();UITests();return 0;}
