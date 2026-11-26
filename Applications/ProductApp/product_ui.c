#include "product_ui.h"
#include "product_graphics.h"
#include "firmware_version.h"
#include "product_screen_policy.h"
#include <stdio.h>
#include <string.h>
#if defined(H863_UI_LAYOUT_CHECK)
#include <assert.h>
#endif

/* Warm black glass, quiet separators and white typography follow the product panel.
   Colour is reserved for real running/attention states, never decorative fake status. */
#define BG 0x18A2u
#define WHITE 0xF79Du
#define DIM 0xAD13u
#define DISABLED 0x4A48u
#define LINE 0x4A07u
#define PANEL 0x2103u
#define SELECT 0x39A5u
#define ACCENT 0xBEB8u
#define RED 0xFBCEu
#define AMBER 0xEDAEu

static void Rect(const DisplaySurface *s,unsigned x,unsigned y,unsigned w,unsigned h,uint16_t color)
{
  if(x>=s->width||y>=s->height)return;
  if(w>s->width-x)w=s->width-x;
  if(h>s->height-y)h=s->height-y;
  for(unsigned r=0;r<h;++r){if(r%16u==0u)AppGfx_Service();for(unsigned col=0;col<w;++col)DisplaySurface_Pixel(s,x+col,y+r,color);}
}
static void Text(const DisplaySurface *s,unsigned x,unsigned y,unsigned w,const char *t,uint16_t color)
{(void)AppGfx_Text(s,(int)x,(int)y,w,APP_FONT_TEXT,t,color);}
static void Right(const DisplaySurface *s,unsigned right,unsigned y,unsigned width,const char *t,uint16_t color)
{unsigned n=AppGfx_Width(APP_FONT_TEXT,t);Text(s,right-(n<width?n:width),y,width,t,color);}
static void Center(const DisplaySurface *s,unsigned x,unsigned y,unsigned w,const char *t,uint16_t color)
{unsigned n=AppGfx_Width(APP_FONT_TEXT,t);Text(s,x+(n<w?(w-n)/2u:0u),y,w,t,color);}
static void Temperature(char *buffer,size_t n,int32_t value,bool valid)
{
  if(!valid){(void)snprintf(buffer,n,"--.-");return;}
  /* Convert through unsigned arithmetic, including INT32_MIN. */
  uint32_t magnitude=value<0?0u-(uint32_t)value:(uint32_t)value;
  (void)snprintf(buffer,n,"%s%lu.%lu",value<0?"-":"",(unsigned long)(magnitude/10u),(unsigned long)(magnitude%10u));
}
static void LargeTemperature(const DisplaySurface *s,unsigned x,unsigned y,int32_t value,bool valid)
{
  char buffer[24];Temperature(buffer,sizeof buffer,value,valid);
  AppFont font=AppGfx_Width(APP_FONT_NUMBER,buffer)>262u?APP_FONT_COMPACT:APP_FONT_NUMBER;
  unsigned used=AppGfx_Text(s,(int)x,(int)y+(font==APP_FONT_COMPACT?19:0),285u,font,buffer,WHITE);
  (void)AppGfx_Text(s,(int)(x+used+5u),(int)y+15,58u,APP_FONT_VALUE,"°C",WHITE);
}
const char *AppUI_Reason(AppReason r,bool english)
{
  static const char *const zh[]={"待机","水温达标，本次循环结束","循环时间到，本次循环结束","本轮已停止",
    "停水保护，水泵已停止","水温探头异常，禁止启动","压力传感器异常，禁止启动","压力待标定，禁止启动","显示异常，水泵已停止","运行上限保护，水泵已停止"};
  static const char *const en[]={"Standby","Water target reached. Cycle ended","Time limit reached. Cycle ended","Cycle stopped",
    "No water supply. Pump stopped","Water sensor fault. Start blocked","Pressure sensor fault. Start blocked","Pressure setup required. Start blocked","Display fault. Pump stopped","Maximum run limit. Pump stopped"};
  return (unsigned)r<sizeof zh/sizeof zh[0]?(english?en[r]:zh[r]):(english?"Unknown fault":"未知故障");
}
static const char *Notice(AppNotice n,bool en)
{
  static const char *const zh[]={"","设置已保存","保存失败，原设置保留","循环中，请先停止再修改","此功能暂未开放","当前禁止启动，请检查提示","存储异常，无法保存"};
  static const char *const english[]={"","Settings saved","Save failed. Settings kept","Stop the cycle before editing","Feature not available yet","Start blocked. See status","Storage error. Cannot save"};
  return (unsigned)n<sizeof zh/sizeof zh[0]?(en?english[n]:zh[n]):"";
}
static const char *MenuLabel(unsigned item,bool en)
{
  const char *labels[APP_SETTING_COUNT]={en?"Set temperature":"设定温度",en?"Cycle duration":"循环总时长",en?"Language":"显示语言",en?"Large text":"关怀模式",en?"Orientation":"显示方向",en?"Auto screen off":"自动息屏",en?"Radar wake":"雷达唤醒",en?"Pressure sensor":"压力传感器",en?"Antifreeze":"防冻功能",en?"Firmware version":"固件版本",en?"Back to home":"返回主页"};
  return labels[item<APP_SETTING_COUNT?item:0u];
}
static void MenuValue(const AppView *v,unsigned item,bool en,char *value,size_t n)
{
  value[0]=0;
  if(item==APP_SETTING_TEMPERATURE)(void)snprintf(value,n,"%lu °C",(unsigned long)v->draft.target10/10u);
  else if(item==APP_SETTING_DURATION)(void)snprintf(value,n,"%02lu:%02lu",(unsigned long)v->draft.duration_s/60u,(unsigned long)v->draft.duration_s%60u);
  else if(item==APP_SETTING_LANGUAGE)(void)snprintf(value,n,"%s",v->draft.language?"English":"简体中文");
  else if(item==APP_SETTING_CARE)(void)snprintf(value,n,"%s",en?(v->draft.care?"On":"Off"):(v->draft.care?"开启":"关闭"));
  else if(item==APP_SETTING_ANTIFREEZE)(void)snprintf(value,n,"%s",en?(v->draft.antifreeze_enabled?"On":"Off"):(v->draft.antifreeze_enabled?"开启":"关闭"));
  else if(item==APP_SETTING_PRESSURE)(void)snprintf(value,n,"%s",en?(v->draft.pressure_enabled?"On":"Off"):(v->draft.pressure_enabled?"开启":"关闭"));
  else if(item==APP_SETTING_RADAR)(void)snprintf(value,n,"%s",en?(v->draft.radar_wake?"On":"Off"):(v->draft.radar_wake?"开启":"关闭"));
  else if(item==APP_SETTING_ORIENTATION)(void)snprintf(value,n,"%s",en?(v->draft.portrait?"Portrait":"Landscape"):(v->draft.portrait?"竖屏":"横屏"));
  else if(item==APP_SETTING_SLEEP){
    static const char *const zh[]={"永不息屏","30秒","1分钟","3分钟","5分钟"};
    static const char *const english[]={"Never","30 s","1 min","3 min","5 min"};
    unsigned option=v->draft.auto_sleep<APP_SLEEP_COUNT?v->draft.auto_sleep:APP_SLEEP_30S;
    (void)snprintf(value,n,"%s",en?english[option]:zh[option]);
  }
  else if(item==APP_SETTING_VERSION)(void)snprintf(value,n,"%s",H863_DEVICE_MODEL " " H863_FIRMWARE_VERSION);
  else (void)snprintf(value,n,"> ");
}
static const char *MenuDesc(unsigned item,unsigned line,bool en)
{
  static const char *const zh[APP_SETTING_COUNT][2]={{"运行满30秒后，达温停泵。","20至60°C · 每次调整1°C"},{"达温可提前结束本轮。","30至600秒 · 步进30秒"},{"按确认切换语言并保存。","支持中文与英文显示。"},{"放大所有页面的字体。","按确认保存后立即生效。"},{"横屏或竖屏显示。","保存后切换，断电保留。"},{"无操作时按设定息屏。","雷达唤醒可单独设置。"},{"未接雷达时请关闭","有人常亮，无人计时"},{"关闭后忽略水压。","水温等保护仍生效。"},{"环境低至2°C启动。","升至5°C停止防冻。"},{"当前主控程序版本。","用于核对升级与反馈。"},{"返回主界面。","未确认的修改不保存。"}};
  static const char *const english[APP_SETTING_COUNT][2]={{"Stop threshold after 30 s.","20-60 °C · step 1 °C"},{"Target can end it early.","30-600 s · step 30 s"},{"OK applies and saves.","Chinese / English"},{"Larger text on all screens.","OK saves and applies."},{"Landscape or portrait.","Save to apply and keep."},{"Auto off when idle.","Radar wake: separate."},{"Leave off without a radar.","On: people keep it on."},{"Off: ignore pressure.","Other guards stay on."},{"Ambient 2 °C: start.","Ambient 5 °C: stop."},{"Main controller firmware.","For updates and support."},{"Return to home screen.","Unsaved edits are lost."}};
  return en?english[item][line]:zh[item][line];
}
static void CareText(const DisplaySurface *s,unsigned x,unsigned y,unsigned width,const char *text,AppFont font,uint16_t color)
{(void)AppGfx_Text(s,(int)x,(int)y,width,font,text,color);}
static void CareCenter(const DisplaySurface *s,unsigned x,unsigned y,unsigned width,const char *text,AppFont font,uint16_t color)
{unsigned w=AppGfx_Width(font,text);CareText(s,x+(w<width?(width-w)/2u:0u),y,width,text,font,color);}
static void CareRight(const DisplaySurface *s,unsigned right,unsigned y,unsigned width,const char *text,AppFont font,uint16_t color)
{unsigned w=AppGfx_Width(font,text);CareText(s,right-(w<width?w:width),y,width,text,font,color);}
static void ClockHeader(const AppView *v,const DisplaySurface *s,bool home,bool off)
{
  char date[24]="----/--/--",time[24]="--:--:--";
  if(v->date.valid){
    (void)snprintf(date,sizeof date,"%04u/%02u/%02u",v->date.year,v->date.month,v->date.day);
    (void)snprintf(time,sizeof time,"%02u:%02u:%02u",v->date.hour,v->date.minute,v->date.second);
  }
  bool care=v->control->settings.care!=0u;
  AppFont font=care?APP_FONT_CARE_TEXT:APP_FONT_TEXT;
  unsigned x=off?300u:(home?640u:500u),width=off?360u:250u;
  unsigned y=off?20u:(care?3u:8u),step=care?34u:28u;
  CareCenter(s,x,y,width,date,font,v->date.valid?WHITE:DIM);
  CareCenter(s,x,y+step,width,time,font,v->date.valid?WHITE:DIM);
}
static void CareSettings(const AppView *v,const DisplaySurface *s,bool en)
{
  unsigned selected=v->selection<APP_SETTING_COUNT?v->selection:0u;
  char value[40];MenuValue(v,selected,en,value,sizeof value);
  bool edit=v->editing&&selected<APP_SETTING_VERSION;
  CareText(s,42u,13u,430u,edit?MenuLabel(selected,en):(en?"Settings":"设置"),APP_FONT_CARE_TITLE,WHITE);
  ClockHeader(v,s,false,false);
  char position[24];(void)snprintf(position,sizeof position,"%u / %u",selected+1u,(unsigned)APP_SETTING_COUNT);
  CareRight(s,918u,22u,200u,position,APP_FONT_CARE_TEXT,WHITE);
  Rect(s,42u,68u,876u,1u,LINE);
  if(edit){
    AppGfx_Round(s,42,85,876u,103u,12u,SELECT);
    CareCenter(s,62u,104u,836u,value,selected<2u?APP_FONT_CARE_VALUE:APP_FONT_CARE_STATUS,WHITE);
    for(unsigned i=0;i<2u;++i)CareText(s,48u,205u+i*42u,864u,MenuDesc(selected,i,en),APP_FONT_CARE_TEXT,WHITE);
    if(v->notice)CareCenter(s,48u,292u,864u,Notice(v->notice,en),APP_FONT_CARE_STATUS,AMBER);
  }else{
    unsigned first=selected<3u?0u:selected-2u;
    for(unsigned row=0;row<3u;++row){
      unsigned item=first+row,y=80u+row*72u;bool focus=item==selected;
      if(focus){AppGfx_Round(s,34,(int)y,892u,64u,10u,SELECT);AppGfx_Round(s,44,(int)y+15,4u,34u,2u,WHITE);}
      CareText(s,62u,y+9u,500u,MenuLabel(item,en),APP_FONT_CARE_STATUS,WHITE);
      MenuValue(v,item,en,value,sizeof value);CareRight(s,890u,y+9u,318u,value,APP_FONT_CARE_STATUS,WHITE);
    }
    const char *hint=MenuDesc(selected,0u,en);
    CareCenter(s,42u,306u,876u,v->notice?Notice(v->notice,en):hint,APP_FONT_CARE_TEXT,v->notice?AMBER:WHITE);
  }
  Rect(s,42u,345u,876u,1u,LINE);
  const char *guide;
  if(selected==APP_SETTING_VERSION)guide=en?"UP/DOWN Select · SET Back":"上/下 选择 · 设置 返回";
  else if(selected==APP_SETTING_BACK)guide=en?"UP/DOWN Select · OK Back · SET Back":"上/下 选择 · 确认 返回 · 设置 返回";
  else guide=en?(edit?"UP/DOWN Adjust · OK Save · SET Cancel":"UP/DOWN Select · OK Edit · SET Back"):
    (edit?"上/下 调整 · 确认 保存 · 设置 取消":"上/下 选择 · 确认 修改 · 设置 返回");
  CareCenter(s,42u,353u,876u,guide,APP_FONT_CARE_TEXT,WHITE);
}
static void Settings(const AppView *v,const DisplaySurface *s,bool en)
{
  if(v->control->settings.care){CareSettings(v,s,en);return;}
  unsigned selection=v->selection<APP_SETTING_COUNT?v->selection:0u;
  bool edit=v->editing&&selection<APP_SETTING_VERSION;
  (void)AppGfx_Text(s,42,20,350u,APP_FONT_TITLE,en?"Settings":"设置",WHITE);
  ClockHeader(v,s,false,false);
  Rect(s,42u,70u,876u,1u,LINE);
  unsigned first=selection<6u?0u:selection-5u;
  for(unsigned row=0;row<6u;++row){
    unsigned i=first+row,y=80u+row*40u;bool selected=i==selection;
    if(selected){
      AppGfx_Round(s,34,(int)y,518u,36u,10u,edit?ACCENT:LINE);
      AppGfx_Round(s,35,(int)y+1,516u,34u,9u,SELECT);
      AppGfx_Round(s,44,(int)y+8,3u,20u,1u,edit?ACCENT:WHITE);
    }
    Text(s,62u,y+2u,294u,MenuLabel(i,en),selected?WHITE:DIM);
    char value[40];MenuValue(v,i,en,value,sizeof value);
    Right(s,526u,y+2u,172u,value,selected?WHITE:DIM);
  }
  AppGfx_Round(s,584,80,334u,234u,14u,PANEL);
  Text(s,608u,98u,286u,en?(edit?"EDIT VALUE":"SELECTED ITEM"):(edit?"正在调整":"当前选项"),edit?ACCENT:DIM);
  char value[40];MenuValue(v,selection,en,value,sizeof value);
  if(selection<2u)(void)AppGfx_Text(s,608,139,286u,APP_FONT_VALUE,value,WHITE);
  else Text(s,608u,151u,286u,selection==APP_SETTING_BACK?MenuLabel(selection,en):value,WHITE);
  for(unsigned i=0;i<2u;++i)Text(s,608u,218u+i*31u,286u,MenuDesc(selection,i,en),DIM);
  Rect(s,42u,330u,876u,1u,LINE);
  const char *guide;
  if(selection==APP_SETTING_VERSION)guide=en?"UP / DOWN  Select      SET  Back":"上 / 下  选择项目        设置  返回";
  else if(selection==APP_SETTING_BACK)guide=en?"UP / DOWN  Select      OK  Back      SET  Back":"上 / 下  选择项目        确认  返回        设置  返回";
  else guide=en?(edit?"UP / DOWN  Adjust      OK  Save      SET  Cancel":"UP / DOWN  Select      OK  Edit      SET  Back"):
    (edit?"上 / 下  调整数值        确认  保存        设置  取消":"上 / 下  选择项目        确认  修改        设置  返回");
  Center(s,42u,348u,876u,v->notice?Notice(v->notice,en):guide,v->notice?AMBER:DIM);
}
static const char *CareReason(AppReason reason,bool en)
{
  static const char *const zh[]={"待机 · 按需循环","水温已达温，本轮结束","时间到，本轮结束","本轮已停止", "停水保护，水泵已停止","水温探头异常，禁止启动","压力探头异常，禁止启动","压力待标定，禁止启动","显示异常，水泵已停止","运行超时，水泵已停止"};
  static const char *const english[]={"Standby · On-demand","Target reached · Cycle ended","Time limit · Cycle ended","Cycle stopped", "No water · Pump stopped","Water sensor fault · Start blocked","Pressure sensor fault · Start blocked","Pressure not set · Start blocked","Display fault · Pump stopped","Run limit · Pump stopped"};
  return (unsigned)reason<10u?(en?english[reason]:zh[reason]):(en?"Unknown fault":"未知故障");
}
static void CareTemperature(const DisplaySurface *s,unsigned center,int32_t value,bool valid)
{
  char buffer[24];Temperature(buffer,sizeof buffer,value,valid);
  AppFont font=AppGfx_Width(APP_FONT_CARE_NUMBER,buffer)>270u?APP_FONT_CARE_COMPACT:APP_FONT_CARE_NUMBER;
  unsigned number=AppGfx_Width(font,buffer),unit=AppGfx_Width(APP_FONT_CARE_UNIT,"°C"),total=number+8u+unit;
  unsigned x=center-total/2u;
  CareText(s,x,font==APP_FONT_CARE_COMPACT?123u:100u,300u,buffer,font,WHITE);
  CareText(s,x+number+8u,118u,70u,"°C",APP_FONT_CARE_UNIT,WHITE);
}
/* TODO(TDS-VERIFY): User explicitly requests numeric-only TDS presentation.
   Keep UNVERIFIED internal: checksum rule, electrode accuracy and absent NTC
   compensation still need captured frames/vendor confirmation. Remind at delivery.
   Display only complete, fresh, in-range AA replies passing the candidate checksum;
   never promote this display allowance to valid telemetry or a control input. */
