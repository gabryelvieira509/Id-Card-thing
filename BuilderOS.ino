#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include <SPI.h>
#include "photo.h"
#include <Wire.h>
#include <Adafruit_SSD1306.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <time.h>
#include <math.h>
#include <esp_timer.h>

const char* WIFI_NAME = "iPhone";
const char* WIFI_PASSWORD = "Deni-1988";
// Pittsburgh regional weather; change coordinates if desired.
const char* WEATHER_URL = "http://api.open-meteo.com/v1/forecast?latitude=40.44&longitude=-80.0&current=temperature_2m,relative_humidity_2m,weather_code,wind_speed_10m,apparent_temperature&temperature_unit=fahrenheit&wind_speed_unit=mph";
Adafruit_SSD1306 oled(128,64,&Wire,-1);
bool oledOK=false;
struct Weather { float temp, feels, wind; int humidity, code; bool valid; uint32_t updated; };
Weather weather = {};
portMUX_TYPE weatherMux = portMUX_INITIALIZER_UNLOCKED;
uint64_t oledStart=0;
uint32_t lastOLED=0;
const uint32_t PAGE_MS=30000;

void networkTask(void*) {
  uint32_t lastTry=0, lastWeather=0; bool first=true;
  for (;;) {
    uint32_t now=millis();
    if(WiFi.status()!=WL_CONNECTED) {
      if(now-lastTry>=15000) { WiFi.reconnect(); lastTry=now; }
    } else if(first || now-lastWeather>=600000) {
      first=false; lastWeather=now;
      HTTPClient http;
      http.setConnectTimeout(4000); http.setTimeout(4000);
      if(http.begin(WEATHER_URL)) {
        int status=http.GET();
        if(status==200) {
          DynamicJsonDocument doc(2048);
          if(!deserializeJson(doc,http.getString())) {
            JsonObject c=doc["current"];
            if(!c["temperature_2m"].isNull() && !c["weather_code"].isNull() && !c["relative_humidity_2m"].isNull() && !c["wind_speed_10m"].isNull() && !c["apparent_temperature"].isNull()) {
              Weather w={c["temperature_2m"].as<float>(),c["apparent_temperature"].as<float>(),c["wind_speed_10m"].as<float>(),c["relative_humidity_2m"].as<int>(),c["weather_code"].as<int>(),true,millis()};
              portENTER_CRITICAL(&weatherMux); weather=w; portEXIT_CRITICAL(&weatherMux);
            }
          }
        }
        Serial.printf("Weather HTTP: %d\n",status); http.end();
      }
    }
    vTaskDelay(pdMS_TO_TICKS(1000));
  }
}
void beginOLED() {
  Wire.begin(21,22);
  oledOK=oled.begin(SSD1306_SWITCHCAPVCC,0x3C);
  if(oledOK) { oled.clearDisplay(); oled.setTextColor(SSD1306_WHITE); oled.setTextWrap(false); oled.setCursor(5,20); oled.print("BUILDER OS 2.0"); oled.display(); }
  else Serial.println("OLED init failed");
  WiFi.mode(WIFI_STA); WiFi.begin(WIFI_NAME,WIFI_PASSWORD);
  configTzTime("EST5EDT,M3.2.0,M11.1.0","pool.ntp.org","time.nist.gov");
  xTaskCreate(networkTask,"weather",8192,nullptr,1,nullptr);
  oledStart=esp_timer_get_time()/1000ULL;
}
void centerText(const char* s,int y,int size=1) {
  oled.setTextSize(size); oled.setCursor(max(0,(128-(int)strlen(s)*6*size)/2),y); oled.print(s);
}
const char* sky(int c) {
  if(c==0) return "CLEAR"; if(c<=3) return "CLOUDY"; if(c<=48) return "FOG"; if(c<=57) return "DRIZZLE"; if(c<=67) return "RAIN"; if(c<=77) return "SNOW"; if(c<=82) return "SHOWERS"; if(c<=86) return "SNOW SHOWERS"; return "THUNDERSTORM";
}
void robotFace(uint32_t t) {
  int mood=(t/6000)%5; float p=(t%6000)/6000.0f;
  int dx=mood==1?int(9*sin(p*6.283f)):0;
  int h=30; int rh=30;
  uint32_t b=t%3700;
  if(b<260) h=rh=4+int(26*fabsf((float)b-130)/130);
  if(mood==2) h=rh=12;
  if(mood==3) rh=15;
  if(mood==4) h=rh=5;
  oled.fillRoundRect(23+dx,34-h/2,32,h,min(8,h/2),SSD1306_WHITE);
  oled.fillRoundRect(73+dx,34-rh/2,32,rh,min(8,rh/2),SSD1306_WHITE);
  if(mood==2) { oled.drawLine(57,48,63,52,1); oled.drawLine(63,52,69,48,1); }
  if(mood==4) { oled.setTextSize(1); oled.setCursor(110,16); oled.print("Z"); }
}
void updateOLED() {
  if(!oledOK) return;
  uint32_t now=millis(); if(now-lastOLED<65) return; lastOLED=now;
  uint64_t elapsed=esp_timer_get_time()/1000ULL-oledStart;
  int page=(elapsed/PAGE_MS)%8; uint32_t phase=elapsed%PAGE_MS;
  static const char* titles[]={"LOCAL TIME","LIVE WEATHER","SYSTEM STATUS","WI-FI NETWORK","FOCUS TIMER","SYSTEM UPTIME","OUTDOOR WEATHER","ROBOT COMPANION"};
  oled.clearDisplay(); oled.setTextColor(1); oled.setTextSize(1);
  centerText(titles[page],1); oled.drawFastHLine(4,11,120,1);
  char s[40], sub[40];
  Weather w; portENTER_CRITICAL(&weatherMux); w=weather; portEXIT_CRITICAL(&weatherMux);
  bool fresh=w.valid && now-w.updated<1200000UL;
  switch(page) {
    case 0: { time_t ts=time(nullptr); struct tm tmv; localtime_r(&ts,&tmv); if(ts>1700000000) { strftime(s,sizeof(s),"%H:%M:%S",&tmv); strftime(sub,sizeof(sub),"%a / %b %d",&tmv); centerText(s,22,2); centerText(sub,45); } else centerText("SYNCING TIME",28); break; }
    case 1: if(fresh) { snprintf(s,sizeof(s),"%.0f F",w.temp); centerText(s,18,3); centerText(sky(w.code),45); } else centerText("WAITING FOR DATA",28); break;
    case 2: snprintf(s,sizeof(s),"FREE %lu KB",(unsigned long)(ESP.getFreeHeap()/1024)); centerText(s,21); snprintf(s,sizeof(s),"CPU %u MHz",(unsigned)ESP.getCpuFreqMHz()); centerText(s,37); break;
    case 3: if(WiFi.status()==WL_CONNECTED) { centerText("ONLINE",18,2); snprintf(s,sizeof(s),"RSSI %ld dBm",(long)WiFi.RSSI()); centerText(s,43); } else centerText("CONNECTING...",28); break;
    case 4: { uint32_t left=1500-(elapsed/1000)%1500; snprintf(s,sizeof(s),"%02lu:%02lu",(unsigned long)(left/60),(unsigned long)(left%60)); centerText(s,19,3); centerText("AUTO FOCUS CYCLE",46); break; }
    case 5: { uint64_t sec=esp_timer_get_time()/1000000ULL; snprintf(s,sizeof(s),"%02llu:%02llu:%02llu",(unsigned long long)(sec/3600),(unsigned long long)(sec/60%60),(unsigned long long)(sec%60)); centerText(s,23,2); centerText("SYSTEM ACTIVE",45); break; }
    case 6: if(fresh) { snprintf(s,sizeof(s),"HUMIDITY %d%%",w.humidity); centerText(s,17); snprintf(s,sizeof(s),"WIND %.0f MPH",w.wind); centerText(s,30); snprintf(s,sizeof(s),"FEELS %.0f F",w.feels); centerText(s,43); } else centerText("WAITING FOR DATA",28); break;
    case 7: robotFace(phase); break;
  }
  oled.drawRect(3,59,122,5,1); oled.fillRect(5,61,phase*118/PAGE_MS,1,1);
  oled.display();
}


