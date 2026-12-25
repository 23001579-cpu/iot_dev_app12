<h1 align="center">Thiết kế và chế tạo tủ thuốc thông minh ứng dụng IoT</h1>

<p align="center">
  <strong>Học phần</strong> · Phát triển ứng dụng IoT (IoT Apps Dev)<br>
  <strong>Sinh viên thực hiện</strong> · Vũ Việt Anh &nbsp;·&nbsp; <strong>MSSV</strong> · 23001579<br>
  <strong>Giảng viên hướng dẫn</strong> · Nguyễn Anh Tuấn
</p>

## 1. Giới thiệu

### 1.1. Lý do lựa chọn đề tài

Khi hai người trong gia đình có lịch dùng thuốc khác nhau, người chăm sóc cần biết đến lượt ai và thuốc đã được lấy khỏi đĩa nhận hay chưa. Hộp chia thuốc giúp sắp xếp từng liều nhưng không ghi lại thời điểm người dùng lấy thuốc. Từ nhu cầu đó, em chọn thiết kế tủ thuốc hai tầng PB01, kết hợp cơ cấu chia thuốc với cảm biến khối lượng và giao diện theo dõi trên trình duyệt.

### 1.2. Mục tiêu đề tài

- Quản lý lịch nhắc độc lập cho hai người, mỗi người có một khay, một nút xác nhận và một tín hiệu còi riêng.
- Điều khiển khay tiến một ngăn sau khi người dùng xác nhận và hệ thống kiểm tra các điều kiện cấp phát.
- Dùng đĩa cân chung để phân biệt thời điểm vật mẫu được cấp phát và thời điểm người dùng lấy vật mẫu.
- Xây dựng giao diện Node-RED để cài lịch, theo dõi từng khay và xem lịch sử.

### 1.3. Phạm vi nghiên cứu

PB01 là mô hình học tập dùng vật mẫu. Hai khay hoạt động lần lượt vì cùng sử dụng một đĩa cân. Nút nhấn xác định khay được chọn, còn cảm biến ghi nhận sự thay đổi tải trên đĩa. Hai tín hiệu này chưa đủ để xác định danh tính người lấy hoặc xác nhận người đó đã uống thuốc.

Báo cáo trình bày thiết kế hệ thống, mô hình đã lắp ráp và kết quả kiểm tra phần mềm. Mục 6.3 phân biệt kết quả kiểm thử phần mềm với các phép đo còn cần thực hiện trên thiết bị.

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

Theo thiết kế, ESP32 và máy chủ Node-RED trao đổi dữ liệu qua bộ môi giới MQTT Aedes trong mạng nội bộ. Người dùng truy cập Dashboard bằng trình duyệt. ESP32 lưu lịch trong bộ nhớ NVS, đọc giờ từ DS3231 và đồng bộ qua NTP khi có mạng. Lịch hiển thị theo múi giờ UTC+7.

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

### 2.3. Giao thức MQTT

MQTT cho phép Dashboard đăng ký nhận trạng thái từng khay và gửi lệnh trên các chủ đề riêng. Bảng dưới đây quy định các chủ đề dự kiến khi kết nối thiết bị, cùng dùng tiền tố `pillbox/pb01/`.

| Phần sau tiền tố | Chiều dữ liệu | Nội dung |
|---|---|---|
| `status`, `state` | ESP32 → Dashboard | Kết nối, RSSI, firmware, chế độ, mốc cân |
| `tray/1`, `tray/2` | ESP32 → Dashboard | Số ô còn lại, ô kế tiếp, trạng thái khóa |
| `sensor/weight` | ESP32 → Dashboard | Số đọc ADC, độ lệch, mức ổn định và tín hiệu sẵn sàng |
| `event` | ESP32 → Dashboard | Phản hồi lệnh, quá hạn, lỗi cấp phát, vật mẫu đã rời đĩa |
| `config/persons`, `schedule/set` | Dashboard → ESP32 | Hồ sơ và giờ nhắc của hai người |
| `schedule/active` | ESP32 → Dashboard | Lịch mà thiết bị đã nhận |
| `cmd/dispense`, `cmd/jog` | Dashboard → ESP32 | Tiến một ô hoặc vi chỉnh |
| `cmd/tray_reset`, `cmd/silence` | Dashboard → ESP32 | Cập nhật bộ đếm hoặc tắt còi |

