#ifndef BB_PHONE_H
#define BB_PHONE_H
/* Phone app (apps/system/phone/): Favorites, Recents, Contacts, Keypad. UI only for now: no calls, the contacts are sample data. */
typedef struct{const char*name,*label;}Contact;
typedef struct{int contact,missed;const char*when;}Recent;
extern const Contact PH_CONTACTS[]; extern const int PH_NCONTACTS;
extern const int PH_FAVS[]; extern const int PH_NFAVS;
extern const Recent PH_RECENTS[]; extern const int PH_NRECENTS;

enum{TAB_FAVORITES,TAB_RECENTS,TAB_CONTACTS,TAB_KEYPAD,TAB_N};
extern int ph_tab;
extern float ph_scroll[TAB_N];       /* scroll position of each tab (px) */
extern float ph_content_end;         /* a list screen reports where its content ends (px, unscrolled), the framework of the app limits scrolling with it */

/* each screen: draw() fills the layer, tap() handles a tap (returns 1 = redraw), press() a finger going down / key feedback */
void fav_draw(void);      int fav_tap(float x,float y);
void rec_draw(void);      int rec_tap(float x,float y);
void con_draw(void);      int con_tap(float x,float y);
void key_draw(void);      int key_tap(float x,float y);  int key_press(float x,float y,int down);
#endif
