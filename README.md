# Tủ thuốc thông minh 2 tầng – nhắc giờ, chia thuốc, xác nhận đã uống

> **IoT Apps Dev** · ESP32 · MQTT · Node-RED Dashboard · PlatformIO · KiCad

| | |
|---|---|
| **Sinh viên thực hiện** | Vũ Việt Anh – 23001579 |
| **Giảng viên hướng dẫn** | Nguyễn Anh Tuấn |
| **Vi điều khiển** | 1 × ESP32-WROOM-32 |
| **Cơ cấu chia thuốc** | 2 khay độc lập (mỗi người 1 khay), mỗi khay 8 ngăn (1 ngăn rỗng + 7 ngăn thuốc), mỗi khay 1 động cơ bước 28BYJ-48 |
| **Truyền thông** | MQTT/TLS (HiveMQ Cloud) → Node-RED Dashboard |

## 1. Giới thiệu

Thiết bị là một tủ thuốc thu nhỏ **hai tầng** dành cho **hai người** (ví dụ ông và bà). Mỗi người có một khay thuốc và một nút bấm riêng. Thiết bị làm đúng một việc, theo đúng một kịch bản:

```text
Đến giờ  →  Còi báo động  →  Đúng người bấm nút của mình  →  Thuốc rơi xuống đĩa cân
        →  Loadcell xác nhận thuốc đã rơi  →  Người đó lấy thuốc  →  Loadcell xác nhận đã lấy  →  Kết thúc
```

- **Nhắc giờ:** đến giờ hẹn, còi phát mẫu âm riêng cho từng người (người 1: 1 tiếng, người 2: 2 tiếng) lặp lại cho đến khi người đó bấm nút. Thiết bị không có màn hình.
- **Chia thuốc đúng người:** bấm nút của ai thì chỉ khay của người đó quay, thuốc rơi xuống đĩa cân. Bấm nhầm nút (hoặc bấm ngoài giờ) thì không có thuốc nào rơi.
- **Xác nhận bằng loadcell:** hai giai đoạn, thuốc đã **rơi** xuống đĩa và thuốc đã **được lấy đi**. Kết quả được gửi lên Node-RED Dashboard cho người thân theo dõi.

Giờ uống được cài từ xa, lưu trong NVS của ESP32 và chạy theo đồng hồ thời gian thực DS3231, nên mất mạng thiết bị vẫn báo đúng giờ.

## 2. Mục tiêu và phạm vi

**Mục tiêu**

- Báo giờ bằng còi, mẫu âm riêng cho từng người.
- Mỗi người bấm nút riêng (giữ ≥ 1 s) trong cửa sổ 5 phút kể từ giờ hẹn để nhận đúng một liều.
- Loadcell xác nhận thuốc đã rơi và đã được lấy đi.
- Báo về dashboard một trong các kết quả: **Đã uống / Chưa uống / Chưa lấy thuốc / Lỗi nhả thuốc**.
- Cài giờ, tên người, tên thuốc, ngưỡng khối lượng từ xa; có lệnh TARE, nhả thủ công, tắt còi, đặt lại khay.

**Giới hạn đã biết**

- Nút bấm chỉ là xác nhận chủ động, **không xác thực danh tính**; người khác vẫn có thể bấm nút của người kia trong cửa sổ giờ hẹn.
- Không có camera nên chỉ biết thuốc **đã rời khỏi đĩa cân**, không chứng minh được người bệnh đã nuốt thuốc.
- Hai người dùng chung một loadcell, nên firmware phải gắn mỗi sự kiện cân với người đang được phục vụ. ESP32 chỉ phục vụ **một người tại một thời điểm**; hai giờ hẹn trùng nhau được xử lý tuần tự (nên đặt cách nhau ≥ 10 phút).
- Viên thuốc nhẹ gần với sai số loadcell (~0,1 g) nên cần hiệu chuẩn và đặt ngưỡng `min_g` theo từng loại thuốc.
- Liều được đếm theo lần nhả, không theo ngày lịch: liều của lần bị bỏ lỡ vẫn nằm trong ngăn và được nhả vào lần sau.

## 3. Kiến trúc hệ thống

