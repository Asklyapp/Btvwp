/* Blueberry OS - the built-in system apps. Add a line here for each new system app (apps/system/<name>/). */
#include "appfw.h"
void phone_app_register(void);
void system_apps_register(void){
  phone_app_register();
}
