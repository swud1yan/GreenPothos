// ESP32-S3 智能多肉宠物 最终稳定版
// TFT:SCL=12 MOSI=11 RST=10 DC=9 CS=8 BL=21
// 蜂鸣器:14 按键:7 土壤:4 BH1750:SDA=1 SCL=2
// SHT30:SDA=16 SCL=15 MPU6050:SDA=48 SCL=47
#include <Arduino.h>
#include <Wire.h>
#include <BH1750.h>
#define LGFX_USE_V1
#include <LovyanGFX.hpp>

class LGFX:public lgfx::LGFX_Device{lgfx::Panel_ST7789 _p;lgfx::Bus_SPI _b;lgfx::Light_PWM _l;
public:LGFX(){{auto c=_b.config();c.spi_host=SPI3_HOST;c.spi_mode=3;c.freq_write=40000000;c.freq_read=16000000;c.spi_3wire=true;c.pin_sclk=12;c.pin_mosi=11;c.pin_miso=-1;c.pin_dc=9;_b.config(c);_p.setBus(&_b);}{auto c=_p.config();c.pin_cs=8;c.pin_rst=10;c.panel_width=240;c.panel_height=240;c.invert=true;c.rgb_order=false;_p.config(c);}{auto c=_l.config();c.pin_bl=21;c.invert=false;c.freq=44100;c.pwm_channel=0;_l.config(c);_p.setLight(&_l);}setPanel(&_p);}};
LGFX lcd;static LGFX_Sprite*gfx=nullptr;

#define BTN 7
#define BUZ 14
#define BCH 1
#define SOIL 4
#define I2C0_SDA 1
#define I2C0_SCL 2
#define I2C1_SDA_SHT 16
#define I2C1_SCL_SHT 15
#define I2C1_SDA_MPU 48
#define I2C1_SCL_MPU 47
#define LUX_DARK 15
#define LUX_BRIGHT 5000
#define SHT_HUMI_HI 80
#define SHT_TEMP_HI 28
#define SOIL_DRY 2600
#define TILT_ANGLE 20.0f  // 剧烈摇晃才DIZZY
#define TAP_THRESH 16.0f    // 双击脸红
#define CUTE_THRESH 15.0f   // 轻晃脸红(需明显晃动)
#define BL_NORM 255
#define BL_DIM 13

enum Emo{HAPPY=0,THIRSTY=1,BURNT=2,COZY=3,SLEEP=4,DIZZY=5};
enum UIState{UI_MAIN=0,UI_DETAIL=1,UI_HISTORY=2};UIState g_ui=UI_MAIN;

#define BG_H 0xFFF6
#define BG_T 0xCE7F
#define BG_B 0xFC80
#define BG_C 0xFE7A
#define BG_S 0x118E
#define BG_Z 0xB9BF
#define FC_H 0x2E8B
#define FC_T 0x7C20
#define FC_B 0x8C40
#define FC_N 0x1987
#define FC_Z 0x6A2C
#define BLK 0x0000
#define WHT 0xFFFF
#define RED 0xF800
#define PNK 0xF838
#define TEL 0x3D9F
#define YEL 0xFFE0
#define GRN 0x07E0
#define ORG 0xFDA0
#define BLU 0x3D9F
#define FR_MS 33
#define DB_MS 30
#define SENSOR_MS 500
#define MPU_MS 100
#define BP_FQ 2500
#define BP_MS 150
#define DBLCLICK_MS 300
#define CLICK_CONFIRM 420
#define HIST_SIZE 24
#define HIST_INTERVAL 3600000UL
#define MOOD_SAMPLES 60

struct Step{int freq;int dur;};
const Step AT[]={{1200,150},{1000,150},{800,200},{600,300},{0,120},{1000,150},{800,150},{600,200},{400,350},{0,700}};
#define ATL (sizeof(AT)/sizeof(Step))
const Step AB[]={{2800,100},{0,50},{2800,100},{0,50},{2800,100},{0,350},{2200,100},{0,50},{2200,100},{0,50},{2500,150},{0,550}};
#define ABL (sizeof(AB)/sizeof(Step))
const Step AZ[]={{800,150},{1200,150},{800,150},{1200,150},{600,200},{0,100},{800,100},{1200,100},{800,100},{1200,100},{600,250},{0,700}};
#define AZL (sizeof(AZ)/sizeof(Step))
const Step AS[]={{2000,100},{0,80},{2000,100},{0,2900}};
#define ASL (sizeof(AS)/sizeof(Step))