```mermaid
flowchart LR
    subgraph DEV["TỦ THUỐC - 1 x ESP32-WROOM-32"]
        direction TB
        M["ESP32"]
        RTC["RTC DS3231 (I2C)"]
        HX["HX711 + Loadcell 1 kg"]
        BZ["Buzzer1 (module 3 chân, cấp 3,3V)"]
        B1["SW1 - người 1"]
        B2["SW2 - người 2"]
        REG["AMS1117-3.3 (U2)"]
        U1["ULN2003 + 28BYJ-48 tầng trên"]
        U2["ULN2003 + 28BYJ-48 tầng dưới"]
        REG --- RTC
        REG --- HX
        REG --- BZ
        M --- RTC
        M --- HX
        M --- BZ
        B1 --- M
        B2 --- M
        M --- U1
        M --- U2
    end
    subgraph NET["INTERNET / LAN"]
        BRK["HiveMQ Cloud :8883 TLS"]
        NR["Node-RED"]
        DASH["Dashboard"]
        BRK --- NR --- DASH
    end
    M -.->|"Wi-Fi + MQTT/TLS"| BRK
```

Firmware chia hai tác vụ FreeRTOS: tác vụ **điều khiển** (nút, động cơ, cân, lịch) và tác vụ **mạng** (Wi-Fi, MQTT), để việc đo cân không bị ảnh hưởng bởi mạng. Chỉ một động cơ được quay tại một thời điểm và **không đọc cân khi động cơ đang chạy**.

## 4. Phần cứng

### 4.1. Linh kiện (theo schematic `abchik.kicad_sch`)

| Ký hiệu | Linh kiện | Vai trò |
|---|---|---|
| U1 | ESP32-DEVKIT-V1 (WROOM-32) | Xử lý, lịch, đọc nút/cảm biến, điều khiển động cơ, còi, Wi-Fi, MQTT. Dùng WROOM, không dùng WROVER vì GPIO16/17 bị PSRAM chiếm |
| U2 | AMS1117-3.3 | Nguồn 3,3V riêng cho DS3231, HX711 và còi; chân 3V3 của DevKit **không** nối vào mạng này |
| J3 | Jack DC | Vào nguồn 5V |
| C1, C2 | 47 µF (vào AMS1117), 22 µF (ra AMS1117) | Lọc cho U2 |
| C3 | 470 µF trên rail 5V | Chống sụt áp/brownout khi động cơ khởi động |
| J2 | Header DS3231 (GND, 3V3, SDA, SCL) | RTC giữ giờ khi mất điện, mất mạng |
| HX711-1, HX711 | Header 4 chân (GND, DT, SCK, VCC) và header 6 chân phía loadcell của module HX711 | Cân khối lượng thuốc, dùng chung cho hai người |
| J11 | Screw terminal 4 chân (E+, E−, A−, A+) | Đấu dây loadcell 1 kg |
| ULN2003-1, ULN2003-2 | Header 4 chân IN1..IN4 cho hai driver ULN2003 | Mỗi bộ điều khiển một 28BYJ-48 (tầng trên, tầng dưới) |
| J6, J8 (5V) và J7, J9 (GND) | Pad 1 chân | Cấp 5V và GND cho hai driver ULN2003 |
| Buzzer1 | Còi 3 chân (GND, tín hiệu, 3,3V) | Báo giờ (mẫu âm riêng từng người), báo bấm sai, báo lỗi |
| SW1, SW2 | 2 nút nhấn lớn (đỏ, xanh dương) | Mỗi người một nút để nhận thuốc |

### 4.2. Bảng chân ESP32 (đọc từ schematic)

| Ngoại vi | Chân ESP32 | Ghi chú |
|---|---|---|
| RTC DS3231 | SDA = GPIO21, SCL = GPIO22 | I2C, địa chỉ 0x68, cấp 3,3V (module có sẵn trở kéo lên) |
| HX711 | DT = GPIO25, SCK = GPIO26 | Cấp 3,3V |
| Còi | GPIO4 (LEDC PWM) | Nối thẳng vào chân tín hiệu của còi, còi cấp 3,3V |
| SW1 – người 1 (đỏ) | GPIO32 | Nối GND khi nhấn, dùng `INPUT_PULLUP` |
| SW2 – người 2 (xanh dương) | GPIO33 | Nối GND khi nhấn, dùng `INPUT_PULLUP` |
| ULN2003 tầng trên (IN1..IN4) | GPIO19, 18, 5, 17 | `AccelStepper(HALF4WIRE, 19, 5, 18, 17)` (thứ tự IN1, IN3, IN2, IN4) |
| ULN2003 tầng dưới (IN1..IN4) | GPIO13, 12, 14, 27 | `AccelStepper(HALF4WIRE, 13, 14, 12, 27)` |

