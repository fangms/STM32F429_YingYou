#include "product_graphics.h"
#include "product_graphics_data.h"
#include <limits.h>
static void (*service_hook)(void);
void AppGfx_SetService(void (*service)(void)){service_hook=service;}
void AppGfx_Service(void){if(service_hook)service_hook();}
#if defined(H863_UI_LAYOUT_CHECK)
#include <assert.h>
#include <stdio.h>
#define LayoutAssert(condition) assert(condition)
#else
#define LayoutAssert(condition) ((void)0)
#endif

/* Resources contain 4-bit coverage. Read the actual destination for transparent edges;
   no extra frame buffer, floating point, heap, or change to the physical scan. */
static uint16_t Blend(uint16_t bg,uint16_t fg,unsigned alpha)
{
  unsigned r=(((bg>>11)&31u)*(15u-alpha)+((fg>>11)&31u)*alpha+7u)/15u;
  unsigned g=(((bg>>5)&63u)*(15u-alpha)+((fg>>5)&63u)*alpha+7u)/15u;
  unsigned b=((bg&31u)*(15u-alpha)+(fg&31u)*alpha+7u)/15u;
  return (uint16_t)((r<<11)|(g<<5)|b);
}
static uint32_t Decode(const unsigned char **p)
{
  uint32_t c=*(*p)++;unsigned n;uint32_t min;
  if(c<128u)return c;
  if(c>=0xC2u&&c<=0xDFu){n=1u;min=0x80u;c&=31u;}
  else if(c>=0xE0u&&c<=0xEFu){n=2u;min=0x800u;c&=15u;}
  else if(c>=0xF0u&&c<=0xF4u){n=3u;min=0x10000u;c&=7u;}
  else return '?';
  for(unsigned i=0;i<n;++i){if((**p&0xC0u)!=0x80u)return '?';c=(c<<6)|(*(*p)++&63u);}
  return c<min||c>0x10FFFFu||(c>=0xD800u&&c<=0xDFFFu)?'?':c;
}
static const AppGlyph *Find(AppFont font,uint32_t code)
{
  unsigned lo=app_fonts[font].start,hi=lo+app_fonts[font].count;
  while(lo<hi){unsigned mid=lo+(hi-lo)/2u;if(app_glyphs[mid].code<code)lo=mid+1u;else hi=mid;}
  if(lo<app_fonts[font].start+app_fonts[font].count&&app_glyphs[lo].code==code)return &app_glyphs[lo];
  LayoutAssert(code=='?');
  return code=='?'?NULL:Find(font,'?');
}
static void Mask(const DisplaySurface *s,int x,int y,unsigned w,unsigned h,uint32_t offset,uint16_t color)
{
  for(unsigned r=0;r<h;++r){if(r%16u==0u)AppGfx_Service();for(unsigned c=0;c<w;++c){
    int px=x+(int)c,py=y+(int)r;if(px<0||py<0||(unsigned)px>=s->width||(unsigned)py>=s->height)continue;
    unsigned index=r*w+c,packed=app_coverage[offset+index/2u],a=index%2u?packed&15u:packed>>4;
    if(a){size_t dest=DisplaySurface_Index(s,(unsigned)px,(unsigned)py);s->pixels[dest]=a==15u?color:Blend(s->pixels[dest],color,a);}
  }}
}
unsigned AppGfx_Width(AppFont font,const char *text)
{
  if(text==NULL||(unsigned)font>=APP_FONT_COUNT)return 0u;
  unsigned width=0u;const unsigned char *p=(const unsigned char *)text;
  while(*p){const AppGlyph *g=Find(font,Decode(&p));if(!g)continue;if(UINT_MAX-width<g->advance)return UINT_MAX;width+=g->advance;}
  return width;
}
unsigned AppGfx_Text(const DisplaySurface *s,int x,int y,unsigned width,AppFont font,const char *text,uint16_t color)
{
  if(!s||!s->pixels||!text||(unsigned)font>=APP_FONT_COUNT)return 0u;
  unsigned used=0u;const unsigned char *p=(const unsigned char *)text;
  while(*p){const AppGlyph *g=Find(font,Decode(&p));if(!g)continue;
#if defined(H863_UI_LAYOUT_CHECK)
    if(g->advance>width-used)(void)fprintf(stderr,"UI overflow at %d,%d: width=%u text=%s\n",x,y,width,text);
#endif
    LayoutAssert(g->advance<=width-used);
    if(g->advance>width-used)break;
    LayoutAssert(x+(int)used+g->dx>=0&&y+g->dy>=0);
    LayoutAssert(x+(int)used+g->dx+g->w<=(int)s->width&&y+g->dy+g->h<=(int)s->height);
    Mask(s,x+(int)used+g->dx,y+g->dy,g->w,g->h,g->offset,color);used+=g->advance;
  }
  return used;
}
void AppGfx_Icon(const DisplaySurface *s,unsigned icon,int x,int y,uint16_t color,bool care)
{unsigned size=care?56u:48u;if(s&&s->pixels&&icon<APP_ICON_COUNT)Mask(s,x,y,size,size,app_icons[care?1u:0u][icon],color);}
void AppGfx_PortraitIcon(const DisplaySurface *s,unsigned icon,int x,int y,uint16_t color,bool care)
{
  unsigned size=care?48u:44u;
  if(!s||!s->pixels||icon>=7u)return;
  LayoutAssert(x>=0&&y>=0&&x+(int)size<=(int)s->width&&y+(int)size<=(int)s->height);
  Mask(s,x,y,size,size,app_portrait_icons[care?1u:0u][icon],color);
}
void AppGfx_Round(const DisplaySurface *s,int x,int y,unsigned w,unsigned h,unsigned radius,uint16_t color)
{
  if(!s||!s->pixels||!w||!h)return;
  if(radius>w/2u)radius=w/2u;
  if(radius>h/2u)radius=h/2u;
  int r=(int)radius;
  for(unsigned row=0;row<h;++row){if(row%16u==0u)AppGfx_Service();for(unsigned col=0;col<w;++col){
    int px=x+(int)col,py=y+(int)row;if(px<0||py<0||(unsigned)px>=s->width||(unsigned)py>=s->height)continue;
    int dx=(int)col<r?r-(int)col:((int)col>=(int)w-r?(int)col-((int)w-r-1):0);
    int dy=(int)row<r?r-(int)row:((int)row>=(int)h-r?(int)row-((int)h-r-1):0);
    if(dx*dx+dy*dy<=r*r)DisplaySurface_Pixel(s,(unsigned)px,(unsigned)py,color);
  }}
}
