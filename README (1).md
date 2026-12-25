# Tủ thuốc thông minh 2 tầng – nhắc giờ, chia thuốc và theo dõi lấy thuốc

> **IoT Apps Dev** · ESP32 · MQTT/TLS · Node-RED Dashboard 2.0 · Arduino · KiCad

| Thông tin | Nội dung |
|---|---|
| **Sinh viên thực hiện** | Vũ Việt Anh – 23001579 |
| **Giảng viên hướng dẫn** | Nguyễn Anh Tuấn |
| **Vi điều khiển** | ESP32 DevKit V1 sử dụng module ESP32-WROOM-32 |
| **Cơ cấu chia thuốc** | Hai khay độc lập, mỗi khay có 7 ngăn chứa thuốc, 1 ngăn nghỉ và 1 động cơ bước 28BYJ-48 |
| **Truyền thông** | Wi-Fi → MQTT/TLS qua broker Aedes nội bộ → Node-RED Dashboard 2.0 |
| **Phiên bản mô hình** | PB01 · Firmware PB1-45P |

## Sơ đồ khối hệ thống

```mermaid
flowchart LR
  UI["Dashboard 2.0"] <--> NR["Node-RED"]
  NR <-->|MQTT/TLS| MQ["Broker Aedes"]
  MQ <-->|Wi-Fi| ESP["ESP32 • Máy trạng thái"]
  RTC["DS3231"] <-->|I2C| ESP
  BTN["SW1 và SW2"] --> ESP
  ESP --> BZ["Còi"]
  ESP --> D1["ULN2003 số 1"] --> M1["28BYJ-48 • Khay 1"]
  ESP --> D2["ULN2003 số 2"] --> M2["28BYJ-48 • Khay 2"]
  M1 -.-> P["Đĩa nhận chung"]
  M2 -.-> P
  P --> LC["Load cell"] --> ADC["HX711"] --> ESP
```

ESP32 quản lý lịch nhắc, đọc cảm biến và điều khiển hai khay. Node-RED hiển thị dữ liệu và gửi lệnh qua MQTT/TLS. Hai khay dùng chung một đĩa cân nên ESP32 chỉ xử lý một lượt cấp phát tại một thời điểm.

