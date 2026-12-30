#pragma once
#include <Arduino.h>
#include <esp_sntp.h>
#include <WiFi.h>
#include <WiFiManager.h>
#include <Preferences.h>
#include <RTClib.h>
#include <HX711.h>
#include <AccelStepper.h>
#include <ArduinoJson.h>
#include <mqtt_client.h>
#include <esp_crt_bundle.h>
#include "LocalConfig.h"
#include <sys/time.h>

constexpr int REV=4076, DIRS[]={1,1}, BUZ=4, ON=HIGH;
constexpr char ROOT[]="pillbox/pb01/";
WiFiManager wm;
WiFiManagerParameter host("host","MQTT hostname", "",100),user("user","MQTT user","",60),pass("pass","MQTT password","",80,"type='password'");
String broker,loginName,secret;
Preferences db;
RTC_DS3231 rtc;
HX711 hx;
AccelStepper motors[]={AccelStepper(8,19,5,18,17,false),AccelStepper(8,13,14,12,27,false)};
esp_mqtt_client_handle_t mq=nullptr;
struct Packet{char path[64],body[768];bool duringMotion;};
volatile bool motorBusy=false;
QueueHandle_t inbox;
volatile bool connected=false,syncNeeded=false;
bool hasRTC=false,updated=false;
enum Mode{IDLE,WAIT,MOVE,INDEX_ONE,SETTLE,CHECK,PICK,JOG};
Mode mode=IDLE;
const char* modes[]={"Rảnh","Chờ bấm nút","Đang quay","Quay một ô","Chờ hết rung","Kiểm tra cân","Chờ lấy","Vi chỉnh"};
struct Tray{int left,next;bool locked;};
Tray trays[2];
bool firstFill[2]={};
const char *keys[]={"tray1","tray2"};
bool lockedBeforeJog=true,lockedBeforeIndex=false;
int active=0,due[2]={},lastDay[2]={};
JsonDocument people,plan;
uint32_t since=0,lastBuzz=0,soundStart=0,lastSample=0,stableAt=0;
int pulses=0;
bool muted=false,stable=false,zeroed=false;
float weight=0,peak=0,factor=0,threshold=0;
long raw[10]={},offsetADC=0,meanADC=0;
int samples=0;
long spreadADC=0,emptyBand=0;
float deltaADC(){return float(meanADC-offsetADC);}
float dropBand(){return emptyBand*2.5f;}
void enter(Mode m){motorBusy=(m==MOVE||m==INDEX_ONE||m==JOG);mode=m;since=millis();syncNeeded=true;}
void beep(int n){pulses=n;soundStart=millis();}
void sendMsg(String path,JsonDocument& d,bool retain=true,int qos=1){
 if(!mq||(!connected&&!qos))return;
 String s;serializeJson(d,s);
 esp_mqtt_client_enqueue(mq,(String(ROOT)+path).c_str(),s.c_str(),s.length(),qos,retain,true);
}
void eventBox(const char* type,int p,const char* reason=""){
 JsonDocument d;d["type"]=type;d["person"]=p+1;d["reason"]=reason;
 d["ts"]=time(nullptr);if(factor)d["w_peak"]=peak;else d["peak_adc"]=peak;d["slot"]=p+1;
 serializeJson(d,Serial);Serial.println();sendMsg("event",d,false);
}
void mqttEvent(void*,esp_event_base_t,int32_t id,void* data){
 auto e=(esp_mqtt_event_handle_t)data;
 if(id==MQTT_EVENT_DISCONNECTED)connected=false;
 if(id==MQTT_EVENT_CONNECTED){
  for(auto suffix:{"cmd/+","config/persons","schedule/set"})
   esp_mqtt_client_subscribe(e->client,(String(ROOT)+suffix).c_str(),1);
  connected=syncNeeded=true;
 }
 if(id!=MQTT_EVENT_DATA||e->data_len!=e->total_data_len||e->topic_len>=64||e->data_len>=768)return;
 Packet x={};x.duringMotion=motorBusy;memcpy(x.path,e->topic,e->topic_len);memcpy(x.body,e->data,e->data_len);
 if(e->retain&&strstr(x.path,"/cmd/"))return;
 xQueueSend(inbox,&x,0);
}
void startMQ(){
 esp_mqtt_client_config_t c={};
 c.broker.address.hostname=broker.c_str();c.broker.address.port=8883;
 c.broker.address.transport=MQTT_TRANSPORT_OVER_SSL;
 if(broker==LOCAL_HOST){
  c.broker.verification.certificate=LOCAL_CA;
  c.broker.verification.common_name="pb01.local";
 }else c.broker.verification.crt_bundle_attach=esp_crt_bundle_attach;
 c.credentials.username=loginName.c_str();c.credentials.authentication.password=secret.c_str();
 c.session.last_will.topic="pillbox/pb01/status";c.session.last_will.msg="{\"online\":false}";
 c.session.last_will.qos=1;c.session.last_will.retain=true;
 mq=esp_mqtt_client_init(&c);
 if(mq){esp_mqtt_client_register_event(mq,MQTT_EVENT_ANY,mqttEvent,nullptr);esp_mqtt_client_start(mq);}
}
bool saveTray(int p){firstFill[p]=false;return db.putBytes(keys[p],&trays[p],sizeof(Tray))==sizeof(Tray);}
void clearSamples(){samples=0;stable=false;stableAt=millis();}
void weigh(){
 if(millis()-lastSample>800)clearSamples();
 if(!hx.is_ready())return;
 lastSample=millis();raw[samples++%10]=hx.read();
 if(samples<10){stableAt=millis();return;}
 long lo=raw[0],hi=lo;int64_t sum=0;
 for(long v:raw){lo=min(lo,v);hi=max(hi,v);sum+=v;}
 spreadADC=hi-lo;meanADC=sum/10;weight=factor?(meanADC-offsetADC)/factor:0;
 if(hi-lo>(factor?fabsf(factor)*0.06f:1500)||abs(meanADC)>8300000)stableAt=millis();
 stable=millis()-stableAt>=1000;
}
bool emptyPlate(){
 return stable&&zeroed&&(factor?fabsf(weight)<0.06f:fabsf(deltaADC())<=emptyBand);
}
float changeSize(){return factor?weight:fabsf(deltaADC());}
// Round successive boundaries, so eight relative movements total exactly REV.
constexpr int slotSteps(int n){return (REV*n+4)/8-(REV*(n-1)+4)/8;}
static_assert(slotSteps(1)+slotSteps(2)+slotSteps(3)+slotSteps(4)+
              slotSteps(5)+slotSteps(6)+slotSteps(7)+slotSteps(8)==REV,"slot sum");