BH1750 g_luxMeter;
float g_lux=100,g_temp=0,g_humi=0,g_accX=0,g_accY=0,g_accZ=0;
int g_soil=2000;bool g_shtOk=false,g_mpuOk=false;
unsigned long g_sensMs=0,g_mpuMs=0;
Emo g_userEmo=HAPPY,g_dispEmo=HAPPY;
bool g_override=false,g_buzMute=false,g_wasOvrd=false;
unsigned long g_fr=0,g_zm=0;
float g_wb=0,g_fl=0,g_dz=0;int g_t1=-30,g_t2=-30,g_zi=0;
float g_moodBuf[MOOD_SAMPLES];int g_moodIdx=0;unsigned long g_moodMs=0;
float g_moodScore=75;unsigned long g_bootMs=0;
bool g_bs=HIGH,g_btnLast=HIGH;unsigned long g_bd=0;
unsigned long g_clickMs=0;bool g_clickWait=false;int g_clickCount=0;
bool g_ba=false;unsigned long g_bsT=0;
bool g_aa=false,g_ap=false;int g_apt=0;
int g_as=0;unsigned long g_asT=0;int g_al=0;const Step*g_apn=nullptr;
float g_accMag=0;int g_tapCount=0;unsigned long g_tapMs=0;bool g_blush=false;unsigned long g_blushMs=0; float g_refX=0,g_refY=0,g_refZ=0;bool g_refSet=false;
unsigned long g_jsonMs=0;
// 启动动画
int g_startPhase=0;unsigned long g_startMs=0;
#define START_DUR 7000  // 标题+进度条7秒
#define HELLO_DUR 3500  // 你好3.5秒
#define SMILE_DUR 2500  // 笑脸2.5秒

struct DataLog{float t[HIST_SIZE],h[HIST_SIZE],l[HIST_SIZE];int s[HIST_SIZE];int idx;unsigned long lastMs;};DataLog g_log;
void initMockHistory(){g_log.idx=0;g_log.lastMs=millis();for(int i=0;i<HIST_SIZE;i++){float hh=(float)i;g_log.t[i]=22+sin(hh/24.0f*2*PI)*3+random(-10,10)*0.1f;g_log.h[i]=55+sin((hh-6)/24.0f*2*PI)*20+random(-5,5)*0.5f;g_log.l[i]=200+sin((hh-12)/24.0f*2*PI)*1800+random(-50,50);if(g_log.l[i]<0)g_log.l[i]=5;g_log.s[i]=1800+sin(hh/24.0f*2*PI)*600+random(-100,100);if(g_log.s[i]<1000)g_log.s[i]=1100;if(g_log.s[i]>3200)g_log.s[i]=3100;}}
void bz(int f);void sBp();void sAl(const Step*p,int l);void stAl();void upAl();
void hBt();void readSensors();void readMPU();void applySensorOverride();
bool shtRead(float&t,float&h);uint8_t shtCRC8(const uint8_t*d,int len);
void swWire1ToSHT();void swWire1ToMPU();
void drawMain();void drawDetail();void drawHistory();
void dFB(uint16_t bg,uint16_t fc,int oY);void dEmo(Emo e,unsigned long n);
void recordHistory();
float calcMood();void drawHeart(int x,int y,int score);void drawClock(int x,int y);