Giả định chân 1..4 của header ULN2003 nối đúng với IN1..IN4 của driver; nếu cắm ngược thứ tự thì motor sẽ rung hoặc quay sai chiều. GPIO12 là chân strapping của ESP32 (phải ở mức thấp khi nạp/khởi động); không gắn thêm điện trở kéo lên vào chân này.

### 4.3. Nguồn

Adapter **5V – 2A** là đủ. Rail 5V cấp cho VIN của ESP32, đầu vào AMS1117 và hai driver ULN2003.

| Thành phần | Dòng điển hình | Dòng đỉnh |
|---|---|---|
| ESP32-WROOM (có Wi-Fi) | 100 mA | 260 mA |
| 1 × 28BYJ-48 (một khay quay tại một thời điểm) | ~200 mA | ~300–500 mA |
| AMS1117 + DS3231 + HX711 + loadcell + còi | ~30 mA | ~60 mA |
| **Tổng ước tính** | **~0,35 A** | **~0,8 A** |

Firmware chỉ cho một động cơ chạy tại một thời điểm và cắt dòng cuộn dây ngay khi khay dừng.

### 4.4. Sơ đồ đấu nối các đầu nối (theo schematic)

| Đầu nối | Chân 1 | Chân 2 | Chân 3 | Chân 4 | Chân 5 | Chân 6 |
|---|---|---|---|---|---|---|
| J3 (jack DC) | +5V | GND | – | – | – | – |
| J2 (DS3231) | GND | 3,3V | SDA (GPIO21) | SCL (GPIO22) | – | – |
| HX711-1 (4 chân) | GND | DT (GPIO25) | SCK (GPIO26) | 3,3V | – | – |
| HX711 (6 chân) | không nối | không nối | A+ | A− | E− | E+ |
| J11 (loadcell) | E+ | E− | A− | A+ | – | – |
| Buzzer1 | GND | Tín hiệu (GPIO4) | 3,3V | – | – | – |
| ULN2003-1 (tầng trên) | IN1 (GPIO19) | IN2 (GPIO18) | IN3 (GPIO5) | IN4 (GPIO17) | – | – |
| ULN2003-2 (tầng dưới) | IN1 (GPIO13) | IN2 (GPIO12) | IN3 (GPIO14) | IN4 (GPIO27) | – | – |
| SW1 / SW2 | GND | GPIO32 / GPIO33 | – | – | – | – |

Header 6 chân của HX711 nối chéo sang J11: A+ ↔ chân 4 của J11, A− ↔ chân 3, E− ↔ chân 2, E+ ↔ chân 1.

## 5. Nguyên lý hoạt động

### 5.1. Cơ cấu chia thuốc

Mỗi khay tròn chia 8 ngăn bằng nhau (45°/ngăn): **1 ngăn rỗng (R)** làm vị trí nghỉ, nằm trên cửa rơi nên không có thuốc rơi ngoài ý muốn, và **7 ngăn thuốc (1–7)**, mỗi ngăn một liều do người thân chia sẵn. Khay trên phục vụ người 1, khay dưới phục vụ người 2; hai khay dùng chung máng dẫn và đĩa cân loadcell.

```text
       [0] [1] [2]
    [6]           [3]
    [5]   [ R ]   [4]
```

**Một lần nhả thuốc** của người P ở liều thứ `j`:

1. Quay khay của tầng P từ vị trí nghỉ tới ngăn `j`.
2. Dừng ~1 s cho thuốc rơi qua máng xuống đĩa cân.
3. Quay ngược về vị trí nghỉ, cắt dòng cuộn dây, chờ ~0,5 s cho hết rung rồi mới đọc cân.

Số bước/vòng của 28BYJ-48 (tham khảo ~4076 nửa bước) cần đo thực nghiệm trên cơ cấu đã lắp. Khay luôn quay về vị trí nghỉ sau mỗi lần nhả nên sai số không tích lũy; cờ "đang quay" lưu NVS để sau mất điện đột ngột, thiết bị đưa khay về vị trí nghỉ trước khi nhả tiếp.

