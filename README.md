<h1 align="center">Thiết kế và chế tạo tủ thuốc thông minh ứng dụng IoT</h1>

<p align="center">
  <strong>Học phần</strong> · Phát triển ứng dụng IoT (IoT Apps Dev)<br>
  <strong>Sinh viên thực hiện</strong> · Vũ Việt Anh &nbsp;·&nbsp; <strong>MSSV</strong> · 23001579<br>
  <strong>Giảng viên hướng dẫn</strong> · Nguyễn Anh Tuấn
</p>

[Video thử nghiệm tủ thuốc](video-demo.mp4) · [Video Dashboard](test-dashboard.mp4) · [Chương trình ESP32](firmware/PB01/Pillbox.h) · [Flow Node-RED](node-red/Dashboard.json) · [Sơ đồ nguyên lý](hardware/PB01.pdf) · [Mô hình 3D](mechanical)

Tủ có hai khay riêng và một đĩa nhận chung. Mỗi khay gồm bảy ngăn chứa và một vị trí nghỉ. Khi đến giờ, người dùng nhấn nút của mình để khay quay 45°. Cảm biến dưới đĩa giúp xác định vật mẫu đã rời đĩa.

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

ESP32 và máy chủ Node-RED trao đổi dữ liệu qua bộ môi giới MQTT Aedes trong mạng nội bộ. Dashboard chạy trên máy chủ tại `127.0.0.1:1881`. ESP32 kết nối qua Wi-Fi tới địa chỉ IPv4 nội bộ của máy này ở cổng `8883`. ESP32 lưu lịch trong bộ nhớ NVS, đọc giờ từ DS3231 và đồng bộ qua NTP khi có mạng. Lịch hiển thị theo múi giờ UTC+7.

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

### 2.3. Giao tiếp MQTT

ESP32 và Node-RED dùng hai tài khoản trên broker Aedes. Các chủ đề dưới đây có chung tiền tố `pillbox/pb01/`.

| Chủ đề | Bên gửi | Dữ liệu |
|---|---|---|
| `status`, `state` | ESP32 | Kết nối, RSSI, phiên bản firmware, trạng thái và người đang được nhắc |
| `tray/1`, `tray/2` | ESP32 | Số ngăn còn lại, vị trí kế tiếp, trạng thái khóa |
| `sensor/weight` | ESP32 | Số đọc ADC, mức ổn định, độ lệch hoặc khối lượng sau hiệu chuẩn |
| `event` | ESP32 | Kết quả thao tác, sự kiện lấy mẫu và lỗi |
| `config/persons`, `schedule/set` | Node-RED | Hồ sơ, ngưỡng phát hiện và lịch nhắc |
| `schedule/active` | ESP32 | Lịch thiết bị đã nhận |
| `cmd/dispense`, `cmd/jog` | Node-RED | Quay một vị trí hoặc vi chỉnh động cơ |
| `cmd/tray_reset`, `cmd/silence` | Node-RED | Xác nhận nạp khay hoặc tắt còi |

Broker giữ bản tin hồ sơ và lịch để gửi lại khi ESP32 kết nối. Các lệnh tức thời có dấu thời gian và không được giữ lại. ESP32 từ chối lệnh trùng, lệnh lệch quá 20 giây hoặc lệnh quay chồng khi động cơ đang chạy.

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

## 4. Nguyên lý hoạt động

### 4.1. Nhắc theo lịch

ESP32 so sánh giờ hiện tại với lịch từng người. Còi phát một tiếng cho khay 1 và hai tiếng cho khay 2. Tủ chờ tối đa 5 phút để người dùng nhấn đúng nút. Nếu hai lịch trùng nhau, lượt còn lại được lưu để xử lý sau.

```mermaid
stateDiagram-v2
    [*] --> IDLE
    IDLE --> WAIT : Đến giờ
    WAIT --> MOVE : Đúng nút và đủ điều kiện
    WAIT --> IDLE : Hết 5 phút
    MOVE --> SETTLE : Quay một vị trí
    SETTLE --> CHECK : Chờ 600 ms
    CHECK --> PICK : Phát hiện vật mẫu
    CHECK --> IDLE : Hết 8 giây
    PICK --> IDLE : Đĩa trống hoặc hết 5 phút
    IDLE --> INDEX_ONE : Nhả thủ công
    INDEX_ONE --> IDLE : Cập nhật bộ đếm
```