#define TFT_CS 5
#define TFT_DC 16
#define TFT_RST 17
Adafruit_ST7789 tft(&SPI, TFT_CS, TFT_DC, TFT_RST);

const uint16_t BG = 0x0862, CYAN = 0x07FF, GREEN = 0x47F0, DIM = 0x19CA;
const char* line1 = "I like to";
const char* line2 = "build stuff.";
bool introDone = false;
int scanRow = -1;
int borderStep = -1;
int lastGlow = -1;
int lastEnergy = -1;
unsigned long startTime, lastFrame = 0;
int revealed = 0, typed = 0, oldScan = -1, oldDot = -1;
uint16_t rowPixels[200];

void photoRow(int y, uint8_t brightness = 255) {
  if (y < 0 || y >= PHOTO_H) return;
  for (int x=0; x<PHOTO_W; x++) {
    uint16_t c = pgm_read_word(&photo[y*PHOTO_W+x]);
    if (brightness != 255) {
      c = (((c>>11)*brightness/255)<<11) |
          ((((c>>5)&63)*brightness/255)<<5) |
          ((c&31)*brightness/255);
    }
    rowPixels[x]=c;
  }
  tft.drawRGBBitmap(20, 32+y, rowPixels, PHOTO_W, 1);
}

void frame() {
  tft.fillScreen(BG);
  tft.drawRect(12,24,216,196,DIM);
  for (int x=12;x<=212;x+=200) {
    tft.drawFastHLine(x,24,16,CYAN);
    tft.drawFastHLine(x,219,16,CYAN);
  }
  tft.drawFastVLine(12,24,16,CYAN);
  tft.drawFastVLine(227,24,16,CYAN);
  tft.drawFastVLine(12,204,16,CYAN);
  tft.drawFastVLine(227,204,16,CYAN);
  tft.setTextSize(1);
  tft.setTextColor(CYAN,BG);
  tft.setCursor(20,8); tft.print("// BUILDER PROFILE");
  tft.setTextColor(GREEN,BG);
  tft.setCursor(174,8); tft.print("ONLINE");
  tft.drawFastHLine(20,270,200,DIM);
  revealed=0; typed=0; oldScan=-1; oldDot=-1;
}

