#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>
#include <AccelStepper.h>
#include <HX711.h>
#include <Preferences.h>
#include <RTClib.h>
#include <WiFi.h>
#include <Wire.h>
#include <mqtt_client.h>
#include <esp_sntp.h>
#include <sys/time.h>
#include <esp_idf_version.h>

#if __has_include("Network.h") && __has_include("WifiPrivate.h")
#include "Network.h"
#include "WifiPrivate.h"
#else
#warning "PB01: configure Network.h and WifiPrivate.h before flashing. Offline build."
#define WIFI_SSID ""
#define WIFI_PASSWORD ""
#define MQTT_HOST ""
#define MQTT_PASS ""
static const char MQTT_CA[] = "";
#endif

namespace pb {
constexpr char prefix[] = "pillbox/pb01/";
constexpr int halfStepsPerRevolution = 4076;  // nửa bước/vòng, cần đối chiếu với hộp số thực tế
constexpr int buzzer = 4;
constexpr int buttons[2] = {32, 33};
constexpr float emptyMargin = 0.06f;
constexpr uint32_t waitMs = 300000;
Preferences nv;
RTC_DS3231 rtc;
HX711 hx;
AccelStepper motors[] = {AccelStepper(8, 19, 5, 18, 17, false), AccelStepper(8, 13, 14, 12, 27, false)};
struct Tray {
  uint8_t left, next;
  bool locked;
};
Tray trays[2] = {{0, 1, true}, {0, 1, true}};
const char* keys[] = {"tray1", "tray2"};
enum Mode { IDLE, WAIT, MOVE, SETTLE, CHECK, PICK, JOG };
const char* names[] = {"IDLE", "WAIT", "MOVE", "SETTLE", "CHECK", "PICK", "JOG"};
Mode mode = IDLE;
int selected = 0, pulses = 0;
uint32_t since = 0, buzzAt = 0, lastBeep = 0;
int64_t lastStamp = 0, jobStamp = 0;
bool rtcOK = false, muted = false, due[2] = {}, haveStorage = false;
int lastDay[2] = {};
JsonDocument plan;
struct Packet {
  char path[48];
  char body[1536];
  bool busy;
};
QueueHandle_t inbox;
esp_mqtt_client_handle_t mqtt = nullptr;
volatile bool online = false, dirty = true, moving = false;
void enter(Mode m) {
  mode = m;
  since = millis();
  moving = m == MOVE || m == JOG;
  dirty = true;
}
void beep(int count) {
  pulses = count;
  buzzAt = millis();
}
bool save(int i) {
  if (haveStorage && nv.putBytes(keys[i], &trays[i], sizeof(Tray)) == sizeof(Tray)) {
    return true;
  }
  trays[i].locked = true;
  return false;
}
void publish(const char* topic, JsonDocument& d, bool retained = false, int qos = 1) {
  if (!online || !mqtt) {
    return;
  }
  String data;
  serializeJson(d, data);
  esp_mqtt_client_enqueue(mqtt, (String(prefix) + topic).c_str(), data.c_str(), data.length(), qos,
                          retained, true);
}
void event(const char* type, int i, const char* reason, int64_t stamp = 0) {
  JsonDocument d;
  d["ts"] = (int64_t)time(nullptr);
  d["person"] = i + 1;
  d["type"] = type;
  d["reason"] = reason;
  d["stamp"] = stamp;
  serializeJson(d, Serial);
  Serial.println();
  publish("event", d);
  dirty = true;
}
// Callback MQTT chỉ xếp hàng. Vòng lặp chính thực hiện lệnh và điều khiển động cơ.
void onMqtt(void*, esp_event_base_t, int32_t id, void* ptr) {
  auto e = (esp_mqtt_event_handle_t)ptr;
  if (id == MQTT_EVENT_ERROR && e->error_handle) {
    Serial.printf("[MQTT] error=%d TLS=0x%x verify=0x%x\n", int(e->error_handle->error_type),
                  unsigned(e->error_handle->esp_tls_last_esp_err), unsigned(e->error_handle->esp_tls_cert_verify_flags));
  }
  if (id == MQTT_EVENT_DISCONNECTED) {
    Serial.println("[MQTT] Disconnected");
    online = false;
  }
  if (id == MQTT_EVENT_CONNECTED) {
    esp_mqtt_client_subscribe(e->client, "pillbox/pb01/cmd/+", 1);
    esp_mqtt_client_subscribe(e->client, "pillbox/pb01/schedule/set", 1);
    Serial.println("[MQTT] Connected to local Aedes");
    online = true;
    dirty = true;
  }
  if (id != MQTT_EVENT_DATA || e->retain || e->current_data_offset != 0 ||
      e->data_len != e->total_data_len) {
    return;
  }
  Packet packet = {};
  int len = e->topic_len - int(strlen(prefix));
  if (len <= 0 || len >= int(sizeof(packet.path)) || e->data_len < 1 ||
      e->data_len >= int(sizeof(packet.body)) || memcmp(e->topic, prefix, strlen(prefix))) {
    return;
  }
  memcpy(packet.path, e->topic + strlen(prefix), len);
  memcpy(packet.body, e->data, e->data_len);
  packet.busy = moving;
  xQueueSend(inbox, &packet, 0);
}
void connectBroker() {
  esp_mqtt_client_config_t c = {};
  static const char will[] = "{\"online\":false}";
#if ESP_IDF_VERSION_MAJOR >= 5
  c.buffer.size = 2048;
  c.broker.address.hostname = MQTT_HOST;
  c.broker.address.port = 8883;
  c.broker.address.transport = MQTT_TRANSPORT_OVER_SSL;
  c.broker.verification.certificate = MQTT_CA;
  c.credentials.username = "device";
  c.credentials.client_id = "pb01-device";
  c.credentials.authentication.password = MQTT_PASS;
  c.session.last_will.topic = "pillbox/pb01/status";
  c.session.last_will.msg = will;
  c.session.last_will.qos = 1;
  c.session.last_will.retain = true;
  c.session.keepalive = 10;
#else
  c.buffer_size = 2048;
  c.host = MQTT_HOST;
  c.port = 8883;
  c.transport = MQTT_TRANSPORT_OVER_SSL;
  c.cert_pem = MQTT_CA;
  c.username = "device";
  c.client_id = "pb01-device";
  c.password = MQTT_PASS;
  c.lwt_topic = "pillbox/pb01/status";
  c.lwt_msg = will;
  c.lwt_retain = true;
  c.lwt_qos = 1;
  c.keepalive = 10;
#endif
  mqtt = esp_mqtt_client_init(&c);
  if (mqtt) {
    esp_mqtt_client_register_event(mqtt, MQTT_EVENT_ANY, onMqtt, nullptr);
    esp_mqtt_client_start(mqtt);
  }
}

long samples[10] = {}, adc = 0, offset = 0;
int count = 0, pos = 0;
float factor = 0, weight = 0;
bool zeroed = false, stable = false;
uint32_t sampled = 0, stableStart = 0;
void clearWindow() {
  pos = count = 0;
  stable = false;
  stableStart = millis();
}
bool ready() {
  return count == 10 && millis() - sampled < 800;
}
bool calibrated() {
  return factor != 0 && isfinite(factor);
}
bool emptyPlate() {
  return ready() && stable && zeroed && calibrated() && fabsf(weight) < emptyMargin;
}
// Mỗi lần bật nguồn cần lấy mốc trống. NVS chỉ lưu hệ số hiệu chuẩn.
void weigh() {
  if (millis() - sampled >= 800) {
    clearWindow();
  }
  if (!hx.is_ready()) {
    return;
  }
  sampled = millis();
  samples[pos] = hx.read();
  pos = (pos + 1) % 10;
  if (count < 10) {
    ++count;
  }
  if (count != 10) {
    return;
  }
  int64_t sum = 0;
  long lo = samples[0], hi = lo;
  for (long n : samples) {
    lo = min(lo, n);
    hi = max(hi, n);
    sum += n;
  }
  adc = sum / 10;
  weight = zeroed && calibrated() ? (adc - offset) / factor : 0;
  if (hi - lo > (calibrated() ? fabsf(factor) * emptyMargin : 1500) || hi >= 8300000 || lo <= -8300000) {
    stableStart = millis();
  }
  stable = millis() - stableStart >= 600;
}
void sendWeight() {
  JsonDocument d;
  d["ready"] = ready();
  d["stable"] = stable && ready();
  d["empty"] = emptyPlate();
  d["zeroed"] = zeroed;
  d["calibrated"] = calibrated();
  if (ready()) {
    d["raw"] = adc;
  }
  if (ready() && calibrated() && zeroed) {
    d["g"] = weight;
  }
  publish("sensor/weight", d, false, 0);
}
void report() {
  dirty = false;
  JsonDocument d;
  d["online"] = true;
  d["ts"] = (int64_t)time(nullptr);
  d["fw"] = "PB01-2.0-LAN";
  d["rssi"] = WiFi.RSSI();
  publish("status", d, true);
  d.clear();
  d["mode"] = names[mode];
  d["person"] = mode == IDLE ? 0 : selected + 1;
  publish("state", d);
  for (int i = 0; i < 2; i++) {
    d.clear();
    d["left"] = trays[i].left;
    d["next"] = trays[i].next;
    d["locked"] = trays[i].locked;
    publish(i ? "tray/2" : "tray/1", d);
  }
  if (plan["slots"].size() == 2) {
    publish("schedule/active", plan);
  }
  sendWeight();
}
bool validTime(String s) {
  return s.length() == 5 && s[2] == ':' && isDigit(s[0]) && isDigit(s[1]) && isDigit(s[3]) &&
         isDigit(s[4]) && s.toInt() <= 23 && s.substring(3).toInt() <= 59;
}
bool validPlan(JsonDocument& d) {
  if (!d["slots"].is<JsonArray>() || d["slots"].size() != 2) {
    return false;
  }
  for (int i = 0; i < 2; i++) {
    JsonObject s = d["slots"][i].as<JsonObject>();
    float threshold = s["min_g"] | 0.f;
    if (s["person"].as<int>() != i + 1 || !s["enabled"].is<bool>() ||
        !validTime(s["time"].as<String>()) || !s["name"].is<const char*>() ||
        !s["drug"].is<const char*>() || !strlen(s["name"]) || strlen(s["name"]) > 128 ||
        strlen(s["drug"]) > 160 || !isfinite(threshold) || threshold < 0.15f || threshold > 500) {
      return false;
    }
  }
  return true;
}
// Chỉ ghi nhận một lần mỗi ngày, kể cả khi khởi động lại trong cùng phút.
void schedule() {
  time_t now = time(nullptr);
  if (now < 1700000000 || !haveStorage) {
    return;
  }
  tm local;
  localtime_r(&now, &local);
  char clock[6];
  strftime(clock, sizeof clock, "%H:%M", &local);
  int day = (now + 25200) / 86400;
  for (int i = 0; i < 2; i++) {
    JsonObject slot = plan["slots"][i].as<JsonObject>();
    if (!slot["enabled"].as<bool>() || slot["time"].as<String>() != clock || lastDay[i] >= day) {
      continue;
    }
    if (nv.putInt(i ? "day2" : "day1", day)) {
      lastDay[i] = day;
      due[i] = true;
    }
  }
}
bool trackPickup = false;
void dispense(int i, int64_t stamp) {
  auto& t = trays[i];
  if (!haveStorage || t.locked || !t.left) {
    event("DENIED", i, "check_tray", stamp);
    return;
  }
  // Nếu mất nguồn trong lúc quay, khay phải được kiểm tra trước khi dùng lại.
  t.locked = true;
  if (!save(i)) {
    event("ERROR", i, "NVS", stamp);
    return;
  }
  const bool overlap = mode == CHECK || mode == PICK;
  if (overlap) event("UNVERIFIED", selected, "next_cycle", jobStamp);
  trackPickup = !overlap && emptyPlate() && validPlan(plan);
  selected = i;
  jobStamp = stamp;
  due[i] = false;
  beep(0);
  // Làm tròn vị trí tích lũy để tránh cộng dồn sai số qua bảy ngăn.
  int steps = lroundf(halfStepsPerRevolution * t.next / 8.f) -
              lroundf(halfStepsPerRevolution * (t.next - 1) / 8.f);
  motors[i].enableOutputs();
  motors[i].move(steps);
  clearWindow();
  enter(MOVE);
}
void receive(const Packet& pkt) {
  JsonDocument d;
  if (deserializeJson(d, pkt.body)) {
    return;
  }
  String path = pkt.path;
  int i = path == "schedule/set" ? 0 : (d["person"] | 0) - 1;
  if (i < 0 || i > 1) {
    return;
  }
  int64_t stamp = d["stamp"] | int64_t(0);
  if (!haveStorage || stamp <= lastStamp || llabs(stamp / 1000 - time(nullptr)) > 20) {
    event("DENIED", i, "expired_or_duplicate", stamp);
    return;
  }
  if (!nv.putLong64("stamp", stamp)) {
    event("ERROR", i, "NVS", stamp);
    return;
  }
  lastStamp = stamp;
  if (path == "cmd/silence") {
    muted = true;
    beep(0);
    event("OK", i, "silence", stamp);
    return;
  }
  const bool nextCycle = path == "cmd/dispense" && (mode == CHECK || mode == PICK);
  if ((mode != IDLE && !nextCycle) || due[0] || due[1] || pkt.busy) {
    event("DENIED", i, "busy", stamp);
    return;
  }
  if (path == "schedule/set") {
    if (!validPlan(d)) {
      event("DENIED", i, "invalid_schedule", stamp);
      return;
    }
    d["revision"] = stamp;
    String saved;
    serializeJson(d, saved);
    if (nv.putString("plan", saved) != saved.length()) {
      event("ERROR", i, "NVS", stamp);
      return;
    }
    plan = d;
    dirty = true;
    return;
  }
  if (path == "cmd/dispense") {
    dispense(i, stamp);
    return;
  }
  float grams = d["grams"] | 0.f;
  int steps = d["steps"] | 0;
  if (path == "cmd/tare" && stable && ready()) {
    offset = adc;
    zeroed = true;
    clearWindow();
  } else if (path == "cmd/calibrate" && stable && ready() && zeroed && grams >= 1 && grams <= 1000 &&
             labs(adc - offset) > 100) {
    float gain = (adc - offset) / grams;
    if (!nv.putFloat("gain", gain)) {
      event("ERROR", i, "NVS", stamp);
      return;
    }
    factor = gain;
    clearWindow();
  } else if (path == "cmd/tray_reset" && d["left"].as<int>() == 7) {
    trays[i] = {7, 1, false};
    if (!save(i)) {
      event("ERROR", i, "NVS", stamp);
      return;
    }
  } else if (path == "cmd/jog" && !trays[i].left && (steps == 20 || steps == -20)) {
    selected = i;
    jobStamp = stamp;
    motors[i].enableOutputs();
    motors[i].move(steps);
    clearWindow();
    enter(JOG);
    return;
  } else {
    event("DENIED", i, "invalid_or_not_ready", stamp);
    return;
  }
  event("OK", i, path.c_str(), stamp);
}
void machine() {
  uint32_t age = millis() - since;
  auto& m = motors[selected];
  auto& t = trays[selected];
  switch (mode) {
    case IDLE:
      for (int i = 0; i < 2; i++) {
        if (due[i]) {
          selected = i;
          muted = false;
          lastBeep = millis() - 2000;
          enter(WAIT);
          break;
        }
      }
      break;
    case WAIT:
      if (age >= waitMs) {
        due[selected] = false;
        beep(0);
        event("MISSED", selected, "no_press");
        enter(IDLE);
      } else if (!muted && millis() - lastBeep >= 2000) {
        lastBeep = millis();
        beep(selected + 1);
      }
      break;
    case JOG:
    case MOVE:
      if (!m.run()) {
        m.disableOutputs();
        if (mode == JOG) {
          event("OK", selected, "jog", jobStamp);
          enter(IDLE);
          break;
        }
        // Một lần quay chỉ trừ một ngăn. Cân chỉ theo dõi lượt lấy.
        t.locked = false;
        --t.left;
        if (t.left) {
          ++t.next;
        }
        if (!save(selected)) {
          event("ERROR", selected, "NVS", jobStamp);
          enter(IDLE);
          break;
        }
        enter(SETTLE);
      }
      break;
    case SETTLE:
      if (age >= 600) {
        clearWindow();
        if (trackPickup) {
          event("OK", selected, "indexed_one", jobStamp);
          enter(CHECK);
        } else {
          event("UNVERIFIED", selected, "no_baseline", jobStamp);
          enter(IDLE);
        }
      }
      break;
    case CHECK:
      if (due[0] || due[1]) {
        event("UNVERIFIED", selected, "next_schedule", jobStamp);
        enter(IDLE);
      } else if (ready() && stable && weight >= plan["slots"][selected]["min_g"].as<float>()) {
        enter(PICK);
      } else if (age >= 8000) {
        event("UNVERIFIED", selected, "no_reading", jobStamp);
        enter(IDLE);
      }
      break;
    case PICK:
      if (due[0] || due[1] || !ready()) {
        event("UNVERIFIED", selected, ready() ? "next_schedule" : "scale_offline", jobStamp);
        enter(IDLE);
      } else if (emptyPlate()) {
        event("TAKEN", selected, "plate_empty", jobStamp);
        enter(IDLE);
      } else if (age >= waitMs) {
        event("MISSED", selected, "not_picked", jobStamp);
        enter(IDLE);
      }
      break;
  }
}
void begin() {
  Serial.begin(115200);
  pinMode(buzzer, OUTPUT);
  digitalWrite(buzzer, LOW);
  haveStorage = nv.begin("pb01v1", false);
  for (int i = 0; i < 2; i++) {
    pinMode(buttons[i], INPUT_PULLUP);
    motors[i].disableOutputs();
    motors[i].setMaxSpeed(620);
    motors[i].setAcceleration(380);
    auto& t = trays[i];
    if (nv.getBytesLength(keys[i]) != sizeof(Tray) || nv.getBytes(keys[i], &t, sizeof t) != sizeof t ||
        t.left > 7 || t.next < 1 || t.next > 7 || (t.left && t.left + t.next != 8)) {
      t = {0, 1, true};
    }
    lastDay[i] = nv.getInt(i ? "day2" : "day1", 0);
  }
  lastStamp = nv.getLong64("stamp", 0);
  factor = nv.getFloat("gain", 0);
  if (deserializeJson(plan, nv.getString("plan", "{}")) || !validPlan(plan)) {
    plan.clear();
  }
  hx.begin(25, 26);
  pinMode(25, INPUT_PULLUP);
  Wire.begin(21, 22);
  rtcOK = rtc.begin();
  if (rtcOK && !rtc.lostPower()) {
    timeval tv = {};
    tv.tv_sec = rtc.now().unixtime();
    settimeofday(&tv, nullptr);
  }
  inbox = xQueueCreate(6, sizeof(Packet));
  if (strlen(WIFI_SSID) && strlen(MQTT_HOST) && inbox) {
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    configTime(0, 0, "pool.ntp.org", "time.google.com");
  } else {
    Serial.println("PB01 offline: check WiFi and Network.h");
  }
  setenv("TZ", "ICT-7", 1);
  tzset();
}
void tick() {
  static uint32_t lastSecond = 0, reported = 0, edge[2] = {};
  static bool previous[2] = {true, true}, raw[2] = {true, true}, synced = false;
  if (!moving) {
    if (mode != SETTLE) {
      weigh();
    }
    if (millis() - lastSecond >= 1000) {
      lastSecond = millis();
      static uint32_t diag = 0;
      if (!online && (!diag || millis() - diag >= 10000)) {
        diag = millis();
        Serial.printf("[PB01] WiFi=%d IP=%s UTC=%ld MQTT=%s:8883\n", int(WiFi.status()),
                      WiFi.localIP().toString().c_str(), long(time(nullptr)), MQTT_HOST);
        if (WiFi.isConnected() && time(nullptr) < 1700000000) Serial.println("[TIME] Waiting for NTP or RTC");
      }
      if (WiFi.isConnected() && time(nullptr) > 1700000000) {
        if (!mqtt && strlen(MQTT_HOST)) {
          connectBroker();
        }
        if (rtcOK && !synced && sntp_get_sync_status() == SNTP_SYNC_STATUS_COMPLETED) {
          rtc.adjust(DateTime((uint32_t)time(nullptr)));
          synced = true;
        }
      }
      schedule();
      if (online) {
        sendWeight();
      }
    }
    static Packet pkt;
    if (inbox && xQueueReceive(inbox, &pkt, 0)) {
      receive(pkt);
    }
    if (online && !moving && (dirty || millis() - reported >= 5000)) {
      report();
      reported = millis();
    }
  }
  machine();
  for (int i = 0; i < 2; i++) {
    bool pin = digitalRead(buttons[i]);
    if (pin != raw[i]) {
      edge[i] = millis();
      raw[i] = pin;
    }
    if (pin != previous[i] && millis() - edge[i] > 40) {
      previous[i] = pin;
      if (!pin && mode == WAIT) {
        if (i == selected) {
          dispense(i, 0);
        } else {
          event("DENIED", i, "wrong_button");
        }
      }
    }
  }
  uint32_t dt = millis() - buzzAt;
  digitalWrite(buzzer, dt < unsigned(pulses) * 240 && dt % 240 < 115 ? HIGH : LOW);
  if (!moving) {
    delay(2);
  }
}
}  // namespace pb