static bool TDSNumber(const AppView *v)
{
  const BA111Reading *r=&v->tds;
  return ((r->state==BA111_READY&&r->valid)||r->state==BA111_UNVERIFIED)&&
    r->ppm<=3000u&&v->now-r->at<BA111_MAX_AGE_MS;
}
static void TDSValue(const AppView *v,char *value,size_t n)
{if(TDSNumber(v))(void)snprintf(value,n,"%u",(unsigned)v->tds.ppm);else (void)snprintf(value,n,"--");}
static void PressureValue(const AppView *v,char *value,size_t n)
{
  const AppInputs *in=v->inputs;
  if(!v->control->settings.pressure_enabled){
    (void)snprintf(value,n,"%s",v->control->settings.language?"Off":"已关闭");return;
  }
  /* Raw ADC is intentionally not MPa; failed reads must not reuse old values. */
  if(in->pressure_sample_ok&&v->now-in->pressure_at<=APP_SAMPLE_MAX_AGE_MS)
    (void)snprintf(value,n,"ADC %u",(unsigned)in->pressure_display_raw);
  else (void)snprintf(value,n,"ADC --");
}
static const char *FrostText(const AppView *v,bool en)
{
  const AppControl *c=v->control;const AppInputs *in=v->inputs;
  if(!c->settings.antifreeze_enabled)return en?"Antifreeze off":"防冻已关闭";
  if(!in->sampled||v->now-in->sampled_at>APP_SAMPLE_MAX_AGE_MS||!in->ambient_valid)
    return en?"Ambient fault · Frost paused":"环境探头异常，防冻暂停";
  if(c->frost.phase==APP_FROST_BLOCKED)return en?"Frost locked · Check system":"防冻保护锁定，请检查";
  if(c->fault!=APP_OK)return en?"Frost blocked · Check status":"防冻受保护，请检查提示";
  if(c->frost.phase==APP_FROST_RUN)return en?"Antifreeze running":"防冻运行中";
  if(c->frost.phase==APP_FROST_REST)return en?"Antifreeze resting":"防冻间歇中";
  return en?"Antifreeze monitoring":"防冻监测中";
}
static bool FrostStatus(const AppView *v)
{
  return v->control->mode!=APP_RUNNING&&v->control->fault==APP_OK&&
    (v->control->frost.phase==APP_FROST_RUN||v->control->frost.phase==APP_FROST_REST||v->control->frost.phase==APP_FROST_BLOCKED);
}
static void AmbientValue(const AppView *v,char *value,size_t n,bool en)
{
  char number[24];Temperature(number,sizeof number,v->inputs->ambient10,v->inputs->ambient_valid);
  (void)snprintf(value,n,"%s %s °C",en?"Ambient":"环境温度",number);
}
static void DurationValue(const AppView *v,char *value,size_t n)
{
  const AppControl *c=v->control;uint32_t elapsed=c->elapsed_ms/1000u;
  if(c->frost.phase==APP_FROST_RUN){
    uint32_t seconds=(v->now-c->frost.since)/1000u;
    (void)snprintf(value,n,"%02lu:%02lu/03:00",(unsigned long)seconds/60u,(unsigned long)seconds%60u);return;
  }
  if(c->mode==APP_RUNNING)(void)snprintf(value,n,"%02lu:%02lu/%02lu:%02lu",(unsigned long)elapsed/60u,(unsigned long)elapsed%60u,(unsigned long)c->settings.duration_s/60u,(unsigned long)c->settings.duration_s%60u);
  else (void)snprintf(value,n,"%02lu:%02lu",(unsigned long)c->settings.duration_s/60u,(unsigned long)c->settings.duration_s%60u);
}
static void Footer(const AppView *v,const DisplaySurface *s,bool en,bool care)
{
  char ambient[40],value[24],tds[24],pressure[24],timer[48];
  Temperature(value,sizeof value,v->inputs->ambient10,v->inputs->ambient_valid);
  (void)snprintf(ambient,sizeof ambient,"%s °C",value);
  TDSValue(v,tds,sizeof tds);PressureValue(v,pressure,sizeof pressure);DurationValue(v,timer,sizeof timer);
  AppFont font=care?APP_FONT_CARE_TEXT:APP_FONT_TEXT;unsigned top=care?321u:336u,bottom=care?355u:365u;
  CareText(s,care?42u:48u,top,190u,en?"Ambient":"环境温度",font,care?WHITE:DIM);
  CareText(s,care?42u:48u,bottom,190u,ambient,font,v->inputs->ambient_valid?WHITE:AMBER);
  AppGfx_Icon(s,APP_ICON_TDS,care?240:268,care?331:338,DIM,care);
  CareText(s,care?308u:326u,top,170u,"TDS ppm",font,care?WHITE:DIM);
  CareText(s,care?308u:326u,bottom,170u,tds,font,WHITE);
  CareText(s,490u,top,198u,en?"Pressure":"水压信号",font,care?WHITE:DIM);
  CareText(s,490u,bottom,198u,pressure,font,WHITE);
  CareRight(s,care?918u:912u,top,212u,en?"Cycle":"总时长",font,care?WHITE:DIM);
  CareRight(s,care?918u:912u,bottom,212u,timer,font,WHITE);
}
static void CareHome(const AppView *v,const DisplaySurface *s,bool en)
{
  const AppControl *c=v->control;const AppInputs *in=v->inputs;
  CareCenter(s,42u,78u,416u,en?"Water temp.":"水温",APP_FONT_CARE_TEXT,WHITE);
  CareCenter(s,502u,78u,416u,en?"Set temperature":"设定温度",APP_FONT_CARE_TEXT,WHITE);
  CareTemperature(s,250u,in->water10,in->water_valid);CareTemperature(s,710u,(int32_t)c->settings.target10,true);
  AppReason reason=c->fault!=APP_OK?c->fault:c->reason;bool alarm=c->fault!=APP_OK;
  const char *status=c->mode==APP_RUNNING?(en?"Circulating · On-demand":"循环中 · 按需循环"):CareReason(reason,en);
  if(FrostStatus(v))status=FrostText(v,en);
  uint16_t color=alarm?(reason==APP_PRESSURE_UNSET?AMBER:RED):(AppControl_Pump(c)?ACCENT:WHITE);
  CareCenter(s,42u,235u,876u,status,APP_FONT_CARE_STATUS,color);
  const char *hint=en?"Use water or hold Power to start":"用水启动，或长按开关循环";
  if(c->mode==APP_RUNNING)hint=c->elapsed_ms<APP_MIN_RUN_MS?(en?"Minimum run · 30 seconds":"最短运行阶段 · 30秒"):(en?"Cycle continues after closing tap":"关闭龙头后，本轮继续");
  else if(alarm)hint=reason==APP_PRESSURE_UNSET?(en?"Confirm pressure sensor parameters":"请先确认压力传感器参数"):(en?"New request needed after recovery":"恢复后待机，等待新请求");
  if(FrostStatus(v))hint=en?"Run 3 min · Rest 3 min":"运行3分钟 · 间歇3分钟";
  if(!in->ambient_valid&&!alarm)hint=en?"Ambient sensor fault · Cycle available":"环境探头异常，不影响循环";
  CareCenter(s,42u,278u,876u,v->notice?Notice(v->notice,en):hint,APP_FONT_CARE_TEXT,v->notice?AMBER:WHITE);
  Rect(s,42u,320u,876u,1u,LINE);
  if(c->mode==APP_RUNNING){
    uint32_t duration=c->settings.duration_s*1000u;
    Rect(s,42u,320u,duration==0u||c->elapsed_ms>=duration?876u:c->elapsed_ms*876u/duration,2u,ACCENT);
  }
  Footer(v,s,en,true);
}
/* Wrap at UTF-8 boundaries, optionally preferring complete status clauses.
   A NULL surface measures rows using the same rules as drawing. No allocation. */