void setup(){Serial.begin(115200);delay(300);lcd.init();lcd.setRotation(2);lcd.setBrightness(BL_NORM);lcd.fillScreen(BLK);gfx=new LGFX_Sprite(&lcd);gfx->setPsram(true);gfx->createSprite(240,240);if(gfx->width()==0){gfx->setPsram(false);gfx->createSprite(240,240);}gfx->fillScreen(BLK);gfx->pushSprite(0,0);pinMode(BTN,INPUT_PULLUP);pinMode(SOIL,INPUT);analogReadResolution(12);ledcSetup(BCH,2500,8);ledcAttachPin(BUZ,BCH);ledcWrite(BCH,0);Wire.begin(I2C0_SDA,I2C0_SCL);g_luxMeter.begin(BH1750::CONTINUOUS_HIGH_RES_MODE);swWire1ToSHT();for(uint8_t a=0x44;a<=0x45;a++){Wire1.beginTransmission(a);if(Wire1.endTransmission()==0){g_shtOk=true;break;}}swWire1ToMPU();int mf=0;for(uint8_t a=1;a<127;a++){Wire1.beginTransmission(a);if(Wire1.endTransmission()==0)mf++;}g_mpuOk=(mf>0);if(g_mpuOk){Wire1.beginTransmission(0x68);Wire1.write(0x6B);Wire1.write(0x00);Wire1.endTransmission();delay(1);Wire1.beginTransmission(0x68);Wire1.write(0x1C);Wire1.write(0x18);Wire1.endTransmission();delay(1);}g_refSet=false;initMockHistory();g_bootMs=millis();g_moodMs=millis();for(int i=0;i<MOOD_SAMPLES;i++)g_moodBuf[i]=75;Serial.println(F("====== 智能多肉宠物 ======"));Serial.print(F("MPU6050:"));Serial.println(g_mpuOk?F("OK"):F("FAIL"));g_fr=millis();g_bd=millis();g_sensMs=millis();g_mpuMs=millis();g_jsonMs=millis();g_startMs=millis();g_startPhase=0;}

void drawStartup(){unsigned long e=millis()-g_startMs;gfx->fillScreen(BLK);
  if(g_startPhase==0){int pct=min(100,(int)(e*100/START_DUR));gfx->setFont(&fonts::efontCN_24);gfx->setTextColor(GRN);gfx->setCursor(35,50);gfx->print("绿脉精灵");gfx->setFont(&fonts::efontCN_16);gfx->setCursor(85,80);gfx->printf("v1.0");int bx=30,by=110,bw=180,bh=16;gfx->drawRoundRect(bx,by,bw,bh,6,GRN);int fw=(bw-4)*pct/100;if(fw>0)gfx->fillRoundRect(bx+2,by+2,fw,bh-4,4,GRN);gfx->setFont(nullptr);gfx->setTextColor(GRN);gfx->setCursor(100,by+bh+8);gfx->printf("%d%%",pct);if(e>=START_DUR){g_startPhase=1;g_startMs=millis();}}
  else if(g_startPhase==1){float t=(float)e/HELLO_DUR;if(t>1)t=1;int sz=(int)(t*100);if(sz<20)sz=20;int cx=120,cy=115;gfx->fillCircle(cx,cy,sz,FC_H);gfx->drawCircle(cx,cy,sz,FC_H+0x0420);if(t>0.4f){int er=(int)((t-0.4f)/0.6f*16);if(er>16)er=16;gfx->fillCircle(cx-28,cy-20,er,BLK);gfx->fillCircle(cx+28,cy-20,er,BLK);gfx->fillCircle(cx-24,cy-24,er/3,WHT);gfx->fillCircle(cx+32,cy-24,er/3,WHT);}if(t>0.7f){int mr=(int)((t-0.7f)/0.3f*10);if(mr>10)mr=10;gfx->fillArc(cx,cy+25,mr/2,mr,0,180,BLK);}if(e>=HELLO_DUR){g_startPhase=2;g_startMs=millis();}}
  else if(g_startPhase==2){dEmo(HAPPY,millis());gfx->setFont(&fonts::efontCN_24);gfx->setTextColor(WHT);gfx->setCursor(30,210);gfx->print("你好，主人");float hp=(float)(e%600)/600*2*PI;int hs=8+(int)(sin(hp)*4);gfx->fillCircle(200,215,hs,0xFCC0);gfx->setFont(nullptr);if(e>=SMILE_DUR)g_startPhase=3;}
}
void loop(){unsigned long n=millis();
  if(g_startPhase<3){if(n-g_fr>=FR_MS){g_fr=n;drawStartup();gfx->pushSprite(0,0);}return;}
  hBt();if(n-g_sensMs>=SENSOR_MS){g_sensMs=n;g_soil=analogRead(SOIL);readSensors();applySensorOverride();}if(n-g_mpuMs>=MPU_MS){g_mpuMs=n;readMPU();}if(n-g_log.lastMs>=HIST_INTERVAL){recordHistory();}if(n-g_moodMs>=10000){g_moodMs=n;g_moodBuf[g_moodIdx]=calcMood();g_moodIdx=(g_moodIdx+1)%MOOD_SAMPLES;float sum=0;for(int i=0;i<MOOD_SAMPLES;i++)sum+=g_moodBuf[i];g_moodScore=sum/MOOD_SAMPLES;}if(g_ba&&(n-g_bsT>=BP_MS)){bz(0);g_ba=false;if(!g_buzMute&&g_ap){g_ap=false;if(g_apt==0)sAl(AT,ATL);else if(g_apt==1)sAl(AB,ABL);else if(g_apt==2)sAl(AS,ASL);else sAl(AZ,AZL);}}if(g_aa&&!g_ba&&!g_buzMute)upAl();if(g_blush&&n-g_blushMs>2000){g_blush=false;}if(n-g_jsonMs>=5000){g_jsonMs=n;Serial.printf("{\"lux\":%.0f,\"temp\":%.1f,\"humi\":%.0f,\"soil\":%d,\"accX\":%.1f,\"accY\":%.1f,\"mood\":%.0f}\n",g_lux,g_temp,g_humi,g_soil,g_accX,g_accY,g_moodScore);}if(n-g_fr>=FR_MS){g_fr=n;if(g_ui==UI_MAIN)drawMain();else if(g_ui==UI_DETAIL)drawDetail();else drawHistory();gfx->pushSprite(0,0);}}

