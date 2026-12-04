#include <MCUFRIEND_kbv.h>
#include <Adafruit_GFX.h>
#include "portrait.h"
#include <avr/pgmspace.h>
#include <math.h>
#include <Wire.h>
#include <RTClib.h>
RTC_DS3231 rtc;
bool rtcOK=false;
MCUFRIEND_kbv tft;
const uint16_t BG=0x0862, CYAN=0x07FF, WHITE=0xFFFF, PANEL=0x0927, GRAY=0x64B2, GREEN=0x07E0;
const int PX=17,PY=61,PW=140,PH=160;
unsigned long lastScan=0,lastStatus=0;
int scan=-1;
bool active=true;
void label(int x,int y,const char* s,int size,uint16_t color){
 tft.setCursor(x,y); tft.setTextSize(size); tft.setTextColor(color); tft.print(s);
}
void photoRow(int y){
 uint16_t row[PW];
 uint32_t base = (y < 80) ? pgm_get_far_address(portraitTop) : pgm_get_far_address(portraitBottom);
 uint32_t offset = (uint32_t)(y % 80) * PW * 2UL;
 for(int x=0;x<PW;x++) row[x]=pgm_read_word_far(base + offset + 2UL*x);
 tft.setAddrWindow(PX,PY+y,PX+PW-1,PY+y);
 tft.pushColors(row,PW,true);
}
void status(){
 tft.fillCircle(365,286,4,active?GREEN:PANEL);
 label(377,279,"ACTIVE",2,GREEN);
}
void card(){
 tft.fillScreen(BG);
 tft.drawRect(6,6,468,308,CYAN);
 tft.fillRect(8,8,464,38,PANEL);
 label(17,19,"BUILDER // IDENTITY",3,CYAN);
 label(417,23,"V5.0",2,GRAY);
 tft.drawRect(16,60,142,162,CYAN);
 for(int y=0;y<PH;y++) photoRow(y);
 label(177,65,"MAKER PROFILE",1,GRAY);
 label(177,86,"GABRYEL VIEIRA",3,WHITE);
 label(177,111,"DOS REIS",3,WHITE);
 tft.drawFastHLine(177,139,280,CYAN);
 label(177,148,"CLASSIFICATION",1,GRAY);
 label(177,163,"CREATOR / MAKER",2,CYAN);
 label(177,190,"SPECIALIZATION",1,GRAY);
 label(177,205,"ROBOTICS & CODING",2,CYAN);
 tft.fillRect(16,235,448,32,PANEL);
 tft.drawRect(16,235,448,32,CYAN);
 label(31,245,"I LIKE TO BUILD STUFF.",2,WHITE);
 for(int i=0;i<55;i++) if((i*13)%7<4) tft.fillRect(18+i*3,279,1+i%2,19,CYAN);
 label(199,281,"ID: BLD-0001",2,CYAN);
 label(18,304,"OFFLINE / PERSONAL MAKER ID",1,GRAY);
 status();
}

