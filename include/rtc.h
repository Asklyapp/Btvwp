#ifndef BB_RTC_H
#define BB_RTC_H
struct tm{int h,m,s,d,mo,y;};
void rtc(struct tm*t);
int wday(int d,int m,int y);
extern const char*MON[];
extern const char*DAY[];
#endif
