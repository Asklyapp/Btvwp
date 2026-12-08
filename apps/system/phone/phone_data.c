/* Phone app - sample data (made-up people, so the lists have something to show) */
#include "phone.h"
const Contact PH_CONTACTS[]={
 {"Alex Morgan","mobile"},{"Avery Chen","mobile"},{"Ben Carter","home"},{"Blake Rivera","mobile"},{"Casey Nguyen","work"},
 {"Dana Whitfield","mobile"},{"Elliot Park","mobile"},{"Fiona Brooks","home"},{"Grace Okafor","mobile"},{"Henry Silva","work"},
 {"Isla Romero","mobile"},{"Jack Turner","mobile"},{"Kai Tanaka","mobile"},{"Lena Fischer","home"},{"Mateo Alvarez","mobile"},
 {"Nora Bennett","work"},{"Owen Hughes","mobile"},{"Priya Patel","mobile"},{"Quinn Murphy","mobile"},{"Riley Foster","home"},
 {"Sam Walker","mobile"},{"Tessa Lindqvist","mobile"},{"Uma Rao","work"},{"Victor Hale","mobile"},{"Wren Dalton","mobile"},{"Zoe Mitchell","mobile"}};
const int PH_NCONTACTS=sizeof(PH_CONTACTS)/sizeof(PH_CONTACTS[0]);
const int PH_FAVS[]={0,5,8,13,17,20};
const int PH_NFAVS=sizeof(PH_FAVS)/sizeof(PH_FAVS[0]);
const Recent PH_RECENTS[]={
 {5,0,"2:41 PM"},{12,1,"1:15 PM"},{0,0,"11:02 AM"},{17,0,"Yesterday"},{3,1,"Yesterday"},{20,0,"Yesterday"},
 {8,0,"Monday"},{22,1,"Monday"},{13,0,"Sunday"},{9,0,"Saturday"},{1,1,"Friday"},{15,0,"Thursday"}};
const int PH_NRECENTS=sizeof(PH_RECENTS)/sizeof(PH_RECENTS[0]);