Để kiểm tra việc lưu lịch, cần so sánh bản tin gửi qua `schedule/set` với phản hồi `schedule/active` từ ESP32. Thiết kế dùng bản tin cuối (LWT) để báo mất kết nối và không lưu lệnh cấp phát trên broker. Phía nhận cần từ chối lệnh trùng, lệnh có dấu thời gian lệch quá 20 giây và lệnh quay khi động cơ đang bận.

## 3. Thiết kế phần cứng và cơ khí

### 3.1. Danh sách linh kiện

| Linh kiện hoặc module | Số lượng | Ký hiệu trên bo | Vai trò |
|---|---:|---|---|
| ESP32 DevKit V1, ESP32-WROOM-32 | 1 | U1 | Chạy lịch, điều khiển hai khay, kết nối Wi-Fi |
| Động cơ bước 28BYJ-48, bản 5 V | 2 | Ngoài bo | Mỗi động cơ dẫn động một khay 8 vị trí |
| Module ULN2003 | 2 | ULN2003-1, ULN2003-2 | Nhận bốn tín hiệu điều khiển cho mỗi động cơ |
| Đồng hồ DS3231 | 1 | J2 | Duy trì thời gian khi có nguồn dự phòng |
| Module HX711 | 1 | HX711, HX711-1 | Đọc tín hiệu load cell và gửi số liệu đến ESP32 |
| Load cell và đĩa nhận | 1 bộ | J11 | Phát hiện thay đổi tải trên đĩa chung |
| Nút nhấn | 2 | SW1, SW2 | Xác nhận lượt theo lịch của mỗi người |
| Module còi | 1 | Buzzer1 | Phát tín hiệu nhắc |
| Jack nguồn và ổn áp AMS1117-3.3 | 1 bộ | J3, U2 | Cấp nguồn 5 V và tạo đường 3,3 V cho ngoại vi |
| Tụ điện | 3 | C1, C2, C3 | Lần lượt 47 µF, 22 µF và 470 µF |
| Đầu nối nguồn phụ | 4 | J6, J7, J8, J9 | J6 và J8 nối 5 V. J7 và J9 nối mass |

| **1. ESP32 DevKit V1** | **2. Động cơ bước 28BYJ-48** | **3. Module ULN2003** |
|:---:|:---:|:---:|
| <img width="240" alt="ESP32 DevKit V1" src="images/linh-kien/esp32.png"> | <img width="240" alt="Động cơ bước 28BYJ-48" src="images/linh-kien/28byj-48.png"> | <img width="240" alt="Module ULN2003" src="images/linh-kien/uln2003.png"> |

| **4. Đồng hồ DS3231** | **5–6. Module HX711 và load cell** | **7. Module còi** |
|:---:|:---:|:---:|
| <img width="240" alt="Đồng hồ DS3231" src="images/linh-kien/ds3231.png"> | <img width="240" alt="Load cell kèm module HX711" src="images/linh-kien/hx711-load-cell.png"> | <img width="240" alt="Module còi" src="images/linh-kien/buzzer.png"> |

| **8. Nút nhấn SW1 và SW2** | **9. Ổn áp AMS1117-3.3** | **10. Jack nguồn DC** |
|:---:|:---:|:---:|
| <img width="240" alt="Nút nhấn SW1 và SW2" src="images/linh-kien/nut-nhan.png"> | <img width="240" alt="Ổn áp AMS1117-3.3" src="images/AMS1117.jpg"> | <img width="240" alt="Jack nguồn DC" src="images/linh-kien/jack-dc.png"> |

### 3.2. Sơ đồ nguyên lý

Sơ đồ PB01 thể hiện khối nguồn, các chân điều khiển hai động cơ và đường tín hiệu từ cảm biến về ESP32. Có thể mở [bản PDF](hardware/PB01.pdf) để phóng to hoặc [tệp KiCad](hardware/PB01.kicad_sch) để tra cứu từng kết nối.

[![Schematic PB01 xuất trực tiếp từ KiCad](images/PB01.svg)](hardware/PB01.pdf)

### 3.3. Thiết kế PCB