### 4.2. Hai chế độ điều khiển

| Đặc điểm | Theo lịch | Nhả thủ công |
|---|---|---|
| Khởi động | Nhấn SW1 hoặc SW2 khi có nhắc | Chọn Nhả thuốc 1 hoặc Nhả thuốc 2 |
| Điều kiện | Khay còn mẫu, không bị khóa, đĩa trống và có mốc cân | Có thể quay khi chưa kết nối cân, đĩa còn vật hoặc bộ đếm bằng 0 |
| Ghi nhận | Kiểm tra vật rơi và thời điểm vật rời đĩa | Xác nhận hoàn tất chuỗi bước bằng `OK / indexed_one` |

Trong [mã PB1-45P](firmware/PB01/Pillbox.h), lệnh thủ công có thể ngắt lượt đang chờ kiểm tra hoặc chờ lấy. Khi đó, thiết bị phát `UNCONFIRMED` cho lượt cũ. Mỗi lệnh mới có thể làm khay tiến thêm một vị trí. Chỉ thử với vật mẫu và quan sát trực tiếp cơ cấu.

### 4.3. Cảm biến và kết quả theo dõi

ESP32 lấy trung bình 10 mẫu từ HX711. Khi chưa hiệu chuẩn theo gam, bộ điều khiển tính độ lệch ADC so với mốc đĩa trống. Biên vùng trống bằng giá trị lớn hơn giữa 100 đơn vị ADC và hai lần khoảng dao động khi lấy mốc. Ngưỡng phát hiện vật rơi bằng 2,5 lần biên này.

- `TAKEN` ghi nhận đĩa đã trở về vùng trống sau khi phát hiện vật.
- `MISSED` cho biết đã hết thời gian bấm nút hoặc chờ lấy.
- `DISPENSE_FAIL` cho biết cân chưa phát hiện được mẫu trong 8 giây. Tủ không tự nhả lại.

## 5. Dashboard Node-RED