void typeNext(int count) {
  int n1=strlen(line1), n2=strlen(line2);
  count=min(count,n1+n2);
  tft.setTextSize(2);
  while(typed<count) {
    if(typed<n1) {
      tft.setTextColor(ST77XX_WHITE,BG);
      tft.setCursor((240-n1*12)/2+typed*12,230);
      tft.print(line1[typed]);
    } else {
      int i=typed-n1;
      tft.setTextColor(GREEN,BG);
      tft.setCursor((240-n2*12)/2+i*12,249);
      tft.print(line2[i]);
    }
    typed++;
  }
}

void setup() {
  Serial.begin(115200);
  SPI.begin(18,-1,23,TFT_CS);
  tft.init(240,280);
  tft.setRotation(0);
  tft.setSPISpeed(20000000);
  tft.setTextWrap(false);
  frame();
  beginOLED();
  oled.setRotation(2);
  startTime=millis();
  Serial.println("Builder display ready");
}

// A moving light on the existing rectangular frame.
void borderPixel(int n, uint16_t color) {
  n = (n + 820) % 820;
  if(n < 216) tft.drawPixel(12+n,24,color);
  else if(n < 411) tft.drawPixel(227,25+n-216,color);
  else if(n < 626) tft.drawPixel(226-(n-411),219,color);
  else tft.drawPixel(12,218-(n-626),color);
}

void ambient(unsigned long t) {
  // Restore the previous scan line from the original photo.
  int phase = t % 8500;
  int nextScan = phase < 3600 ? phase * PHOTO_H / 3600 : -1;
  if(nextScan != scanRow) {
    if(scanRow >= 0) photoRow(scanRow);
    scanRow = nextScan;
    if(scanRow >= 0) {
      for(int x=0; x<PHOTO_W; x++) {
        uint16_t c=pgm_read_word(&photo[scanRow*PHOTO_W+x]);
        int r=(c>>11)&31, g=(c>>5)&63, b=c&31;
        rowPixels[x]=((r*3/4)<<11)|((g+(63-g)/4)<<5)|(b+(31-b)/3);
      }
      tft.drawRGBBitmap(20,32+scanRow,rowPixels,PHOTO_W,1);
    }
  }
  int step=(t/9)%820;
  if(step != borderStep) {
    if(borderStep>=0) for(int i=0;i<24;i++) borderPixel(borderStep-i,DIM);
    for(int i=0;i<24;i++) borderPixel(step-i,i<8?CYAN:GREEN);
    borderStep=step;
  }
  int wave=(t/30)%100;
  if(wave>50) wave=100-wave;
  int glow=12+wave*51/50;
  if(glow!=lastGlow) {
    tft.setTextSize(1);
    tft.setTextColor((uint16_t)((glow<<5)|8),BG);
    tft.setCursor(174,8); tft.print("ONLINE");
    // Side accents outside the photo.
    tft.drawFastVLine(16,48,148,(uint16_t)((glow<<5)|8));
    tft.drawFastVLine(223,48,148,(uint16_t)((glow<<5)|8));
    lastGlow=glow;
  }
  int energy=(t/20)%200;
  if(energy!=lastEnergy) {
    if(lastEnergy>=0) tft.drawFastHLine(20+lastEnergy,270,1,DIM);
    if(energy<lastEnergy) tft.drawFastHLine(20,270,200,DIM);
    tft.drawFastHLine(20,270,energy+1,CYAN);
    lastEnergy=energy;
  }
}

void loop() {
  updateOLED();
  unsigned long now=millis();
  if(now-lastFrame<40) return;
  lastFrame=now;
  unsigned long t=now-startTime;
  if(introDone) {
    ambient(t);
    return;
  }
  if(t<1000) {
    tft.fillRect(20,120,200,4,DIM);
    tft.fillRect(20,120,t*200/1000,4,CYAN);
  } else if(revealed<PHOTO_H) {
    if(oldScan>=0) photoRow(oldScan);
    int target=min((int)PHOTO_H,(int)((t-1000)*PHOTO_H/2400));
    while(revealed<target) photoRow(revealed++);
    if(revealed<PHOTO_H) {
      oldScan=revealed;
      tft.drawFastHLine(20,32+oldScan,200,CYAN);
    } else oldScan=-1;
  }
  if(t>=3600) typeNext((t-3600)/110);
  if(oldDot>=0) tft.drawFastHLine(20+oldDot,270,8,DIM);
  oldDot=(t/25)%193;
  tft.drawFastHLine(20+oldDot,270,8,CYAN);
  if(t>=6500 && revealed==PHOTO_H && typed==(int)(strlen(line1)+strlen(line2))) {
    tft.drawFastHLine(20,270,200,DIM);
    introDone=true;
    startTime=now;
    Serial.println("Intro complete - ambient animation");
  }
}