Bản vẽ dưới đây thể hiện đường mạch và vị trí đầu nối. Hình 3D cho thấy cách bố trí ESP32, jack nguồn và hai nút xác nhận. [Mở thiết kế PCB trong KiCad](hardware/PB01.kicad_pcb).

[![Lớp đồng, ký hiệu và đường biên PCB PB01](images/pcb.svg)](hardware/PB01.kicad_pcb)

<p align="center"><a href="images/board.png"><img src="images/board.png" width="530" alt="Mô hình PCB PB01 trong KiCad"></a></p>

Kết quả kiểm tra kết nối trong KiCad được tổng hợp tại mục 6.3.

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

Mỗi khay có **7 ngăn chứa và 1 ngăn nghỉ**. Tám vị trí phân bố đều quanh trục, do đó góc quay danh định giữa hai vị trí liền kề là **360° / 8 = 45°**. Mỗi lần nạp đủ cho tối đa bảy lượt cấp phát trên một khay.

Khi nạp, căn ngăn nghỉ tại cửa ra, đánh dấu vị trí rồi đặt vật mẫu vào các ngăn từ 1 đến 7. Sau lượt thứ bảy, cần kiểm tra vị trí nghỉ trước khi nạp lại. Bộ đếm phần mềm chỉ phản ánh lệnh đã xử lý. Nếu khay bị kẹt hoặc động cơ trượt bước, vị trí thực tế có thể khác vị trí hiển thị.

### 3.6. Mô hình 3D