void hBt(){bool raw=digitalRead(BTN);if(raw!=g_btnLast)g_bd=millis();if(millis()-g_bd>=DB_MS){if(raw!=g_bs){g_bs=raw;if(g_bs==LOW){Serial.println(F("[单击]"));g_ui=(UIState)(((int)g_ui+1)%3);sBp();}}}g_btnLast=raw;}

void readSensors(){float v=g_luxMeter.readLightLevel();if(v>=0)g_lux=v;swWire1ToSHT();float t,h;if(shtRead(t,h)){g_temp=t;g_humi=h;}}
void readMPU(){swWire1ToMPU();if(!g_mpuOk)return;Wire1.beginTransmission(0x68);Wire1.write(0x3B);if(Wire1.endTransmission()!=0)return;Wire1.requestFrom((uint8_t)0x68,(uint8_t)6);if(Wire1.available()<6)return;int16_t ax=(Wire1.read()<<8)|Wire1.read();int16_t ay=(Wire1.read()<<8)|Wire1.read();int16_t az=(Wire1.read()<<8)|Wire1.read();g_accX=ax/2048.0f*9.8f;g_accY=ay/2048.0f*9.8f;g_accZ=az/2048.0f*9.8f;g_accMag=sqrtf(g_accX*g_accX+g_accY*g_accY+g_accZ*g_accZ);if(!g_refSet&&g_accMag>8&&g_accMag<15){g_refX=g_accX;g_refY=g_accY;g_refZ=g_accZ;g_refSet=true;Serial.println(F("[MPU]水平参考已设定"));}if(g_accMag>CUTE_THRESH&&1){unsigned long n=millis();g_blush=true;g_blushMs=n;if(n-g_tapMs<500){g_tapCount++;if(g_tapCount>=2)Serial.println(F("[双击]可爱!"));else Serial.println(F("[摸头]脸红~"));}else{g_tapCount=1;Serial.println(F("[摸头]脸红~"));}g_tapMs=n;}}
bool shtRead(float&t,float&h){if(!g_shtOk)return false;Wire1.beginTransmission(0x44);Wire1.write(0x2C);Wire1.write(0x06);if(Wire1.endTransmission()!=0)return false;delay(15);Wire1.requestFrom((uint8_t)0x44,(uint8_t)6);if(Wire1.available()<6)return false;uint8_t d[6];for(int i=0;i<6;i++)d[i]=Wire1.read();if(shtCRC8(d,2)!=d[2]||shtCRC8(d+3,2)!=d[5])return false;t=-45.0f+175.0f*(float)((d[0]<<8)|d[1])/65535.0f;h=100.0f*(float)((d[3]<<8)|d[4])/65535.0f;if(h>100)h=100;if(h<0)h=0;return true;}
uint8_t shtCRC8(const uint8_t*d,int len){uint8_t c=0xFF;for(int i=0;i<len;i++){c^=d[i];for(int j=0;j<8;j++)c=(c&0x80)?(uint8_t)(c<<1)^0x31:(c<<1);}return c;}
void swWire1ToSHT(){Wire1.end();Wire1.begin(I2C1_SDA_SHT,I2C1_SCL_SHT);Wire1.setClock(100000);}
void swWire1ToMPU(){Wire1.end();Wire1.begin(I2C1_SDA_MPU,I2C1_SCL_MPU);Wire1.setClock(100000);delay(5);}

