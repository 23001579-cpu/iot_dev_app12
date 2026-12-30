<h1 align="center">Thiết kế và chế tạo tủ thuốc thông minh ứng dụng IoT</h1>

<p align="center">
  <strong>Học phần</strong> · Phát triển ứng dụng IoT (IoT Apps Dev)<br>
  <strong>Sinh viên thực hiện</strong> · Vũ Việt Anh &nbsp;·&nbsp; <strong>MSSV</strong> · 23001579<br>
  <strong>Giảng viên hướng dẫn</strong> · Nguyễn Anh Tuấn
</p>

**Dashboard V7 cho ESP32** · [Tải JSON gốc](https://raw.githubusercontent.com/23001579-cpu/iot_dev_app12/main/node-red/Dashboard.json) · [Mở trên Windows](Mo-Dashboard-V7.cmd) · [Trang điều khiển](http://127.0.0.1:1882/dashboard/page5)

V7 dùng flow thật từ `PB01-v7-GitHub.zip`. Xem mục 5.1 để kết nối với broker đang chạy. Tệp khởi động V7 chỉ chạy Node-RED. Firmware và máy chủ Aedes V2 trong kho vẫn được giữ riêng.

## 1. Giới thiệu

### 1.1. Lý do lựa chọn đề tài

Khi hai người trong gia đình có lịch dùng thuốc khác nhau, người chăm sóc cần biết đến lượt ai và thuốc đã được lấy khỏi đĩa nhận hay chưa. Hộp chia thuốc giúp sắp xếp từng liều nhưng không ghi lại thời điểm người dùng lấy thuốc. Từ nhu cầu đó, em chọn thiết kế tủ thuốc thông minh, kết hợp cơ cấu chia thuốc với cảm biến khối lượng và giao diện theo dõi trên trình duyệt.

### 1.2. Mục tiêu đề tài

- Quản lý lịch nhắc độc lập cho hai người, mỗi người có một khay, một nút xác nhận và một tín hiệu còi riêng.
- Điều khiển khay tiến một ngăn sau khi người dùng xác nhận và hệ thống kiểm tra các điều kiện cấp phát.
- Dùng đĩa cân chung để phân biệt thời điểm vật mẫu được cấp phát và thời điểm người dùng lấy vật mẫu.
- Xây dựng giao diện Node-RED để cài lịch, theo dõi từng khay và xem lịch sử.

### 1.3. Phạm vi nghiên cứu

Tủ thuốc thông minh là mô hình học tập dùng vật mẫu. Hai khay hoạt động lần lượt vì cùng sử dụng một đĩa cân. Nút nhấn xác định khay được chọn, còn cảm biến ghi nhận sự thay đổi tải trên đĩa. Hai tín hiệu này chưa đủ để xác định danh tính người lấy hoặc xác nhận người đó đã uống thuốc.

## 2. Kiến trúc hệ thống

### 2.1. Sơ đồ khối

ESP32 tiếp nhận tín hiệu từ đồng hồ, nút nhấn và cân. Mỗi bộ điều khiển ULN2003 dẫn động một động cơ bước 28BYJ-48. Hai đường nét đứt trong sơ đồ biểu diễn đường đi của vật mẫu từ khay xuống đĩa nhận.

```mermaid
flowchart TB
    UI["Dashboard Node-RED"] <-->|MQTT/TLS qua Aedes| ESP["ESP32"]
    RTC["Đồng hồ DS3231"] <--> ESP
    BTN["Nút SW1 và SW2"] --> ESP
    ESP --> BZ["Còi nhắc"]
    ESP --> M1["ULN2003 · Khay 1"]
    ESP --> M2["ULN2003 · Khay 2"]
    M1 -.-> P["Đĩa nhận chung"]
    M2 -.-> P
    P --> S["Load cell và HX711"]
    S --> ESP
```

### 2.2. Kiến trúc mạng

ESP32 và máy chủ Node-RED trao đổi dữ liệu qua bộ môi giới MQTT Aedes trong mạng nội bộ. Dashboard chạy trên máy chủ tại `127.0.0.1:1882`. ESP32 kết nối qua Wi-Fi tới địa chỉ IPv4 nội bộ của máy này ở cổng `8883`. ESP32 lưu lịch trong bộ nhớ NVS, đọc giờ từ DS3231 và đồng bộ qua NTP khi có mạng. Lịch hiển thị theo múi giờ UTC+7.

```mermaid
flowchart TB
    subgraph Client["Giao diện người dùng"]
        Browser["Trình duyệt • Dashboard 2.0"]
    end
    subgraph LAN["Máy chủ nội bộ"]
        NR["Node-RED • cổng 1882"]
        Broker["Aedes • cổng 8883"]
        NR <-->|MQTT qua TLS| Broker
    end
    subgraph Device["Tủ thuốc thông minh"]
        ESP["ESP32 • FSM"]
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

### 2.3. Giao thức MQTT của bộ V2

[Flow Node-RED](node-red/flows.json) và [chương trình ESP32](firmware/PB01/PB01Core.h) trao đổi bản tin JSON qua MQTT/TLS. Mọi chủ đề dùng chung tiền tố `pillbox/pb01/`.

| Phần sau tiền tố | Chiều dữ liệu | Nội dung |
|---|---|---|
| `status`, `state` | ESP32 → Dashboard | Kết nối, phiên bản, cường độ Wi-Fi, trạng thái vận hành và khay đang xử lý |
| `tray/1`, `tray/2` | ESP32 → Dashboard | Số ngăn còn lại, vị trí tiếp theo và khóa khay |
| `sensor/weight` | ESP32 → Dashboard | Giá trị ADC, trạng thái cân và khối lượng theo gam sau hiệu chuẩn |
| `event` | ESP32 → Dashboard | Phản hồi lệnh, lượt lấy mẫu, quá hạn và lỗi |
| `schedule/set` | Dashboard → ESP32 | Tên, loại mẫu, giờ nhắc, bật tắt lịch và ngưỡng `min_g` của từng người |
| `schedule/active` | ESP32 → Dashboard | Cấu hình đã lưu và mã xác nhận `revision` |
| `cmd/dispense`, `cmd/jog` | Dashboard → ESP32 | Cấp phát một ngăn hoặc vi chỉnh khay trống |
| `cmd/tray_reset`, `cmd/silence` | Dashboard → ESP32 | Xác nhận nạp đủ bảy ngăn hoặc tắt còi |
| `cmd/tare`, `cmd/calibrate` | Dashboard → ESP32 | Lấy mốc đĩa trống hoặc hiệu chuẩn với vật chuẩn |

Lệnh được gửi ở QoS 1 và không lưu trên broker. ESP32 kiểm tra dấu thời gian `stamp` theo mili giây Unix, từ chối lệnh trùng, lệnh cũ hơn lệnh đã nhận hoặc lệch quá 20 giây so với đồng hồ thiết bị. Khi lưu lịch thành công, ESP32 trả về `revision` bằng `stamp` của yêu cầu. Bản tin cuối (LWT) trên `status` báo mất kết nối đột ngột.

## 3. Thiết kế phần cứng và cơ khí

### 3.1. Hình ảnh linh kiện chính

Bảng số lượng linh kiện được trình bày ở mục 6.3.

| **ESP32 DevKit V1** | **Động cơ bước 28BYJ-48** | **Module ULN2003** |
|:---:|:---:|:---:|
| <img width="240" alt="ESP32 DevKit V1" src="images/linh-kien/esp32.png"> | <img width="240" alt="Động cơ bước 28BYJ-48" src="images/linh-kien/28byj-48.png"> | <img width="240" alt="Module ULN2003" src="images/linh-kien/uln2003.png"> |

| **Đồng hồ DS3231** | **Module HX711 và load cell** | **Module còi** |
|:---:|:---:|:---:|
| <img width="240" alt="Đồng hồ DS3231" src="images/linh-kien/ds3231.png"> | <img width="240" alt="Load cell kèm module HX711" src="images/linh-kien/hx711-load-cell.png"> | <img width="240" alt="Module còi" src="images/linh-kien/buzzer.png"> |

| **Nút nhấn SW1 và SW2** | **Ổn áp AMS1117-3.3** | **Jack nguồn DC** |
|:---:|:---:|:---:|
| <img width="240" alt="Nút nhấn SW1 và SW2" src="images/linh-kien/nut-nhan.png"> | <img width="240" alt="Ổn áp AMS1117-3.3" src="images/AMS1117.jpg"> | <img width="240" alt="Jack nguồn DC" src="images/linh-kien/jack-dc.png"> |

### 3.2. Sơ đồ nguyên lý

Sơ đồ PB01 thể hiện khối nguồn, các chân điều khiển hai động cơ và đường tín hiệu từ cảm biến về ESP32. Có thể mở [bản PDF](hardware/PB01.pdf) để phóng to hoặc [tệp KiCad](hardware/PB01.kicad_sch) để tra cứu từng kết nối.

[![Schematic PB01 xuất trực tiếp từ KiCad](images/PB01.svg)](hardware/PB01.pdf)

### 3.3. Thiết kế PCB

Bản vẽ dưới đây thể hiện đường mạch và vị trí đầu nối. Hình 3D cho thấy cách bố trí ESP32, jack nguồn và hai nút xác nhận. [Mở thiết kế PCB trong KiCad](hardware/PB01.kicad_pcb).

[![Lớp đồng, ký hiệu và đường biên PCB PB01](images/pcb.svg)](hardware/PB01.kicad_pcb)

<p align="center"><a href="images/board.png"><img src="images/board.png" width="530" alt="Mô hình PCB PB01 trong KiCad"></a></p>

### 3.4. Bảng chân và nguồn điện

Bảng liệt kê chân theo thứ tự trên đầu nối. Ký hiệu TX2 trên PCB tương ứng GPIO17.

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

Hai đầu nối ULN2003 trên PCB chỉ mang tín hiệu điều khiển. Với chế độ nửa bước, thứ tự khai báo đầu ra của AccelStepper là IN1, IN3, IN2, IN4. Thứ tự dây trên đầu nối vẫn là IN1 đến IN4. SW1 và SW2 nối xuống GND khi nhấn. Trên đầu nối HX711 sáu chân, E+, E−, A−, A+ tương ứng các chân 6, 5, 4, 3.

Sơ đồ sử dụng nguồn DC 5 V tại J3. Đường 5 V nối tới VIN của U1, đầu vào U2 và hai điểm cấp nguồn J6, J8. AMS1117-3.3 tạo đường 3,3 V cho DS3231, HX711 và module còi. J7 và J9 nối mass chung. Tụ C1 và C3 nằm trên đường 5 V, C2 nằm trên đường 3,3 V.

### 3.5. Thiết kế cơ khí

Mỗi khay có **7 ngăn chứa và 1 ngăn rơi thuốc**. Tám vị trí phân bố đều quanh trục, do đó góc quay danh định giữa hai vị trí liền kề là **360° / 8 = 45°**. Mỗi lần nạp đủ cho tối đa bảy lượt cấp phát trên một khay.

Khi nạp, căn ngăn rơi thuốc tại cửa ra, đánh dấu vị trí rồi đặt vật mẫu vào các ngăn từ 1 đến 7. Sau lượt thứ bảy, cần kiểm tra vị trí ngăn rơi thuốc trước khi nạp lại. Bộ đếm phần mềm chỉ phản ánh lệnh đã xử lý. Nếu khay bị kẹt hoặc động cơ trượt bước, vị trí thực tế có thể khác vị trí hiển thị.

### 3.6. Mô hình 3D

Các tệp STL được chia theo tầng và theo bộ phận.

| Tầng | Bánh chia thuốc | Thân tủ |
|:---:|:---:|:---:|
| 1 | [Bánh chia tầng 1](https://github.com/23001579-cpu/iot_dev_app12/blob/main/mechanical/bánh%20chia%20thuốc%20tầng%201.stl) | [Thân tủ tầng 1](https://github.com/23001579-cpu/iot_dev_app12/blob/main/mechanical/thân%20tủ%20thuốc%20tầng%201.stl) |
| 2 | [Bánh chia tầng 2](https://github.com/23001579-cpu/iot_dev_app12/blob/main/mechanical/bánh%20chia%20thuốc%20tầng%202.stl) | [Thân tủ tầng 2](https://github.com/23001579-cpu/iot_dev_app12/blob/main/mechanical/thân%20tủ%20thuốc%20tầng%202.stl) |

## 4. Nguyên lý hoạt động của firmware V2

### 4.1. Nguyên lý hoạt động tổng thể

**Quy trình cấp phát thuốc theo lịch** gồm bốn bước. Các mốc thời gian dưới đây là thông số của thuật toán thiết kế.

1. **Nhắc lịch.** Còi phát một tiếng cho người thứ nhất và hai tiếng cho người thứ hai. Tín hiệu lặp lại khoảng hai giây một lần trong thời gian chờ.
2. **Xác nhận bằng nút nhấn tương ứng.** Trong vòng 5 phút, ESP32 kiểm tra nút được nhấn, trạng thái khóa và số ngăn còn lại.
3. **Cấp phát.** Khay tiến một ngăn và chờ 600 ms. Nếu có mốc đĩa trống và ngưỡng hợp lệ, tủ theo dõi mẫu rơi trong tối đa 8 giây.
4. **Ghi nhận lượt lấy.** Sau khi cân phát hiện vật mẫu, hệ thống chờ tối đa 5 phút. Khi khối lượng trở về ngưỡng không tải và tín hiệu ổn định, bộ điều khiển ghi nhận vật mẫu đã rời đĩa.

### 4.2. Các chế độ vận hành

| Thao tác | Cách thực hiện | Điều kiện |
|---|---|---|
| Cấp phát theo lịch | Đến giờ, nhấn SW1 hoặc SW2 theo tín hiệu còi | Đúng khay đang chờ và còn thời gian xác nhận |
| Cấp phát thủ công | Chọn **Nhả thuốc 1** hoặc **Nhả thuốc 2** | Khay còn ngăn, cơ cấu đã dừng và không có lịch đang chờ xác nhận |
| Vi chỉnh | Quay ±20 nửa bước để căn cửa ra | Khay trống và bộ đếm bằng 0 |

Cân chỉ dùng để theo dõi lượt lấy. Có thể nhả khi thiếu HX711, chưa hiệu chuẩn hoặc đĩa còn vật. Mỗi lệnh mới sau chu kỳ quay có thể cấp thêm một ngăn. Chỉ thử với vật mẫu. Bản tin MQTT cũ hoặc phát lại vẫn bị loại.

### 4.3. Máy trạng thái hữu hạn (FSM)

ESP32 quản lý một lượt cấp phát tại một thời điểm. Biến `selected` chỉ khay đang xử lý. Nếu hai lịch trùng nhau, lượt còn lại được lưu trong `due` cho đến khi hệ thống trở về `IDLE`.

```mermaid
stateDiagram-v2
    direction TB
    state "IDLE • Rảnh" as IDLE
    state "WAIT • Chờ xác nhận" as WAIT
    state "MOVE • Tiến một ngăn" as MOVE
    state "SETTLE • Chờ ổn định tín hiệu" as SETTLE
    state "CHECK • Kiểm tra cân" as CHECK
    state "PICK • Chờ lấy vật mẫu" as PICK
    state "JOG • Vi chỉnh" as JOG

    [*] --> IDLE
    IDLE --> WAIT : Đến giờ nhắc
    WAIT --> WAIT : Sai nút hoặc chưa đủ điều kiện
    WAIT --> IDLE : Hết 5 phút chưa bấm
    WAIT --> MOVE : Xác nhận hợp lệ
    MOVE --> SETTLE : Hoàn tất một ô
    SETTLE --> CHECK : Có mốc cân và ngưỡng
    SETTLE --> IDLE : Không theo dõi được
    CHECK --> MOVE : Lệnh nhả mới
    PICK --> MOVE : Lệnh nhả mới
    CHECK --> PICK : Cân ổn định và đạt ngưỡng
    CHECK --> IDLE : Hết 8 giây chưa phát hiện vật
    PICK --> IDLE : Đĩa trống hoặc hết 5 phút
    IDLE --> MOVE : Lệnh thủ công hợp lệ
    IDLE --> JOG : Vi chỉnh
    JOG --> IDLE : Giữ nguyên bộ đếm
```

ESP32 khóa khay trong lúc quay. Khi hoàn tất chuỗi bước, bộ điều khiển trừ một ngăn và mở khóa khay nếu lưu thành công. Lệnh mới có thể kết thúc lượt theo dõi trước đó. Khi dùng hết bảy ngăn cần nạp lại.

### 4.4. Xử lý tín hiệu cảm biến

**Phương pháp xử lý tín hiệu cảm biến khối lượng** sử dụng trung bình 10 mẫu HX711. Khi đĩa trống, người vận hành lưu giá trị trung bình làm mốc. Sau đó đặt vật có khối lượng đã biết để tính hệ số quy đổi.

| Đại lượng | Cách tính hoặc điều kiện |
|---|---|
| Hệ số quy đổi | (ADC khi đặt vật chuẩn − ADC khi đĩa trống) / khối lượng chuẩn tính bằng gam |
| Khối lượng hiện tại | (ADC trung bình − mốc đĩa trống) / hệ số quy đổi |
| Có vật mẫu sau cấp phát | Tín hiệu ổn định và khối lượng đạt ngưỡng `min_g` của khay đang xử lý |
| Đĩa trống | Tín hiệu ổn định, đã hiệu chuẩn và trị tuyệt đối của khối lượng dưới 0,06 g |

Dải cài đặt ngưỡng là 0,15–500 g. Đây là giới hạn phần mềm. Khi lắp mô hình cần chọn ngưỡng theo tải trọng cảm biến, độ nhiễu và khối lượng vật mẫu thực tế.

### 4.5. Xử lý sự cố

**Phân loại và truyền sự kiện qua MQTT** giúp người vận hành theo dõi từng lượt qua chủ đề `pillbox/pb01/event`.

| Mã | Điều kiện và phản hồi |
|---|---|
| `MISSED / no_press` | Hết thời gian xác nhận, giữ nguyên vị trí khay |
| `OK / indexed_one` | Đã tiến một ngăn và bắt đầu theo dõi tín hiệu cân |
| `UNVERIFIED` | Thiếu mốc, chưa xác nhận mẫu rơi, mất cân hoặc chuyển lượt. Không ghi nhận đã lấy thuốc |
| `MISSED / not_picked` | Chưa xác nhận được đĩa trống sau 5 phút |
| `DENIED` | Lệnh trùng, quá hạn, sai nút hoặc chưa đủ điều kiện |
| `ERROR / NVS` | Không lưu được dữ liệu vào bộ nhớ |
| `TAKEN` | Khối lượng trở về ngưỡng không tải trong thời gian chờ lấy |

Nếu mất điện giữa lúc quay hoặc nghi ngờ trượt bước, cần kiểm tra vị trí, lấy hết vật mẫu, căn lại khay và nạp đủ bảy ngăn trước khi xác nhận nạp.

## 5. Dashboard Node-RED

### 5.1. Dashboard V7

[Flow V7](node-red/Dashboard.json) và [dashboard.json](dashboard.json) có cùng nội dung. Chọn một trong hai cách sau.

- **Đã có Node-RED** — Cài `@flowfuse/node-red-dashboard` nếu cần. Sao lưu flow đang dùng và tránh chạy hai flow điều khiển cùng một tủ. Chọn **Import → select a file**, chọn một tệp JSON V7 rồi kiểm tra cấu hình trước khi Deploy.
- **Mở riêng trên Windows** — Giải nén toàn bộ kho, cài Node.js 22 và chạy [Mo-Dashboard-V7.cmd](Mo-Dashboard-V7.cmd) khi cổng 1882 còn trống. Mở [trình chỉnh sửa Node-RED](http://127.0.0.1:1882/). Lần đầu chương trình sao chép flow vào `.runtime/v7`. Những lần sau dùng lại cấu hình đã lưu tại đó. Không nhập thêm lần nữa.

Trong **PB01 Local TLS**, kiểm tra địa chỉ MQTT, tài khoản Dashboard và CA theo broker bạn đang dùng. Flow gốc đặt `127.0.0.1:8883` và xác minh tên `pb01.local`. Nếu broker chạy trên thiết bị khác, dùng địa chỉ của thiết bị đó và tên trên chứng chỉ. Không đưa mật khẩu hoặc tệp trong `.runtime` lên GitHub.

V7 đăng ký `pillbox/pb01/#`, lưu hồ sơ qua `config/persons` và lịch qua `schedule/set`. Các lệnh `cmd/+` không giữ lại trên broker. Máy chủ V2 trong kho có quy tắc tài khoản và quyền truy cập khác. Không dùng cấu hình V2 thay cho cấu hình V7.

Kiểm tra đường dẫn lưu lịch sử trong `fn_load`, `fn_persist` và `fn_clear_file` vì bản gốc dùng thư mục cố định trên ổ D. Chọn **Deploy**, mở [Home](http://127.0.0.1:1882/dashboard/page1) và kiểm tra riêng trạng thái MQTT và ESP32. Nếu dùng Node-RED có sẵn, thay 1882 bằng cổng của phiên đó.

### 5.2. Ảnh tham khảo của Dashboard V2

Các ảnh dưới đây được chụp trực tiếp từ flow MQTT/TLS dùng với ESP32; dữ liệu minh họa do chương trình kiểm thử gửi qua broker nội bộ, chưa phải số liệu đo trên tủ thật. Nhấn vào ảnh để xem kích thước đầy đủ.

#### 1. Home

[![Home](images/dashboard-1.png)](images/dashboard-1.png)

*Hình 5.1. Trang chủ tổng hợp giờ hiện tại, kết nối MQTT, trạng thái thiết bị và lịch nhắc của hai người.*

#### 2. Khay thuốc

[![Khay thuốc](images/dashboard-2.png)](images/dashboard-2.png)

*Hình 5.2. Mỗi khay có bảy ô và hiển thị cảnh báo khi chỉ còn từ hai liều trở xuống.*

#### 3. Cân

[![Cân](images/dashboard-3.png)](images/dashboard-3.png)

*Hình 5.3. Một cân dùng chung cho hai khay; trang Cân hiển thị ngưỡng theo khay và tình trạng kết nối, có chức năng hiệu chuẩn.*

#### 4. Lịch & Người dùng

[![Lịch & Người dùng](images/dashboard-4.png)](images/dashboard-4.png)

*Hình 5.4. Người dùng cài tên, loại thuốc, ngưỡng khối lượng và giờ nhắc riêng cho từng khay.*

#### 5. Điều khiển

[![Điều khiển](images/dashboard-5.png)](images/dashboard-5.png)

*Hình 5.5. Các nút cho phép nhả thuốc thủ công, đặt lại số liều sau khi nạp, vi chỉnh khay và tắt còi.*

#### 6. Lịch sử lấy thuốc

[![Lịch sử lấy thuốc](images/dashboard-6.png)](images/dashboard-6.png)

*Hình 5.6. Lịch sử từng người thống kê đã lấy thuốc, chưa xác nhận và bỏ lỡ lượt lấy thuốc. Phiên bản hiện tại chưa phân loại riêng lượt lấy thuốc muộn.*

### 5.3. Kết nối bằng bộ V2

Bộ khởi động Windows ở mục 6 sử dụng [flow dành cho ESP32](node-red/flows.json) với MQTT/TLS trên cổng 8883. Bản này kiểm tra trạng thái thiết bị trước khi gửi lệnh và sử dụng đúng giao diện trong sáu ảnh trên. Khi sử dụng tủ thật, mở [trang Điều khiển](http://127.0.0.1:1882/dashboard/page5) sau khi khởi động.

## 6. Triển khai hệ thống

### 6.1. Môi trường phát triển của bộ V2

Sơ đồ và PCB được thiết kế bằng KiCad. [Mã nguồn ESP32](firmware/PB01/PB01.ino) dùng Arduino Core và PlatformIO. Máy tính chạy Node.js, Node-RED, FlowFuse Dashboard 2.0 và broker Aedes.

**Mở tủ thật trên Windows.** Sau khi cài Node.js và [cấu hình kết nối ESP32](firmware/README.md), nhấp đúp [Mo-Dashboard.cmd](Mo-Dashboard.cmd) trong thư mục đã giải nén. Tệp này cài thư viện nếu cần, khởi động MQTT và Node-RED rồi mở trình duyệt tại trang Điều khiển. Giữ cửa sổ lệnh mở khi sử dụng.

Để cấu hình lần đầu hoặc chạy thủ công, từ thư mục gốc của dự án, chạy các lệnh sau. Thay `192.168.1.20` bằng IPv4 nội bộ của máy tính chạy Node-RED.

```sh
npm ci --ignore-scripts
npm run setup -- 192.168.1.20
npm start
```

Mở [Dashboard tại cổng 1882](http://127.0.0.1:1882/dashboard/page1) trên máy chạy Node-RED. Trên Windows có thể dùng [tệp PowerShell](Start-PB01-Demo.ps1) thay cho `npm start`. Xem [hướng dẫn cấu hình Wi-Fi, nạp ESP32 và hiệu chuẩn cân](firmware/README.md).

### 6.2. Quá trình lắp ráp

1. Lắp ESP32, mạch nguồn, nút nhấn và còi lên PCB.
2. Kết nối DS3231, HX711 và hai bộ điều khiển ULN2003 theo bảng chân ở mục 3.4.
3. Gắn động cơ và bánh chia vào từng tầng, sau đó căn ngăn rơi thuốc của mỗi khay tại cửa cấp phát.
4. Ghép hai tầng tủ, lắp load cell và đặt đĩa nhận dưới cửa cấp phát chung.

### 6.3. Danh sách linh kiện

| Tên linh kiện | Số lượng |
|---|:---:|
| ESP32 DevKit V1 (ESP32-WROOM-32) | 1 |
| Động cơ bước 28BYJ-48 (5 V) | 2 |
| Module điều khiển động cơ ULN2003 | 2 |
| Module đồng hồ thời gian thực DS3231 | 1 |
| Module HX711 | 1 |
| Cảm biến khối lượng (load cell) | 1 |
| Đĩa nhận | 1 |
| Nút nhấn | 2 |
| Module còi | 1 |
| Bo mạch in PB01 (PCB) | 1 |
| Nguồn DC 5 V | 1 |
| Jack nguồn DC | 1 |
| IC ổn áp AMS1117-3.3 | 1 |
| Tụ điện 47 µF | 1 |
| Tụ điện 22 µF | 1 |
| Tụ điện 470 µF | 1 |
| Đầu nối nguồn phụ | 4 |
| Dây nối | 1 bộ |
| Thân tủ in 3D | 2 |
| Bánh chia thuốc in 3D | 2 |

## 7. Sản phẩm thực tế

### 7.1. Mạch điều khiển thực tế

<p align="center">
  <a href="images/real-circuit.png"><img src="images/real-circuit.png" width="660" alt="Bo điều khiển thực tế với ESP32 và các linh kiện nối dây"></a>
</p>

Hình ảnh mạch điều khiển thực tế. Chọn ảnh để xem toàn bộ mạch và dây nối.

### 7.2. Mô hình hoàn thiện

<p align="center">
  <a href="images/real-printed-model.png"><img src="images/real-printed-model.png" alt="Mô hình tủ thuốc thông minh sau khi in 3D" width="450"></a>
</p>

Mô hình in 3D gồm hai tầng xếp theo chiều dọc. Mỗi tầng có một khay riêng, cùng dẫn vật mẫu xuống đĩa nhận.

### 7.3. Video demo

[Xem video vận hành tủ thuốc thông minh (MP4, 51 giây)](video-demo.mp4)

Video ghi lại cơ cấu cấp phát vật mẫu trên mô hình đã lắp ráp.

## 8. Kết luận và hướng phát triển

Ở mô hình ban đầu, còi báo đúng giờ, khay nhả mẫu khi nhấn đúng nút và các lệnh thủ công hoạt động. Load cell phân biệt được ba tình huống gồm đĩa trống, có mẫu và mẫu đã được lấy. Chưa ghi lại số đo khối lượng để đánh giá sai số. Phiên bản V2 đã được kiểm tra logic Dashboard trong bộ nhớ. Cần biên dịch, nạp và kiểm tra lại trên thiết bị thật.

Mã ESP32 trong phiên bản này đã biên dịch thành công. Dashboard đã được kiểm tra qua MQTT/TLS bằng chương trình đóng vai thiết bị. Bước tiếp theo là nạp phiên bản này lên tủ, đối chiếu số ngăn với vị trí thực, hiệu chuẩn cân bằng vật chuẩn và đo sai số qua nhiều lượt. Có thể bổ sung cảm biến vị trí khay và nguồn dự phòng.

## 9. Tài liệu tham khảo

**Phần cứng**

- [Espressif · ESP32 Series Datasheet](https://www.espressif.com/sites/default/files/documentation/esp32_datasheet_en.pdf)
- [Analog Devices · DS3231](https://www.analog.com/media/en/technical-documentation/data-sheets/DS3231.pdf)
- [Texas Instruments · ULN2003A](https://www.ti.com/lit/ds/symlink/uln2003a.pdf)
- [Avia Semiconductor · HX711](https://cdn.sparkfun.com/datasheets/Sensors/ForceFlex/hx711_english.pdf)

**Phần mềm và giao thức**

[AccelStepper](https://www.airspayce.com/mikem/arduino/AccelStepper/) · [Node-RED](https://nodered.org/docs/) · [FlowFuse Dashboard](https://dashboard.flowfuse.com/) · [KiCad](https://docs.kicad.org/) · [MQTT](https://mqtt.org/)
