#include "ui_text.h"
#if defined(H863_APP)
#include "product_font_data.h"
#else
#include "ui_font_data.h"
#endif
#include <limits.h>

static uint32_t Decode(const unsigned char **cursor)
{
  const unsigned char *p=*cursor;
  uint32_t code=*p++;
  if(code<0x80u) { *cursor=p; return code; }
  unsigned extra;
  uint32_t minimum;
  if(code>=0xC2u && code<=0xDFu) { extra=1u; minimum=0x80u; code&=0x1Fu; }
  else if(code>=0xE0u && code<=0xEFu) { extra=2u; minimum=0x800u; code&=0x0Fu; }
  else if(code>=0xF0u && code<=0xF4u) { extra=3u; minimum=0x10000u; code&=7u; }
  else { *cursor=p; return '?'; }
  for(unsigned i=0u;i<extra;++i) {
    if((*p&0xC0u)!=0x80u) { *cursor=p; return '?'; }
    code=(code<<6u)|(*p++&0x3Fu);
  }
  *cursor=p;
  return code<minimum || code>0x10FFFFu || (code>=0xD800u && code<=0xDFFFu) ? '?' : code;
}
static const UiFontGlyph *Find(uint32_t code)
{
  unsigned lo=0u,hi=sizeof ui_font_glyphs/sizeof ui_font_glyphs[0];
  while(lo<hi) {
    unsigned mid=lo+(hi-lo)/2u;
    if(ui_font_glyphs[mid].code<code) lo=mid+1u; else hi=mid;
  }
  return lo<sizeof ui_font_glyphs/sizeof ui_font_glyphs[0] && ui_font_glyphs[lo].code==code ? &ui_font_glyphs[lo]:NULL;
}
bool UiText_HasGlyph(uint32_t codepoint) { return Find(codepoint)!=NULL; }
unsigned UiText_Width(const char *text)
{
  if(text==NULL) return 0u;
  const unsigned char *p=(const unsigned char *)text;
  unsigned width=0u;
  while(*p) {
    const UiFontGlyph *g=Find(Decode(&p));
    if(g==NULL) g=Find('?');
    if(UINT_MAX-width<g->advance) return UINT_MAX;
    width+=g->advance;
  }
  return width;
}
unsigned UiText_Draw(const DisplaySurface *s,unsigned x,unsigned y,unsigned max_width,
                     const char *text,uint16_t color)
{
  if(s==NULL || s->pixels==NULL || text==NULL || x>=s->width || y>=s->height) return 0u;
  if(max_width>s->width-x) max_width=s->width-x;
  unsigned used=0u;
  const unsigned char *p=(const unsigned char *)text;
  while(*p) {
    const UiFontGlyph *g=Find(Decode(&p));
    if(g==NULL) g=Find('?');
    if(g->advance>max_width-used) break;
    for(unsigned r=0u;r<UI_TEXT_HEIGHT && r<s->height-y;++r)
      for(unsigned c=0u;c<g->advance;++c)
        if(ui_font_bitmap[g->offset+r*3u+c/8u]&(0x80u>>(c%8u)))
          DisplaySurface_Pixel(s,x+used+c,y+r,color);
    used+=g->advance;
  }
  return used;
}
