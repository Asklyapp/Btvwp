#ifndef BB_KIT_H
#define BB_KIT_H
#include "types.h"
/* Blueberry UI kit (ui/kit/kit.c): the look of Blueberry OS as ready-made parts, so every app looks like it belongs.
   Everything draws through PLOT into the current target (apps: the layer the framework gives them), all sizes in pixels.
   Use U (1% of the screen width) for sizes so it looks the same on every screen. */

/* ---- colours (light theme) */
#define KIT_BLUE    0x007AFF
#define KIT_RED     0xFF3B30
#define KIT_GREEN   0x34C759
#define KIT_LABEL   0x000000
#define KIT_LABEL2  0x8E8E93      /* secondary text */
#define KIT_FILL    0xEEEEF0      /* search field, segmented control, keypad keys */
#define KIT_BAND    0xF4F4F6      /* section header band */
#define KIT_LINE    0xD9D9DD      /* separators */

/* ---- glyphs (24 x 24 designs, drawn at any size) */
enum{KIT_STAR,KIT_CLOCK,KIT_PERSON,KIT_KEYPAD,KIT_SEARCH,KIT_PHONE,KIT_BACKSPACE,KIT_INFO};
void kit_glyph(int glyph,float cx,float cy,float size,u32 colour,int alpha);

/* ---- text. f: 0 = semibold, 1 = bold. y is the vertical CENTRE of the line (capital letters), not the baseline */
float kit_text_w(int f,float size,const char*s);
void kit_text(int f,float size,float x,float cy,const char*s,u32 c,int a);     /* left edge at x   */
void kit_text_r(int f,float size,float x,float cy,const char*s,u32 c,int a);   /* right edge at x  */
void kit_text_c(int f,float size,float x,float cy,const char*s,u32 c,int a);   /* centred on x     */
void kit_title(float cy,const char*s);                                        /* large page title ("Contacts") */

/* ---- parts */
void kit_shadow(float x,float y,float w,float h,float r,int strength);
void kit_hairline(float x0,float x1,float y);
void kit_avatar(float cx,float cy,float r,const char*name);                    /* grey circle with the initials of name */
void kit_search_field(float x,float y,float w,float h,const char*placeholder);
void kit_segmented(float x,float y,float w,float h,const char*const*labels,int n,int sel);
int  kit_segmented_hit(float x,float y,float w,float h,int n,float tx,float ty);   /* segment under a point, -1 for none */
void kit_round_key(float cx,float cy,float r,const char*big,const char*small,int pressed);   /* keypad key */
void kit_round_button(float cx,float cy,float r,u32 colour,int glyph);         /* coloured circle with a white glyph (call button) */

/* ---- the floating navigation bar (pill-shaped, floats above the content, solid fill for now) */
typedef struct{const char*label;int glyph;}KitTab;
void kit_bar_draw(const KitTab*tabs,int n,int selected);
int  kit_bar_hit(int n,float tx,float ty);                                     /* tab under a point, -1 for none */
float kit_bar_top(void);                                                       /* y of the bar's top edge: content stops above this when it must stay visible */

/* ---- clipping: everything drawn between kit_clip() and kit_unclip() is cut at y0 / y1 (scrolling lists) */
void kit_clip(int y0,int y1);
void kit_unclip(void);
#endif
