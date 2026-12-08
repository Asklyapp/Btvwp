/* Phone app - Recents tab (All / Missed) */
#include "gfx.h"
#include "kit.h"
#include "phone.h"

#define LM (5.4f*U)
#define ROW (14.6f*U)
#define TOP (44.f*U)
static int missed_only;
static const char*const SEG[2]={"All","Missed"};
#define SEGX (sw*.5f-21.f*U)
#define SEGY (16.3f*U)
#define SEGW (42.f*U)
#define SEGH (7.4f*U)
void rec_draw(void){
  float oy=-ph_scroll[TAB_RECENTS]; int row=0;
  kit_clip((int)(14.f*U),sh);
  kit_text(0,4.4f*U,LM,20.f*U+oy,"Edit",KIT_BLUE,255);
  kit_segmented(SEGX,SEGY+oy,SEGW,SEGH,SEG,2,missed_only);
  kit_title(34.5f*U+oy,"Recents");
  for(int i=0;i<PH_NRECENTS;i++){
    const Recent*r=&PH_RECENTS[i]; if(missed_only&&!r->missed)continue;
    const Contact*c=&PH_CONTACTS[r->contact]; float t=TOP+row*ROW+oy,cy=t+ROW*.5f; row++;
    kit_text(0,4.5f*U,LM,cy-2.3f*U,c->name,r->missed?KIT_RED:KIT_LABEL,255);
    kit_glyph(KIT_PHONE,LM+1.7f*U,cy+2.9f*U,3.4f*U,KIT_LABEL2,255);
    kit_text(0,3.6f*U,LM+4.2f*U,cy+2.7f*U,c->label,KIT_LABEL2,255);
    kit_text_r(0,3.7f*U,sw-12.5f*U,cy,r->when,KIT_LABEL2,255);
    kit_glyph(KIT_INFO,sw-7.f*U,cy,5.6f*U,KIT_BLUE,255);
    kit_hairline(LM,sw,t+ROW);}
  ph_content_end=TOP+row*ROW;
  kit_unclip();}
int rec_tap(float x,float y){
  float oy=-ph_scroll[TAB_RECENTS];
  int s=kit_segmented_hit(SEGX,SEGY+oy,SEGW,SEGH,2,x,y);
  if(s>=0&&s!=missed_only){missed_only=s; ph_scroll[TAB_RECENTS]=0.f; return 1;}
  return 0;}
