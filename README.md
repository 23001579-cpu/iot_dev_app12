# Tủ thuốc thông minh 2 tầng – nhắc giờ, chia thuốc và theo dõi lấy thuốc

> **IoT Apps Dev** · ESP32 · MQTT/TLS · Node-RED Dashboard 2.0 · Arduino · KiCad

| Thông tin | Nội dung |
|---|---|
| **Sinh viên thực hiện** | Vũ Việt Anh – 23001579 |
| **Giảng viên hướng dẫn** | Nguyễn Anh Tuấn |
| **Vi điều khiển** | ESP32 DevKit V1 sử dụng module ESP32-WROOM-32 |
| **Cơ cấu chia thuốc** | Hai khay độc lập, mỗi khay 8 ô, một động cơ bước 28BYJ-48 cho mỗi khay |
| **Truyền thông** | Wi-Fi → MQTT/TLS qua broker Aedes nội bộ → Node-RED Dashboard 2.0 |
| **Phiên bản mô hình** | PB01 · Firmware PB1-45P |

[Kiến trúc hệ thống](#3-kiến-trúc-hệ-thống) · [Máy trạng thái](#52-máy-trạng-thái) · [Bản vẽ](#11-sơ-đồ-và-thiết-kế-mạch) · [Ảnh linh kiện](#12-hình-ảnh-linh-kiện) · [Kết quả Dashboard](#13-kết-quả-giao-diện-dashboard)

## Chạy thử Dashboard v6 trên Windows

Bản demo dùng dữ liệu mẫu cho hai người dùng. Bạn có thể xem lịch nhắc, số ô còn lại ở từng khay, tín hiệu cân và lịch sử lấy thuốc mà không cần ESP32 hay broker MQTT.

![Dashboard PB01 với lịch nhắc của hai người](images/home.png)

### Cài đặt lần đầu

Cài [Node.js](https://nodejs.org/) kèm npm. Mở PowerShell tại thư mục chứa README này rồi chạy các lệnh sau. Các phiên bản bên dưới khớp với môi trường đã chạy thử.

```powershell
npm.cmd install -g node-red@5.0.10
npm.cmd install --prefix "$HOME\.node-red" @flowfuse/node-red-dashboard@1.39.0
```

### Khởi động

```powershell
.\Start-PB01-Demo.ps1
```

Khi PowerShell trả về mã `200`, mở [Dashboard trên máy của bạn](http://127.0.0.1:1882/dashboard/page1). Chọn trang khay để xem số ô còn lại, sau đó mở lịch sử để đối chiếu các lượt lấy mẫu.

**Nếu cổng 1882 đang được dùng**, script sẽ giữ nguyên dịch vụ cũ. Để chạy riêng bản v6, dùng lệnh dưới đây và mở [Dashboard ở cổng 1886](http://127.0.0.1:1886/dashboard/page1). Giữ cửa sổ PowerShell mở trong lúc xem và nhấn `Ctrl+C` để dừng phiên này.

```powershell
node-red.cmd -u demo -s demo/settings.js -p 1886
```

Nếu trang chưa mở được khi chạy bằng script, xem `demo/server.log` và `demo/err.log`. Script dùng thư mục npm toàn cục mặc định trên Windows. Nếu bạn đã đổi thư mục này, có thể dùng lệnh `node-red.cmd` ở trên.

Gói v6 gồm [flow Node-RED](demo/flows.json), [thiết kế KiCad](hardware/), [sơ đồ PDF](hardware/PB01.pdf) và [ảnh minh họa](images/). Các mục tiếp theo mô tả cả phần cứng thực tế. Mã nguồn firmware ESP32 không đi kèm gói demo này.

## 1. Giới thiệu

Tủ thuốc PB01 phục vụ hai người dùng chung một thiết bị. Mỗi người có một tầng, một khay chia tám ô, một nút nhấn và một giờ nhắc riêng. Hai khay dùng chung đĩa nhận gắn load cell. Người theo dõi có thể xem tên, loại thuốc, giờ nhắc và số ô còn lại trên trình duyệt.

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

### 4.4. Sơ đồ đấu nối các đầu nối

| Cụm | Thứ tự trên PCB | Đích kết nối |
|---|---|---|
| Động cơ tầng 1 | D19, D18, D5, TX2 | IN1 đến IN4 của ULN2003-1 → 28BYJ-48 số 1 |
| Động cơ tầng 2 | D13, D12, D14, D27 | IN1 đến IN4 của ULN2003-2 → 28BYJ-48 số 2 |
| J11 → HX711 | E+, E−, A−, A+ | Chân 6, 5, 4, 3 trên đầu nối HX711 sáu chân. Hai chân 1 và 2 để trống |
| HX711-1 → U1 | GND, DT, SCK, 3V3 | Dữ liệu và xung đồng hồ trên GPIO25 và GPIO26 |
| J2 → U1 | GND, 3V3, SDA, SCL | RTC kết nối bus I²C |
| SW1 và SW2 | PEOPLE1 và PEOPLE2 | GPIO32 và GPIO33 dùng điện trở kéo lên nội, nhấn ở mức thấp |

Xem [dự án KiCad](hardware/PB01.kicad_pro), [tệp schematic](hardware/PB01.kicad_sch) và [tệp PCB](hardware/PB01.kicad_pcb). Các điểm cần kiểm tra trước khi gia công được liệt kê trong mục 11.

## 5. Nguyên lý hoạt động

### 5.1. Cơ cấu chia thuốc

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

**Giới hạn của cân.** Khi chưa có hệ số quy đổi, Dashboard hiển thị số đọc ADC. Chế độ theo lịch cần lấy mốc trống sau khi khởi động. Firmware có lệnh `cmd/tare` nhưng Dashboard hiện tại đã bỏ nút này. Cần có mốc hợp lệ trước khi kiểm thử lịch. Không quy đổi trực tiếp số ADC sang gam.

### 5.4. Nạp thuốc và đặt lại khay

1. Kiểm tra vị trí của khay và đánh dấu ô xuất phát khi khay trống. Hai nút vi chỉnh dịch chuyển ±20 nửa bước để căn cơ khí.
2. Nạp đủ tám vật mẫu theo đúng thứ tự. Chỉ dùng nút **Xác nhận nạp đủ 8 ô** khi đã nạp đủ và căn đúng mốc. Thao tác này ghi số lượng 8 và đặt ô kế tiếp về 1.
3. Sau mỗi lần tiến một ô, chỉ số tăng từ 1 đến 8 rồi trở lại 1. Số lượng giảm đến 0 và không tự tăng khi khay quay hết vòng.
4. Khi mất điện trong lúc quay hoặc có vật mắc kẹt, kiểm tra trực tiếp vị trí và số vật còn lại trước khi tiếp tục. Lệnh nạp không tự tìm vị trí gốc.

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

Giao diện dùng FlowFuse Dashboard 2.0. Trên máy chủ đã cài đặt, mở [trang Home](http://127.0.0.1:1881/dashboard/page1) bằng trình duyệt.

| Trang | Chức năng |
|---|---|
| Home | Đồng hồ, kết nối, tên người, loại thuốc và giờ uống |
| Khay thuốc | Tám ô mỗi khay, số lượng theo bộ đếm và ô kế tiếp |
| Cân | Số đọc, độ ổn định và ngưỡng phát hiện |
| Lịch & Người dùng | Chỉnh hồ sơ, giờ và công tắc nhắc cho từng người |
| Điều khiển | Tắt còi, nhả thủ công, nạp đủ tám ô, vi chỉnh ±20 nửa bước |
| Lịch sử lấy thuốc | Bảy lượt gần nhất của mỗi người và các sự kiện thử được đánh dấu |

Trang Điều khiển hiện có **Tắt còi**, **Nhả thuốc 1**, **Nhả thuốc 2**, nạp khay và vi chỉnh. Khu vực thử nghiệm ở trang Lịch sử tạo bản ghi minh họa để kiểm tra cách hiển thị mà không quay động cơ.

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

## 9. Kế hoạch thực hiện

| Giai đoạn | Công việc | Cách đối chiếu |
|---|---|---|
| 1. Thiết kế | Phân chia các khối, lập bảng chân, vẽ schematic và PCB | So khớp chân phần cứng với firmware, rà soát ERC/DRC |
| 2. Điều khiển | Tách riêng hai khay, chia một vòng thành tám bước quay | Đánh dấu khay, kiểm tra vị trí sau từng lần quay |
| 3. Kết nối | Kết nối broker, thiết lập Dashboard và lịch | So sánh lịch gửi đi với lịch thiết bị phản hồi |
| 4. Kiểm thử | Thử mất mạng, nhiễu cân và kẹt khay bằng vật mẫu | Ghi lại lỗi và kiểm tra vị trí thực sau mỗi lần thử |

## 10. Tài liệu tham khảo

- [Espressif · ESP32 Series Datasheet](https://www.espressif.com/sites/default/files/documentation/esp32_datasheet_en.pdf)
- [Analog Devices · DS3231](https://www.analog.com/media/en/technical-documentation/data-sheets/DS3231.pdf)
- [Texas Instruments · ULN2003A](https://www.ti.com/lit/ds/symlink/uln2003a.pdf)
- [Avia Semiconductor · HX711](https://cdn.sparkfun.com/datasheets/Sensors/ForceFlex/hx711_english.pdf)
- [AccelStepper](https://www.airspayce.com/mikem/arduino/AccelStepper/) · [Node-RED](https://nodered.org/docs/) · [FlowFuse Dashboard](https://dashboard.flowfuse.com/) · [KiCad](https://docs.kicad.org/)

## 11. Sơ đồ và thiết kế mạch

### 11.1. Sơ đồ khối

```mermaid
flowchart LR
  UI["Dashboard 2.0"] <--> NR["Node-RED"]
  NR <-->|MQTT TLS| MQ["Broker Aedes"]
  MQ <-->|Wi-Fi| ESP["ESP32 DevKit V1"]
  RTC["DS3231"] <-->|I2C| ESP
  BTN["SW1 và SW2"] --> ESP
  ESP --> BZ["Còi"]
  ESP --> D1["ULN2003 số 1"] --> M1["28BYJ-48 • Khay 1"]
  ESP --> D2["ULN2003 số 2"] --> M2["28BYJ-48 • Khay 2"]
  M1 -.-> P["Đĩa nhận chung"]
  M2 -.-> P
  P --> LC["Load cell"] --> ADC["HX711"] --> ESP
```

Hai khay dùng hai bộ truyền động độc lập. Đường nét đứt mô tả vật rơi xuống đĩa chung. Load cell và HX711 đưa tín hiệu phản hồi về ESP32.

### 11.2. Sơ đồ nguyên lý

[![Schematic PB01 xuất trực tiếp từ KiCad](images/PB01.svg)](hardware/PB01.pdf)

[Mở PDF để phóng to](hardware/PB01.pdf) · [Mở tệp KiCad](hardware/PB01.kicad_sch)

### 11.3. Bản vẽ PCB

[![Lớp đồng, ký hiệu và đường biên PCB PB01](images/pcb.svg)](hardware/PB01.kicad_pcb)

> **Cần rà soát trước khi gia công.** [Báo cáo DRC](hardware/DRC.txt) ghi nhận ba kết nối chưa hoàn tất ở J2 chân 1 (Earth), SW1 (PEOPLE1) và SW2 (PEOPLE2). [Báo cáo ERC](hardware/ERC.txt) ghi nhận hai lỗi khai báo nguồn tại VIN và GND của U1, cùng hai cảnh báo về tên Earth/GND và dấu No Connect. Cần đối chiếu với mạch thực tế và chạy lại kiểm tra sau khi sửa.

### 11.4. Hình 3D PCB

<p align="center"><img src="images/board.png" width="800" alt="PCB PB01 nhìn gần thẳng từ mặt linh kiện, jack nguồn phía trên và hai nút nhấn ở góc dưới phải"></p>

*Bản dựng từ KiCad nhìn từ mặt linh kiện, nghiêng 9°. Vị trí U1 và các hàng đầu nối dành cho module cắm rời. Một số module chưa có mô hình 3D trong thư viện.*

## 12. Hình ảnh linh kiện

<!-- Ảnh PNG đã có được hiển thị bên dưới; các linh kiện chưa có ảnh vẫn để chỗ trống. -->

| **1. ESP32 DevKit V1** | **2. Động cơ bước 28BYJ-48** | **3. Module ULN2003** |
|:---:|:---:|:---:|
| <img width="240" alt="ESP32 DevKit V1" src="images/linh-kien/esp32.png"> | <img width="240" alt="Động cơ bước 28BYJ-48" src="images/linh-kien/28byj-48.png"> | <img width="240" alt="Module ULN2003" src="images/linh-kien/uln2003.png"> |

| **4. Đồng hồ DS3231** | **5–6. Module HX711 và load cell** | **7. Module còi** |
|:---:|:---:|:---:|
| <img width="240" alt="Đồng hồ DS3231" src="images/linh-kien/ds3231.png"> | <img width="240" alt="Load cell kèm module HX711" src="images/linh-kien/hx711-load-cell.png"> | <img width="240" alt="Module còi" src="images/linh-kien/buzzer.png"> |

| **8. Nút nhấn SW1 và SW2** | **9. Khay 8 ô** | **10. Ổn áp AMS1117-3.3** |
|:---:|:---:|:---:|
| <img width="240" alt="Nút nhấn SW1 và SW2" src="images/linh-kien/nut-nhan.png"> | <!-- <img width="240" alt="Khay 8 ô" src="images/linh-kien/khay-8-o.jpg"> --> | <!-- <img width="240" alt="Ổn áp AMS1117-3.3" src="images/linh-kien/ams1117.jpg"> --> |

| **11. Jack nguồn DC** | **12. Tụ C1, C2 và C3** | &nbsp; |
|:---:|:---:|:---:|
| <img width="240" alt="Jack nguồn DC" src="images/linh-kien/jack-dc.png"> | <!-- <img width="240" alt="Tụ C1, C2 và C3" src="images/linh-kien/tu-dien.jpg"> --> | &nbsp; |

## 13. Kết quả giao diện Dashboard

Sáu ảnh được chụp trực tiếp từ [Dashboard trình diễn](http://127.0.0.1:1882/dashboard/page1). Trạng thái kết nối, lịch sử và số đo trong bản này dùng dữ liệu mẫu độc lập với ESP32. Trên máy Windows đã cài Node-RED và FlowFuse Dashboard, chạy [Start-PB01-Demo.ps1](Start-PB01-Demo.ps1) để mở lại [flow trình diễn](demo/flows.json) trên cổng 1882.

### 13.1. Trang chủ

![Trang chủ với đồng hồ, kết nối và lịch uống của hai người](images/home.png)

Trang chủ hiển thị **ONLINE**, MQTT **Connected**, tên người dùng, loại thuốc và giờ uống.

### 13.2. Khay thuốc

Trong ví dụ này, mỗi khay dành một ô làm vị trí nghỉ và bảy ô để chứa vật mẫu. Khay 1 còn **4/7 ô**, khay 2 còn **6/7 ô**. Firmware thực tế vẫn quản lý tám ô.

![Khay 1 còn 4/7 ô và khay 2 còn 6/7 ô](images/trays-demo.png)

### 13.3. Cân

Ảnh minh họa trạng thái **Đã kết nối** với ngưỡng khối lượng **15 g** sau hiệu chuẩn.

![HX711 đã kết nối, ngưỡng 15 g](images/scale-demo.png)

### 13.4. Lịch và người dùng

![Hai biểu mẫu tên, loại thuốc, ngưỡng, giờ và công tắc nhắc](images/schedule.png)

### 13.5. Điều khiển

![Các nút tắt còi, nhả thuốc, nạp khay và vi chỉnh](images/controls.png)

### 13.6. Lịch sử lấy thuốc

Ba lượt mẫu gồm hai lượt đã lấy và một lượt lấy muộn.

![Lịch sử ba lượt lấy thuốc của hai người](images/history-demo.png)