[Nguyên lý hoạt động](#5-nguyên-lý-hoạt-động) · [Kết luận và hướng phát triển](#kết-luận-và-hướng-phát-triển) · [Linh kiện](#11-phụ-lục-a--hình-ảnh-linh-kiện) · [Sơ đồ và PCB](#12-phụ-lục-b--sơ-đồ-và-thiết-kế-mạch) · [Mô hình 3D](#125-mô-hình-3d-stl) · [Tủ thực tế](#126-mô-hình-in-thực-tế) · [Mạch thực tế](#127-hình-ảnh-mạch-thực-tế) · [Dashboard](#13-phụ-lục-c--kết-quả-giao-diện-dashboard)

## 1. Giới thiệu

### 1.1. Lý do lựa chọn đề tài

Khi hai người trong gia đình có lịch uống thuốc khác nhau, người thân cần biết đến lượt ai và thuốc đã được lấy hay chưa. Hộp chia thuốc thông thường giúp sắp xếp từng liều nhưng khó cung cấp thông tin này khi người chăm sóc vắng mặt.

Vì vậy, em chọn đề tài **Thiết kế và chế tạo tủ thuốc thông minh ứng dụng IoT**. Mô hình PB01 kết hợp nhắc giờ, chia thuốc theo từng khay và ghi nhận thời điểm vật được lấy khỏi đĩa cân.

### 1.2. Mô hình PB01

Mỗi người có một khay, một nút nhấn và một lịch nhắc riêng. Người theo dõi có thể xem tên người dùng, loại thuốc, giờ nhắc và số ngăn còn lại trên trình duyệt trong mạng nội bộ.

**Một lượt theo lịch**

Đến giờ → Còi báo → Bấm đúng nút → Kiểm tra khay và đĩa trống → Quay một ô → Phát hiện vật rơi → Chờ lấy vật → Ghi sự kiện.

**Một lượt điều khiển thủ công**

Chọn Nhả thuốc 1 hoặc Nhả thuốc 2 → Khay tương ứng tiến một ô → Dừng tại vị trí mới → Cập nhật bộ đếm.

## 2. Mục tiêu và phạm vi

**Mục tiêu**

- Cho phép quản lý riêng thông tin, giờ và công tắc nhắc của hai người.
- Phân biệt lượt nhắc bằng một tiếng còi cho người 1 và hai tiếng cho người 2. Mẫu âm lặp lại sau khoảng hai giây trong lúc chờ.
- Điều khiển từng khay theo bước 45° và theo dõi ô kế tiếp.
- Gửi trạng thái, tín hiệu cân và lịch sử lấy vật lên Dashboard.

**Giới hạn đã biết**

- Đây là mô hình học tập, chỉ thử với khay trống hoặc vật mẫu. Cân nhận biết tải trên đĩa thay đổi, không xác nhận người dùng đã uống thuốc.
- Lệnh nhả tay bỏ qua điều kiện cân, khóa theo lịch và số lượng còn lại. Bấm tiếp khi đĩa còn vật có thể làm rơi thêm vật.
- Không có cảm biến đo góc hoặc vị trí gốc. Bộ đếm phản ánh lệnh đã thực hiện và có thể lệch so với thực tế khi động cơ trượt bước hoặc kẹt.

## 3. Kiến trúc hệ thống

PB01 chia công việc giữa **ESP32 tại tủ** và **máy chủ trong mạng nội bộ**. ESP32 giữ lịch, đọc nút và cân, phát còi và điều khiển động cơ. Node-RED hiển thị dữ liệu, nhận thao tác từ trình duyệt và chuyển lệnh qua broker Aedes.

```mermaid
flowchart TB
    subgraph Client["Giao diện người dùng"]
        Browser["Trình duyệt • Dashboard 2.0"]
    end
    subgraph LAN["Máy chủ nội bộ"]
        NR["Node-RED • cổng 1881"]
        Broker["Aedes • cổng 8883"]
        NR <-->|MQTT qua TLS| Broker
    end
    subgraph Device["Tủ thuốc PB01"]
        ESP["ESP32 • Máy trạng thái"]
        NVS[("NVS • Hồ sơ, lịch và vị trí khay")]
        RTC["Đồng hồ DS3231"]
        Input["SW1, SW2 và HX711"]
        Output["Còi và hai bộ điều khiển ULN2003"]
        RTC <-->|I2C| ESP
        Input --> ESP
        ESP <--> NVS
        ESP --> Output
    end
    Browser <-->|HTTP và WebSocket| NR
    Broker <-->|Wi-Fi • MQTT qua TLS| ESP
    NTP["Máy chủ thời gian NTP"] -.->|Đồng bộ giờ khi có mạng| ESP
```

| Luồng | Đường đi | Cách kiểm tra |
|---|---|---|
| Cài đặt | Dashboard → Node-RED → Aedes → ESP32 → NVS | Đối chiếu lịch gửi qua `schedule/set` với lịch trả về qua `schedule/active` |
| Điều khiển | Nút Nhả thuốc → `cmd/dispense` → ESP32 → động cơ của khay đã chọn | Kiểm tra sự kiện `OK` với lý do `indexed_one`, sau đó đối chiếu dấu trên khay |
| Giám sát | ESP32 → Aedes → Node-RED → Dashboard | Xem `status`, `state`, `tray/1`, `tray/2`, `sensor/weight` và `event` |

Khi mất mạng, ESP32 vẫn có thể xử lý lịch đã lưu nếu đồng hồ còn đúng giờ. Lệnh từ Dashboard cần kết nối MQTT. Chỉ báo **Connected** của Node-RED cho biết kết nối đến broker. Muốn xác nhận tủ còn hoạt động, cần kiểm tra bản tin `status` mới từ ESP32.

## 4. Phần cứng

### 4.1. Linh kiện theo [sơ đồ PB01](hardware/PB01.pdf)

| Linh kiện hoặc module | Số lượng | Ký hiệu trên bo | Vai trò |
|---|---:|---|---|
| ESP32 DevKit V1, ESP32-WROOM-32 | 1 | U1 | Chạy lịch, điều khiển hai khay, kết nối Wi-Fi |
| Động cơ bước 28BYJ-48, bản 5 V | 2 | Ngoài bo | Mỗi động cơ dẫn động một khay 8 ô |
| Module ULN2003 | 2 | ULN2003-1, ULN2003-2 | Nhận bốn tín hiệu điều khiển cho mỗi động cơ |
| Đồng hồ DS3231 | 1 | J2 | Duy trì thời gian khi có nguồn dự phòng |
| Module HX711 | 1 | HX711, HX711-1 | Đọc tín hiệu load cell và gửi số liệu đến ESP32 |
| Load cell và đĩa nhận | 1 bộ | J11 | Phát hiện thay đổi tải trên đĩa chung |
| Nút nhấn | 2 | SW1, SW2 | Xác nhận lượt theo lịch của mỗi người |
| Module còi | 1 | Buzzer1 | Phát tín hiệu nhắc |
| Jack nguồn và ổn áp AMS1117-3.3 | 1 bộ | J3, U2 | Cấp nguồn 5 V và tạo đường 3,3 V cho ngoại vi |
| Tụ điện | 3 | C1, C2, C3 | Lần lượt 47 µF, 22 µF và 470 µF |
| Đầu nối nguồn phụ | 4 | J6, J7, J8, J9 | J6 và J8 nối 5 V. J7 và J9 nối mass |

### 4.2. Bảng chân ESP32

Đọc các chân theo thứ tự trên đầu nối. Tên TX2 trên PCB tương ứng GPIO17 trong firmware.

| Đầu nối | Tín hiệu theo thứ tự chân | GPIO ESP32 |
|---|---|---|
| ULN2003-1 | IN1, IN2, IN3, IN4 | 19, 18, 5, 17 |
| ULN2003-2 | IN1, IN2, IN3, IN4 | 13, 12, 14, 27 |
| HX711-1 | GND, DT, SCK, 3V3 | DT → 25, SCK → 26 |
| J2 · DS3231 | GND, 3V3, SDA, SCL | SDA → 21, SCL → 22 |
| Buzzer1 | GND, tín hiệu, 3V3 | 4 |
| SW1, SW2 | Nhấn nối xuống GND | 32, 33 |
| J11 | E+, E−, A−, A+ | Qua HX711 |
| J3 | Chân 1 là 5 V, chân 2 là GND | Cấp nguồn |

AccelStepper nhận thứ tự IN1, IN3, IN2, IN4 trong mã điều khiển nửa bước. Khi đấu dây, vẫn dùng thứ tự IN1 đến IN4 như bảng. Hai đầu nối ULN2003 trên PCB chỉ mang tín hiệu điều khiển.

### 4.3. Nguồn

Sơ đồ sử dụng nguồn DC 5 V tại J3. Đường 5 V nối tới VIN của U1, đầu vào U2 và hai điểm cấp nguồn J6, J8. AMS1117-3.3 tạo đường 3,3 V cho DS3231, HX711 và module còi. J7 và J9 nối mass chung. Tụ C1 và C3 nằm trên đường 5 V, C2 nằm trên đường 3,3 V.

### 4.4. Đấu nối các bộ phận

| Cụm | Thứ tự trên PCB | Đích kết nối |
|---|---|---|
| Động cơ tầng 1 | D19, D18, D5, TX2 | IN1 đến IN4 của ULN2003-1 → 28BYJ-48 số 1 |
| Động cơ tầng 2 | D13, D12, D14, D27 | IN1 đến IN4 của ULN2003-2 → 28BYJ-48 số 2 |
| J11 → HX711 | E+, E−, A−, A+ | Chân 6, 5, 4, 3 trên đầu nối HX711 sáu chân. Hai chân 1 và 2 để trống |
| HX711-1 → U1 | GND, DT, SCK, 3V3 | Dữ liệu và xung đồng hồ trên GPIO25 và GPIO26 |
| J2 → U1 | GND, 3V3, SDA, SCL | RTC kết nối bus I²C |
| SW1 và SW2 | PEOPLE1 và PEOPLE2 | GPIO32 và GPIO33 dùng điện trở kéo lên nội, nhấn ở mức thấp |

### 4.5. Các nhóm chi phí

| Nhóm | Nội dung chi phí |
|---|---|
| Vi điều khiển và truyền thông | ESP32, nguồn và cấu hình mạng |
| Phần cứng điều khiển | Động cơ bước, ULN2003, DS3231, HX711, load cell, còi, nút nhấn |
| PCB và linh kiện | Gia công PCB, ổn áp, tụ điện, jack và dây nối |
| Cơ khí | Nhựa in 3D, bánh chia thuốc, thân khay và thân tủ |
| Phần mềm và triển khai | Máy chủ Node-RED, MQTT Broker và công cụ thiết kế/lập trình |

## 5. Nguyên lý hoạt động

### 5.1. Cơ cấu chia thuốc

Mỗi khay có 8 vị trí cách đều nhau, gồm **7 ngăn chứa thuốc và 1 ngăn nghỉ để trống**. Góc quay giữa hai vị trí liền kề là 360° / 8 = 45°. Mỗi khay chứa tối đa 7 liều trong một lần nạp.

[Xem bản vẽ 3D của hai khay và thân tủ](#125-mô-hình-3d-stl)

| | Theo lịch | Nhả thủ công trên Dashboard |
|---|---|---|
| Bắt đầu | Đến giờ đã bật nhắc, còi báo và chờ đúng nút vật lý | Bấm **Nhả thuốc 1** hoặc **Nhả thuốc 2** |
| Điều kiện | Kiểm tra khóa, số ô còn lại, mốc cân và đĩa trống | Ưu tiên lệnh tay, bỏ qua cân, khóa theo lịch và bộ đếm |
| Chuyển động | Tiến một ô rồi dừng | Tiến một ô rồi dừng, không tự quay về |
| Kết quả | Theo dõi vật rơi và việc lấy vật khỏi đĩa | Báo hoàn tất chuỗi bước. Không ghi nhận sự kiện đã lấy |

**Chia góc.** Firmware đặt 4.076 nửa bước cho một vòng. Một ô tương ứng 509,5 nửa bước. Hai lệnh liên tiếp lần lượt đi 510 và 509 nửa bước. Sau tám lệnh, tổng bằng 4.076. Không có cảm biến đo góc nên cần kiểm tra sai số trên khay thực tế.

### 5.2. Máy trạng thái

Firmware `PB1-45P` dùng chung một máy trạng thái cho hai khay. Biến `active` chọn khay đang xử lý. Nếu hai người cùng đến giờ, ESP32 giữ lượt còn lại trong `due` và xử lý khi trở về `IDLE`.

```mermaid
stateDiagram-v2
    direction TB
    state "IDLE • Rảnh" as IDLE
    state "WAIT • Chờ bấm nút" as WAIT
    state "MOVE • Quay theo lịch" as MOVE
    state "SETTLE • Chờ hết rung" as SETTLE
    state "CHECK • Kiểm tra cân" as CHECK
    state "PICK • Chờ lấy vật" as PICK
    state "INDEX_ONE • Quay tay một ô" as INDEX_ONE
    state "JOG • Vi chỉnh" as JOG

    [*] --> IDLE
    IDLE --> WAIT : Đến giờ nhắc
    WAIT --> WAIT : Sai nút hoặc chưa đủ điều kiện
    WAIT --> IDLE : Hết 5 phút chưa bấm
    WAIT --> MOVE : Đúng nút và đủ điều kiện
    MOVE --> SETTLE : Hoàn tất một ô
    SETTLE --> CHECK : Sau 600 ms
    CHECK --> PICK : Cân ổn định và đạt ngưỡng
    CHECK --> IDLE : Hết 8 giây chưa phát hiện vật
    PICK --> IDLE : Đĩa trống hoặc hết 5 phút
    IDLE --> INDEX_ONE : Nhả thủ công
    INDEX_ONE --> IDLE : Cập nhật ô kế tiếp
    IDLE --> JOG : Vi chỉnh
    JOG --> IDLE : Khôi phục trạng thái khóa
```

**Lệnh ưu tiên.** Ngoài các đường chuyển chính trong sơ đồ, lệnh nhả thủ công hợp lệ có thể chuyển từ `WAIT`, `SETTLE`, `CHECK` hoặc `PICK` sang `INDEX_ONE`. Nếu đang chờ bấm, lệnh tay xóa lượt chờ của khay được chọn. Nếu lượt theo lịch đã quay nhưng chưa kiểm tra xong, firmware tính ô đã quay một lần và ghi `UNCONFIRMED`. Nếu đang chờ lấy vật, firmware ghi `UNCONFIRMED` mà không trừ thêm ô cho lượt cũ. Trong `MOVE`, `INDEX_ONE` và `JOG`, máy từ chối lệnh quay chồng.

| Sự kiện | Khi nào phát sinh |
|---|---|
| `OK / indexed_one` | Hoàn tất chuỗi bước thủ công và lưu bộ đếm thành công |
| `TAKEN` | Cân trở về vùng đĩa trống trong lúc chờ lấy vật |
| `MISSED / no_press` | Hết 5 phút chờ nút vật lý |
| `MISSED / not_picked` | Hết 5 phút mà cân chưa trở về vùng trống |
| `DISPENSE_FAIL` | Hết 8 giây kiểm tra mà tín hiệu chưa đạt ngưỡng. Máy chuyển sang ô kế tiếp và không tự thử lại |
| `DENIED` | Lệnh bị từ chối, chẳng hạn do trùng thời điểm, quá hạn hoặc động cơ đang bận |

Các mã sự kiện là kết quả gửi qua MQTT. Ví dụ, khi cân trở về vùng trống, ESP32 phát `TAKEN` rồi chuyển thẳng từ `PICK` về `IDLE`.

### 5.3. Xác nhận bằng load cell

HX711 gửi dữ liệu thô tới ESP32. Firmware lấy trung bình 10 mẫu, theo dõi độ dao động và chỉ xét tín hiệu khi ổn định. Sau khi động cơ dừng, lượt theo lịch chờ 600 ms để giảm ảnh hưởng rung cơ khí rồi mới lấy mẫu lại.

| Đại lượng | Chế độ đo tương đối của PB1-45P |
|---|---|
| Mốc trống | Giá trị trung bình tại thời điểm lấy mốc trên đĩa trống |
| Độ lệch | Giá trị trung bình hiện tại trừ mốc trống |
| Vùng trống | Lớn hơn trong hai giá trị 100 đơn vị ADC và hai lần khoảng dao động của 10 mẫu khi lấy mốc |
| Ngưỡng phát hiện vật rơi | 2,5 lần độ rộng một phía của vùng trống |
| Đã lấy vật | Độ lệch tuyệt đối trở lại trong vùng trống khi cân ổn định |

Ví dụ, nếu mốc là 144.000 và vùng trống là ±130 đơn vị ADC thì ngưỡng rơi là 325. Khi số đọc ổn định ở 144.400, độ lệch 400 vượt ngưỡng. Khi số đọc trở lại 144.050, độ lệch còn 50 và máy ghi nhận đĩa trống.

### 5.4. Nạp thuốc và đặt lại khay

1. Khi khay trống, căn ngăn nghỉ tại cửa ra và đánh dấu vị trí. Dùng nút vi chỉnh ±20 nửa bước nếu cần.
2. Nạp vật mẫu vào các ngăn từ 1 đến 7. Giữ trống ngăn nghỉ.
3. Trong bản trình diễn, chọn **Xác nhận nạp đủ 7 ô** của đúng khay. Bộ đếm hiển thị 7 ngăn còn lại và ngăn kế tiếp là 1.
4. Sau khi khay hết vật mẫu, kiểm tra và căn lại vị trí nghỉ trước khi nạp. Nếu mất điện giữa lúc quay hoặc khay bị kẹt, đối chiếu vị trí và số vật thực tế trước khi tiếp tục.

## 6. Giao tiếp MQTT

Các chủ đề dùng chung tiền tố `pillbox/pb01/`. Node-RED và ESP32 dùng hai tài khoản riêng trên broker nội bộ. Lệnh tức thời không lưu tại broker để tránh phát lại khi kết nối lại.

| Phần sau tiền tố | Chiều dữ liệu | Nội dung |
|---|---|---|
| `status`, `state` | ESP32 → Dashboard | Kết nối, RSSI, firmware, chế độ, mốc cân |
| `tray/1`, `tray/2` | ESP32 → Dashboard | Số ô còn lại, ô kế tiếp, trạng thái khóa |
| `sensor/weight` | ESP32 → Dashboard | Số đọc ADC, độ lệch, mức ổn định và tín hiệu sẵn sàng |
| `event` | ESP32 → Dashboard | Phản hồi lệnh, quá hạn, lỗi nhả, vật đã rời đĩa |
| `config/persons`, `schedule/set` | Dashboard → ESP32 | Hồ sơ và giờ nhắc của hai người |
| `schedule/active` | ESP32 → Dashboard | Lịch mà thiết bị đã nhận |
| `cmd/dispense`, `cmd/jog` | Dashboard → ESP32 | Tiến một ô hoặc vi chỉnh |
| `cmd/tray_reset`, `cmd/silence` | Dashboard → ESP32 | Cập nhật bộ đếm hoặc tắt còi |

Mỗi lệnh tức thời mang số khay và dấu thời gian mili giây. Firmware loại lệnh trùng, lệnh lệch giờ quá 20 giây và lệnh quay chồng khi động cơ đang chạy.

ESP32 dùng bản tin cuối (LWT) để báo mất kết nối. Hồ sơ và lịch được giữ trên broker để thiết bị nhận lại khi kết nối. Firmware lưu cấu hình trong NVS và dùng DS3231 cùng NTP để duy trì thời gian. Lịch hiển thị theo UTC+7.

## 7. Dashboard Node-RED

Giao diện sử dụng FlowFuse Dashboard 2.0. Trên máy chạy bản trình diễn, mở [trang chủ](http://127.0.0.1:1881/dashboard/page1) để xem sáu trang chức năng.

> [Flow trình diễn](demo/flows.json) sử dụng dữ liệu mô phỏng. Để kiểm tra kết nối với tủ thật, cần đối chiếu bản tin MQTT do ESP32 gửi với thao tác trên thiết bị.

| Trang | Chức năng |
|---|---|
| Home | Đồng hồ, kết nối, tên người, loại thuốc và giờ uống |
| Khay thuốc | Số ngăn còn lại trên tổng số 7 ngăn chứa và vị trí kế tiếp |
| Cân | Ngưỡng khối lượng minh họa và trạng thái kết nối |
| Lịch & Người dùng | Chỉnh hồ sơ, giờ và công tắc nhắc cho từng người |
| Điều khiển | Tắt còi, nhả thủ công, xác nhận nạp đủ 7 ngăn và vi chỉnh ±20 nửa bước |
| Lịch sử lấy thuốc | Bảy lượt gần nhất của mỗi người và các sự kiện thử được đánh dấu |

[Xem hình ảnh từng trang Dashboard](#13-phụ-lục-c--kết-quả-giao-diện-dashboard)

## 8. Công cụ và môi trường phát triển

| Thành phần | Chức năng trong bản PB1-45P |
|---|---|
| Arduino IDE / Arduino CLI, ESP32 Arduino Core 3.3.8 | Biên dịch firmware C++ cho ESP32 Dev Module |
| AccelStepper | Phát chuỗi nửa bước, điều khiển tốc độ và gia tốc |
| RTClib, Adafruit BusIO | Đọc DS3231 qua I²C |
| HX711, ArduinoJson, WiFiManager | Lấy mẫu cân, xử lý JSON và cấu hình Wi-Fi |
| ESP-MQTT, Aedes | Trao đổi thông tin qua MQTT có TLS trên cổng 8883 |
| Node-RED và FlowFuse Dashboard 2.0 | Hiển thị sáu trang vận hành và gửi lệnh |
| KiCad 10 | Thiết kế schematic, PCB, kiểm tra ERC và DRC |

### 8.1. Lắp ráp và triển khai

- Lắp các mô-đun, đấu dây theo [bảng chân ESP32](#42-bảng-chân-esp32) và kiểm tra đường nguồn trước khi cấp điện.
- Gắn hai động cơ, hai khay và đĩa cân vào thân tủ. Kiểm tra vị trí nghỉ từng khay khi chưa nạp vật mẫu.
- Để xem giao diện, dùng [tệp khởi động bản trình diễn](Start-PB01-Demo.ps1) và [flow Node-RED](demo/flows.json).
- Khi thử trên phần cứng, kiểm tra đồng hồ, cấu hình MQTT/TLS và đối chiếu lịch đã lưu với lịch gửi từ Dashboard.

## 9. Kế hoạch thực hiện

| Giai đoạn | Công việc | Cách đối chiếu |
|---|---|---|
| 1. Thiết kế | Phân chia các khối, lập bảng chân, vẽ schematic và PCB | So khớp chân phần cứng với firmware, rà soát ERC/DRC |
| 2. Điều khiển | Tách riêng hai khay, chia một vòng thành tám bước quay | Đánh dấu khay, kiểm tra vị trí sau từng lần quay |
| 3. Kết nối | Kết nối broker, thiết lập Dashboard và lịch | So sánh lịch gửi đi với lịch thiết bị phản hồi |
| 4. Kiểm thử | Thử mất mạng, nhiễu cân và kẹt khay bằng vật mẫu | Ghi lại lỗi và kiểm tra vị trí thực sau mỗi lần thử |

### 9.1. Nội dung kiểm thử

| Hạng mục | Cách kiểm tra |
|---|---|
| Động cơ | Đo góc sau từng bước 45° và độ lệch so với mốc ban đầu sau 8 bước. |
| Cân | Ghi số đọc ADC khi đĩa trống, khi vật rơi và sau khi lấy vật. Đo thời gian tín hiệu ổn định. |
| Kết nối | Đo độ trễ phản hồi của thiết bị. Kiểm tra lịch sau khi khởi động lại hoặc mất mạng. |
| Toàn hệ thống | Thử bấm sai nút, bỏ lỡ lịch, hai lịch trùng nhau, hết 7 ngăn, kẹt khay và mất điện khi quay. |

## Kết luận và hướng phát triển

### Kết luận

Em đã thiết kế và chế tạo mô hình tủ thuốc hai tầng PB01 và giao diện Node-RED cho hai người dùng. Mỗi người có lịch nhắc và khay riêng. Cảm biến khối lượng giúp theo dõi việc lấy vật khỏi đĩa. Dữ liệu này chưa đủ để xác nhận người dùng đã uống thuốc.

### Hạn chế

Khay chưa có cảm biến vị trí gốc nên bộ đếm có thể lệch khi động cơ trượt bước. Rung động cũng ảnh hưởng đến tín hiệu cân. Hệ thống hiện hoạt động trong mạng nội bộ và chưa có nguồn dự phòng cho toàn bộ thiết bị.

### Hướng phát triển

- Ưu tiên bổ sung cảm biến vị trí gốc và khóa lệnh nhả khi đĩa còn vật để hạn chế cấp phát trùng.
- Giảm rung cơ khí, hiệu chuẩn cân và đánh giá sai số với nhiều khối lượng mẫu.
- Bổ sung nguồn dự phòng và kiểm tra khả năng khôi phục sau khi mất điện.
- Phát triển ứng dụng di động, nhắc bằng giọng nói và gửi thông báo cho người thân khi người dùng bỏ lỡ lượt.
- Mở rộng số khay và khung giờ nhắc. Nghiên cứu dùng AI để nhận biết thay đổi trong thói quen lấy thuốc.

## 10. Tài liệu tham khảo

- [Espressif · ESP32 Series Datasheet](https://www.espressif.com/sites/default/files/documentation/esp32_datasheet_en.pdf)
- [Analog Devices · DS3231](https://www.analog.com/media/en/technical-documentation/data-sheets/DS3231.pdf)
- [Texas Instruments · ULN2003A](https://www.ti.com/lit/ds/symlink/uln2003a.pdf)
- [Avia Semiconductor · HX711](https://cdn.sparkfun.com/datasheets/Sensors/ForceFlex/hx711_english.pdf)
- [AccelStepper](https://www.airspayce.com/mikem/arduino/AccelStepper/) · [Node-RED](https://nodered.org/docs/) · [FlowFuse Dashboard](https://dashboard.flowfuse.com/) · [KiCad](https://docs.kicad.org/) · [MQTT](https://mqtt.org/)

## 11. Phụ lục A – Hình ảnh linh kiện

| **1. ESP32 DevKit V1** | **2. Động cơ bước 28BYJ-48** | **3. Module ULN2003** |
|:---:|:---:|:---:|
| <img width="240" alt="ESP32 DevKit V1" src="images/linh-kien/esp32.png"> | <img width="240" alt="Động cơ bước 28BYJ-48" src="images/linh-kien/28byj-48.png"> | <img width="240" alt="Module ULN2003" src="images/linh-kien/uln2003.png"> |

| **4. Đồng hồ DS3231** | **5–6. Module HX711 và load cell** | **7. Module còi** |
|:---:|:---:|:---:|
| <img width="240" alt="Đồng hồ DS3231" src="images/linh-kien/ds3231.png"> | <img width="240" alt="Load cell kèm module HX711" src="images/linh-kien/hx711-load-cell.png"> | <img width="240" alt="Module còi" src="images/linh-kien/buzzer.png"> |

| **8. Nút nhấn SW1 và SW2** | **9. Ổn áp AMS1117-3.3** | **10. Jack nguồn DC** |
|:---:|:---:|:---:|
| <img width="240" alt="Nút nhấn SW1 và SW2" src="images/linh-kien/nut-nhan.png"> | <img width="240" alt="Ổn áp AMS1117-3.3" src="images/AMS1117.jpg"> | <img width="240" alt="Jack nguồn DC" src="images/linh-kien/jack-dc.png"> |

## 12. Phụ lục B – Sơ đồ và thiết kế mạch

### 12.1. Sơ đồ khối

Xem sơ đồ khối tổng thể ở [phần mở đầu tài liệu](#sơ-đồ-khối-hệ-thống). Hai khay dùng hai bộ truyền động độc lập. Đường nét đứt mô tả vật rơi xuống đĩa chung. Load cell và HX711 đưa tín hiệu phản hồi về ESP32.

### 12.2. Sơ đồ nguyên lý

[![Schematic PB01 xuất trực tiếp từ KiCad](images/PB01.svg)](hardware/PB01.pdf)

[Mở PDF để phóng to](hardware/PB01.pdf) · [Mở tệp KiCad](hardware/PB01.kicad_sch)

### 12.3. Bản vẽ PCB

[![Lớp đồng, ký hiệu và đường biên PCB PB01](images/pcb.svg)](hardware/PB01.kicad_pcb)

### 12.4. Hình 3D PCB

<p align="center"><img src="images/board.png" width="800" alt="PCB PB01 nhìn gần thẳng từ mặt linh kiện, jack nguồn phía trên và hai nút nhấn ở góc dưới phải"></p>

### 12.5. Mô hình 3D STL

Xem trực tiếp cả 4 mô hình trên [trang mô hình 3D PB01](https://23001579-cpu.github.io/iot_dev_app12/) với chức năng xoay, thu phóng và di chuyển.

| Bộ phận | Tệp STL |
|---|---|
| Bánh chia thuốc tầng 1 | [Tải/Xem STL](https://github.com/23001579-cpu/iot_dev_app12/blob/main/fingure%203d/bánh%20chia%20thuốc%20tầng%201.stl) |
| Bánh chia thuốc tầng 2 | [Tải/Xem STL](https://github.com/23001579-cpu/iot_dev_app12/blob/main/fingure%203d/bánh%20chia%20thuốc%20tầng%202.stl) |
| Thân tủ thuốc tầng 1 | [Tải/Xem STL](https://github.com/23001579-cpu/iot_dev_app12/blob/main/fingure%203d/thân%20tủ%20thuốc%20tầng%201.stl) |
| Thân tủ thuốc tầng 2 | [Tải/Xem STL](https://github.com/23001579-cpu/iot_dev_app12/blob/main/fingure%203d/thân%20tủ%20thuốc%20tầng%202.stl) |

### 12.6. Mô hình in thực tế

<p align="center"><img src="images/real-printed-model.png" width="800" alt="Mô hình tủ thuốc hai tầng đã in thực tế"></p>

Hình trên là mô hình tủ thuốc hai tầng đã in thực tế, gồm khay chia thuốc, thân tủ và cơ cấu dẫn động.

### 12.7. Hình ảnh mạch thực tế

<p align="center"><img src="images/real-circuit.png" width="800" alt="Mạch điều khiển thực tế của mô hình tủ thuốc"></p>

Hình trên là mạch điều khiển thực tế với ESP32, module ULN2003, HX711, động cơ bước và các kết nối dây tín hiệu.

## 13. Phụ lục C – Kết quả giao diện Dashboard

### 13.1. Trang chủ

![Trang chủ với đồng hồ, kết nối và lịch uống của hai người](images/home.png)

Trang chủ hiển thị **ONLINE**, MQTT **Connected**, tên người dùng, loại thuốc và giờ uống.

### 13.2. Khay thuốc

Trong bản trình diễn, khay 1 còn **4/7 ngăn** và khay 2 còn **6/7 ngăn**. Mỗi khay có thêm một ngăn nghỉ để trống.

![Khay 1 còn 4/7 ô và khay 2 còn 6/7 ô](images/trays-demo.png)

### 13.3. Cân

Trang cân minh họa trạng thái **Đã kết nối** và ngưỡng **15 g**. Giá trị này là dữ liệu trình diễn. Mục 5.3 mô tả cách xử lý tín hiệu ADC trên thiết bị.

![HX711 đã kết nối, ngưỡng 15 g](images/scale-demo.png)

### 13.4. Lịch và người dùng

![Hai biểu mẫu tên, loại thuốc, ngưỡng, giờ và công tắc nhắc](images/schedule.png)

### 13.5. Điều khiển

![Các nút tắt còi, nhả thuốc, nạp khay và vi chỉnh](images/controls.png)

### 13.6. Lịch sử lấy thuốc

Ba lượt mẫu gồm hai lượt đã lấy và một lượt lấy muộn.

![Lịch sử ba lượt lấy thuốc của hai người](images/history-demo.png)
