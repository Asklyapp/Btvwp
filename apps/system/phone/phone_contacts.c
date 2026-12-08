/* Phone app - Contacts tab: search field, "Me" card, alphabetical sections, index on the right */
#include "gfx.h"
#include "kit.h"
#include "phone.h"

#define LM (5.4f*U)
#define ROW (12.6f*U)
#define BAND (5.6f*U)
void con_draw(void){
  float oy=-ph_scroll[TAB_CONTACTS],y=53.f*U;
  kit_clip((int)(14.f*U),sh);
  kit_text(0,4.4f*U,LM,20.f*U+oy,"Lists",KIT_BLUE,255);
  {float cx=sw-8.f*U,cy=20.f*U+oy,s=4.4f*U; rr(cx-s*.5f,cy-.3f*U,s,.6f*U,.3f*U,KIT_BLUE,255); rr(cx-.3f*U,cy-s*.5f,.6f*U,s,.3f*U,KIT_BLUE,255);}
  kit_title(34.5f*U+oy,"Contacts");
  kit_search_field(4.f*U,41.f*U+oy,sw-8.f*U,9.f*U,"Search");
  /* my card */
  kit_avatar(LM+4.8f*U,y+7.5f*U+oy,4.8f*U,"Me");
  kit_text(0,4.9f*U,LM+12.f*U,y+5.2f*U+oy,"Me",KIT_LABEL,255);
  kit_text(0,3.5f*U,LM+12.f*U,y+10.f*U+oy,"My Card",KIT_LABEL2,255);
  y+=15.f*U; kit_hairline(0,sw,y+oy);
  /* sections */
  char last=0;
  for(int i=0;i<PH_NCONTACTS;i++){
    const Contact*c=&PH_CONTACTS[i];
    if(c->name[0]!=last){last=c->name[0]; char l[2]={last,0};
      rr(0,y+oy,sw,BAND,0.f,KIT_BAND,255); kit_text(1,3.7f*U,LM,y+BAND*.5f+oy,l,0x6B6B70,255); y+=BAND;}
    kit_text(0,4.5f*U,LM,y+ROW*.5f+oy,c->name,KIT_LABEL,255);
    y+=ROW; kit_hairline(LM,sw,y+oy);}
  ph_content_end=y;
  kit_unclip();
  /* the index stays where it is while the list scrolls */
  {char l[2]={0,0}; float iy=55.f*U; for(int k=0;k<27;k++){l[0]=k<26?(char)('A'+k):'#'; kit_text_c(1,2.1f*U,sw-3.3f*U,iy+k*3.35f*U,l,KIT_BLUE,255);}}}
int con_tap(float x,float y){(void)x;(void)y;return 0;}   /* opening a contact is not built yet */