[Xem và xoay mô hình PB01 trên trình duyệt](https://23001579-cpu.github.io/iot_dev_app12/). Các tệp STL được chia theo tầng và theo bộ phận.

| Tầng | Bánh chia thuốc | Thân tủ |
|:---:|:---:|:---:|
| 1 | [Bánh chia tầng 1](https://github.com/23001579-cpu/iot_dev_app12/blob/main/fingure%203d/bánh%20chia%20thuốc%20tầng%201.stl) | [Thân tủ tầng 1](https://github.com/23001579-cpu/iot_dev_app12/blob/main/fingure%203d/thân%20tủ%20thuốc%20tầng%201.stl) |
| 2 | [Bánh chia tầng 2](https://github.com/23001579-cpu/iot_dev_app12/blob/main/fingure%203d/bánh%20chia%20thuốc%20tầng%202.stl) | [Thân tủ tầng 2](https://github.com/23001579-cpu/iot_dev_app12/blob/main/fingure%203d/thân%20tủ%20thuốc%20tầng%202.stl) |

## 4. Nguyên lý hoạt động

### 4.1. Nguyên lý hoạt động tổng thể

**Quy trình cấp phát thuốc theo lịch** gồm bốn bước. Các mốc thời gian dưới đây là thông số của thuật toán thiết kế.

1. **Nhắc lịch.** Còi phát một tiếng cho người thứ nhất và hai tiếng cho người thứ hai. Tín hiệu lặp lại khoảng hai giây một lần trong thời gian chờ.
2. **Xác nhận bằng nút nhấn tương ứng.** Trong vòng 5 phút, ESP32 kiểm tra nút được nhấn, trạng thái khóa, số ngăn còn lại và tình trạng đĩa nhận.
3. **Cấp phát.** Khi đủ điều kiện, khay tiến một vị trí. Hệ thống chờ ổn định tín hiệu trong 600 ms rồi kiểm tra sự thay đổi tải trong tối đa 8 giây.
4. **Ghi nhận lượt lấy.** Sau khi thuốc hoặc vật mẫu được cấp phát, hệ thống chờ tối đa 5 phút. Khi khối lượng trở về ngưỡng không tải và tín hiệu ổn định, bộ điều khiển ghi nhận vật mẫu đã rời đĩa.

### 4.2. Các chế độ vận hành

| Tiêu chí | Cấp phát theo lịch | Cấp phát thủ công |
|---|---|---|
| Khởi động | Đến giờ và có xác nhận của người dùng | Chọn khay trên trang Điều khiển |
| Điều kiện | Kiểm tra khóa, số ngăn còn lại và đĩa nhận | Theo thiết kế ban đầu, lệnh thử có thể bỏ qua các kiểm tra này |
| Chuyển động | Tiến một ngăn | Tiến một ngăn |
| Phản hồi | Theo dõi cấp phát và lấy vật mẫu | Báo hoàn tất lệnh quay, chưa xác nhận vật đã rời đĩa |

Chế độ thủ công dành cho việc kiểm tra cơ cấu bằng vật mẫu. Lệnh điều khiển khi đĩa còn vật có thể dẫn đến cấp phát trùng. Cần bổ sung khóa liên động trước khi mở rộng phạm vi sử dụng.

### 4.3. Máy trạng thái hữu hạn (FSM)

ESP32 quản lý một lượt cấp phát tại một thời điểm. Biến `active` chỉ khay đang xử lý. Nếu hai lịch trùng nhau, lượt còn lại được lưu trong `due` cho đến khi hệ thống trở về `IDLE`. Trước lượt tiếp theo, bộ điều khiển phải kiểm tra lại đĩa nhận.

```mermaid
stateDiagram-v2
    direction TB
    state "IDLE • Rảnh" as IDLE
    state "WAIT • Chờ xác nhận" as WAIT
    state "MOVE • Quay theo lịch" as MOVE
    state "SETTLE • Chờ ổn định tín hiệu" as SETTLE
    state "CHECK • Kiểm tra cân" as CHECK
    state "PICK • Chờ lấy vật mẫu" as PICK
    state "INDEX_ONE • Cấp phát thủ công" as INDEX_ONE
    state "JOG • Vi chỉnh" as JOG

    [*] --> IDLE
    IDLE --> WAIT : Đến giờ nhắc
    WAIT --> WAIT : Sai nút hoặc chưa đủ điều kiện
    WAIT --> IDLE : Hết 5 phút chưa bấm
    WAIT --> MOVE : Xác nhận hợp lệ
    MOVE --> SETTLE : Hoàn tất một ô
    SETTLE --> CHECK : Sau 600 ms
    CHECK --> PICK : Cân ổn định và đạt ngưỡng
    CHECK --> IDLE : Hết 8 giây chưa phát hiện vật
    PICK --> IDLE : Đĩa trống hoặc hết 5 phút
    IDLE --> INDEX_ONE : Cấp phát thủ công
    INDEX_ONE --> IDLE : Cập nhật ô kế tiếp
    IDLE --> JOG : Vi chỉnh
    JOG --> IDLE : Khôi phục trạng thái khóa
```

Sơ đồ thể hiện các chuyển trạng thái chính. Theo thiết kế, lệnh thủ công có thể thay thế một lượt đang chờ. Nếu khay đã quay nhưng việc lấy chưa được xác nhận, hệ thống ghi `UNCONFIRMED` để tránh trừ số ngăn hai lần. Trong các trạng thái `MOVE`, `INDEX_ONE` và `JOG`, bộ điều khiển từ chối lệnh quay chồng.

### 4.4. Xử lý tín hiệu cảm biến

**Phương pháp xử lý tín hiệu cảm biến khối lượng** dựa trên độ lệch của số đọc HX711 so với mốc đĩa trống. Thuật toán lấy trung bình 10 mẫu và kiểm tra độ dao động trước khi phân loại trạng thái.

| Đại lượng | Cách xác định theo thiết kế |
|---|---|
| Mốc không tải | Trung bình 10 mẫu khi đĩa trống |
| Độ lệch | Trung bình hiện tại trừ mốc không tải |
| Biên không tải | Giá trị lớn hơn giữa 100 đơn vị ADC và hai lần chênh lệch giữa mẫu lớn nhất và nhỏ nhất lúc lấy mốc |
| Ngưỡng nhận biết cấp phát | 2,5 lần biên không tải |
| Điều kiện ghi nhận đã lấy | Tín hiệu ổn định và giá trị tuyệt đối của độ lệch trở về trong biên không tải |

Các ngưỡng trên dùng đơn vị ADC. Muốn báo cáo khối lượng theo gam, cần hiệu chuẩn bằng vật chuẩn và ghi lại sai số của từng phép đo.

### 4.5. Xử lý sự cố

**Phân loại và truyền sự kiện qua MQTT** giúp phân biệt lỗi cơ cấu, quá hạn và trạng thái khay. Theo thiết kế, chủ đề `pillbox/pb01/event` mang các mã sau.

| Mã | Điều kiện và phản hồi dự kiến |
|---|---|
| `MISSED / no_press` | Hết thời gian xác nhận, giữ nguyên vị trí khay |
| `DISPENSE_FAIL` | Hết thời gian kiểm tra mà tải chưa đạt ngưỡng, dừng và không tự cấp phát lại |
| `MISSED / not_picked` | Đĩa vẫn còn tải khi hết thời gian chờ lấy |
| `UNCONFIRMED` | Lượt đã quay nhưng bị gián đoạn trước khi xác nhận |
| `DENIED` | Lệnh trùng, quá hạn hoặc động cơ đang bận |
| `TAKEN` | Khối lượng trở về ngưỡng không tải trong thời gian chờ lấy |
| `OK / indexed_one` | Hoàn tất chuỗi bước thủ công và lưu bộ đếm |

Nếu mất điện giữa lúc quay hoặc khay bị kẹt, cần đối chiếu dấu vị trí với số ngăn còn lại trước khi tiếp tục.

## 5. Dashboard Node-RED

### 5.1. Flow Node-RED

Trong [flow của dự án](demo/flows.json), các nút chức năng xử lý lịch, bộ đếm khay và lịch sử tại Node-RED. Sơ đồ dưới đây tóm tắt đường đi của dữ liệu trong tệp này.

```mermaid
flowchart TB
    Init["Khởi tạo dữ liệu"] --> S["Cập nhật lịch"]
    Init --> T["Cập nhật khay"]
    Save["Lưu thay đổi"] --> S
    Cmd["Nút điều khiển"] --> T
    S --> Cards["Hồ sơ và giờ nhắc"]
    T --> Tray["Bộ đếm và thông báo"]
    S --> View["Tổng hợp lịch sử"]
    E["Sự kiện kiểm thử"] --> Class["Phân loại lượt lấy"]
    Class --> View
    View --> History["Lịch sử theo người dùng"]
```

Flow này khởi tạo dữ liệu tại chỗ và chưa có nút MQTT In/Out. Các trạng thái kết nối và giá trị cân trên giao diện chưa có bản tin ESP32 đối chứng. Mục 2 mô tả kiến trúc khi tích hợp thiết bị.

### 5.2. Giao diện giám sát

FlowFuse Dashboard 2.0 gồm sáu trang. Các liên kết dưới đây dẫn tới ảnh minh họa giao diện với dữ liệu khởi tạo.

| Trang | Chức năng |
|---|---|
| [Trang chủ](images/home.png) | Tổng hợp hồ sơ, lịch nhắc và trạng thái kết nối |
| [Khay thuốc](images/trays-demo.png) | Theo dõi bộ đếm và vị trí kế tiếp của từng khay |
| [Cân](images/scale-demo.png) | Hiển thị ngưỡng khối lượng và trạng thái kết nối |
| [Lịch và người dùng](images/schedule.png) | Cài tên, loại thuốc, giờ nhắc và trạng thái bật lịch |
| [Điều khiển](images/controls.png) | Chọn khay, xác nhận nạp, vi chỉnh và tắt còi |
| [Lịch sử lấy thuốc](images/history-demo.png) | Tổng hợp các lượt theo người dùng và thời điểm |

### 5.3. Chức năng điều khiển

![Các nhóm lệnh điều khiển hai khay](images/controls.png)

Hai nút **Nhả thuốc 1** và **Nhả thuốc 2** gọi chức năng cấp phát thủ công của khay tương ứng. Lệnh xác nhận nạp đặt bộ đếm về 7 và ngăn kế tiếp về 1. Các nút vi chỉnh gửi giá trị ±20 nửa bước cho hàm xử lý. Trong flow hiện tại, phản hồi quan sát được là thay đổi trên giao diện.

## 6. Triển khai và kiểm thử

### 6.1. Môi trường phát triển

Các công cụ dùng cho thiết kế PB01 và phạm vi kiểm tra của từng phần được liệt kê dưới đây.

| Thành phần | Vai trò |
|---|---|
| KiCad | Thiết kế sơ đồ, PCB và xuất báo cáo ERC, DRC |
| Arduino IDE, ESP32 Arduino Core | Môi trường dự kiến để biên dịch chương trình cho ESP32 |
| AccelStepper, RTClib, HX711 | Điều khiển động cơ, đọc đồng hồ và cảm biến |
| ESP-MQTT và Aedes | Giao tiếp MQTT/TLS theo kiến trúc đề xuất |
| Node-RED và FlowFuse Dashboard 2.0 | Xây dựng luồng xử lý và sáu trang giao diện |
| Node.js 24.24.0 | Chạy các ca kiểm thử độc lập cho bốn hàm JavaScript trong flow |

Kho mã có [tệp khởi động PowerShell](Start-PB01-Demo.ps1). Khi dịch vụ chạy trên máy chủ, mở [Dashboard nội bộ](http://127.0.0.1:1881/dashboard/page1).

### 6.2. Quá trình lắp ráp

1. Đối chiếu sơ đồ với PCB, kiểm tra mạch nguồn và các đầu nối của hai khay.
2. Lắp ESP32, đồng hồ, bộ đọc cân và hai bộ điều khiển động cơ theo bảng chân ở mục 3.4.
3. Ghép thân tủ với hai khay, căn ngăn nghỉ và đặt đĩa cân dưới cửa cấp phát chung.
4. Kiểm tra từng khay với vật mẫu trước khi thử hai lịch trùng nhau. Đối chiếu số ngăn còn lại trên giao diện với vị trí cơ khí.

### 6.3. Kết quả thực nghiệm

**Kiểm thử phần mềm**

Có **7 trong 8 ca đạt yêu cầu** khi chạy trực tiếp bốn hàm JavaScript của flow bằng Node.js với đầu vào kiểm thử. Chương trình kiểm thử lưu trạng thái trong bộ nhớ cục bộ, không kết nối với động cơ, cảm biến hay broker MQTT.

| Ca | Điều kiện kiểm tra | Kết quả quan sát | Đánh giá |
|---:|---|---|---|
| 1 | Khởi tạo hai lịch riêng | Mỗi người nhận đúng giờ trong dữ liệu đầu vào | Đạt |
| 2 | Đặt lại khay 1 | Còn 7 ngăn, bắt đầu tại ngăn 1, bộ đếm khay 2 giữ nguyên | Đạt |
| 3 | Gửi lệnh cấp phát đầu tiên | Khay 1 còn 6 ngăn, vị trí kế tiếp là 2 | Đạt |
| 4 | Gửi đủ 7 lệnh | Bộ đếm khay 1 về 0 | Đạt |
| 5 | Gửi thêm một lệnh khi khay đã hết | Bộ đếm vẫn bằng 0 nhưng vị trí kế tiếp tăng từ 1 lên 2 | **Chưa đạt** |
| 6 | Sự kiện lấy sau giờ hẹn 60 phút | Hàm phân loại trả về `ok` | Đạt |
| 7 | Sự kiện lấy sau giờ hẹn 61 phút | Hàm phân loại trả về `late` | Đạt |
| 8 | Nhận sự kiện `MISSED` | Hàm phân loại trả về `missed` | Đạt |

Ca 5 cho thấy hàm xử lý khay giới hạn số ngăn ở 0 nhưng vẫn tăng chỉ số vị trí. Cần kiểm tra số ngăn còn lại trước khi cập nhật cả hai giá trị. Các ca 6 và 7 kiểm tra quy tắc phân loại lịch sử của Dashboard. Mốc 60 phút này khác với thời hạn 5 phút của quy trình tại tủ. Cần thống nhất hai quy tắc trước khi tích hợp.

Để chạy lại, dùng `node tests/check-flow.cjs` tại thư mục gốc của dự án. Tệp `tests/results.txt` lưu kết quả đối chiếu. Chương trình trả mã thoát 1 khi có ca chưa đạt.

**Kiểm tra thiết kế mạch**

| Báo cáo KiCad ngày 24/12/2026 | Kết quả ghi trong tệp |
|---|---|
| [ERC – sơ đồ nguyên lý](hardware/ERC.txt) | 2 lỗi nguồn tại VIN và GND của U1. Hai cảnh báo liên quan đến tên mạng Earth/GND và dấu không kết nối đặt rời. |
| [DRC – bảng mạch](hardware/DRC.txt) | Mục vi phạm quy tắc ghi 0. Mục kết nối liệt kê 3 chân chưa nối gồm J2 chân 1, SW1 chân 2 và SW2 chân 2. |

Các tệp trên phản ánh phiên bản thiết kế tại thời điểm xuất báo cáo. Cần kiểm tra lại các đường nối trên bo đã lắp và xuất báo cáo mới sau khi hiệu chỉnh.

**Đo trên thiết bị**

Chưa có nhật ký đo góc quay, sai số cân, độ trễ MQTT hoặc tỷ lệ cấp phát thành công của mô hình. Góc 45° là giá trị tính theo hình học. Kết quả 7/8 ở trên chỉ phản ánh các ca kiểm thử phần mềm.

### 6.4. Chi phí thực hiện

Chi phí gồm linh kiện điện tử, gia công PCB, in 3D và vật tư lắp ráp. Bảng dưới đây xác định các hạng mục cần tổng hợp. Chưa có đủ đơn giá để xác định tổng chi phí.

| Hạng mục | Số lượng theo thiết kế |
|---|---|
| ESP32 DevKit V1 | 1 bo |
| Động cơ 28BYJ-48 và bộ điều khiển ULN2003 | 2 bộ |
| DS3231 | 1 mô-đun |
| Load cell, HX711 và đĩa nhận | 1 bộ |
| Nút nhấn và còi | 2 nút, 1 còi |
| PCB, nguồn, dây dẫn và đầu nối | 1 bộ |
| Chi tiết in 3D | 2 thân tủ và 2 bánh chia |

## 7. Sản phẩm thực tế

### 7.1. Mạch điều khiển thực tế

<p align="center">
  <a href="images/real-circuit.png"><img src="images/mach-ngang.svg" width="660" alt="Bo điều khiển PB01 với ESP32 nằm ngang"></a>
</p>

Ảnh cho thấy vị trí ESP32, jack nguồn và hai nút xác nhận. Chọn ảnh để xem toàn bộ mạch và dây nối.

### 7.2. Mô hình hoàn thiện

<p align="center">
  <a href="images/real-printed-model.png"><img src="images/real-printed-model.png" alt="Mô hình tủ thuốc PB01 hai tầng sau khi in 3D" width="450"></a>
</p>

Mô hình in 3D gồm hai tầng xếp theo chiều dọc. Mỗi tầng có một khay riêng, cùng dẫn vật mẫu xuống đĩa nhận.

### 7.3. Video demo

Chưa có video vận hành kèm theo. Kịch bản ghi hình gồm cài lịch, xác nhận bằng nút nhấn tương ứng, quan sát khay quay và đối chiếu sự kiện trên Dashboard khi lấy vật mẫu.

## 8. Kết luận và hướng phát triển

Đề tài đã xây dựng mô hình PB01 hai tầng và giao diện quản lý lịch cho hai người. Việc dùng chung một đĩa cân giúp giảm số cảm biến nhưng đòi hỏi xử lý tuần tự từng lượt. Kiểm thử phần mềm phát hiện trường hợp vị trí khay tiếp tục thay đổi khi bộ đếm đã về 0.

Ưu tiên tiếp theo là sửa logic khay trống, kiểm tra ba điểm kết nối trên PCB và đối chiếu dữ liệu Dashboard với bản tin từ ESP32. Sau đó, cần đo sai số góc quay, hiệu chuẩn cân và kiểm tra tình huống hai lịch trùng nhau. Có thể bổ sung cảm biến vị trí gốc, nguồn dự phòng và thông báo cho người thân khi bỏ lỡ lượt.

## 9. Tài liệu tham khảo

**Phần cứng**

- [Espressif · ESP32 Series Datasheet](https://www.espressif.com/sites/default/files/documentation/esp32_datasheet_en.pdf)
- [Analog Devices · DS3231](https://www.analog.com/media/en/technical-documentation/data-sheets/DS3231.pdf)
- [Texas Instruments · ULN2003A](https://www.ti.com/lit/ds/symlink/uln2003a.pdf)
- [Avia Semiconductor · HX711](https://cdn.sparkfun.com/datasheets/Sensors/ForceFlex/hx711_english.pdf)

**Phần mềm và giao thức**

[AccelStepper](https://www.airspayce.com/mikem/arduino/AccelStepper/) · [Node-RED](https://nodered.org/docs/) · [FlowFuse Dashboard](https://dashboard.flowfuse.com/) · [KiCad](https://docs.kicad.org/) · [MQTT](https://mqtt.org/)