static unsigned WrapText(const DisplaySurface *s,unsigned x,unsigned y,unsigned width,unsigned lines,
                 unsigned step,AppFont font,const char *text,uint16_t color,bool clauses)
{
  const char *p=text;unsigned row=0u;
  for(;row<lines&&*p;++row){
    char line[256];size_t used=0u,last_space=0u,last_clause=0u;unsigned pixels=0u;
    while(p[used]&&used+5u<sizeof line){
      const unsigned char c=(unsigned char)p[used];size_t n=c<0x80u?1u:(c<0xE0u?2u:(c<0xF0u?3u:4u));
      char glyph[5]={0};memcpy(glyph,p+used,n);unsigned w=AppGfx_Width(font,glyph);
      if(pixels+w>width)break;
      if(c==' ')last_space=used;
      if(clauses&&(strcmp(glyph,"，")==0||strcmp(glyph,"。")==0||strcmp(glyph,"·")==0))last_clause=used+n;
      memcpy(line+used,glyph,n);used+=n;pixels+=w;
    }
    if(used==0u)return row;
    if(p[used]&&last_clause!=0u)used=last_clause;
    else if(p[used]&&last_space!=0u)used=last_space;
    memcpy(line,p,used);line[used]=0;
    if(s!=NULL)CareText(s,x,y+row*step,width,line,font,color);
    p+=used;while(*p==' ')++p;
  }
#if defined(H863_UI_LAYOUT_CHECK)
  assert(*p=='\0'); /* All safety and navigation text must fit, not silently truncate. */
#endif
  return row;
}
static unsigned Wrap(const DisplaySurface *s,unsigned x,unsigned y,unsigned width,unsigned lines,
                 unsigned step,AppFont font,const char *text,uint16_t color)
{
  return WrapText(s,x,y,width,lines,step,font,text,color,false);
}
static uint16_t IconColor(const AppView *v,unsigned i)
{
  const AppInputs *in=v->inputs;uint16_t color=DISABLED;
  if(i==0u)color=in->water_valid?WHITE:RED;
  if(i==2u)color=WHITE;
  if(i==3u&&AppControl_Pump(v->control))color=ACCENT;
  if(i==4u)color=!v->control->settings.pressure_enabled?DISABLED:(!in->pressure_configured?AMBER:(!in->pressure_valid?RED:(!in->supply_ok?((v->now/500u)%2u?RED:DISABLED):WHITE)));
  if(i==5u&&v->lora_seen&&v->now-v->lora_at<1000u)color=ACCENT;
  if(i==6u&&v->wifi_online)color=WHITE;
  return color;
}
static void PortraitClock(const AppView *v,const DisplaySurface *s,bool care,unsigned y)
{
  char date[24]="----/--/--",time[24]="--:--:--";
  if(v->date.valid){
    (void)snprintf(date,sizeof date,"%04u/%02u/%02u",v->date.year,v->date.month,v->date.day);
    (void)snprintf(time,sizeof time,"%02u:%02u:%02u",v->date.hour,v->date.minute,v->date.second);
  }
  AppFont font=care?APP_FONT_CARE_TEXT:APP_FONT_TEXT;
  CareCenter(s,24u,y,352u,date,font,v->date.valid?WHITE:DIM);
  CareCenter(s,24u,y+(care?40u:32u),352u,time,font,v->date.valid?WHITE:DIM);
}
static void PortraitSettings(const AppView *v,const DisplaySurface *s,bool en,bool care)
{
  unsigned selected=v->selection<APP_SETTING_COUNT?v->selection:0u;
  bool edit=v->editing&&selected<APP_SETTING_VERSION;
  AppFont font=care?APP_FONT_CARE_TEXT:APP_FONT_TEXT;
  CareText(s,24u,22u,220u,en?"Settings":"设置",care?APP_FONT_CARE_TITLE:APP_FONT_TITLE,WHITE);
  char position[24];(void)snprintf(position,sizeof position,"%u/%u",selected+1u,(unsigned)APP_SETTING_COUNT);
  CareRight(s,376u,30u,120u,position,font,DIM);PortraitClock(v,s,care,88u);
  Rect(s,24u,178u,352u,1u,LINE);
  if(edit){
    Wrap(s,24u,202u,352u,2u,44u,care?APP_FONT_CARE_STATUS:APP_FONT_TEXT,MenuLabel(selected,en),WHITE);
    AppGfx_Round(s,20,300,360u,98u,12u,SELECT);
    char value[40];MenuValue(v,selected,en,value,sizeof value);
    CareCenter(s,32u,325u,336u,value,care?APP_FONT_CARE_STATUS:APP_FONT_TEXT,WHITE);
    for(unsigned i=0u;i<2u;++i)Wrap(s,24u,444u+i*115u,352u,2u,40u,font,MenuDesc(selected,i,en),WHITE);
    if(v->notice)Wrap(s,24u,680u,352u,3u,38u,font,Notice(v->notice,en),AMBER);
  }else{
    unsigned rows=care?4u:5u,first=selected<rows?0u:selected-(rows-1u);
    for(unsigned row=0u;row<rows;++row){
      unsigned item=first+row,y=198u+row*118u;bool focus=item==selected;
      if(focus)AppGfx_Round(s,18,(int)y,364u,108u,10u,SELECT);
      CareText(s,32u,y+7u,336u,MenuLabel(item,en),font,focus?WHITE:DIM);
      char value[40];MenuValue(v,item,en,value,sizeof value);
      CareText(s,32u,y+52u,336u,value,care?APP_FONT_CARE_STATUS:APP_FONT_TEXT,WHITE);
    }
    Wrap(s,24u,care?688u:792u,352u,care?3u:2u,care?38u:32u,font,v->notice?Notice(v->notice,en):MenuDesc(selected,0u,en),v->notice?AMBER:DIM);
  }
  Rect(s,24u,care?814u:864u,352u,1u,LINE);
  unsigned guide_y=care?828u:872u,step=care?40u:28u;
  CareText(s,24u,guide_y,352u,en?(edit?"UP/DOWN Adjust":"UP/DOWN Select"):(edit?"上/下 调整":"上/下 选择"),font,WHITE);
  const char *confirm=selected==APP_SETTING_VERSION?(en?"Read only":"仅查看"):
    (en?(edit?"OK Save":(selected==APP_SETTING_BACK?"OK Back":"OK Edit")):
        (edit?"确认 保存":(selected==APP_SETTING_BACK?"确认 返回":"确认 修改")));
  CareText(s,24u,guide_y+step,352u,confirm,font,WHITE);
  CareText(s,24u,guide_y+2u*step,352u,en?(edit?"SET Cancel":"SET Back"):(edit?"设置 取消":"设置 返回"),font,DIM);
}
static void PortraitTemperature(const DisplaySurface *s,unsigned y,int32_t value,bool valid,bool care)
{
  char number[24];Temperature(number,sizeof number,value,valid);
  AppFont font=care?APP_FONT_CARE_NUMBER:APP_FONT_NUMBER;
  if(AppGfx_Width(font,number)>352u)font=care?APP_FONT_CARE_COMPACT:APP_FONT_COMPACT;
  CareCenter(s,24u,y,352u,number,font,WHITE);
}
static void PortraitHome(const AppView *v,const DisplaySurface *s,bool en,bool care)
{
  const AppControl *c=v->control;const AppInputs *in=v->inputs;AppFont font=care?APP_FONT_CARE_TEXT:APP_FONT_TEXT;
  PortraitClock(v,s,care,18u);Rect(s,24u,104u,352u,1u,LINE);
  for(unsigned i=0u;i<7u;++i){
    /* 52px pitch: 44px standard + 8px gap; 48px care + 4px gap.
       Symmetric 22px/20px margins, one row; text remains full care size. */
    unsigned start=care?20u:22u,y=care?132u:134u;
    AppGfx_PortraitIcon(s,i,(int)(start+i*52u),(int)y,IconColor(v,i),care);
  }
  /* Keep each label close to its number and group the two temperatures.
     The rule leaves space for the care font's full numeric ink bounds. */
  CareCenter(s,24u,208u,352u,en?"Water temp. °C":"水温 °C",font,DIM);
  PortraitTemperature(s,246u,in->water10,in->water_valid,care);
  Rect(s,48u,394u,304u,1u,LINE);
  CareCenter(s,24u,410u,352u,en?"Set temp. °C":"设定温度 °C",font,DIM);
  char target[24];Temperature(target,sizeof target,(int32_t)c->settings.target10,true);
  CareCenter(s,24u,448u,352u,target,care?APP_FONT_CARE_COMPACT:APP_FONT_COMPACT,WHITE);
  AppReason reason=c->fault!=APP_OK?c->fault:c->reason;
  const char *status=c->mode==APP_RUNNING?(en?"Circulating · On-demand":"循环中 · 按需循环"):CareReason(reason,en);
  if(FrostStatus(v))status=FrostText(v,en);
  uint16_t color=c->fault!=APP_OK?(reason==APP_PRESSURE_UNSET?AMBER:RED):(AppControl_Pump(c)?ACCENT:WHITE);
  /* Centre actual wrapped text in a reserved status band, so both a short
     Chinese status and a three-line English alarm have balanced spacing. */
  const char *message=v->notice?Notice(v->notice,en):status;
  unsigned step=care?38u:30u,rows=WrapText(NULL,0u,0u,352u,3u,step,font,message,color,true);
  unsigned text_height=rows==0u?0u:(rows-1u)*step+(care?34u:24u);
  unsigned status_y=584u+(text_height<144u?(144u-text_height)/2u:0u);
  WrapText(s,24u,status_y,352u,3u,step,font,message,v->notice?AMBER:color,true);
  Rect(s,24u,750u,352u,1u,LINE);
  char number[24],ambient[40],tds[24],pressure[24],timer[48];
  Temperature(number,sizeof number,in->ambient10,in->ambient_valid);(void)snprintf(ambient,sizeof ambient,"%s °C",number);
  TDSValue(v,tds,sizeof tds);PressureValue(v,pressure,sizeof pressure);DurationValue(v,timer,sizeof timer);
  CareText(s,24u,762u,168u,en?"Ambient":"环境温度",font,DIM);
  CareText(s,24u,801u,168u,ambient,font,in->ambient_valid?WHITE:AMBER);
  AppGfx_Icon(s,APP_ICON_TDS,212,767,DIM,care);
  CareText(s,care?278u:270u,762u,care?98u:106u,"ppm",font,DIM);
  CareText(s,care?278u:270u,801u,care?98u:106u,tds,font,WHITE);
  CareText(s,24u,857u,180u,en?"Pressure":"水压信号",font,DIM);
  CareText(s,24u,896u,180u,pressure,font,WHITE);
  CareRight(s,376u,857u,164u,AppControl_Pump(c)?(en?"Elapsed":"已运行"):(en?"Cycle":"总时长"),font,DIM);
  if(c->mode==APP_RUNNING||c->frost.phase==APP_FROST_RUN){
    uint32_t elapsed=c->frost.phase==APP_FROST_RUN?(v->now-c->frost.since)/1000u:c->elapsed_ms/1000u;
    (void)snprintf(timer,sizeof timer,"%02lu:%02lu",(unsigned long)elapsed/60u,(unsigned long)elapsed%60u);
  }
  CareRight(s,376u,896u,164u,timer,font,WHITE);
}
static void PortraitOff(const AppView *v,const DisplaySurface *s,bool en,bool care)
{
  PortraitClock(v,s,care,22u);
  CareCenter(s,24u,300u,352u,en?"Powered off":"已关机",care?APP_FONT_CARE_TITLE:APP_FONT_TITLE,WHITE);
  AppFont font=care?APP_FONT_CARE_TEXT:APP_FONT_TEXT;
  Wrap(s,24u,418u,352u,3u,44u,font,en?"Press Power to return to standby":"按开 / 关返回待机",WHITE);
  Wrap(s,24u,594u,352u,3u,44u,font,FrostText(v,en),WHITE);
  char ambient[64];AmbientValue(v,ambient,sizeof ambient,en);
  Wrap(s,24u,754u,352u,2u,44u,font,ambient,DIM);
}
bool AppUI_Draw(const AppView *v,volatile uint16_t *pixels,size_t bytes)
{
  if(v==NULL||v->control==NULL||v->inputs==NULL)return false;
  DisplaySurface s;
  if(!DisplaySurface_Init(&s,pixels,bytes,v->control->settings.portrait?DISPLAY_ROTATION_0:DISPLAY_ROTATION_CW90))return false;
  Rect(&s,0u,0u,s.width,s.height,BG);
  const AppControl *c=v->control;const AppInputs *in=v->inputs;bool en=c->settings.language!=0u;
  bool care=c->settings.care!=0u;
  if(c->settings.portrait){
    if(c->mode==APP_OFF)PortraitOff(v,&s,en,care);
    else if(v->settings)PortraitSettings(v,&s,en,care);
    else PortraitHome(v,&s,en,care);
    return true;
  }
  if(c->mode==APP_OFF){
    ClockHeader(v,&s,false,true);
    if(care){
      CareCenter(&s,42u,112u,876u,en?"Powered off":"已关机",APP_FONT_CARE_TITLE,WHITE);
      CareCenter(&s,42u,187u,876u,en?"Press Power to return to standby":"按开 / 关返回待机",APP_FONT_CARE_TEXT,WHITE);
      CareCenter(&s,42u,240u,876u,FrostText(v,en),APP_FONT_CARE_TEXT,WHITE);
      char ambient[64];AmbientValue(v,ambient,sizeof ambient,en);
      CareCenter(&s,42u,294u,876u,ambient,APP_FONT_CARE_TEXT,DIM);
      return true;
    }
    unsigned w=AppGfx_Width(APP_FONT_TITLE,en?"Powered off":"已关机");
    (void)AppGfx_Text(&s,(int)((960u-w)/2u),122,900u,APP_FONT_TITLE,en?"Powered off":"已关机",WHITE);
    Center(&s,0u,189u,960u,en?"Press Power to return to standby":"按开 / 关返回待机",DIM);
    Center(&s,0u,233u,960u,FrostText(v,en),WHITE);
    char ambient[64];AmbientValue(v,ambient,sizeof ambient,en);Center(&s,0u,283u,960u,ambient,DIM);
    return true;
  }
  if(v->settings){Settings(v,&s,en);return true;}
  for(unsigned i=0;i<7u;++i){
    uint16_t color=DISABLED;
    if(i==0u)color=in->water_valid?WHITE:RED;
    if(i==2u)color=WHITE;
    if(i==3u&&AppControl_Pump(c))color=ACCENT;
    if(i==4u)color=!v->control->settings.pressure_enabled?DISABLED:(!in->pressure_configured?AMBER:(!in->pressure_valid?RED:(!in->supply_ok?((v->now/500u)%2u?RED:DISABLED):WHITE)));
    if(i==5u&&v->lora_seen&&v->now-v->lora_at<1000u)color=ACCENT;
    if(i==6u&&v->wifi_online)color=WHITE;
    AppGfx_Icon(&s,i,(int)(42u+i*80u),care?13:25,color,care);
  }
  ClockHeader(v,&s,true,false);
  if(care){CareHome(v,&s,en);return true;}
  if(en){
    Text(&s,46u,151u,98u,"Water",DIM);Text(&s,46u,181u,98u,"temp.",DIM);
    Text(&s,516u,151u,88u,"Set",DIM);Text(&s,516u,181u,88u,"temp.",DIM);
  }else{
    Text(&s,62u,151u,68u,"水温",DIM);Text(&s,62u,181u,68u,"",DIM);
    Text(&s,528u,151u,68u,"设定",DIM);Text(&s,528u,181u,68u,"温度",DIM);
  }
  LargeTemperature(&s,148u,108u,in->water10,in->water_valid);
  LargeTemperature(&s,614u,108u,(int32_t)c->settings.target10,true);
  /* One slim separator only: maintain the product's open glass-panel layout. */
  Rect(&s,480u,140u,1u,88u,LINE);
  unsigned pill=en?156u:128u;
  AppGfx_Round(&s,48,269,pill,39u,19u,LINE);
  AppGfx_Round(&s,49,270,pill-2u,37u,18u,BG);
  Center(&s,48u,273u,pill,en?"On-demand":"按需循环",WHITE);
  AppReason reason=c->fault!=APP_OK?c->fault:c->reason;
  bool alarm=c->fault!=APP_OK;
  const char *status=c->mode==APP_RUNNING?(en?"Circulating":"循环中"):AppUI_Reason(reason,en);
  if(FrostStatus(v))status=FrostText(v,en);
  /* Keep safety status readable, even in the default pressure-unconfigured build. */
  uint16_t status_color=alarm?(reason==APP_PRESSURE_UNSET?AMBER:RED):(AppControl_Pump(c)?ACCENT:WHITE);
  unsigned status_x=48u+pill+42u;
  AppGfx_Round(&s,(int)status_x-18,284,6u,6u,3u,status_color);
  Text(&s,status_x,273u,912u-status_x,status,status_color);
  Rect(&s,48u,330u,864u,1u,LINE);
  if(c->mode==APP_RUNNING){
    uint32_t duration=c->settings.duration_s*1000u;
    uint32_t progress=duration==0u||c->elapsed_ms>=duration?864u:c->elapsed_ms*864u/duration;
    Rect(&s,48u,330u,progress,2u,ACCENT);
  }
  const char *hint=en?"Use water or hold Power":"用水启动 / 长按开关循环";
  if(c->mode==APP_RUNNING)hint=c->elapsed_ms<APP_MIN_RUN_MS?(en?"Minimum run · 30 s":"最短运行阶段 · 30秒"):(en?"Cycle in progress":"正在完成本轮循环");
  else if(alarm)hint=c->fault==APP_PRESSURE_UNSET?(en?"Confirm pressure parameters":"请先确认压力传感器参数"):(en?"New request after recovery":"恢复后等待新请求");
  if(FrostStatus(v))hint=en?"Run 3 min · Rest 3 min":"运行3分钟 · 间歇3分钟";
  if(!in->ambient_valid&&!alarm)hint=en?"Ambient sensor fault":"环境探头异常";
  Text(&s,status_x,303u,912u-status_x,v->notice?Notice(v->notice,en):hint,v->notice?AMBER:DIM);
  Footer(v,&s,en,false);
  return true;
}
