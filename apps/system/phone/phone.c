/* Blueberry OS - Phone app (system app): tabs, scrolling and touch routing.
   Screens live in phone_favorites.c, phone_recents.c, phone_contacts.c, phone_keypad.c; sample data in phone_data.c. */
#include "appfw.h"
#include "kit.h"
#include "phone.h"

int ph_tab=TAB_FAVORITES; float ph_scroll[TAB_N]; float ph_content_end;
static const KitTab TABS[TAB_N]={{"Favorites",KIT_STAR},{"Recents",KIT_CLOCK},{"Contacts",KIT_PERSON},{"Keypad",KIT_KEYPAD}};

static void draw(void){
  ph_content_end=0.f;
  switch(ph_tab){
    case TAB_FAVORITES:fav_draw();break;
    case TAB_RECENTS:rec_draw();break;
    case TAB_CONTACTS:con_draw();break;
    default:key_draw();break;}
  kit_bar_draw(TABS,TAB_N,ph_tab);}                                  /* the floating bar is always on top */

static int down,dragging,bar_down; static float x0,y0,s0;
static int touch(int ev,float x,float y){
  int r=0;
  if(ev==APP_TOUCH_DOWN){
    down=1;dragging=0;x0=x;y0=y;s0=ph_scroll[ph_tab]; bar_down=kit_bar_hit(TAB_N,x,y)>=0;
    if(ph_tab==TAB_KEYPAD&&!bar_down)r=key_press(x,y,1);
    return r;}
  if(!down)return 0;
  if(ev==APP_TOUCH_MOVE){
    if(ph_tab==TAB_KEYPAD||bar_down)return 0;
    float dy=y-y0; if(!dragging&&(dy>6.f*PS||dy<-6.f*PS))dragging=1;
    if(dragging){
      float max=ph_content_end-(kit_bar_top()-2.f*U); if(max<0.f)max=0.f;
      float v=s0-dy; v=v<0.f?0.f:v>max?max:v;
      if(v!=ph_scroll[ph_tab]){ph_scroll[ph_tab]=v;return 1;}}
    return 0;}
  /* APP_TOUCH_UP */
  down=0;
  if(bar_down){int t=kit_bar_hit(TAB_N,x,y); if(t>=0&&t!=ph_tab){ph_tab=t;return 1;} return 0;}
  if(ph_tab==TAB_KEYPAD){r=key_tap(x,y); r|=key_press(x,y,0); return r;}
  if(dragging)return 0;
  switch(ph_tab){case TAB_FAVORITES:return fav_tap(x,y);case TAB_RECENTS:return rec_tap(x,y);default:return con_tap(x,y);}}

static const AppDef PHONE={"Phone",0xFFFFFF,1,draw,touch};
void phone_app_register(void){appfw_register(&PHONE);}
