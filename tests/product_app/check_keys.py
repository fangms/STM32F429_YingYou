"""Run the actual APP key handler; models storage/time, not physical keys or flash."""
from pathlib import Path
import subprocess,sys
repo=Path(sys.argv[1]);out=Path(sys.argv[2]);out.mkdir(parents=True,exist_ok=True)
src=(repo/'Applications/ProductApp/product_app.c').read_text(encoding='utf-8')
handler=src[src.index('static void Notice('):src.index('static void UpdateDisplay(')]
code=r'''
#include "product_ui.h"
#include "product_io.h"
#include "product_store.h"
#include "product_screen_policy.h"
#include <assert.h>
#include <stdio.h>
#include <stdarg.h>
static AppControl control;
static AppView view;
static uint32_t notice_at,tick;
static unsigned saves,safes,feeds;
static bool save_ok;
static AppSettings stored;
static uint32_t HAL_GetTick(void){return tick;}
static int DebugLog_Printf(const char *format,...){(void)format;return 0;}
void AppIO_Safe(void){++safes;}
void AppIO_WatchdogFeed(void){++feeds;}
void AppH863_AfterStore(void){}
void AppH863_BeforeStore(void){}
bool AppStore_Save(const AppSettings *s){++saves;if(save_ok)stored=*s;return save_ok;}
'''+handler+r'''
static AppRequest Key(unsigned short_keys,unsigned long_keys)
{AppIO io={.short_keys=short_keys,.long_keys=long_keys};return HandleKeys(&io,++tick);}
static void Reset(void)
{AppSettings s=AppSettings_Default();AppControl_Init(&control,&s);view=(AppView){.control=&control};saves=safes=feeds=0;save_ok=true;}
static void ReadOnlyVersion(void)
{
  view.selection=APP_SETTING_VERSION;
  AppSettings settings=control.settings,draft=view.draft;
  unsigned old_saves=saves,old_safes=safes,old_feeds=feeds;
  for(unsigned i=0;i<3u;++i)assert(Key(16u,0u)==APP_REQUEST_NONE);
  assert(view.settings&&!view.editing&&view.notice==APP_NOTICE_NONE);
  assert(saves==old_saves&&safes==old_safes&&feeds==old_feeds);
  assert(control.settings.target10==settings.target10&&control.settings.duration_s==settings.duration_s&&
         control.settings.language==settings.language&&control.settings.care==settings.care);
  assert(view.draft.target10==draft.target10&&view.draft.duration_s==draft.duration_s&&
         view.draft.language==draft.language&&view.draft.care==draft.care);
}
int main(void)
{
  Reset();Key(2u,0u);assert(view.settings&&view.selection==0u);
  Key(4u,0u);assert(view.selection==APP_SETTING_BACK);Key(8u,0u);assert(view.selection==0u);
  for(unsigned i=1u;i<=APP_SETTING_COUNT;++i){Key(8u,0u);assert(view.selection==i%APP_SETTING_COUNT);}
  for(unsigned i=0;i<3u;++i)Key(8u,0u);
  assert(view.selection==3u);Key(16u,0u);assert(view.editing);
  Key(8u,0u);assert(view.draft.care==1u&&control.settings.care==0u&&saves==0u);
  Key(2u,0u);assert(!view.settings&&control.settings.care==0u&&saves==0u);
  Key(2u,0u);for(unsigned i=0;i<3u;++i)Key(8u,0u);Key(16u,0u);Key(4u,0u);Key(16u,0u);
  assert(control.settings.care==1u&&stored.care==1u&&saves==1u&&safes==1u&&feeds==2u);
  assert(view.settings&&!view.editing&&view.selection==3u&&view.notice==APP_NOTICE_SAVED);
  assert(control.settings.target10==420u&&control.settings.duration_s==180u&&control.settings.language==0u);
  Key(16u,0u);Key(8u,0u);save_ok=false;Key(16u,0u);
  assert(control.settings.care==1u&&view.draft.care==1u&&view.notice==APP_NOTICE_SAVE_FAILED);
  save_ok=true;Key(16u,0u);Key(8u,0u);Key(16u,0u);
  assert(control.settings.care==0u&&stored.care==0u);
  Key(4u,0u);assert(view.selection==2u);Key(16u,0u);Key(8u,0u);Key(16u,0u);
  assert(control.settings.language==1u&&stored.language==1u&&stored.care==0u);
  Key(8u,0u);Key(8u,0u);assert(view.selection==APP_SETTING_ORIENTATION);
  Key(16u,0u);Key(8u,0u);assert(view.draft.portrait==1u&&control.settings.portrait==0u);Key(2u,0u);
  Key(2u,0u);view.selection=APP_SETTING_ORIENTATION;Key(16u,0u);Key(8u,0u);Key(16u,0u);
  assert(control.settings.portrait==1u&&stored.portrait==1u);
  Key(16u,0u);Key(8u,0u);save_ok=false;Key(16u,0u);assert(control.settings.portrait==1u&&view.draft.portrait==1u);save_ok=true;
  Key(8u,0u);assert(view.selection==APP_SETTING_SLEEP);Key(16u,0u);Key(8u,0u);Key(16u,0u);
  assert(control.settings.auto_sleep==2u&&stored.auto_sleep==2u&&stored.portrait==1u);
  for(unsigned option=3u;option<=6u;++option){
    Key(16u,0u);Key(8u,0u);Key(16u,0u);
    assert(control.settings.auto_sleep==option%5u&&stored.auto_sleep==option%5u);
  }
  Key(16u,0u);Key(4u,0u);Key(16u,0u);assert(control.settings.auto_sleep==0u);
  Key(16u,0u);Key(4u,0u);Key(16u,0u);assert(control.settings.auto_sleep==4u);
  Key(8u,0u);assert(view.selection==APP_SETTING_RADAR);
  assert(control.settings.radar_wake==0u);
  Key(16u,0u);Key(8u,0u);assert(view.draft.radar_wake==1u&&control.settings.radar_wake==0u);
  Key(2u,0u);Key(2u,0u);view.selection=APP_SETTING_RADAR;
  Key(16u,0u);Key(4u,0u);Key(16u,0u);assert(control.settings.radar_wake==1u&&stored.radar_wake==1u);
  Key(16u,0u);Key(8u,0u);save_ok=false;Key(16u,0u);
  assert(control.settings.radar_wake==1u&&view.draft.radar_wake==1u&&view.notice==APP_NOTICE_SAVE_FAILED);
  save_ok=true;Key(16u,0u);Key(8u,0u);Key(16u,0u);
  assert(control.settings.radar_wake==0u&&stored.radar_wake==0u&&control.settings.auto_sleep==4u);
  Key(8u,0u);assert(view.selection==APP_SETTING_PRESSURE);
  assert(control.settings.pressure_enabled==1u);
  Key(16u,0u);Key(8u,0u);assert(view.draft.pressure_enabled==0u&&control.settings.pressure_enabled==1u);
  Key(2u,0u);Key(2u,0u);view.selection=APP_SETTING_PRESSURE;
  Key(16u,0u);Key(4u,0u);Key(16u,0u);assert(control.settings.pressure_enabled==0u&&stored.pressure_enabled==0u);
  Key(16u,0u);Key(8u,0u);save_ok=false;Key(16u,0u);
  assert(control.settings.pressure_enabled==0u&&view.draft.pressure_enabled==0u&&view.notice==APP_NOTICE_SAVE_FAILED);
  save_ok=true;Key(16u,0u);Key(8u,0u);Key(16u,0u);
  assert(control.settings.pressure_enabled==1u&&stored.pressure_enabled==1u&&control.settings.auto_sleep==4u);
  Key(8u,0u);assert(view.selection==APP_SETTING_ANTIFREEZE);
  assert(control.settings.antifreeze_enabled==1u);
  Key(16u,0u);Key(8u,0u);assert(view.draft.antifreeze_enabled==0u&&control.settings.antifreeze_enabled==1u);
  Key(2u,0u);Key(2u,0u);view.selection=APP_SETTING_ANTIFREEZE;
  Key(16u,0u);Key(4u,0u);Key(16u,0u);assert(control.settings.antifreeze_enabled==0u&&stored.antifreeze_enabled==0u);
  Key(16u,0u);Key(8u,0u);save_ok=false;Key(16u,0u);
  assert(control.settings.antifreeze_enabled==0u&&view.notice==APP_NOTICE_SAVE_FAILED);
  save_ok=true;Key(16u,0u);Key(8u,0u);Key(16u,0u);
  assert(control.settings.antifreeze_enabled==1u&&stored.antifreeze_enabled==1u);
  Key(8u,0u);assert(view.selection==APP_SETTING_VERSION);
  ReadOnlyVersion();Key(8u,0u);assert(view.selection==APP_SETTING_BACK);Key(16u,0u);assert(!view.settings);
  for(unsigned care=0u;care<2u;++care)for(unsigned lang=0u;lang<2u;++lang){
    control.settings.care=care;control.settings.language=lang;
    Key(2u,0u);ReadOnlyVersion();Key(2u,0u);assert(!view.settings);
  }
  control.mode=APP_RUNNING;Key(2u,0u);Key(16u,0u);
  assert(!view.editing&&view.notice==APP_NOTICE_RUNNING);
  ReadOnlyVersion();Key(8u,0u);Key(16u,0u);assert(!view.settings);
  Key(2u,0u);
  assert(Key(1u,0u)==APP_REQUEST_POWER&&!view.settings&&!view.editing);
  control.mode=APP_OFF;Key(2u,0u);assert(!view.settings);
  assert(Key(0u,1u)==APP_REQUEST_CYCLE&&view.notice==APP_NOTICE_BLOCKED);
  puts("PASS actual APP key handler: 11-item wrap, antifreeze default/apply/cancel/failure, pressure default/apply/cancel/failure, radar/orientation/sleep apply/cancel/failure, read-only version without Flash writes in both languages/modes and while running, care toggle/apply/cancel/failure, language preservation, back, running/off guards");
}
'''
harness=out/'actual_keys.c';harness.write_text(code,encoding='utf-8')
args=['cc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-fno-omit-frame-pointer',
      '-I',str(repo/'Applications/ProductApp'),'-I',str(repo/'Core/Inc'),str(harness),
      str(repo/'Applications/ProductApp/product_control.c'),str(repo/'Applications/ProductApp/product_antifreeze.c'),str(repo/'Core/Src/ntc_temperature.c'),'-o',str(out/'test_keys')]
subprocess.run(args,check=True);subprocess.run([str(out/'test_keys')],check=True)