### 5.2. Máy trạng thái

```mermaid
stateDiagram-v2
    direction LR
    state "Rảnh" as RANH
    state "Chờ bấm nút" as CHO_NUT
    state "Nhả thuốc" as NHA
    state "Chờ lấy thuốc" as CHO_LAY
    state "Đã uống" as DA_UONG
    state "Chưa uống" as CHUA_UONG
    state "Chưa lấy thuốc" as CHUA_LAY
    state "Lỗi nhả thuốc" as LOI

    [*] --> RANH
    RANH --> CHO_NUT: Đến giờ, còi hú
    CHO_NUT --> CHO_NUT: Bấm sai nút, không nhả thuốc
    CHO_NUT --> NHA: Đúng người bấm nút
    CHO_NUT --> CHUA_UONG: Quá 5 phút không bấm
    NHA --> CHO_LAY: Loadcell thấy thuốc rơi
    NHA --> LOI: Thuốc không rơi
    CHO_LAY --> DA_UONG: Loadcell về gần 0
    CHO_LAY --> CHUA_LAY: Quá 5 phút chưa lấy
    DA_UONG --> RANH: Báo về
    CHUA_UONG --> RANH: Báo về
    CHUA_LAY --> RANH: Báo về
    LOI --> RANH: Báo về
```

| Trường hợp | ESP32 xử lý | Báo về dashboard |
|---|---|---|
| Bấm đúng nút, thuốc rơi, thuốc được lấy | Nhả thuốc, loadcell xác nhận hai lần (rơi, rồi được lấy) | **Đã uống** (`TAKEN`) |
| Bấm sai nút hoặc ngoài giờ | Không nhả thuốc, còi 3 tiếng ngắn | Ghi nhận bấm sai (`DENIED`) |
| Không bấm nút trong 5 phút | Ngừng chờ, tắt còi | **Chưa uống** (`MISSED`, `no_press`) |
| Thuốc rơi nhưng không được lấy trong 5 phút | Ngừng chờ | **Chưa lấy thuốc** (`MISSED`, `not_picked`) |
| Thuốc không rơi (kẹt) | Thử nhả lại 1 lần; vẫn không rơi thì còi 5 tiếng ngắn | **Lỗi nhả thuốc** (`DISPENSE_FAIL`) |

**Mẫu âm của còi**

| Tình huống | Mẫu âm |
|---|---|
| Đến giờ người 1 | 1 tiếng bíp ngắn, lặp mỗi 2 s cho đến khi bấm SW1 |
| Đến giờ người 2 | 2 tiếng bíp ngắn, lặp mỗi 2 s cho đến khi bấm SW2 |
| Bấm sai nút / ngoài giờ | 3 tiếng ngắn nhanh |
| Thuốc đã rơi, mời lấy thuốc | 1 tiếng dài |
| Lỗi nhả thuốc | 5 tiếng ngắn nhanh |

### 5.3. Xác nhận bằng loadcell

- **Nguyên lý:** loadcell (cầu Wheatstone, tín hiệu cỡ mV) → HX711 (khuếch đại + ADC 24-bit) → ESP32 [1].
- **Tare:** tự động khi khởi động (~20 mẫu), tự tare lại khi đĩa cân rảnh và ổn định, và lệnh TARE từ Dashboard.
- **Hiệu chuẩn tuyến tính** bằng vật chuẩn (ví dụ 100 g): `hệ số = (ADC_tải − ADC_không_tải) / khối_lượng_chuẩn`, `m(g) = (ADC − offset) / hệ số`.
- **Lọc nhiễu:** trung bình trượt ~10 mẫu rồi mới so ngưỡng; chỉ đọc sau khi động cơ dừng, đã cắt dòng và khay hết rung.
- **Giai đoạn 1, thuốc đã rơi:** khối lượng tăng ≥ `min_g` và ổn định ≥ 1 s. Không tăng thì thử nhả lại một lần; vẫn không tăng ⇒ `DISPENSE_FAIL`. Số liều còn lại **chỉ giảm khi nhả thành công**.
- **Giai đoạn 2, thuốc đã lấy:** khối lượng giảm về gần 0 (trong sai số) và ổn định ⇒ `TAKEN`.

