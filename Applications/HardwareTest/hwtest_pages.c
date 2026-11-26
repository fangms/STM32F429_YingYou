#include "hwtest_pages.h"
#include "ui_text.h"
#include "display_config.h"
#include "display_test.h"
#include "firmware_version.h"
#include <stdio.h>

static const char *const pages[]={"总览","系统与存储","按键与传感器","输出测试","通信模块"};
static const char *const items[4][6]={
  {"启动与显示","外部存储器","屏幕图案",NULL,NULL,NULL},
  {"五个按键","温度一","温度二","水压","流量","雷达"},
  {"蜂鸣器","流量传感器供电","泵与阀","背光",NULL,NULL},
  {"UART5 调试串口","U5 无线模块","H863 模块","语音模块","TDS 模块",NULL}
};
static const char *const key_names[]={"电源","设置","上","下","确认"};
static const char *const pattern_names[]={"白色","黑色","红色","绿色","蓝色","彩条","棋盘格","边框与几何"};
static const DisplayTest_Pattern patterns[]={
  DISPLAY_PATTERN_WHITE,DISPLAY_PATTERN_BLACK,DISPLAY_PATTERN_RED,DISPLAY_PATTERN_GREEN,
  DISPLAY_PATTERN_BLUE,DISPLAY_PATTERN_COLOR_BARS,DISPLAY_PATTERN_CHECKERBOARD,DISPLAY_PATTERN_GEOMETRY
};
unsigned HWTestPages_ItemCount(unsigned page)
{ static const unsigned counts[]={4u,3u,6u,4u,5u}; return page<=4u?counts[page]:0u; }
static const char *Result(HWTestResult result)
{
  static const char *const names[]={"未测试","测试中","通过","失败","已停止"};
  return (unsigned)result<5u?names[result]:"未知";
}
static void Rect(const DisplaySurface *s,unsigned x,unsigned y,unsigned w,unsigned h,uint16_t color)
{
  if(x>=s->width || y>=s->height) return;
  if(w>s->width-x) w=s->width-x;
  if(h>s->height-y) h=s->height-y;
  for(unsigned r=y;r<y+h;++r) for(unsigned c=x;c<x+w;++c) DisplaySurface_Pixel(s,c,r,color);
}
static void Text(const DisplaySurface *s,unsigned x,unsigned y,unsigned width,const char *text,uint16_t color)
{ (void)UiText_Draw(s,x,y,width,text,color); }
static void Line(const DisplaySurface *s,unsigned row,const char *text,uint16_t color)
{ Text(s,250u,124u+row*25u,694u,text,color); }
static void Temperature(char *line,size_t size,const char *name,const HWTestNTC *n)
{
  static const char *const faults[]={"估算","疑似短路","疑似开路","超出范围","采样失败"};
  if(!n->valid || n->condition!=0u) {
    unsigned condition=n->valid && n->condition<=4u?n->condition:4u;
    (void)snprintf(line,size,"%s：%s ADC %u",name,faults[condition],(unsigned)n->raw);
  } else {
    int32_t v=n->temperature10;
    uint32_t a=v<0?(uint32_t)(-(int64_t)v):(uint32_t)v;
    (void)snprintf(line,size,"%s %s%lu.%lu℃ ADC %u",name,v<0?"-":"",(unsigned long)(a/10u),(unsigned long)(a%10u),(unsigned)n->raw);
  }
}
static void Hex(char *line,size_t size,const uint8_t *bytes,unsigned count)
{
  size_t used=0u;
  for(unsigned i=0u;i<count && used+4u<=size;++i) {
    int n=snprintf(line+used,size-used,"%02X ",bytes[i]);
    if(n!=3) break;
    used+=3u;
  }
  if(size) line[used]='\0';
}
static void Overview(const BoardTest *s,const DisplaySurface *d,const HWTestIO *io,BoardTest_Buzzer b)
{
  char line[128];
  static const char *const titles[]={"系统与存储","传感器","通信与输出"};
  for(unsigned col=0u;col<3u;++col) {
    unsigned x=12u+col*318u;
    Text(d,x,96u,302u,titles[col],0x07FFu);
    for(unsigned row=0u;row<8u;++row) {
      uint16_t color=0xFFFFu;
      if(col==0u) switch(row) {
        case 0u: (void)snprintf(line,sizeof line,"内存%s：%s",s->memory_full?"完整":"快速",s->sdram_pass?"通过":"失败"); color=s->sdram_pass?0x07E0u:0xF800u; break;
        case 1u: (void)snprintf(line,sizeof line,"内存耗时 %lums",(unsigned long)s->memory_ms); break;
        case 2u: (void)snprintf(line,sizeof line,"首帧提交 %lums",(unsigned long)s->first_frame_ms); break;
        case 3u: (void)snprintf(line,sizeof line,"显示桥 %04X %s",s->bridge_id,s->bridge_pass?"正常":"失败"); break;
        case 4u: (void)snprintf(line,sizeof line,"屏初始化：%s",s->panel_init?"已发送":"失败"); break;
        case 5u: (void)snprintf(line,sizeof line,"显示错误 %lu",(unsigned long)s->display_errors); color=s->display_errors?0xF800u:0x07E0u; break;
        case 6u: (void)snprintf(line,sizeof line,"外部存储：%s",HWFlash_ResultName(io->flash.result)); break;
        default: (void)snprintf(line,sizeof line,"蜂鸣 %lu次 丢弃%lu",(unsigned long)b.started,(unsigned long)b.dropped); break;
      } else if(col==1u) switch(row) {
        case 0u: Temperature(line,sizeof line,"温度一",&io->ntc[0]); break;
        case 1u: Temperature(line,sizeof line,"温度二",&io->ntc[1]); break;
        case 2u: (void)snprintf(line,sizeof line,"水压：待确认量程"); color=0xFFE0u; break;
        case 3u: (void)snprintf(line,sizeof line,"流量脉冲 %lu",(unsigned long)io->flow_pulses); break;
        case 4u: (void)snprintf(line,sizeof line,"频率 %lu.%03luHz",(unsigned long)(io->flow_millihz/1000u),(unsigned long)(io->flow_millihz%1000u)); break;
        case 5u: (void)snprintf(line,sizeof line,"雷达：%s 变化%lu",(s->levels&1u)?"高":"低",(unsigned long)io->radar_events); break;
        case 6u: (void)snprintf(line,sizeof line,"流量供电：%s",io->flow_power?"已开启":"已关闭"); break;
        default: (void)snprintf(line,sizeof line,"温度、流量尚未标定"); color=0xFFE0u; break;
      } else switch(row) {
        case 0u: (void)snprintf(line,sizeof line,"U5 本地：%s",Result(io->lora.state)); break;
        case 1u: (void)snprintf(line,sizeof line,"U5 无线：等待对端"); color=0xFFE0u; break;
        case 2u: (void)snprintf(line,sizeof line,"H863 接收 %lu字节",(unsigned long)io->uart_rx[2]); break;
        case 3u: (void)snprintf(line,sizeof line,"语音 接收 %lu字节",(unsigned long)io->uart_rx[3]); break;
        case 4u: (void)snprintf(line,sizeof line,"TDS 接收 %lu字节",(unsigned long)io->uart_rx[4]); break;
        case 5u: (void)snprintf(line,sizeof line,"泵与阀：动作未开放"); color=0xFFE0u; break;
        case 6u: (void)snprintf(line,sizeof line,"泵指令%s 阀指令%s",(s->levels&8u)?"开":"关",(s->levels&16u)?"开":"关"); break;
        default: {
          uint32_t drops=0u; for(unsigned i=0u;i<5u;++i) drops+=io->uart_drops[i];
          (void)snprintf(line,sizeof line,"串口丢弃 %lu字节",(unsigned long)drops); color=drops?0xF800u:0xFFFFu; break;
        }
      }
      Text(d,x,121u+row*25u,302u,line,color);
    }
  }
  Rect(d,320u,94u,1u,224u,0x7BEFu); Rect(d,638u,94u,1u,224u,0x7BEFu);
  for(unsigned i=0u;i<4u;++i) {
    unsigned x=12u+i*237u;
    Rect(d,x,323u,225u,24u,s->selection[0]==i?0x03E0u:0x2104u);
    (void)snprintf(line,sizeof line,"%u %s",i+1u,pages[i+1u]);
    Text(d,x+6u,323u,213u,line,0xFFFFu);
  }
}
static void Receive(const DisplaySurface *d,const HWTestIO *io,unsigned index,uint32_t tick)
{
  char line[160];
  const HWTestRxData *rx=&io->rx[index];
  (void)snprintf(line,sizeof line,"接收 %lu字节   错误 %lu   丢弃 %lu",(unsigned long)io->uart_rx[index],(unsigned long)io->uart_errors[index],(unsigned long)io->uart_drops[index]); Line(d,0u,line,0xFFFFu);
  Line(d,1u,"115200 8N1   自动显示接收内容",0xC618u);
  if(rx->size==0u) { Line(d,2u,"等待接收数据",0xFFE0u); return; }
  unsigned n=rx->size>HWTEST_RX_DISPLAY?HWTEST_RX_DISPLAY:rx->size;
  (void)snprintf(line,sizeof line,"当前内容（十六进制），%lums前更新",(unsigned long)(tick-rx->updated_tick)); Line(d,2u,line,0x07FFu);
  for(unsigned row=0u;row<3u;++row) {
    unsigned begin=row*16u;
    unsigned count=n>begin?n-begin:0u; if(count>16u) count=16u;
    Hex(line,sizeof line,rx->bytes+begin,count); Line(d,3u+row,line,0xFFFFu);
  }
  char text[HWTEST_RX_DISPLAY+1u];
  for(unsigned i=0u;i<n;++i) text[i]=rx->bytes[i]>=32u && rx->bytes[i]<=126u?(char)rx->bytes[i]:'.';
  text[n]='\0'; Line(d,6u,text,0xC618u);
  if(rx->omitted) (void)snprintf(line,sizeof line,"本段另有%lu字节未显示",(unsigned long)rx->omitted);
  else (void)snprintf(line,sizeof line,"新数据覆盖旧内容，非文本以点号显示");
  Line(d,7u,line,0xFFE0u);
}
static void Details(const BoardTest *s,const DisplaySurface *d,const HWTestIO *io,BoardTest_Buzzer b,uint32_t tick)
{
  unsigned page=s->page,item=s->selection[page]; char line[160];
  Text(d,12u,96u,220u,pages[page],0x07FFu);
  for(unsigned i=0u;i<HWTestPages_ItemCount(page);++i) {
    Rect(d,12u,124u+i*31u,222u,27u,i==item?0x03E0u:0x2104u);
    Text(d,18u,125u+i*31u,210u,items[page-1u][i],0xFFFFu);
  }
  Rect(d,242u,94u,1u,250u,0x7BEFu); Text(d,250u,96u,694u,items[page-1u][item],0x07FFu);
  if(page==1u) switch(item) {
    case 0u:
      (void)snprintf(line,sizeof line,"内存%s检查：%s，耗时%lums",s->memory_full?"完整":"快速",s->sdram_pass?"通过":"失败",(unsigned long)s->memory_ms); Line(d,0u,line,s->sdram_pass?0x07E0u:0xF800u);
      (void)snprintf(line,sizeof line,"首帧提交：%lums（软件记录）",(unsigned long)s->first_frame_ms); Line(d,1u,line,0xFFFFu);
      (void)snprintf(line,sizeof line,"显示桥 %04X，显示错误 %lu",s->bridge_id,(unsigned long)s->display_errors); Line(d,2u,line,0xFFFFu);
      Line(d,4u,"默认快速检查，保留双帧缓冲校验",0xC618u);
      Line(d,5u,"按住设置键重新上电：完整内存与屏诊断",0xFFE0u);
      Line(d,6u,"显示是否正常，请观察实际画面",0xC618u); break;
    case 1u: {
      const HWFlashInfo *f=&io->flash;
      (void)snprintf(line,sizeof line,"W25Q128 16MiB 编号 %02X %02X %02X",f->id[0],f->id[1],f->id[2]); Line(d,0u,line,0xFFFFu);
      (void)snprintf(line,sizeof line,"测试区 E00000~FFFFFF 状态 %02X/%02X",f->sr1,f->sr2); Line(d,1u,line,0xC618u);
      (void)snprintf(line,sizeof line,"%s %lu%%",HWFlash_PhaseName(f->phase),(unsigned long)(f->total ? (uint64_t)f->done*100u/f->total : 0u)); Line(d,2u,line,0x07FFu);
      (void)snprintf(line,sizeof line,"本轮：%s 耗时 %lu.%lus",HWFlash_ResultName(f->result),(unsigned long)(f->elapsed_ms/1000u),(unsigned long)(f->elapsed_ms%1000u/100u)); Line(d,3u,line,f->result==FLASH_FAIL?0xF800u:0xFFFFu);
      if(f->result==FLASH_FAIL) {
        (void)snprintf(line,sizeof line,"错误：%s",f->error?f->error:"未知"); Line(d,4u,line,0xF800u);
        if(f->mismatch) (void)snprintf(line,sizeof line,"地址 %06lX 预期 %02X 实际 %02X",(unsigned long)f->bad_address,f->expected,f->actual);
        else (void)snprintf(line,sizeof line,"地址 %06lX 总线 %s",(unsigned long)f->bad_address,SpiNor_ResultName(f->transport));
        Line(d,5u,line,0xFFE0u);
      } else {
        (void)snprintf(line,sizeof line,"进度 %lu/%luKiB CRC %08lX",(unsigned long)(f->done/1024u),(unsigned long)(f->total/1024u),(unsigned long)f->crc); Line(d,4u,line,0xFFFFu);
        Line(d,5u,"全零等跨页图案 + 1MiB模拟包",0xC618u);
      }
      (void)snprintf(line,sizeof line,"上电：%s",HWFlash_RetentionName(f->retention)); Line(d,6u,line,f->retention==RET_PASS?0x07E0u:0xFFE0u);
      Line(d,7u,f->result==FLASH_RUNNING?"设置或换项：停止，等待当前擦写结束":f->ready?"确认开始擦写；通过后断电重启核对":"上电只读检查中或故障，禁止擦写",0x07FFu);
      break;
    }
    default:
      Line(d,0u,"按确认：开始八种图案，每页四秒",0x07FFu);
      Line(d,1u,"白、黑、红、绿、蓝、彩条、棋盘格、边框",0xFFFFu);
      Line(d,3u,"设置：退出图案；电源：停止并返回总览",0xC618u); break;
  }
  else if(page==2u) switch(item) {
    case 0u:
      Line(d,0u,"顶部显示五个按键的状态与累计次数",0xFFFFu);
      Line(d,1u,"每次按下，记录日志并蜂鸣一次",0x07FFu);
      Line(d,2u,"长按不连发，松开后可再次触发",0xC618u); break;
    case 1u: case 2u:
      Temperature(line,sizeof line,item==1u?"温度一":"温度二",&io->ntc[item-1u]); Line(d,0u,line,0xFFFFu);
      Line(d,2u,"加热对应探头，观察数值变化",0x07FFu);
      Line(d,3u,"温度为估算值，尚未标定",0xFFE0u); break;
    case 3u:
      Line(d,0u,"待确认传感器量程与输出电压",0xFFE0u);
      Line(d,1u,"本版暂不采样水压",0xFFFFu); break;
    case 4u:
      (void)snprintf(line,sizeof line,"累计脉冲 %lu，频率 %lu.%03luHz",(unsigned long)io->flow_pulses,(unsigned long)(io->flow_millihz/1000u),(unsigned long)(io->flow_millihz%1000u)); Line(d,0u,line,0xFFFFu);
      (void)snprintf(line,sizeof line,"传感器供电：%s，剩余%lu秒",io->flow_power?"开启":"关闭",(unsigned long)((io->flow_remaining_ms+999u)/1000u)); Line(d,1u,line,0xFFFFu);
      Line(d,3u,"按确认：开关供电，三十秒自动关闭",0x07FFu);
      Line(d,4u,"设置或电源键停止，流量尚未标定",0xFFE0u); break;
    default:
      (void)snprintf(line,sizeof line,"当前电平：%s，变化次数 %lu",(s->levels&1u)?"高":"低",(unsigned long)io->radar_events); Line(d,0u,line,0xFFFFu);
      Line(d,2u,"靠近、离开，观察电平和次数",0x07FFu);
      Line(d,3u,"雷达还会影响硬件背光控制",0xC618u); break;
  }
  else if(page==3u) switch(item) {
    case 0u:
      (void)snprintf(line,sizeof line,"蜂鸣已启动 %lu次，丢弃 %lu次",(unsigned long)b.started,(unsigned long)b.dropped); Line(d,0u,line,0xFFFFu);
      Line(d,2u,"按任意键：蜂鸣一次，请听实际声音",0x07FFu); break;
    case 1u:
      (void)snprintf(line,sizeof line,"流量供电：%s，剩余%lu秒",io->flow_power?"开启":"关闭",(unsigned long)((io->flow_remaining_ms+999u)/1000u)); Line(d,0u,line,0xFFFFu);
      Line(d,2u,"按确认：开关供电，三十秒自动关闭",0x07FFu);
      Line(d,3u,"设置、电源或换项后停止",0xC618u); break;
    case 2u:
      Line(d,0u,"本版未开放泵、阀动作",0xFFE0u);
      Line(d,2u,"默认关闭，待确认负载与水路后单独测试",0xFFFFu); break;
    default:
      Line(d,0u,"观察背光亮度是否稳定",0x07FFu);
      Line(d,2u,"本版不调光，雷达也可影响背光",0xC618u); break;
  }
  else if(item==1u) {
    const HWTestLoRa *l=&io->lora;
    (void)snprintf(line,sizeof line,"本地查询：%s，成功 %lu/%lu",Result(l->state),(unsigned long)l->ok,(unsigned long)l->attempts); Line(d,0u,line,0xFFFFu);
    (void)snprintf(line,sizeof line,"超时 %lu，错误 %lu；无线等待对端",(unsigned long)l->timeouts,(unsigned long)l->errors); Line(d,1u,line,0xFFE0u);
    if(l->config_valid) (void)snprintf(line,sizeof line,"地址 %02X%02X，网络 %02X，信道 %u",l->config[0],l->config[1],l->config[2],l->config[5]);
    else (void)snprintf(line,sizeof line,"尚未读到配置");
    Line(d,2u,line,0xFFFFu);
    Line(d,3u,"当前接收内容（十六进制）：",0xC618u);
    unsigned n=io->rx[1].size>16u?16u:io->rx[1].size;
    Hex(line,sizeof line,io->rx[1].bytes,n); Line(d,4u,n?line:"等待接收数据",0xFFFFu);
    Line(d,6u,"按确认：二十轮只读查询；设置或电源停止",0x07FFu);
    Line(d,7u,"只读本地参数，不代表无线收发通过",0xFFE0u);
  } else Receive(d,io,item,tick);
}
bool HWTestPages_Draw(const BoardTest *s,volatile uint16_t *pixels,size_t capacity,uint32_t tick)
{
  DisplaySurface d;
  if(s==NULL || s->page>4u || s->selection[s->page]>=HWTestPages_ItemCount(s->page) ||
     !DisplaySurface_Init(&d,pixels,capacity,(DisplayRotation)H863_DISPLAY_ROTATION)) return false;
  if(s->patterns) {
    if(s->pattern>=8u || !DisplayTest_DrawOriented(pixels,capacity,patterns[s->pattern],(DisplayRotation)H863_DISPLAY_ROTATION)) return false;
    Rect(&d,0u,0u,960u,28u,0x0841u);
    char label[128]; (void)snprintf(label,sizeof label,"屏幕测试 " H863_FIRMWARE_VERSION "  %u/8 %s  每页四秒  设置退出",s->pattern+1u,pattern_names[s->pattern]);
    Text(&d,12u,2u,936u,label,0xFFFFu); return true;
  }
  for(size_t i=0u;i<DISPLAY_NATIVE_FRAME_BYTES/2u;++i) pixels[i]=0x0841u;
  BoardTest_Buzzer b=BoardTest_GetBuzzer(); const HWTestIO *io=HWTestIO_Get();
  uint16_t border=s->display_errors || !b.ready || b.dropped?0xF800u:0x07E0u;
  Rect(&d,0u,0u,960u,3u,border); Rect(&d,0u,397u,960u,3u,border);
  Rect(&d,0u,0u,3u,400u,border); Rect(&d,957u,0u,3u,400u,border);
  Text(&d,12u,8u,300u,"硬件测试 " H863_FIRMWARE_VERSION,0xFFFFu);
  Text(&d,330u,8u,360u,pages[s->page],0x07FFu);
  char line[160]; (void)snprintf(line,sizeof line,"运行 %lu秒",(unsigned long)(tick/1000u)); Text(&d,710u,8u,234u,line,0x07FFu);
  for(unsigned i=0u;i<5u;++i) {
    unsigned x=12u+i*189u; Rect(&d,x,37u,178u,54u,s->keys[i].down?0x03E0u:0x2104u);
    (void)snprintf(line,sizeof line,"%s：%s",key_names[i],s->keys[i].down?"按下":"松开"); Text(&d,x+5u,39u,168u,line,0xFFFFu);
    (void)snprintf(line,sizeof line,"次数 %lu",(unsigned long)s->keys[i].presses); Text(&d,x+5u,63u,168u,line,0xC618u);
  }
  if(s->page==0u) Overview(s,&d,io,b); else Details(s,&d,io,b,tick);
  Rect(&d,12u,350u,936u,1u,0x7BEFu);
  (void)snprintf(line,sizeof line,"最近按键：%s  %s",s->last_key<5u?key_names[s->last_key]:"无",s->event);
  Text(&d,12u,351u,936u,line,0xFFE0u);
  Text(&d,12u,375u,936u,"上/下：选择   确认：进入或测试   设置：返回   电源：停止",0xC618u);
  return true;
}
