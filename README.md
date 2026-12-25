<h1 align="center">Tủ thuốc thông minh hai tầng PB01</h1>

<p align="center">Nhắc giờ, chia thuốc và theo dõi việc lấy thuốc cho hai người dùng</p>

<p align="center">
  <a href="https://23001579-cpu.github.io/iot_dev_app12/">Xem mô hình 3D</a> ·
  <a href="hardware/PB01.pdf">Sơ đồ nguyên lý</a> ·
  <a href="#5-dashboard-node-red">Dashboard</a> ·
  <a href="#6-triển-khai-và-kiểm-thử">Kiểm thử</a>
</p>

<p align="center">
  <img src="images/real-printed-model.png" alt="Mô hình tủ thuốc PB01 hai tầng sau khi in 3D" width="285">
</p>

<p align="center"><strong>IoT Apps Dev</strong> · Vũ Việt Anh (23001579) · GVHD Nguyễn Anh Tuấn</p>

## 1. Giới thiệu

Khi hai người trong gia đình có giờ uống thuốc khác nhau, người chăm sóc cần biết đến lượt ai và thuốc đã được lấy hay chưa. Vì vậy, em thiết kế PB01 với **hai khay độc lập và một đĩa cân chung**. Mỗi người có lịch nhắc, tín hiệu còi và nút xác nhận riêng.

**Một lượt theo lịch**

1. Đến giờ, tủ phát một tiếng còi cho người thứ nhất hoặc hai tiếng cho người thứ hai.
2. Khi người dùng bấm đúng nút, ESP32 kiểm tra khay và đĩa nhận rồi cho khay tương ứng quay 45°.
3. Cân phát hiện vật rơi xuống đĩa. Khi đĩa trống trở lại, hệ thống ghi nhận lượt lấy và cập nhật Dashboard.

> PB01 là mô hình học tập dùng vật mẫu. Cân ghi nhận vật đã rời đĩa. Dữ liệu này chưa đủ để xác định người dùng đã uống thuốc.

## 2. Kiến trúc hệ thống

ESP32 điều khiển phần cứng tại tủ. Node-RED nhận dữ liệu và gửi lệnh qua máy chủ MQTT Aedes trong mạng nội bộ. Khi mất mạng, tủ vẫn có thể nhắc theo lịch trong bộ nhớ NVS nếu đồng hồ DS3231 còn đúng giờ.

```mermaid
flowchart TB
    UI["Dashboard Node-RED"] <-->|MQTT/TLS qua Aedes| ESP["ESP32"]
    RTC["Đồng hồ DS3231"] <--> ESP
    BTN["Nút SW1 và SW2"] --> ESP
    ESP --> BZ["Còi nhắc"]
    ESP --> M1["Động cơ khay 1"]
    ESP --> M2["Động cơ khay 2"]
    M1 -.-> P["Đĩa nhận chung"]
    M2 -.-> P
    P --> S["Load cell và HX711"]
    S --> ESP
```

Hai đường nét đứt biểu diễn đường đi của vật mẫu. Nếu hai lịch trùng nhau, ESP32 xử lý từng khay theo thứ tự để xác định vật trên đĩa thuộc lượt nào.

<details>
<summary><strong>Kiến trúc mạng và đồng bộ thời gian</strong></summary>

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

ESP32 dùng bản tin cuối (LWT) để báo mất kết nối. Hồ sơ và lịch được giữ trên broker để thiết bị nhận lại khi kết nối. Firmware lưu cấu hình trong NVS và dùng DS3231 cùng NTP để duy trì thời gian. Lịch hiển thị theo UTC+7.

</details>

<details>
<summary><strong>Giao tiếp MQTT và các lệnh điều khiển</strong></summary>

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

| Luồng | Đường đi | Cách kiểm tra |
|---|---|---|
| Cài đặt | Dashboard → Node-RED → Aedes → ESP32 → NVS | Đối chiếu lịch gửi qua `schedule/set` với lịch trả về qua `schedule/active` |
| Điều khiển | Nút Nhả thuốc → `cmd/dispense` → ESP32 → động cơ của khay đã chọn | Kiểm tra sự kiện `OK` với lý do `indexed_one`, sau đó đối chiếu dấu trên khay |
| Giám sát | ESP32 → Aedes → Node-RED → Dashboard | Xem `status`, `state`, `tray/1`, `tray/2`, `sensor/weight` và `event` |