[Đọc flow](node-red/Dashboard.json) · [Tải JSON để nhập vào Node-RED](https://raw.githubusercontent.com/23001579-cpu/iot_dev_app12/main/node-red/Dashboard.json)

### 5.1. Trang chủ

[![Trang chủ hiển thị kết nối ESP32 và MQTT](images/dashboard-1.png)](images/dashboard-1.png)

Tại thời điểm chụp, ESP32 báo **ONLINE**, firmware **PB1-45P**, RSSI **−43 dBm** và trạng thái **Rảnh**. Node-RED báo **Connected** với broker. Tên, loại thuốc và giờ nhắc trên hai thẻ là dữ liệu minh họa. Trong video Dashboard, trang Home chạy tại `http://127.0.0.1:1881/dashboard/page1`, hiển thị cùng phiên bản firmware **PB1-45P** và trạng thái **ONLINE / Connected** (RSSI −41 dBm ở đầu video).

### 5.2. Khay thuốc

[![Khay 1 còn 5 ngăn, khay 2 còn 7 ngăn](images/dashboard-2.png)](images/dashboard-2.png)

Khay 1 hiển thị 5/7 ngăn, khay 2 hiển thị 7/7 ngăn. Vị trí nghỉ được tách riêng. Bộ đếm phản ánh số bước điều khiển đã hoàn tất.

### 5.3. Cân

[![Đồng hồ ngưỡng ADC và trạng thái số đọc](images/dashboard-3.png)](images/dashboard-3.png)

Ảnh hiển thị ngưỡng ADC ở 0% và chưa có số đọc. Chưa thể suy ra khối lượng trên đĩa từ ảnh này.

### 5.4. Lịch và người dùng

[![Hai biểu mẫu cấu hình lịch nhắc](images/dashboard-4.png)](images/dashboard-4.png)

Mỗi người có tên, loại thuốc, ngưỡng khối lượng, giờ nhắc và công tắc riêng. Video thử nghiệm cho thấy người vận hành chỉnh hồ sơ, đặt giờ nhắc thử cho hai người là **22:00** và **22:02**, sau đó lưu và nhận thông báo “Đã gửi cấu hình”; hai giờ mới xuất hiện trên Home. Giá trị 15 g trong biểu mẫu là tham số cài đặt, không phải khối lượng đo được. Sau khi lưu có thể đối chiếu lịch thiết bị trả về qua `schedule/active`.

### 5.5. Điều khiển

[![Các nút điều khiển hai khay](images/dashboard-5.png)](images/dashboard-5.png)

Người vận hành có thể tắt còi, nhả từng khay, xác nhận nạp đủ bảy ngăn và vi chỉnh ±20 nửa bước. Chỉ xác nhận nạp sau khi đã căn khay và đặt đủ mẫu. Trong video, Dashboard thông báo thiết bị đang bận khi nhận lệnh trong lúc xử lý, sau đó hiển thị “Đã chạy xong lệnh nhả thuốc 2” và “Đã chạy xong lệnh nhả thuốc 1”. Đây là phản hồi hoàn tất lệnh quay, không phải xác nhận vật đã rơi đúng đĩa hoặc đã được lấy.

### 5.6. Lịch sử lấy thuốc

[![Lịch sử theo từng người và vùng tạo sự kiện thử](images/dashboard-6.png)](images/dashboard-6.png)

Mỗi bảng hiển thị tối đa bảy lượt gần nhất. Ảnh minh họa là trạng thái trống ở lần chụp trước. Video Dashboard sử dụng bố cục lịch sử cập nhật với nhóm “Thêm lịch thủ công”, các lượt “Bấm nhả”, các bản ghi “Tự ghi” và nút “Xóa lịch sử”. Video minh họa thêm bản ghi thủ công ở khoảng 01:19 và xóa lịch sử ở khoảng 01:25. Những bản ghi tự nhập không dùng làm kết quả phát hiện của cân hoặc bằng chứng người dùng đã uống thuốc.

## 6. Triển khai hệ thống

### 6.1. Phần mềm

1. Mở [mã Arduino](firmware/PB01/PB01.ino) và cấu hình theo [hướng dẫn ESP32](firmware/README.md). Tài khoản và khóa riêng được lưu trên máy triển khai.
2. Chuẩn bị broker Aedes có TLS trên cổng 8883. Cài Node-RED và `@flowfuse/node-red-dashboard`. Có thể chạy `node-red -p 1881` để dùng cổng giao diện của dự án.
3. Trong Node-RED, chọn **Import**, chọn [Dashboard.json](node-red/Dashboard.json) và cấu hình **PB01 Local TLS** với tài khoản và CA của broker. Flow mặc định dùng broker cùng máy tại `127.0.0.1` và xác minh tên `pb01.local`.
4. Chọn **Deploy** rồi mở [trang Home](http://127.0.0.1:1881/dashboard/page1) trên máy chạy Node-RED. Kiểm tra riêng tín hiệu MQTT và trạng thái ESP32 trước khi thử lệnh.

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

### 7.3. Video thử nghiệm

Có thể xem cả hai video mà không cần cài Node-RED. Địa chỉ `127.0.0.1` trong video Dashboard chỉ dùng trên máy đang chạy Node-RED ở cổng `1881`.

| Nội dung | Thời lượng | Tệp MP4 |
| --- | --- | --- |
| Thử nghiệm trên mô hình tủ thuốc | 57 giây | [Xem video sản phẩm](video-demo.mp4) · [Tải MP4](https://raw.githubusercontent.com/23001579-cpu/iot_dev_app12/main/video-demo.mp4) |
| Thao tác trên Dashboard và kiểm tra trạng thái kết nối ESP32, MQTT | 6 phút 24 giây | [Xem video Dashboard](test-dashboard.mp4) · [Tải MP4](https://raw.githubusercontent.com/23001579-cpu/iot_dev_app12/main/test-dashboard.mp4) |

**Nội dung quan sát trong video sản phẩm (57 giây)**

| Mốc video (xấp xỉ) | Nội dung quan sát |
|---|---|
| 00:00–00:10 | Mô hình hai tầng, khay trên có các nắp chai nhựa làm vật mẫu và phía dưới có đĩa nhận chung. |
| 00:15–00:30 | Khay trên quay qua các vị trí và nhả mẫu. Có mẫu xuống đĩa và có mẫu rơi ra ngoài đĩa. |
| 00:35–00:55 | Quan sát khay dưới quay và cấp phát vật mẫu; một số mẫu không nằm lại trong đĩa nhận. |

**Nội dung quan sát trong video Dashboard (6 phút 24 giây)**

| Mốc video (xấp xỉ) | Nội dung quan sát |
|---|---|
| 00:00 | Home ở cổng 1881, ESP32 ONLINE, firmware PB1-45P, MQTT Connected, RSSI −41 dBm. |
| 00:13–00:57 | Chỉnh hồ sơ, giờ nhắc hai người thành 22:00 và 22:02; lưu cấu hình, Home hiển thị lịch mới. |
| 01:06–01:13 | Gửi lệnh nhả và nhận thông báo từ chối do thiết bị đang bận. |
| 01:19–01:25 | Thêm bản ghi thủ công, xem lịch sử và xóa lịch sử. |
| 03:46–03:58 | Đồng hồ Home đến 22:00; Dashboard hiển thị thao tác gửi lệnh tắt còi người 1 và nhả thuốc người 2. |
| 04:46–04:50 | Dashboard hiển thị thông báo đã chạy xong lệnh nhả thuốc 2. |
| 06:06–06:14 | Gửi lệnh nhả thuốc 1 và nhận thông báo đã chạy xong lệnh. |

Hai video ghi lại cơ cấu và giao diện ở các cảnh riêng, không phải phép đo đồng bộ theo từng lệnh. Video xác nhận khả năng quay, nhả vật mẫu và hiển thị phản hồi điều khiển; chưa xác minh độ chính xác góc quay, phản ứng còi thực tế, cảm biến khối lượng hay tỉ lệ mẫu rơi đúng vị trí.

## 8. Kết luận và hướng phát triển

Hai video cho thấy mô hình tủ thuốc hai tầng có thể quay khay và nhả vật mẫu; Dashboard kết nối ESP32 qua MQTT TLS nội bộ, cập nhật lịch hiển thị và nhận phản hồi hoàn tất lệnh nhả của cả hai khay. Dashboard cũng hiển thị phản hồi khi thiết bị đang bận và hỗ trợ thêm, xóa lịch sử thủ công. Chưa có dữ liệu đo để kết luận về độ chính xác cân, khả năng xác nhận vật đã được lấy hay tỉ lệ cấp phát thành công.

Hướng phát triển tiếp theo là cải thiện đường dẫn và đĩa nhận để hạn chế vật mẫu rơi ra ngoài, bổ sung cảm biến vị trí để phát hiện trượt bước, đối chiếu bộ đếm với vị trí thực tế và hiệu chuẩn cân bằng vật có khối lượng biết trước. Việc vật mẫu rời đĩa chưa đủ để xác nhận người dùng đã uống thuốc.

## 9. Tài liệu tham khảo

**Phần cứng**

- [Espressif · ESP32 Series Datasheet](https://www.espressif.com/sites/default/files/documentation/esp32_datasheet_en.pdf)
- [Analog Devices · DS3231](https://www.analog.com/media/en/technical-documentation/data-sheets/DS3231.pdf)
- [Texas Instruments · ULN2003A](https://www.ti.com/lit/ds/symlink/uln2003a.pdf)
- [Avia Semiconductor · HX711](https://cdn.sparkfun.com/datasheets/Sensors/ForceFlex/hx711_english.pdf)

**Phần mềm và giao thức**

[AccelStepper](https://www.airspayce.com/mikem/arduino/AccelStepper/) · [Node-RED](https://nodered.org/docs/) · [FlowFuse Dashboard](https://dashboard.flowfuse.com/) · [KiCad](https://docs.kicad.org/) · [MQTT](https://mqtt.org/)