### 5.4. Nạp thuốc và đặt lại khay

1. Bỏ thuốc vào ngăn 1–7 của khay cần nạp, để ngăn nghỉ trống.
2. Xoay khay bằng tay (hoặc dùng `cmd/jog` trên Dashboard) cho ngăn nghỉ nằm đúng lỗ rơi, rồi bấm `cmd/set_home`.
3. Bấm **Đặt lại khay** trên Dashboard (`cmd/tray_reset`, chọn người và số liều, ví dụ 7).

Khay không có cảm biến vị trí; số liều còn lại của từng người lưu trong NVS sau mỗi lần nhả thành công.

## 6. Giao tiếp MQTT

HiveMQ Cloud (Serverless, gói miễn phí), TLS cổng 8883, xác thực user/password [8]. Tiền tố topic `pillbox/pb01/…`, `person` = 1 hoặc 2.

| Topic | Hướng | QoS / retain | Nội dung |
|---|---|---|---|
| `.../status` | ESP32 → Node-RED | 1, retained + LWT | online/offline, fw, RSSI |
| `.../state` | ESP32 → Node-RED | 1, retained | Trạng thái và người đang phục vụ |
| `.../sensor/weight` | ESP32 → Node-RED | 0 | Khối lượng (g), cờ ổn định |
| `.../tray/<person>` | ESP32 → Node-RED | 1, retained | Số liều còn lại |
| `.../event` | ESP32 → Node-RED | 1 | `TAKEN` / `MISSED` / `DISPENSE_FAIL` / `DENIED` / `TRAY_LOW` |
| `.../config/persons` | Node-RED → ESP32 | 1, retained | Tên người, tên thuốc, `min_g` |
| `.../schedule/set` | Node-RED → ESP32 | 1, retained | Giờ uống theo người |
| `.../schedule/active` | ESP32 → Node-RED | 1, retained | Lịch hiện hành (ACK) |
| `.../cmd/tare`, `silence`, `reboot` | Node-RED → ESP32 | 1, không retain | `{}` |
| `.../cmd/dispense` | Node-RED → ESP32 | 1, không retain | `{"person":1}` |
| `.../cmd/tray_reset` | Node-RED → ESP32 | 1, không retain | `{"person":1,"left":7}` |
| `.../cmd/jog`, `cmd/set_home` | Node-RED → ESP32 | 1, không retain | `{"steps":-20}`; `{}` |

```jsonc
// .../event
{ "evt": "20261111-0800-1", "type": "TAKEN", "person": 1, "slot": 1,
  "w_peak": 0.52, "ts": "2026-11-11T08:01:12+07:00" }

// .../config/persons
{ "1": { "name": "Ba", "drug": "Thuốc huyết áp",    "min_g": 0.4 },
  "2": { "name": "Mẹ", "drug": "Thuốc tiểu đường", "min_g": 0.3 } }

// .../schedule/set
{ "slots": [ { "id": 1, "person": 1, "time": "08:00", "enabled": true },
             { "id": 2, "person": 2, "time": "20:00", "enabled": true } ] }
```

**Nguyên tắc:** lịch và cấu hình **retained** để thiết bị kết nối lại vẫn nhận được; lệnh điều khiển **không retain** để khởi động lại không vô tình nhả thuốc; trạng thái online dùng **LWT**.

**Cấu hình Wi-Fi/MQTT lần đầu:** ESP32 chưa có Wi-Fi trong NVS sẽ phát Access Point (captive portal `192.168.4.1`, thư viện `WiFiManager`) để nhập SSID, mật khẩu, địa chỉ broker và tài khoản MQTT [10].

## 7. Dashboard Node-RED

Dùng `@flowfuse/node-red-dashboard` (Dashboard 2.0); bản `node-red-dashboard` cũ đã ngừng phát triển từ tháng 6/2024 [9].