void rotateBox(bool manual){
 auto &t=trays[active];
 if(!manual&&(t.locked||t.next<1||t.next>8)){eventBox("DENIED",active,"tray_locked");return;}
 if(manual)lockedBeforeIndex=t.locked;
 if(t.next<1||t.next>8)t.next=1;
 t.locked=true;
 if(!saveTray(active)){eventBox("ERROR",active,"NVS");return;}
 due[active]=0;peak=0;beep(0);
 auto &m=motors[active];
 enter(manual?INDEX_ONE:MOVE);
 m.enableOutputs();
 m.move(DIRS[active]*slotSteps(t.next));
}
void dispense(){
 auto &t=trays[active];threshold=factor?(people[active?"2":"1"]["min_g"]|0.f):dropBand();
 if(!t.left||!emptyPlate()||threshold<0.15f){
  eventBox("DENIED",active,"check_scale_tray_config");beep(3);return;
 }
 rotateBox(false);
}
// Persist a temporary lock during motion. A failed write must not enable another turn.
bool finishMotion(bool locked){
 auto &t=trays[active];
 t.locked=locked;
 if(!saveTray(active)){t.locked=true;eventBox("ERROR",active,"NVS");return false;}
 return true;
}
bool advanceSlot(){
 auto &t=trays[active];
 // A missed sensor reading does not prove the slot is still full.
 if(t.left>0)t.left--;
 t.next=t.next%8+1;
 if(!finishMotion(mode==INDEX_ONE&&lockedBeforeIndex))return false;
 if(t.left<=2&&mode!=INDEX_ONE)eventBox("TRAY_LOW",active);
 return true;
}
void machine(){
 uint32_t age=millis()-since;
 auto &m=motors[active];
 switch(mode){
 case IDLE:
  for(int i=0;i<2;i++)if(due[i]){
   active=i;muted=false;peak=0;lastBuzz=millis()-2000;enter(WAIT);break;
  }break;
 case WAIT:
  if(age>=300000){due[active]=0;eventBox("MISSED",active,"no_press");beep(0);enter(IDLE);}
  else if(!muted&&millis()-lastBuzz>=2000){beep(active+1);lastBuzz=millis();}
  break;
 case MOVE:case INDEX_ONE:case JOG:
  if(!m.run()){
   m.disableOutputs();
   if(mode==INDEX_ONE){
    if(advanceSlot())eventBox("OK",active,"indexed_one");
    clearSamples();
    enter(IDLE);
   }
   else if(mode==JOG){finishMotion(lockedBeforeJog);clearSamples();enter(IDLE);}
   else enter(SETTLE);
  }break;
 case SETTLE:if(age>=600){clearSamples();enter(CHECK);}break;
 case CHECK:
  if(stable&&zeroed&&changeSize()>=threshold){
   peak=changeSize();advanceSlot();
   beep(-1);enter(PICK);
  }else if(age>=8000){
   advanceSlot();
   eventBox("DISPENSE_FAIL",active,"inspect_tray");beep(5);enter(IDLE);
  }break;
 case PICK:
  if(stable)peak=max(peak,changeSize());
  if(emptyPlate()){eventBox("TAKEN",active);enter(IDLE);}
  else if(age>=300000){eventBox("MISSED",active,"not_picked");enter(IDLE);}
  break;
 }
}
void scheduleBox(){
 time_t now=time(nullptr);if(now<1700000000)return;
 tm local;localtime_r(&now,&local);char hh[6];strftime(hh,sizeof hh,"%H:%M",&local);
 int day=(now+25200)/86400;
 for(JsonObject s:plan["slots"].as<JsonArray>()){
  int p=(s["person"]|0)-1;
  if(p<0||p>1||!s["enabled"].as<bool>()||s["time"].as<String>()!=hh||day<=lastDay[p])continue;
  lastDay[p]=day;
  if(db.putInt(p?"day2":"day1",day)&&!due[p])due[p]=1;
 }
}
bool validTime(String v){
 return v.length()==5&&v[2]==':'&&isDigit(v[0])&&isDigit(v[1])&&isDigit(v[3])&&isDigit(v[4])&&v.toInt()<24&&v.substring(3).toInt()<60;
}
void receiveBox(Packet &x){
 String path=String(x.path).substring(strlen(ROOT));JsonDocument d;
 if(deserializeJson(d,x.body))return;
 if(path=="config/persons"||path=="schedule/set"){
  bool config=path=="config/persons";
  if(!config&&d["slots"].size()!=2)return;
  for(int i=0;i<2;i++){
   if(config){
    JsonObject a=d[i?"2":"1"].as<JsonObject>();float f=a["min_g"]|0.f;
    if(f<0.15f||f>500||!a["name"].is<const char*>()||!a["drug"].is<const char*>())return;
   }else{
    JsonObject a=d["slots"][i].as<JsonObject>();
    if(a["person"]!=i+1||!validTime(a["time"].as<String>())||!a["enabled"].is<bool>())return;
   }
  }
  const char *key=config?"people":"plan";
  if(db.getString(key)!=x.body&&!db.putString(key,x.body))return;
  (config?people:plan)=d;syncNeeded=true;return;
 }
 int p=(d["person"]|0)-1;
 if(p<0||p>1)return;
 int64_t stamp=d["stamp"]|int64_t(0);
 static int64_t previous=0;
 if(stamp<=previous||llabs(stamp/1000-time(nullptr))>20){eventBox("DENIED",p,"expired");return;}
 previous=stamp;
 if(path=="cmd/silence"){muted=true;beep(0);return;}
 if(x.duringMotion||motorBusy){eventBox("DENIED",p,"busy");return;}
 if(path=="cmd/dispense"){
  // A scheduled move that already finished must be counted exactly once.
  if(mode==SETTLE||mode==CHECK){
   if(!advanceSlot())return;
   eventBox("UNCONFIRMED",active,"manual_override");
  }else if(mode==PICK)eventBox("UNCONFIRMED",active,"manual_override");
  active=p;
  enter(IDLE);
  rotateBox(true);return;
 }
 if(mode!=IDLE||due[0]||due[1]){eventBox("DENIED",p,"busy");return;}
 active=p;auto &t=trays[p];int n=d["left"]|-1;int steps=d["steps"]|0;float grams=d["grams"]|0.f;
 if(path=="cmd/tare"&&stable){offsetADC=meanADC;
  // Learn the empty-plate noise once. Never follow a load or re-zero on a reconnect.
  emptyBand=max(100L,2*spreadADC);zeroed=true;clearSamples();}
 else if(path=="cmd/calibrate"&&stable&&zeroed&&grams>=1&&grams<=1000&&abs(meanADC-offsetADC)>100){
  factor=(meanADC-offsetADC)/grams;db.putFloat("factor",factor);clearSamples();
 }else if(path=="cmd/jog"&&steps&&steps>=-100&&steps<=100){
  lockedBeforeJog=t.locked;
  t.locked=true;if(!saveTray(p)){eventBox("ERROR",p,"NVS");return;}
  motors[p].enableOutputs();motors[p].move(steps);enter(JOG);
 }else if(path=="cmd/set_home"){
  motors[p].setCurrentPosition(0);t.locked=false;t.left=0;t.next=1;if(!saveTray(p))t.locked=true;
 }else if(path=="cmd/tray_reset"&&(!t.locked||(firstFill[p]&&d["aligned"].as<bool>()))&&n>=0&&n<=8){
  t.left=n;t.next=1;t.locked=false;
  if(!saveTray(p)){t.locked=true;eventBox("ERROR",p,"NVS");return;}
 }else if(path=="cmd/reboot")ESP.restart();
 else{eventBox("DENIED",p,"check_parameters_or_lock");return;}
 syncNeeded=true;eventBox("OK",p,path.c_str());
}
void reportBox(){
 JsonDocument d;d["online"]=true;d["rssi"]=WiFi.RSSI();d["fw"]="PB1-45P";d["ts"]=time(nullptr);sendMsg("status",d);
 d.clear();d["mode"]=modes[mode];d["person"]=mode==IDLE?0:active+1;d["factor"]=factor;d["tare"]=zeroed;
 d["people"]=people.as<JsonVariant>();sendMsg("state",d);
 for(int i=0;i<2;i++){
  d.clear();d["left"]=trays[i].left;d["locked"]=trays[i].locked;d["firstFill"]=firstFill[i];d["next"]=trays[i].next;sendMsg(i?"tray/2":"tray/1",d);
 }
 if(plan.size())sendMsg("schedule/active",plan);
}
void initBox(){
 Serial.begin(115200);pinMode(BUZ,OUTPUT);digitalWrite(BUZ,!ON);
 db.begin("pillbox",false);
 for(int i=0;i<2;i++){
  pinMode(32+i,INPUT_PULLUP);
  auto &m=motors[i];m.enableOutputs();m.disableOutputs();m.setMaxSpeed(620);m.setAcceleration(380);
  firstFill[i]=!db.isKey(keys[i]);
  if(db.getBytes(keys[i],&trays[i],sizeof(Tray))!=sizeof(Tray))trays[i]={0,1,true};
  lastDay[i]=db.getInt(i?"day2":"day1",0);
 }
 factor=db.getFloat("factor",0);deserializeJson(people,db.getString("people"));deserializeJson(plan,db.getString("plan"));
 hx.begin(25,26);Wire.begin(21,22);hasRTC=rtc.begin();
 if(hasRTC&&!rtc.lostPower()){
  timeval tv={};tv.tv_sec=rtc.now().unixtime();settimeofday(&tv,nullptr);
 }
 inbox=xQueueCreate(8,sizeof(Packet));
 broker=LOCAL_HOST;loginName="esp";secret=LOCAL_PASS;
 wm.addParameter(&host);wm.addParameter(&user);wm.addParameter(&pass);
 wm.setSaveParamsCallback([](){
  if(strlen(host.getValue())&&strlen(user.getValue())&&strlen(pass.getValue())){
   db.putString("broker",host.getValue());db.putString("login",user.getValue());db.putString("secret",pass.getValue());
   broker=host.getValue();loginName=user.getValue();secret=pass.getValue();
   Serial.println("Reset after WiFi setup to apply broker changes");
  }
 });
 wm.setConfigPortalBlocking(false);wm.setConfigPortalTimeout(180);
 WiFi.mode(WIFI_STA);WiFi.setAutoReconnect(true);
 if((!digitalRead(32)&&!digitalRead(33))||!broker.length())wm.startConfigPortal("TuThuoc-PB01",AP_PASS);
 else WiFi.begin();
 WiFi.onEvent([](WiFiEvent_t,WiFiEventInfo_t){Serial.println(WiFi.localIP());},ARDUINO_EVENT_WIFI_STA_GOT_IP);
 configTime(0,0,"pool.ntp.org","time.google.com");setenv("TZ","ICT-7",1);tzset();
}
void tickBox(){
 static uint32_t sec=0,report=0;
 static bool old[2]={1,1},pin[2]={1,1};static uint32_t changed[2]={};
 bool moving=motorBusy;
 if(!moving){
  wm.process();
  if(mode!=SETTLE)weigh();
  Packet x;if(xQueueReceive(inbox,&x,0))receiveBox(x);
  if(millis()-sec>=1000){
   sec=millis();
   if(WiFi.isConnected()&&time(nullptr)>1700000000){
    if(!mq&&broker.length()&&!wm.getConfigPortalActive())startMQ();
    if(hasRTC&&!updated&&sntp_get_sync_status()==SNTP_SYNC_STATUS_COMPLETED){
     rtc.adjust(DateTime((uint32_t)time(nullptr)));updated=true;
    }
   }
   scheduleBox();
   if(connected){
    JsonDocument d;
    if(factor&&zeroed)d["g"]=weight;
    d["relative"]=!factor;d["raw"]=meanADC;
    if(zeroed){
     d["delta_adc"]=deltaADC();
     if(!factor){d["drop_adc"]=dropBand();d["empty_adc"]=emptyBand;}
    }
    d["stable"]=stable;d["ready"]=millis()-lastSample<800&&samples>=10;
    sendMsg("sensor/weight",d,false,0);
   }
  }
  if(connected&&(syncNeeded||millis()-report>10000)){syncNeeded=false;report=millis();reportBox();}
 }
 machine();
 for(int i=0;i<2;i++){
  bool b=digitalRead(32+i);
  if(b!=pin[i]){pin[i]=b;changed[i]=millis();}
  if(old[i]!=b&&millis()-changed[i]>40){
   old[i]=b;
   if(!b){
    if(mode==WAIT&&active==i)dispense();
    else{beep(3);eventBox("DENIED",i,"wrong_button");}
   }
  }
 }
 uint32_t dt=millis()-soundStart;
 bool sound=pulses<0?dt<850:dt<unsigned(pulses)*240&&dt%240<115;
 digitalWrite(BUZ,sound?ON:!ON);
 if(!motorBusy)delay(2);
}
