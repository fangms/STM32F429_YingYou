#include "h863_protocol.h"
#include <stdio.h>
#include <string.h>
#include <limits.h>

static const char *const services[]={"switch","temperature","OperationTime","zeroColdSwitch","commonFaultDetection"};
const char *H863_Service(unsigned i){return i<H863_SERVICE_COUNT?services[i]:NULL;}
static bool Send(H863Protocol *p,const char *s)
{if(p->cb.send(p->cb.context,s,strlen(s)))return true;++p->tx_errors;return false;}
static unsigned Days(unsigned y,unsigned m)
{
  static const unsigned days[]={31,28,31,30,31,30,31,31,30,31,30,31};
  return days[m-1u]+(m==2u&&y%4u==0u&&(y%100u!=0u||y%400u==0u));
}
static void Clock(H863Protocol *p,uint32_t now)
{
  uint32_t delta=now-p->clock_at;p->clock_at=now;
  if(!p->date.valid)return;
  uint32_t seconds=delta/1000u;
  p->clock_remainder+=delta%1000u;seconds+=p->clock_remainder/1000u;p->clock_remainder%=1000u;
  uint32_t day_seconds=p->date.hour*3600u+p->date.minute*60u+p->date.second+seconds;
  uint32_t days=day_seconds/86400u;day_seconds%=86400u;
  p->date.hour=day_seconds/3600u;p->date.minute=(day_seconds/60u)%60u;p->date.second=day_seconds%60u;
  while(days--){if(++p->date.day>Days(p->date.year,p->date.month)){p->date.day=1u;if(++p->date.month>12u){p->date.month=1u;++p->date.year;}}}
  if(p->date.year>2099u)p->date.valid=false;
}
static bool UInt(const char *s,uint32_t *value)
{
  if(!s||!*s)return false;
  uint32_t n=0u;
  for(;*s;++s){if(*s<'0'||*s>'9'||n>(UINT32_MAX-(unsigned)(*s-'0'))/10u)return false;n=n*10u+(unsigned)(*s-'0');}
  *value=n;return true;
}
static void Time(H863Protocol *p,const char *s,uint32_t now)
{
  p->time_wait=false;p->time_at=now;
  if(strlen(s)!=15u||s[8]!=',')return;
  for(unsigned i=0;i<15u;++i)if(i!=8u&&(s[i]<'0'||s[i]>'9'))return;
  unsigned y=0u;for(unsigned i=0;i<4u;++i)y=y*10u+(unsigned)(s[i]-'0');
  unsigned m=(unsigned)(s[4]-'0')*10u+(unsigned)(s[5]-'0');
  unsigned d=(unsigned)(s[6]-'0')*10u+(unsigned)(s[7]-'0');
  unsigned h=(unsigned)(s[9]-'0')*10u+(unsigned)(s[10]-'0');
  unsigned min=(unsigned)(s[11]-'0')*10u+(unsigned)(s[12]-'0');
  unsigned sec=(unsigned)(s[13]-'0')*10u+(unsigned)(s[14]-'0');
  if(y<2000u||y>2099u||m<1u||m>12u||d<1u||d>Days(y,m)||h>23u||min>59u||sec>59u)return;
  p->date=(H863Date){y,m,d,h,min,sec,true};p->clock_at=now;p->clock_remainder=0u;
}
static void Session(H863Protocol *p,uint32_t now)
{
  p->configured=p->over=p->cloud=p->router=false;
  p->status=p->ble=UINT_MAX;p->config_pending=p->config_wait=false;
  p->report_wait=p->time_wait=p->time_pending=false;
  p->config_at=now;memset(p->reported,0,sizeof p->reported);
}
void H863_Init(H863Protocol *p,const H863Callbacks *cb,const char *config,uint32_t now)
{
  *p=(H863Protocol){.cb=*cb,.config=config,.clock_at=now,.observed_checksum=UINT32_MAX};
  p->config_length=strlen(config);
  for(size_t i=0;i<p->config_length;++i)p->checksum=(p->checksum+(uint8_t)config[i])&255u;
  Session(p,now);
  /* Only a module POWERON notification starts configuration; no timed fallback. */
}
static void ConfigFailed(H863Protocol *p,uint32_t now)
{
  ++p->config_failures;
  p->configured=p->over=p->config_wait=p->config_pending=false;
  p->config_at=now;
  /* Wait for another module POWERON; never restart it or resend on a timer. */
}
static bool Sid(const char *s,size_t n)
{
  if(n==0u||n>=64u)return false;
  for(size_t i=0;i<n;++i)if(!((s[i]>='a'&&s[i]<='z')||(s[i]>='A'&&s[i]<='Z')||(s[i]>='0'&&s[i]<='9')||s[i]=='_'))return false;
  return true;
}
static void Property(H863Protocol *p,char *args,bool put)
{
  char *comma=strchr(args,',');char *payload=NULL;
  if(comma){*comma=0;payload=comma+1;}
  if(!Sid(args,strlen(args))){++p->malformed;return;}
  if(payload&&(!strcmp(payload,"SUCCESS")||!strcmp(payload,"FAIL"))){
    ++p->replies;
    if(!strcmp(payload,"FAIL"))for(unsigned i=0;i<H863_SERVICE_COUNT;++i)if(!strcmp(args,services[i]))p->reported[i][0]=0;
    return;
  }
  if((put&&(!payload||payload[0]!='{'))||(!put&&payload)){++p->malformed;return;}
  if(!p->configured)return;
  char body[H863_PAYLOAD_MAX]={0},line[H863_PAYLOAD_MAX+96u];
  bool available=p->cb.property(p->cb.context,args,put?payload:NULL,body,sizeof body);
  if(!available){++p->unavailable;strcpy(body,"{}");}
  int n=snprintf(line,sizeof line,"AT+HILINK%sCHAR=%s,%s\r\n",put?"PUT":"GET",args,body);
  if(n>0&&(size_t)n<sizeof line)(void)Send(p,line);
}
static void Line(H863Protocol *p,uint32_t now)
{
  char *s=p->line;uint32_t n;
  ++p->lines;
  if(!strcmp(s,"AT+POWERON")){++p->powerons;Session(p,now);p->config_pending=true;return;}
  if(!strncmp(s,"AT+HILINKCONFIG=",16u)){
    const char *result=s+16u;
    if(!p->config_wait)return;
    const char *comma=strchr(result,',');
    if(comma&&UInt(comma+1u,&n))p->observed_checksum=n;
    if(!strncmp(result,"OK,",3u)&&UInt(result+3u,&n)&&n==p->checksum){p->configured=true;p->config_wait=false;}
    else ConfigFailed(p,now);
    return;
  }
  if(!strncmp(s,"AT+HILINKSTATUS=",16u)){
    if(!UInt(s+16u,&n)){++p->malformed;return;}p->status=n;
    if(n>25u){p->cloud=false;return;}
    if(n==1u){if(!p->cloud){p->time_pending=true;memset(p->reported,0,sizeof p->reported);}p->cloud=p->router=true;}
    else if(n==8u){p->router=true;p->cloud=false;}
    else if(n==9u){p->cloud=false;}
    else if(n<=7u||n==10u||n==12u||n==13u||n==14u||n==15u||n==23u||n==25u){
      p->cloud=false;p->report_wait=false;if(n!=0u&&n!=2u&&n!=9u&&n!=25u)p->router=false;
    }
    return;
  }
  if(!strncmp(s,"AT+BLESTATUS=",13u)){
    if(UInt(s+13u,&n)){p->ble=n;if(n==262u)p->cloud=false;}
    else ++p->malformed;
    return;
  }
  if(!strcmp(s,"AT+HILINKOVER")){if(p->configured){p->over=true;p->time_pending=true;memset(p->reported,0,sizeof p->reported);}return;}
  if(!strncmp(s,"AT+HILINKGETCHAR=",17u)){Property(p,s+17u,false);return;}
  if(!strncmp(s,"AT+HILINKPUTCHAR=",17u)){Property(p,s+17u,true);return;}
  if(!strncmp(s,"AT+HILINKREPORT=",16u)){
    char *comma=strchr(s+16u,',');
    if(comma&&p->report_wait){*comma=0;
      if(!strcmp(s+16u,services[p->report_index])){
        if(!strcmp(comma+1u,"SUCCESS")){strcpy(p->reported[p->report_index],p->report_payload);p->report_wait=false;p->report_retries=0u;}
        else if(!strcmp(comma+1u,"FAIL")){p->report_at=now-2000u;}
      }
    }
    ++p->replies;return;
  }
  if(!strncmp(s,"AT+TIME=",8u)){Time(p,s+8u,now);return;}
  if(!strcmp(s,"AT+OTAENABLE")){p->ota_pending=true;return;}
  if(!strncmp(s,"AT+OTASTART=",12u)||!strncmp(s,"AT+OTADATA=",11u)||!strncmp(s,"AT+OTAEND",9u)){
    p->ota_error_pending=true;return;
  }
  if(!strcmp(s,"AT+APPDELTEDEVICE")){Session(p,now);p->deleted=true;return;}
  /* Unknown lines and acknowledgements never generate a reply loop. */
}
void H863_LostInput(H863Protocol *p){p->discard=true;p->used=0u;p->cr=false;++p->malformed;}
void H863_Feed(H863Protocol *p,const uint8_t *data,size_t n,uint32_t now)
{
  Clock(p,now);
  for(size_t i=0;i<n;++i){uint8_t c=data[i];
    if(c=='\n'){
      if(p->cr&&!p->discard&&p->used){p->line[p->used]=0;Line(p,now);}
      else if(!p->cr)++p->malformed;
      p->discard=false;p->used=0u;p->cr=false;continue;
    }
    if(c=='\r'){if(p->cr)p->discard=true;p->cr=true;continue;}
    if(p->cr||c<32u||c>126u){p->discard=true;p->used=0u;}
    p->cr=false;
    if(p->discard)continue;
    if(p->used+1u>=sizeof p->line){H863_LostInput(p);continue;}
    p->line[p->used++]=(char)c;
  }
}
void H863_Poll(H863Protocol *p,uint32_t now,bool reports)
{
  Clock(p,now);
  if(p->ota_pending){if(Send(p,"AT+OTAENABLE=0\r\n"))p->ota_pending=false;return;}
  if(p->ota_error_pending){if(Send(p,"AT+OTAERR=1\r\n"))p->ota_error_pending=false;return;}
  if(p->config_pending){
    if(p->config_length<18u||p->config_length>2048u||strcmp(p->config+p->config_length-2u,"\r\n")){p->config_pending=false;++p->malformed;return;}
    if(p->cb.send(p->cb.context,p->config,p->config_length)){p->config_pending=false;p->config_wait=true;p->config_at=now;}
    return;
  }
  if(p->config_wait&&now-p->config_at>=5000u){++p->config_timeouts;ConfigFailed(p,now);return;}
  if(!p->configured)return;
  if(p->time_wait&&now-p->time_at>=3000u)p->time_wait=false;
  if(p->cloud&&!p->time_wait&&(p->time_pending||now-p->time_at>=(p->date.valid?3600000u:60000u))){
    if(Send(p,"AT+TIME\r\n")){p->time_pending=false;p->time_wait=true;p->time_at=now;}return;
  }
  if(!reports||!p->over||!p->cloud)return;
  if(p->report_wait){
    if(now-p->report_at<2000u)return;
    if(++p->report_retries>=3u){++p->report_failures;strcpy(p->reported[p->report_index],p->report_payload);p->report_wait=false;p->report_retries=0u;return;}
    p->report_wait=false;
  }else if(now-p->report_at<1000u)return;
  for(unsigned i=0;i<H863_SERVICE_COUNT;++i){
    char body[H863_PAYLOAD_MAX]={0};
    if(!p->cb.property(p->cb.context,services[i],NULL,body,sizeof body)||!strcmp(body,p->reported[i]))continue;
    char line[H863_PAYLOAD_MAX+96u];int n=snprintf(line,sizeof line,"AT+HILINKREPORT=%s,%s\r\n",services[i],body);
    if(n>0&&(size_t)n<sizeof line&&Send(p,line)){
      if(i!=p->report_index||strcmp(body,p->report_payload))p->report_retries=0u;
      p->report_index=i;strcpy(p->report_payload,body);p->report_wait=true;p->report_at=now;
    }
    break;
  }
}
static void Space(const char **s){while(**s==' '||**s=='\t')++*s;}
bool H863_IntegerProperty(const char *s,const char *key,int32_t *out)
{
  if(!s||!key||!out)return false;
  Space(&s);if(*s++!='{')return false;Space(&s);if(*s++!='"')return false;
  size_t n=strlen(key);if(strncmp(s,key,n)||s[n]!='"')return false;s+=n+1u;
  Space(&s);if(*s++!=':')return false;Space(&s);
  bool negative=*s=='-';if(negative)++s;
  if(*s<'0'||*s>'9')return false;
  if(*s=='0'&&s[1]>='0'&&s[1]<='9')return false;
  uint32_t number=0u,limit=negative?2147483648u:2147483647u;
  while(*s>='0'&&*s<='9'){unsigned d=(unsigned)(*s++-'0');if(number>(limit-d)/10u)return false;number=number*10u+d;}
  Space(&s);if(*s++!='}')return false;Space(&s);if(*s)return false;
  *out=negative?(number==2147483648u?INT32_MIN:-(int32_t)number):(int32_t)number;return true;
}