| Nhóm widget | Thành phần |
|---|---|
| Trạng thái hôm nay | Hai thẻ, mỗi người một thẻ: Đã uống (xanh) / Chưa uống / Chưa lấy thuốc / Lỗi nhả thuốc (đỏ) / Đang chờ |
| Khay thuốc | Thanh tiến độ "còn X/7 liều"; cảnh báo khi còn ≤ 2 liều |
| Khối lượng | Gauge và biểu đồ đường theo thời gian thực |
| Người dùng & thuốc | Tên người, tên thuốc, ngưỡng `min_g`, nút Lưu |
| Lịch uống thuốc | Mỗi người một bộ chọn giờ, công tắc bật/tắt, nút Lưu lịch |
| Điều khiển | TARE, nhả thủ công, tắt còi, Đặt lại khay, vi chỉnh khay |
| Nhật ký sự kiện | Bảng giờ, loại sự kiện, người, khối lượng đỉnh; lưu CSV/JSON |
| Thiết bị | Đèn online/offline, RSSI |

## 8. Công cụ và môi trường phát triển

- **Firmware:** PlatformIO, Arduino framework (ESP32), FreeRTOS
- **Thư viện:** PubSubClient, bogde/HX711, RTClib, AccelStepper, WiFiManager, ArduinoJson [10]
- **Giám sát:** Node-RED, `@flowfuse/node-red-dashboard`; broker HiveMQ Cloud
- **Mạch:** KiCad 10 (project `abchik`), PCB một lớp tự gia công
- **Cơ khí:** Fusion 360 / FreeCAD, in 3D FDM bằng PLA
- **Thời gian:** DS3231, múi giờ UTC+7

## 9. Kế hoạch thực hiện

| Giai đoạn | Nội dung |
|---|---|
| 1 | Chốt bảng chân; vẽ sơ đồ nguyên lý và PCB (KiCad); thử từng khối trên breadboard |
| 2 | Firmware: Wi-Fi, MQTT/TLS, WiFiManager; lịch NVS; máy trạng thái; còi |
| 3 | Điều khiển khay (đo số bước/vòng, quay đi–về, cắt dòng); hiệu chuẩn loadcell, đặt `min_g` |
| 4 | Node-RED: dashboard trạng thái, khay, khối lượng, lịch, điều khiển, nhật ký |
| 5 | CAD và in 3D vỏ tủ, hai khay, máng dẫn, đĩa cân; lắp ráp và chỉnh máng |
| 6 | Kiểm thử toàn hệ thống (hai người, trùng giờ, bấm sai, kẹt thuốc, mất mạng, mất điện); quay video |

## 10. Tài liệu tham khảo

1. Avia Semiconductor, *HX711 – 24-Bit ADC for Weigh Scales*. <https://cdn.sparkfun.com/datasheets/Sensors/ForceFlex/hx711_english.pdf>
2. Espressif, *ESP32 Series Datasheet*. <https://www.espressif.com/sites/default/files/documentation/esp32_datasheet_en.pdf>
3. Espressif, *ESP32 Technical Reference Manual*. <https://www.espressif.com/sites/default/files/documentation/esp32_technical_reference_manual_en.pdf>
4. Analog Devices (Maxim), *DS3231 RTC/TCXO/Crystal*. <https://www.analog.com/media/en/technical-documentation/data-sheets/DS3231.pdf>
5. Texas Instruments, *ULN2003A Darlington Transistor Arrays*. <https://www.ti.com/lit/ds/symlink/uln2003a.pdf>
6. *28BYJ-48 Stepper Motor*. <https://components101.com/motors/28byj-48-stepper-motor>
7. OASIS, *MQTT Version 3.1.1 Specification*. <https://docs.oasis-open.org/mqtt/mqtt/v3.1.1/os/mqtt-v3.1.1-os.html>
8. HiveMQ, *HiveMQ Cloud – Serverless (free plan)*. <https://hivemq.com/cloud>
9. Node-RED <https://nodered.org/docs/>; FlowFuse *Node-RED Dashboard 2.0* <https://dashboard.flowfuse.com>; thông báo ngừng Dashboard v1 <https://discourse.nodered.org/t/node-red-dashboard-v1-deprecation-notice/89006>.
10. Thư viện: `PubSubClient` <https://github.com/knolleary/pubsubclient>; `bogde/HX711` <https://github.com/bogde/HX711>; `RTClib` <https://github.com/adafruit/RTClib>; `AccelStepper` <https://www.airspayce.com/mikem/arduino/AccelStepper/>; `WiFiManager` <https://github.com/tzapu/WiFiManager>.
