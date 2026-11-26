#ifndef UI_TEXT_H
#define UI_TEXT_H
#include "display_surface.h"
#define UI_TEXT_HEIGHT 24u
/* UTF-8 UI font shared by future applications. No hardware or test dependency.
   Draws whole glyphs within max_width; invalid UTF-8/unknown glyphs use '?'. */
unsigned UiText_Draw(const DisplaySurface *surface,unsigned x,unsigned y,
                     unsigned max_width,const char *text,uint16_t color);
unsigned UiText_Width(const char *text);
bool UiText_HasGlyph(uint32_t codepoint);
#endif
