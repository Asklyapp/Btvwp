/* Blueberry OS - app manager: the list of apps, their screens (one layer each) and their touches. */
#include "appfw.h"
#include "assets.h"
#include "kstring.h"

#define MAXAPPS 24
#define MAXICONS 40
static const AppDef *REG[MAXAPPS]; static int nreg;
static const AppDef *BYICON[MAXICONS];       /* app of each home-screen icon */
static Layer LAY[MAXICONS]; static u8 MADE[MAXICONS],STALE[MAXICONS];

static int streq(const char*a,const char*b){while(*a&&*a==*b){a++;b++;} return *a==*b;}
void appfw_register(const AppDef*app){if(nreg<MAXAPPS)REG[nreg++]=app;}
void appfw_init(void){
  nreg=0; for(int i=0;i<MAXICONS;i++){BYICON[i]=0;MADE[i]=0;STALE[i]=1;}
  system_apps_register();
  for(int i=0;i<ICON_N&&i<MAXICONS;i++)for(int k=0;k<nreg;k++)if(streq(ICON_NAME[i],REG[k]->name))BYICON[i]=REG[k];}
int appfw_has(int i){return i>=0&&i<MAXICONS&&BYICON[i]!=0;}
u32 appfw_bg(int i){return appfw_has(i)?BYICON[i]->bg:0;}
int appfw_dark_status(int i){return appfw_has(i)&&BYICON[i]->dark_status;}
const Layer* appfw_layer(int i){
  if(!appfw_has(i))return 0;
  if(!MADE[i]){layer_make(&LAY[i],sw,sh);MADE[i]=1;STALE[i]=1;}
  if(STALE[i]){
    target_layer(&LAY[i]); memset(LAY[i].px,0,LAY[i].w*LAY[i].h*4);
    BYICON[i]->draw(); layer_bounds(&LAY[i]); PLOT=plot_bb; STALE[i]=0;}
  return &LAY[i];}
int appfw_touch(int i,int ev,float x,float y){
  if(!appfw_has(i)||!BYICON[i]->touch)return 0;
  int r=BYICON[i]->touch(ev,x,y); if(r)STALE[i]=1; return r;}
