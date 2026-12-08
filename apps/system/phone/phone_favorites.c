/* Phone app - Favorites tab */
#include "gfx.h"
#include "kit.h"
#include "phone.h"

#define LM (5.4f*U)
#define ROW (14.6f*U)
#define TOP (44.f*U)
void fav_draw(void){
  float oy=-ph_scroll[TAB_FAVORITES];
  kit_clip((int)(14.f*U),sh);
  kit_text(0,4.4f*U,LM,20.f*U+oy,"Edit",KIT_BLUE,255);
  {float cx=sw-8.f*U,cy=20.f*U+oy,s=4.4f*U; rr(cx-s*.5f,cy-.3f*U,s,.6f*U,.3f*U,KIT_BLUE,255); rr(cx-.3f*U,cy-s*.5f,.6f*U,s,.3f*U,KIT_BLUE,255);}   /* + */
  kit_title(34.5f*U+oy,"Favorites");
  for(int i=0;i<PH_NFAVS;i++){
    const Contact*c=&PH_CONTACTS[PH_FAVS[i]]; float t=TOP+i*ROW+oy,cy=t+ROW*.5f;
    kit_text(0,4.5f*U,LM,cy-2.3f*U,c->name,KIT_LABEL,255);
    kit_text(0,3.6f*U,LM,cy+2.7f*U,c->label,KIT_LABEL2,255);
    kit_glyph(KIT_INFO,sw-7.f*U,cy,5.6f*U,KIT_BLUE,255);
    kit_hairline(LM,sw,t+ROW);}
  ph_content_end=TOP+PH_NFAVS*ROW;
  kit_unclip();}
int fav_tap(float x,float y){(void)x;(void)y;return 0;}   /* opening a favorite is not built yet */