</details>

## 3. Phần cứng và cơ khí

### Khay chia thuốc

Mỗi tầng dùng một động cơ bước 28BYJ-48 và một bộ điều khiển ULN2003. Khay có **7 ngăn chứa và 1 ngăn nghỉ**. Tám vị trí chia đều một vòng nên mỗi lần quay tương ứng 360° / 8 = 45°.

[Xoay và phóng to mô hình 3D](https://23001579-cpu.github.io/iot_dev_app12/)

<details>
<summary><strong>Tệp STL của hai tầng và cách tính số bước</strong></summary>

| Tầng | Bánh chia thuốc | Thân tủ |
|:---:|:---:|:---:|
| 1 | [Bánh chia tầng 1](https://github.com/23001579-cpu/iot_dev_app12/blob/main/fingure%203d/bánh%20chia%20thuốc%20tầng%201.stl) | [Thân tủ tầng 1](https://github.com/23001579-cpu/iot_dev_app12/blob/main/fingure%203d/thân%20tủ%20thuốc%20tầng%201.stl) |
| 2 | [Bánh chia tầng 2](https://github.com/23001579-cpu/iot_dev_app12/blob/main/fingure%203d/bánh%20chia%20thuốc%20tầng%202.stl) | [Thân tủ tầng 2](https://github.com/23001579-cpu/iot_dev_app12/blob/main/fingure%203d/thân%20tủ%20thuốc%20tầng%202.stl) |

**Chia góc.** Firmware đặt 4.076 nửa bước cho một vòng. Một ô tương ứng 509,5 nửa bước. Hai lệnh liên tiếp lần lượt đi 510 và 509 nửa bước. Sau tám lệnh, tổng bằng 4.076. Không có cảm biến đo góc nên cần kiểm tra sai số trên khay thực tế.

</details>

### Mạch điều khiển

Bo mạch dùng ESP32 DevKit V1 với mô-đun ESP32-WROOM-32. Nguồn 5 V cấp vào J3. Bộ ổn áp AMS1117 tạo nguồn 3,3 V cho đồng hồ, HX711 và còi.

| Mô hình PCB trong KiCad | Mạch lắp thực tế |
|:---:|:---:|
| <a href="images/board.png"><img src="images/board.png" width="400" alt="Mô hình PCB trong KiCad"></a> | <a href="images/real-circuit.png"><img src="images/real-circuit.png" width="400" alt="Mạch lắp thực tế"></a> |

<details>
<summary><strong>Sơ đồ nguyên lý và bản vẽ PCB</strong></summary>

[PDF](hardware/PB01.pdf) · [Sơ đồ KiCad](hardware/PB01.kicad_sch) · [PCB KiCad](hardware/PB01.kicad_pcb)

[![Schematic PB01 xuất trực tiếp từ KiCad](images/PB01.svg)](hardware/PB01.pdf)

[![Lớp đồng, ký hiệu và đường biên PCB PB01](images/pcb.svg)](hardware/PB01.kicad_pcb)

</details>

<details>
<summary><strong>Danh sách và hình ảnh linh kiện</strong></summary>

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

| **1. ESP32 DevKit V1** | **2. Động cơ bước 28BYJ-48** | **3. Module ULN2003** |
|:---:|:---:|:---:|
| <img width="240" alt="ESP32 DevKit V1" src="images/linh-kien/esp32.png"> | <img width="240" alt="Động cơ bước 28BYJ-48" src="images/linh-kien/28byj-48.png"> | <img width="240" alt="Module ULN2003" src="images/linh-kien/uln2003.png"> |

| **4. Đồng hồ DS3231** | **5–6. Module HX711 và load cell** | **7. Module còi** |
|:---:|:---:|:---:|
| <img width="240" alt="Đồng hồ DS3231" src="images/linh-kien/ds3231.png"> | <img width="240" alt="Load cell kèm module HX711" src="images/linh-kien/hx711-load-cell.png"> | <img width="240" alt="Module còi" src="images/linh-kien/buzzer.png"> |

| **8. Nút nhấn SW1 và SW2** | **9. Ổn áp AMS1117-3.3** | **10. Jack nguồn DC** |
|:---:|:---:|:---:|
| <img width="240" alt="Nút nhấn SW1 và SW2" src="images/linh-kien/nut-nhan.png"> | <img width="240" alt="Ổn áp AMS1117-3.3" src="images/AMS1117.jpg"> | <img width="240" alt="Jack nguồn DC" src="images/linh-kien/jack-dc.png"> |

</details>

<details>
<summary><strong>Bảng chân ESP32, đầu nối và nguồn</strong></summary>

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

| Cụm | Thứ tự trên PCB | Đích kết nối |
|---|---|---|
| Động cơ tầng 1 | D19, D18, D5, TX2 | IN1 đến IN4 của ULN2003-1 → 28BYJ-48 số 1 |
| Động cơ tầng 2 | D13, D12, D14, D27 | IN1 đến IN4 của ULN2003-2 → 28BYJ-48 số 2 |
| J11 → HX711 | E+, E−, A−, A+ | Chân 6, 5, 4, 3 trên đầu nối HX711 sáu chân. Hai chân 1 và 2 để trống |
| HX711-1 → U1 | GND, DT, SCK, 3V3 | Dữ liệu và xung đồng hồ trên GPIO25 và GPIO26 |
| J2 → U1 | GND, 3V3, SDA, SCL | RTC kết nối bus I²C |
| SW1 và SW2 | PEOPLE1 và PEOPLE2 | GPIO32 và GPIO33 dùng điện trở kéo lên nội, nhấn ở mức thấp |

Sơ đồ sử dụng nguồn DC 5 V tại J3. Đường 5 V nối tới VIN của U1, đầu vào U2 và hai điểm cấp nguồn J6, J8. AMS1117-3.3 tạo đường 3,3 V cho DS3231, HX711 và module còi. J7 và J9 nối mass chung. Tụ C1 và C3 nằm trên đường 5 V, C2 nằm trên đường 3,3 V.

</details>

## 4. Nguyên lý hoạt động

Người dùng có **5 phút** để bấm nút sau khi còi bắt đầu nhắc. Tín hiệu lặp lại khoảng hai giây một lần. Sau khi động cơ dừng, hệ thống chờ 600 ms để giảm ảnh hưởng của rung động rồi mới kiểm tra cân.

| Tình huống theo lịch | Phản hồi của tủ |
|---|---|
| Hết 5 phút chưa bấm đúng nút | Ghi nhận bỏ lỡ lượt nhắc |
| Sau 8 giây kiểm tra vẫn chưa phát hiện vật | Báo lỗi nhả và dừng, không tự nhả lại |
| Đĩa trống trở lại sau khi nhận vật | Ghi nhận đã lấy |
| Sau 5 phút chờ lấy, đĩa vẫn còn vật | Báo chưa lấy và chờ kiểm tra |

**Nhả thủ công** dùng để thử chuyển động của khay. Lệnh này có thể bỏ qua kiểm tra cân, khóa theo lịch và số ngăn còn lại. Chỉ thử khi đĩa trống và có người quan sát trực tiếp.

<details>
<summary><strong>Nạp vật mẫu và căn vị trí nghỉ</strong></summary>

1. Khi khay trống, căn ngăn nghỉ tại cửa ra và đánh dấu vị trí. Dùng nút vi chỉnh ±20 nửa bước nếu cần.
2. Nạp vật mẫu vào các ngăn từ 1 đến 7. Giữ trống ngăn nghỉ.
3. Trong bản trình diễn, chọn **Xác nhận nạp đủ 7 ô** của đúng khay. Bộ đếm hiển thị 7 ngăn còn lại và ngăn kế tiếp là 1.
4. Sau khi khay hết vật mẫu, kiểm tra và căn lại vị trí nghỉ trước khi nạp. Nếu mất điện giữa lúc quay hoặc khay bị kẹt, đối chiếu vị trí và số vật thực tế trước khi tiếp tục.

</details>

<details>
<summary><strong>So sánh hai chế độ và sơ đồ máy trạng thái</strong></summary>

| Tiêu chí | Theo lịch | Nhả thủ công trên Dashboard |
|---|---|---|
| Bắt đầu | Đến giờ đã bật nhắc, còi báo và chờ đúng nút vật lý | Bấm **Nhả thuốc 1** hoặc **Nhả thuốc 2** |
| Điều kiện | Kiểm tra khóa, số ô còn lại, mốc cân và đĩa trống | Ưu tiên lệnh tay, bỏ qua cân, khóa theo lịch và bộ đếm |
| Chuyển động | Tiến một ô rồi dừng | Tiến một ô rồi dừng, không tự quay về |
| Kết quả | Theo dõi vật rơi và việc lấy vật khỏi đĩa | Báo hoàn tất chuỗi bước. Không ghi nhận sự kiện đã lấy |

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

</details>

<details>
<summary><strong>Cách đọc tín hiệu cân và xác định ngưỡng</strong></summary>

HX711 gửi dữ liệu thô tới ESP32. Firmware lấy trung bình 10 mẫu, theo dõi độ dao động và chỉ xét tín hiệu khi ổn định. Sau khi động cơ dừng, lượt theo lịch chờ 600 ms để giảm ảnh hưởng rung cơ khí rồi mới lấy mẫu lại.

| Đại lượng | Chế độ đo tương đối của PB1-45P |
|---|---|
| Mốc trống | Giá trị trung bình tại thời điểm lấy mốc trên đĩa trống |
| Độ lệch | Giá trị trung bình hiện tại trừ mốc trống |
| Vùng trống | Lớn hơn trong hai giá trị 100 đơn vị ADC và hai lần khoảng dao động của 10 mẫu khi lấy mốc |
| Ngưỡng phát hiện vật rơi | 2,5 lần độ rộng một phía của vùng trống |
| Đã lấy vật | Độ lệch tuyệt đối trở lại trong vùng trống khi cân ổn định |

Ví dụ, nếu mốc là 144.000 và vùng trống là ±130 đơn vị ADC thì ngưỡng rơi là 325. Khi số đọc ổn định ở 144.400, độ lệch 400 vượt ngưỡng. Khi số đọc trở lại 144.050, độ lệch còn 50 và máy ghi nhận đĩa trống.

</details>

<details>
<summary><strong>Mã sự kiện gửi lên Dashboard</strong></summary>

| Sự kiện | Khi nào phát sinh |
|---|---|
| `OK / indexed_one` | Hoàn tất chuỗi bước thủ công và lưu bộ đếm thành công |
| `TAKEN` | Cân trở về vùng đĩa trống trong lúc chờ lấy vật |
| `MISSED / no_press` | Hết 5 phút chờ nút vật lý |
| `MISSED / not_picked` | Hết 5 phút mà cân chưa trở về vùng trống |
| `DISPENSE_FAIL` | Hết 8 giây kiểm tra mà tín hiệu chưa đạt ngưỡng. Máy chuyển sang ô kế tiếp và không tự thử lại |
| `DENIED` | Lệnh bị từ chối, chẳng hạn do trùng thời điểm, quá hạn hoặc động cơ đang bận |

Các mã sự kiện là kết quả gửi qua MQTT. Ví dụ, khi cân trở về vùng trống, ESP32 phát `TAKEN` rồi chuyển thẳng từ `PICK` về `IDLE`.

</details>

## 5. Dashboard Node-RED

FlowFuse Dashboard 2.0 có sáu trang để theo dõi lịch sử, kiểm tra thiết bị và điều khiển tủ. Chọn ảnh để xem ở kích thước đầy đủ.

**Bản trình diễn sử dụng dữ liệu mô phỏng.** Chỉ báo MQTT Connected cho biết Node-RED đã kết nối với máy chủ MQTT. Khi thử thiết bị thật, cần kiểm tra thời điểm ESP32 gửi bản tin `status` gần nhất.

| Trang chủ | Lịch sử lấy thuốc |
|:---:|:---:|
| <a href="images/home.png"><img src="images/home.png" width="400" alt="Trang chủ"></a> | <a href="images/history-demo.png"><img src="images/history-demo.png" width="400" alt="Lịch sử lấy thuốc"></a> |

| Khay thuốc | Cân |
|:---:|:---:|
| <a href="images/trays-demo.png"><img src="images/trays-demo.png" width="400" alt="Khay thuốc"></a> | <a href="images/scale-demo.png"><img src="images/scale-demo.png" width="400" alt="Cân"></a> |

| Lịch và người dùng | Điều khiển |
|:---:|:---:|
| <a href="images/schedule.png"><img src="images/schedule.png" width="400" alt="Lịch và người dùng"></a> | <a href="images/controls.png"><img src="images/controls.png" width="400" alt="Điều khiển"></a> |

<details>
<summary><strong>Chức năng từng trang và cách đọc dữ liệu mẫu</strong></summary>

| Trang | Chức năng |
|---|---|
| Home | Đồng hồ, kết nối, tên người, loại thuốc và giờ uống |
| Khay thuốc | Số ngăn còn lại trên tổng số 7 ngăn chứa và vị trí kế tiếp |
| Cân | Ngưỡng khối lượng minh họa và trạng thái kết nối |
| Lịch & Người dùng | Chỉnh hồ sơ, giờ và công tắc nhắc cho từng người |
| Điều khiển | Tắt còi, nhả thủ công, xác nhận nạp đủ 7 ngăn và vi chỉnh ±20 nửa bước |
| Lịch sử lấy thuốc | Bảy lượt gần nhất của mỗi người và các sự kiện thử được đánh dấu |

Trong ảnh minh họa, khay 1 còn 4/7 ngăn và khay 2 còn 6/7 ngăn. Mức 15 g trên giao diện là ngưỡng minh họa. Thuật toán ở mục 4 dùng độ lệch ADC so với mốc đĩa trống.

</details>

## 6. Triển khai và kiểm thử

**Xem bản trình diễn.** Kho mã có [tệp khởi động PowerShell](Start-PB01-Demo.ps1) và [flow Node-RED](demo/flows.json). Sau khi dịch vụ chạy, mở [Dashboard trên máy chủ](http://127.0.0.1:1881/dashboard/page1).

**Thử trên mô hình.** Kiểm tra từng khay với vật mẫu, sau đó thử hai lịch trùng nhau, mất kết nối và mất điện giữa lúc quay. Bảng dưới đây mô tả các phép thử dự kiến.

| Hạng mục | Cách kiểm tra |
|---|---|
| Động cơ | Đo góc sau từng bước 45° và độ lệch so với mốc ban đầu sau 8 bước. |
| Cân | Ghi số đọc ADC khi đĩa trống, khi vật rơi và sau khi lấy vật. Đo thời gian tín hiệu ổn định. |
| Kết nối | Đo độ trễ phản hồi của thiết bị. Kiểm tra lịch sau khi khởi động lại hoặc mất mạng. |
| Toàn hệ thống | Thử bấm sai nút, bỏ lỡ lịch, hai lịch trùng nhau, hết 7 ngăn, kẹt khay và mất điện khi quay. |

<details>
<summary><strong>Môi trường phát triển và lắp ráp</strong></summary>

| Thành phần | Chức năng trong bản PB1-45P |
|---|---|
| Arduino IDE / Arduino CLI, ESP32 Arduino Core 3.3.8 | Biên dịch firmware C++ cho ESP32 Dev Module |
| AccelStepper | Phát chuỗi nửa bước, điều khiển tốc độ và gia tốc |
| RTClib, Adafruit BusIO | Đọc DS3231 qua I²C |
| HX711, ArduinoJson, WiFiManager | Lấy mẫu cân, xử lý JSON và cấu hình Wi-Fi |
| ESP-MQTT, Aedes | Trao đổi thông tin qua MQTT có TLS trên cổng 8883 |
| Node-RED và FlowFuse Dashboard 2.0 | Hiển thị sáu trang vận hành và gửi lệnh |
| KiCad 10 | Thiết kế schematic, PCB, kiểm tra ERC và DRC |

- Lắp các mô-đun, đấu dây theo bảng chân ESP32 ở mục 3 và kiểm tra đường nguồn trước khi cấp điện.
- Gắn hai động cơ, hai khay và đĩa cân vào thân tủ. Kiểm tra vị trí nghỉ từng khay khi chưa nạp vật mẫu.

- Khi thử trên phần cứng, kiểm tra đồng hồ, cấu hình MQTT/TLS và đối chiếu lịch đã lưu với lịch gửi từ Dashboard.

</details>

<details>
<summary><strong>Kế hoạch thực hiện và nhóm chi phí</strong></summary>

| Giai đoạn | Công việc | Cách đối chiếu |
|---|---|---|
| 1. Thiết kế | Phân chia các khối, lập bảng chân, vẽ schematic và PCB | So khớp chân phần cứng với firmware, rà soát ERC/DRC |
| 2. Điều khiển | Tách riêng hai khay, chia một vòng thành tám bước quay | Đánh dấu khay, kiểm tra vị trí sau từng lần quay |
| 3. Kết nối | Kết nối broker, thiết lập Dashboard và lịch | So sánh lịch gửi đi với lịch thiết bị phản hồi |
| 4. Kiểm thử | Thử mất mạng, nhiễu cân và kẹt khay bằng vật mẫu | Ghi lại lỗi và kiểm tra vị trí thực sau mỗi lần thử |

| Nhóm | Nội dung chi phí |
|---|---|
| Vi điều khiển và truyền thông | ESP32, nguồn và cấu hình mạng |
| Phần cứng điều khiển | Động cơ bước, ULN2003, DS3231, HX711, load cell, còi, nút nhấn |
| PCB và linh kiện | Gia công PCB, ổn áp, tụ điện, jack và dây nối |
| Cơ khí | Nhựa in 3D, bánh chia thuốc, thân khay và thân tủ |
| Phần mềm và triển khai | Máy chủ Node-RED, MQTT Broker và công cụ thiết kế/lập trình |

</details>

## 7. Kết luận và hướng phát triển

Mô hình PB01 kết hợp hai khay độc lập với một đĩa cân chung. Người chăm sóc có thể đối chiếu giờ nhắc với lịch sử lấy vật của từng người trên Dashboard. Độ chính xác của khay và độ ổn định của cân cần được đánh giá qua nhiều lần thử.

| Hạn chế | Hướng phát triển |
|---|---|
| Khay có thể lệch vị trí khi động cơ trượt bước | Thêm cảm biến vị trí gốc và kiểm tra lại vị trí sau khi mất điện |
| Rung động ảnh hưởng đến số đọc của cân | Giảm rung, hiệu chuẩn cân và kiểm tra sai số với nhiều vật mẫu |
| Lệnh tay có thể nhả thêm khi đĩa còn vật | Khóa lệnh khi đĩa chưa trống hoặc cảm biến gặp lỗi |
| Tủ dừng khi mất nguồn, giao diện giới hạn trong mạng nội bộ | Bổ sung nguồn dự phòng và gửi thông báo cho người thân khi bỏ lỡ lượt |

Về lâu dài, có thể mở rộng số khay và giờ nhắc, bổ sung nhắc bằng giọng nói và nghiên cứu dùng AI để nhận biết thay đổi trong thói quen lấy thuốc.

## 8. Tài liệu tham khảo

**Phần cứng**

- [Espressif · ESP32 Series Datasheet](https://www.espressif.com/sites/default/files/documentation/esp32_datasheet_en.pdf)
- [Analog Devices · DS3231](https://www.analog.com/media/en/technical-documentation/data-sheets/DS3231.pdf)
- [Texas Instruments · ULN2003A](https://www.ti.com/lit/ds/symlink/uln2003a.pdf)
- [Avia Semiconductor · HX711](https://cdn.sparkfun.com/datasheets/Sensors/ForceFlex/hx711_english.pdf)

**Phần mềm và giao thức**

[AccelStepper](https://www.airspayce.com/mikem/arduino/AccelStepper/) · [Node-RED](https://nodered.org/docs/) · [FlowFuse Dashboard](https://dashboard.flowfuse.com/) · [KiCad](https://docs.kicad.org/) · [MQTT](https://mqtt.org/)