const char* times[]={"05:00 AM","06:00 AM","03:00 PM","03:00 PM","FLEXIBLE","FLEXIBLE","FLEXIBLE","09:00 PM"};
const char* tasks[]={"WAKE UP & TRAIN","TAKE COLD SHOWER","SCHOOL HOMEWORK","STUDY ELECTRONICS","BUILD PROJECTS","PRACTICE CAD","WORKOUT / RECOVERY","PREPARE TO SLEEP"};
const unsigned long ID_TIME=20000UL, TASK_TIME=20000UL;
int page=-1;
unsigned long entered=0, lastFrame=0;
int oldProgress=0;
void centered(int y,const char* s,int size,uint16_t color){
 label((480-(int)strlen(s)*6*size)/2,y,s,size,color);
}
void transition(){
 for(int x=0;x<480;x+=24){tft.fillRect(x,0,24,320,PANEL);delay(5);}
}
void reminder(){
 tft.fillScreen(BG);
 tft.drawRect(6,6,468,308,CYAN);
 tft.fillRect(8,8,464,36,PANEL);
 label(18,19,"DAILY // MISSION BOARD",2,CYAN);
 label(20,51,"SCHEDULE",1,GRAY);
 label(145,51,"OBJECTIVE",1,GRAY);
 for(int i=0;i<8;i++){
  int y=67+i*26;
  uint16_t color=strcmp(times[i],"FLEXIBLE")==0?0xE5A8:CYAN;
  tft.fillRect(16,y,448,23,i%2?BG:PANEL);
  tft.fillRect(16,y,3,23,color);
  label(27,y+4,times[i],2,color);
  label(145,y+4,tasks[i],2,WHITE);
  tft.drawRect(442,y+7,9,9,GRAY);
 }
 tft.drawRect(16,282,448,6,GRAY);
 label(16,299,"BUILDER OS V5",1,CYAN);
 label(358,299,"SYSTEM ACTIVE",1,GREEN);
 oldProgress=0;
}
void ring(unsigned long elapsed){
 int progress=446UL*elapsed/TASK_TIME;
 if(progress>446)progress=446;
 if(progress>oldProgress)tft.fillRect(17+oldProgress,283,progress-oldProgress,4,CYAN);
 oldProgress=progress;
 tft.fillCircle(450,25,5,(elapsed/500)%2?GREEN:PANEL);
 // Moving highlight in the left gutter, without covering task text.
 int y=67+(elapsed/25)%208;
 static int previous=-1;
 if(previous>=67)tft.drawFastHLine(9,previous,5,BG);
 tft.drawFastHLine(9,y,5,CYAN);previous=y;
}