void applySensorOverride(){Emo tgt=g_userEmo;bool mute=false;uint8_t bl=BL_NORM;const char*rsn="";float am=sqrtf(g_accX*g_accX+g_accY*g_accY+g_accZ*g_accZ);float tilt=0;if(g_refSet){float dot=g_refX*g_accX+g_refY*g_accY+g_refZ*g_accZ;float mags=g_accMag*sqrtf(g_refX*g_refX+g_refY*g_refY+g_refZ*g_refZ);if(mags>0)tilt=acos(dot/mags)*57.3f;}bool shk=(tilt>TILT_ANGLE);if(shk&&g_mpuOk){tgt=DIZZY;rsn="摇晃->DIZZY";}else if(g_lux<LUX_DARK){tgt=SLEEP;mute=true;bl=BL_DIM;rsn="暗光->SLEEP";}else if(g_lux>LUX_BRIGHT){tgt=BURNT;rsn="暴晒->BURNT";}else if(g_shtOk&&g_humi>SHT_HUMI_HI&&g_temp>SHT_TEMP_HI){tgt=BURNT;rsn="桑拿->BURNT";}else if(g_soil>SOIL_DRY){tgt=THIRSTY;rsn="干旱->THIRSTY";}else{if(g_override)Serial.println(F("[恢复]正常"));g_override=false;g_buzMute=false;lcd.setBrightness(BL_NORM);g_dispEmo=g_userEmo;if(g_ui==UI_MAIN)g_dispEmo=g_userEmo;if(g_dispEmo==THIRSTY&&!g_aa&&!g_ba)sAl(AS,ASL);if(g_dispEmo==BURNT&&!g_aa&&!g_ba)sAl(AB,ABL);if(g_dispEmo!=THIRSTY&&g_dispEmo!=BURNT)stAl();g_wasOvrd=false;return;}if(g_ui==UI_MAIN)g_dispEmo=tgt;g_override=true;g_buzMute=mute;lcd.setBrightness(bl);if(mute)stAl();else if(tgt==BURNT&&!g_aa&&!g_ba)sAl(AB,ABL);else if(tgt==DIZZY&&!g_aa&&!g_ba)sAl(AZ,AZL);else if(tgt==THIRSTY&&!g_aa&&!g_ba)sAl(AS,ASL);if(!g_wasOvrd){Serial.print(F("[接管]"));Serial.println(rsn);}g_wasOvrd=true;}

void bz(int f){if(f<=0){ledcWrite(BCH,0);return;}ledcSetup(BCH,f,8);ledcWrite(BCH,128);}
void sBp(){if(g_buzMute)return;bz(BP_FQ);g_ba=true;g_bsT=millis();}
void sAl(const Step*p,int l){g_apn=p;g_al=l;g_as=0;g_aa=true;g_asT=millis();}
void stAl(){g_aa=false;if(!g_ba)bz(0);}
void upAl(){unsigned long n=millis();if(n-g_asT>=(unsigned long)g_apn[g_as].dur){g_as++;if(g_as>=g_al)g_as=0;g_asT=n;}bz(g_apn[g_as].freq);}
void recordHistory(){g_log.t[g_log.idx]=g_temp;g_log.h[g_log.idx]=g_humi;g_log.l[g_log.idx]=g_lux;g_log.s[g_log.idx]=g_soil;g_log.idx=(g_log.idx+1)%HIST_SIZE;g_log.lastMs=millis();}

