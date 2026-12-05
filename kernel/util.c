/* Blueberry OS - small helpers */
#include "util.h"

char*itoa2(char*p,int v,int pad){char t[8];int n=0;do{t[n++]='0'+v%10;v/=10;}while(v);while(n<pad)t[n++]='0';while(n)*p++=t[--n];*p=0;return p;}