const unsigned long PAGE_TIME=20000UL, ALERT_TIME=60000UL;
const uint16_t RED=0xF986;
const int eventMinutes[]={300,360,900,1260};
const char* eventNames[]={"WAKE UP & TRAIN","TAKE COLD SHOWER","HOMEWORK + ELECTRONICS","PREPARE TO SLEEP"};
uint32_t lastDay[4]={0,0,0,0};
int alarm=-1, savedPage=-1;
unsigned long alertStart=0,lastRTC=0;
int previousSecond=-1;
void formatTime(DateTime d,char* b){
 int h=d.hour()%12;if(!h)h=12;
 sprintf(b,"%02d:%02d:%02d",h,d.minute(),d.second());
}
void clockPage(){
 tft.fillScreen(BG);tft.drawRect(6,6,468,308,CYAN);
 tft.fillRect(8,8,464,36,PANEL);label(18,19,"BUILDER // CHRONOS",2,CYAN);
 for(int i=0;i<60;i++){
 float a=i*6.2831853/60;int r=i%5==0?87:95;
 tft.drawLine(240+100*sin(a),150-100*cos(a),240+r*sin(a),150-r*cos(a),i%5==0?CYAN:GRAY);
 }
 centered(105,"LOCAL TIME",1,GRAY);
 tft.drawRect(16,266,448,35,CYAN);label(24,272,"NEXT SCHEDULED TASK",1,GRAY);
 previousSecond=-1;
}
void clockUpdate(DateTime d){
 if(!rtcOK){centered(140,"RTC NOT FOUND",2,RED);return;}
 if(previousSecond==d.second())return;previousSecond=d.second();
 char b[32];formatTime(d,b);
 tft.fillRect(140,130,200,48,BG);centered(135,b,4,WHITE);
 centered(171,d.hour()<12?"AM":"PM",2,CYAN);
 sprintf(b,"%02d/%02d/%04d",d.month(),d.day(),d.year());
 tft.fillRect(170,195,140,12,BG);centered(195,b,1,GRAY);
 int m=d.hour()*60+d.minute(),n=0;while(n<4 && eventMinutes[n]<=m)n++;if(n==4)n=0;
 tft.fillRect(24,284,430,12,BG);label(24,284,eventNames[n],1,GREEN);
 int remaining=(eventMinutes[n]-m+1440)%1440;
 sprintf(b,"IN %02dH %02dM",remaining/60,remaining%60);label(345,284,b,1,CYAN);
 for(int i=0;i<60;i++){
 float a=i*6.2831853/60;
 tft.fillCircle(240+108*sin(a),150-108*cos(a),2,i==d.second()?CYAN:BG);
 }
}
void showPage(){
 scan=-1;oldProgress=0;
 if(page<0)card();else if(page==0)reminder();else clockPage();
 entered=millis();lastFrame=entered;
}
void alertPage(DateTime d){
 tft.fillScreen(BG);tft.drawRect(6,6,468,308,RED);
 tft.fillRect(12,12,456,34,PANEL);centered(21,"BUILDER // TASK ALERT",2,RED);
 tft.drawTriangle(240,60,218,100,262,100,RED);centered(78,"!",2,RED);
 char b[24];formatTime(d,b);centered(113,b,2,WHITE);
 centered(137,d.hour()<12?"AM":"PM",1,GRAY);
 centered(159,"DO NOW",6,RED);
 centered(224,eventNames[alarm],strlen(eventNames[alarm])>24?2:3,WHITE);
 centered(260,"SCHEDULED REMINDER",1,GRAY);
 tft.drawRect(24,283,432,10,RED);
}
void setup(){
 Serial.begin(9600);
 uint16_t id=tft.readID();if(id==0xD3D3)id=0x9486;
 tft.begin(id);tft.setRotation(1);tft.setTextWrap(false);
 Wire.begin();rtcOK=rtc.begin();if(rtcOK && rtc.lostPower())rtc.adjust(DateTime(F(__DATE__),F(__TIME__)));
 tft.fillScreen(BG);
 if(tft.width()!=480 || tft.height()!=320){label(10,10,"Expected 480x320",2,WHITE);while(true){}}
 centered(65,"BUILDER OS",5,CYAN);centered(135,rtcOK?"RTC SYNCHRONIZED":"RTC NOT FOUND",2,WHITE);
 tft.drawRect(40,200,400,20,CYAN);
 for(int i=0;i<=100;i+=2){tft.fillRect(43,203,394L*i/100,14,CYAN);delay(22);}
 showPage();
}
void loop(){
 unsigned long now=millis();
 if(rtcOK && now-lastRTC>=250){
 lastRTC=now;DateTime d=rtc.now();uint32_t day=d.unixtime()/86400UL;
 int m=d.hour()*60+d.minute();
 for(int i=0;i<4;i++)if(alarm<0 && m==eventMinutes[i] && lastDay[i]!=day){
 lastDay[i]=day;alarm=i;savedPage=page;alertPage(d);alertStart=millis();lastFrame=alertStart;return;
 }
 if(alarm<0 && page==1)clockUpdate(d);
 }
 if(alarm>=0){
 unsigned long e=now-alertStart;
 if(e>=ALERT_TIME){alarm=-1;page=savedPage;showPage();return;}
 if(now-lastFrame>=250){lastFrame=now;uint16_t c=(e/500)%2?RED:WHITE;
 centered(159,"DO NOW",6,c);tft.drawRect(6,6,468,308,c);
 int w=428UL*e/ALERT_TIME;tft.fillRect(26,285,w,6,RED);}
 return;
 }
 unsigned long elapsed=now-entered;
 if(elapsed>=PAGE_TIME){transition();page++;if(page>1)page=-1;showPage();if(page==1 && !rtcOK)centered(140,"RTC NOT FOUND",2,RED);return;}
 if(page<0){
 if(now-lastScan>=35){lastScan=now;if(scan>=0)photoRow(scan);scan=(scan+1)%PH;tft.drawFastHLine(PX,PY+scan,PW,CYAN);}
 if(now-lastStatus>=600){lastStatus=now;active=!active;status();}
 }else if(page==0 && now-lastFrame>=90){lastFrame=now;ring(elapsed);}
}