void drawMain(){dEmo(g_dispEmo,millis());drawHeart(28,20,(int)g_moodScore);drawClock(170,16);if(g_blush){gfx->fillCircle(62,135,12,PNK);gfx->fillCircle(178,135,12,PNK);gfx->setTextColor(BLK);gfx->setTextSize(2);gfx->setCursor(80,200);gfx->print(">///<");}gfx->setFont(&fonts::efontCN_16);gfx->setTextSize(1);int y=218;if(g_soil>SOIL_DRY*0.8f){gfx->setTextColor(RED);gfx->setCursor(220,y);gfx->printf("干!%d",g_soil);y-=18;}if(g_lux<LUX_DARK*2||g_lux>LUX_BRIGHT*0.7f){gfx->setTextColor(ORG);gfx->setCursor(175,y);gfx->printf("光%.0f",g_lux);y-=18;}if(g_temp>SHT_TEMP_HI*0.85f&&g_humi>SHT_HUMI_HI*0.85f){gfx->setTextColor(RED);gfx->setCursor(175,y);gfx->printf("闷%.0fC",g_temp);y-=14;gfx->setCursor(175,y);gfx->printf("%.0f%%",g_humi);}gfx->setFont(nullptr);}
void drawDetail(){gfx->fillScreen(0xCE9F);gfx->setFont(&fonts::efontCN_16);gfx->setTextColor(BLK);gfx->setCursor(60,5);gfx->print("体检报告");gfx->fillRoundRect(8,22,224,40,8,0xDEFF);gfx->setCursor(14,28);gfx->printf("体温 %.1fC  %s",g_temp,g_temp>30?"好热!":(g_temp<20?"冷~":"舒适"));gfx->fillRoundRect(8,68,224,40,8,0xDEFF);gfx->setCursor(14,74);gfx->printf("湿度 %.0f%%  %s",g_humi,g_humi<40?"干燥":(g_humi>80?"水嫩":"刚好"));gfx->fillRoundRect(8,114,224,40,8,0xDFFF);gfx->setCursor(14,120);gfx->printf("光照 %.0flux  %s",g_lux,g_lux<LUX_DARK?"太黑":(g_lux>LUX_BRIGHT?"刺眼":"充足"));gfx->fillRoundRect(8,160,224,40,8,0xDEFF);int pct=map(g_soil,1000,3200,100,0);if(pct<0)pct=0;if(pct>100)pct=100;gfx->setCursor(14,166);gfx->printf("土壤 %d%%(%d)  %s",pct,g_soil,pct>60?"饱饱~":"渴!");}
void drawHistory(){gfx->fillScreen(0xE73C);gfx->setFont(&fonts::efontCN_16);gfx->setTextColor(BLK);gfx->setCursor(60,3);gfx->print("24h 回顾");const char*lbs[]={"温","湿","光","土"};for(int row=0;row<4;row++){int y=28+row*48;gfx->setCursor(4,y);gfx->print(lbs[row]);for(int i=0;i<HIST_SIZE;i++){int idx=(g_log.idx+i)%HIST_SIZE;float val;int h;if(row==0){val=g_log.t[idx];h=(int)((val-18)*8);}else if(row==1){val=g_log.h[idx];h=(int)(val/3);}else if(row==2){val=g_log.l[idx];h=(int)(val/160);}else{val=g_log.s[idx];h=(int)((val-1000)/70);}if(h<1)h=1;if(h>30)h=30;int x=22+i*9,by=y+14+30-h;gfx->fillRect(x,by,7,h,row==0?RED:(row==1?BLU:(row==2?YEL:GRN)));}}float aL=0;for(int i=0;i<HIST_SIZE;i++)aL+=g_log.l[(g_log.idx+i)%HIST_SIZE];aL/=HIST_SIZE;gfx->setCursor(5,222);if(aL>1500)gfx->print("主人,过去一天我有认真晒太阳哦!");else gfx->print("过去一天光线不太好,但也还OK~");}

// 可爱版: 大圆眼+高光, 简化脸盘
void dFB(uint16_t bg,uint16_t fc,int oY){gfx->fillScreen(bg);int cy=120+oY;gfx->fillCircle(120,cy,105,fc);gfx->drawCircle(120,cy,105,fc+0x0420);}

// 【可爱表情】重绘: 大圆眼 + 白高光 + 精致嘴型
void dEmo(Emo e,unsigned long n){switch(e){
// ★ HAPPY — 大圆眼+弧笑+腮红脉动
case HAPPY:{dFB(BG_H,FC_H,0);float ph=(float)(n%700)/700.0f*2*PI;int cr=10+(int)(3*(sin(ph)+1));
  // 腮红
  gfx->fillCircle(62,132,cr,PNK);gfx->fillCircle(178,132,cr,PNK);
  // 大圆眼 (黑底+白高光)
  gfx->fillCircle(84,100,17,BLK);gfx->fillCircle(156,100,17,BLK);
  gfx->fillCircle(88,95,7,WHT);gfx->fillCircle(160,95,7,WHT);
  // 微笑弧
  gfx->fillArc(120,155,5,16,0,180,BLK);
  // 眼角笑纹
  gfx->fillArc(70,100,2,6,200,340,BLK);gfx->fillArc(170,100,2,6,200,340,BLK);}break;

// ★ THIRSTY — 大圆眼+泪滴+波浪嘴
case THIRSTY:{dFB(BG_T,FC_T,0);
  // 大眼(微红)
  gfx->fillCircle(84,100,17,BLK);gfx->fillCircle(156,100,17,BLK);
  gfx->fillCircle(88,95,6,WHT);gfx->fillCircle(160,95,6,WHT);
  // 波浪嘴
  for(int x=100;x<140;x+=2)gfx->fillCircle(x,158+(int)(sin((float)(x-100)/40*PI)*6),3,BLK);
  // 泪滴
  g_t1+=2;g_t2+=2;if(g_t1>190||g_t1<0)g_t1=112;if(g_t2>190||g_t2<0)g_t2=112;
  auto tr=[&](int x,int y){gfx->fillCircle(x,y,6,TEL);gfx->fillTriangle(x-4,y+4,x+4,y+4,x,y+16,TEL);gfx->fillCircle(x-2,y-2,2,WHT);};
  tr(84,g_t1);tr(156,g_t2);}break;

// ★ BURNT — 大叉叉眼+波浪嘴+汗滴
case BURNT:{dFB(BG_B,FC_B,0);g_wb+=0.6f;int wx=(int)(sin(g_wb)*5);
  int el=84+wx,er=156+wx,ey=100;
  // 叉叉眼(粗)
  for(int t=-1;t<=1;t++){int xs=12;
    gfx->drawLine(el-xs,ey-xs+t,el+xs,ey+xs+t,BLK);gfx->drawLine(el-xs,ey+xs+t,el+xs,ey-xs+t,BLK);
    gfx->drawLine(er-xs,ey-xs+t,er+xs,ey+xs+t,BLK);gfx->drawLine(er-xs,ey+xs+t,er+xs,ey-xs+t,BLK);}
  // 波浪嘴
  for(int x=100+wx;x<140+wx;x+=2)gfx->fillCircle(x,158+(int)(sin((float)(x-100)/40*PI)*6),3,BLK);
  // 汗滴
  auto sw=[&](int x,int y){gfx->fillCircle(x,y,5,TEL);gfx->fillTriangle(x-3,y+3,x+3,y+3,x,y+12,TEL);gfx->fillCircle(x-1,y-1,2,WHT);};
  sw(94+wx,62);sw(146+wx,62);}break;

// ★ COZY — 眯眯眼(弧)+小嘴+浮动+星
case COZY:{g_fl+=0.07f;int fy=(int)(sin(g_fl)*8);
  dFB(BG_C,FC_H,fy);int ey=100+fy,my=155+fy,cy=130+fy;
  float cp=(float)(n%550)/550*2*PI;int cr=10+(int)(2.5f*(sin(cp)+1));
  gfx->fillCircle(62,cy,cr,PNK);gfx->fillCircle(178,cy,cr,PNK);
  // 眯眯眼(下弧)
  for(int t=0;t<6;t++){int r=16+t;gfx->fillArc(84,ey,r-1,r,180,360,BLK);gfx->fillArc(156,ey,r-1,r,180,360,BLK);}
  // 小嘴
  gfx->fillArc(120,my,2,6,0,180,BLK);
  // 眼角星星
  gfx->fillCircle(66,ey-14,3,YEL);gfx->fillCircle(174,ey-14,3,YEL);}break;

// ★ SLEEP — 横线眼+O嘴+鼻泡+星空+Zzz
case SLEEP:{dFB(BG_S,FC_N,0);
  // 闭眼横线
  for(int t=-2;t<=2;t++){gfx->drawFastHLine(68,100+t,30,BLK);gfx->drawFastHLine(140,100+t,30,BLK);}
  // O嘴
  gfx->fillCircle(120,155,6,BLK);
  // 鼻泡
  float bp=(float)(n%1800)/1800*2*PI;int br=4+(int)((sin(bp)+1)*3),by=140-(int)(sin(bp)*8);
  gfx->drawCircle(120,by,br,WHT);if(br>5)gfx->fillCircle(119,by-1,2,WHT);
  // 星空
  gfx->fillCircle(25,25,2,WHT);gfx->fillCircle(210,40,3,WHT);gfx->fillCircle(40,60,2,WHT);gfx->fillCircle(195,25,2,WHT);gfx->fillCircle(100,15,2,WHT);gfx->fillCircle(160,50,1,WHT);gfx->fillCircle(70,40,1,WHT);
  // Zzz
  if(n-g_zm>=450){g_zm=n;g_zi=(g_zi+1)%3;}int zx=175+g_zi*5,zy=20-g_zi*4;
  const char*zs[]={"Z","Zz","Zzz..."};gfx->setTextColor(WHT);gfx->setTextSize(3);gfx->setCursor(zx,zy);gfx->print(zs[g_zi]);}break;

// ★ DIZZY — 螺旋眼+叉叉+抖动
case DIZZY:{dFB(BG_Z,FC_Z,0);g_dz+=0.1f;int dx=(int)(sin(g_dz*1.7f)*5),dy=(int)(cos(g_dz*1.3f)*4);
  int el=84+dx,er=156+dx,ey=100+dy;
  // 螺旋眼
  for(int r=5;r<=18;r+=5){gfx->drawCircle(el,ey,r,BLK);gfx->drawCircle(er,ey,r,BLK);}
  gfx->fillCircle(el,ey,4,BLK);gfx->fillCircle(er,ey,4,BLK);
  // 小叉叉
  int xs=7;gfx->drawLine(el-xs,ey-xs,el+xs,ey+xs,RED);gfx->drawLine(el-xs,ey+xs,el+xs,ey-xs,RED);
  gfx->drawLine(er-xs,ey-xs,er+xs,ey+xs,RED);gfx->drawLine(er-xs,ey+xs,er+xs,ey-xs,RED);
  // 波浪嘴
  for(int x=100+dx;x<140+dx;x+=2)gfx->fillCircle(x,158+(int)(sin((float)(x-100)/40*PI*2)*5),2,BLK);
  // 旋转星
  for(int i=0;i<3;i++){float ang=g_dz*0.8f+i*2.1f;gfx->fillCircle(120+(int)(sin(ang)*50),50+(int)(cos(ang)*20),2,WHT);}
  // 腮红
  gfx->fillCircle(58+dx,130+dy,8,PNK);gfx->fillCircle(182+dx,130+dy,8,PNK);}break;
}}

float calcMood(){float s=0;if(g_soil>1500&&g_soil<2200)s+=25;else if(g_soil>1200&&g_soil<2600)s+=25-fabsf(g_soil-1850)/44;else s+=max(0.0f,25-fabsf(g_soil-1850)/30);if(g_temp>20&&g_temp<30)s+=25;else s+=max(0.0f,25-fabsf(g_temp-25)*3);if(g_lux>100&&g_lux<5000)s+=25;else if(g_lux>10)s+=25-fabsf(g_lux-2550)/200;else s+=0;if(g_humi>40&&g_humi<80)s+=25;else s+=max(0.0f,25-fabsf(g_humi-60)*1.2f);if(s>100)s=100;if(s<0)s=0;return s;}
void drawHeart(int x,int y,int sc){int r=14;gfx->fillCircle(x-r/2,y,r,0xFCC0);gfx->fillCircle(x+r/2,y,r,0xFCC0);gfx->fillTriangle(x-r*2+1,y+4,x+r*2-1,y+4,x,y+r*2+2,0xFCC0);gfx->setTextColor(BLK);gfx->setTextSize(2);gfx->setCursor(x-12,y-5);gfx->printf("%d%%",sc);}
void drawClock(int x,int y){unsigned long sec=(millis()-g_bootMs)/1000+8*3600;int h=(sec/3600)%24,m=(sec/60)%60;gfx->setTextColor(BLK);gfx->setTextSize(2);gfx->setCursor(x,y);gfx->printf("%02d:%02d",h,m);}
