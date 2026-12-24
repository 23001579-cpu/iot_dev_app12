# TÊN ĐỀ TÀI

## Thông tin đề tài

| Thông tin | Nội dung |
|---|---|
| Tên đề tài | Thiết kế và chế tạo tủ thuốc thông minh ứng dụng IoT |
| Sinh viên thực hiện | Vũ Việt Anh – 23001579 |
| Giảng viên hướng dẫn | Nguyễn Anh Tuấn |
| Vi điều khiển | ESP32 DevKit V1 sử dụng ESP32-WROOM-32 |
| Cơ cấu chia thuốc | Hai khay độc lập, mỗi khay có 7 ngăn chứa thuốc và 1 ngăn trống |
| Truyền thông | Wi-Fi, MQTT/TLS, broker Aedes và Node-RED Dashboard 2.0 |
| Phiên bản mô hình | PB01 |

## Hình ảnh sản phẩm

<p align="center">
  <img src="images/real-printed-model.png" width="800" alt="Mô hình tủ thuốc thông minh đã hoàn thiện">
</p>

## Video demo

Chưa đính kèm tệp video trong repository. Khi có bản ghi, có thể đặt tệp `.mp4` trong thư mục `video/` và thêm liên kết tại vị trí này.

## Mục lục

1. [Tổng quan đề tài](#1-tổng-quan-đề-tài)
2. [Cơ sở lý thuyết](#2-cơ-sở-lý-thuyết)
3. [Phân tích và thiết kế hệ thống](#3-phân-tích-và-thiết-kế-hệ-thống)
4. [Thiết kế phần cứng](#4-thiết-kế-phần-cứng)
5. [Thiết kế cơ khí](#5-thiết-kế-cơ-khí)
6. [Thiết kế phần mềm nhúng](#6-thiết-kế-phần-mềm-nhúng)
7. [Thiết kế hệ thống IoT](#7-thiết-kế-hệ-thống-iot)
8. [Thi công và triển khai hệ thống](#8-thi-công-và-triển-khai-hệ-thống)
9. [Kết quả thực nghiệm](#9-kết-quả-thực-nghiệm)
10. [Chi phí thực hiện](#10-chi-phí-thực-hiện)
11. [Kết luận và hướng phát triển](#11-kết-luận-và-hướng-phát-triển)
12. [Tài liệu tham khảo](#12-tài-liệu-tham-khảo)
13. [Phụ lục](#13-phụ-lục)

---

## 1. Tổng quan đề tài

### 1.1. Lý do lựa chọn đề tài

Việc quên uống thuốc, lấy nhầm thuốc hoặc sử dụng thuốc không đúng thời điểm là những vấn đề thường gặp, đặc biệt đối với người cao tuổi và người mắc bệnh mãn tính. Trong khi đó, các hộp thuốc truyền thống còn hạn chế về khả năng tự động nhắc nhở và giám sát từ xa.

Xuất phát từ nhu cầu thực tế trên, em lựa chọn đề tài “Thiết kế và chế tạo tủ thuốc thông minh ứng dụng IoT” nhằm hỗ trợ nhắc lịch, cấp phát và theo dõi việc lấy thuốc của người sử dụng.

Đề tài đồng thời tạo điều kiện vận dụng kiến thức về hệ thống nhúng, thiết kế mạch điện tử, cơ khí 3D và công nghệ IoT vào giải quyết các vấn đề thực tiễn.

### 1.2. Mục tiêu nghiên cứu

- Xây dựng mô hình tủ thuốc nhắc lịch cho hai người sử dụng.
- Thiết kế mỗi khay gồm 7 ngăn chứa thuốc và 1 ngăn trống để định vị nghỉ.
- Điều khiển hai động cơ bước tương ứng với hai khay thuốc.
- Hiển thị lịch nhắc, trạng thái khay, tình trạng cân và lịch sử lấy thuốc trên Dashboard.
- Cung cấp cơ chế nhắc bằng còi, xác nhận bằng nút nhấn và giám sát bằng cảm biến khối lượng.
- Trao đổi dữ liệu thời gian thực qua MQTT/TLS.

### 1.3. Đối tượng và phạm vi nghiên cứu

Đề tài nghiên cứu mô hình tủ thuốc gia đình quy mô nhỏ, phục vụ hai người dùng. Mỗi người dùng được gắn một khay riêng, một nút nhấn riêng và một lịch nhắc riêng. Mỗi khay có 7 ngăn chứa thuốc và 1 ngăn trống làm vị trí nghỉ, nên tối đa 7 lần cấp phát trên một chu kỳ quay.

Phạm vi phần cứng bao gồm ESP32, hai động cơ bước 28BYJ-48, hai module ULN2003, DS3231, HX711, load cell, còi và nút nhấn. Phạm vi phần mềm bao gồm firmware ESP32, MQTT Broker, Node-RED và Dashboard.

### 1.4. Phương pháp nghiên cứu

- Phân tích yêu cầu và mô hình hóa luồng hoạt động của hệ thống.
- Thiết kế sơ đồ khối, sơ đồ nguyên lý, PCB và mô hình cơ khí 3D.
- Lập trình firmware theo máy trạng thái, kết hợp bộ đếm giờ và điều khiển động cơ.
- Xây dựng luồng MQTT và giao diện Dashboard để quản lý lịch và giám sát.
- Thực nghiệm từng khối, sau đó kiểm thử toàn hệ thống và đối chiếu kết quả.

## 2. Cơ sở lý thuyết

### 2.1. Công nghệ IoT

Internet of Things (IoT) là tập hợp các thiết bị vật lý có khả năng thu thập dữ liệu, kết nối mạng và trao đổi thông tin. Hệ thống tủ thuốc sử dụng ESP32 làm thiết bị đầu cuối, máy chủ Node-RED làm giao diện điều khiển và máy chủ broker làm trung gian truyền thông.

### 2.2. ESP32

ESP32 là vi điều khiển tích hợp Wi-Fi và Bluetooth. Bo ESP32 DevKit V1 thực hiện đọc RTC, nút nhấn và HX711, điều khiển động cơ/còi, lưu cấu hình, duy trì máy trạng thái và kết nối MQTT.

### 2.3. Giao thức MQTT

MQTT là giao thức truyền tin nhẹ dựa trên mô hình publish/subscribe. Hệ thống dùng MQTT/TLS để phân tách dữ liệu trạng thái, lệnh điều khiển, lịch và sự kiện. Broker Aedes cục bộ giúp thiết bị và Dashboard trao đổi thông tin trong mạng nội bộ.

### 2.4. Node-RED

Node-RED tổ chức các luồng xử lý bằng các node và hỗ trợ Dashboard để hiển thị dữ liệu. Trong đề tài, Node-RED nhận trạng thái MQTT, hiển thị lịch/cân/khay và gửi các lệnh nạp, vi chỉnh hoặc cấp phát trở lại ESP32.

### 2.5. Cảm biến và cơ cấu chấp hành

DS3231 duy trì thời gian; HX711 khuếch đại tín hiệu load cell để phát hiện vật rơi và vật được lấy ra khỏi đĩa. 28BYJ-48 kết hợp ULN2003 quay khay theo từng góc. Còi phát nhắc giờ và nút nhấn xác nhận lượt lấy thuốc theo lịch.

## 3. Phân tích và thiết kế hệ thống

### 3.1. Yêu cầu chức năng

- Thiết lập tên người dùng, loại thuốc, giờ nhắc và công tắc nhắc.
- Nhắc riêng từng người bằng bản tín còi hoặc theo cấu hình.
- Xác nhận lượt nhắc bằng nút vật lý tương ứng.
- Cấp phát một ngăn khi điều kiện theo lịch hoặc lệnh thủ công hợp lệ.
- Giám sát số lượng còn lại trên mỗi khay.
- Ghi nhận đã lấy, lấy muộn, bỏ lỡ, lỗi cấp phát hoặc lệnh bị từ chối.
- Cho phép nạp lại 7 ngăn chứa thuốc và giữ 1 ngăn trống.

### 3.2. Yêu cầu phi chức năng

Hệ thống cần hoạt động ổn định trong mạng nội bộ, có cơ chế chống rung khi đọc cân, xác định trạng thái rõ ràng, giảm nguy cơ quay động cơ chồng lệnh và lưu lại lịch/cấu hình quan trọng. Giao diện cần trực quan, dễ đọc và hỗ trợ theo dõi từ xa trong mạng LAN.

### 3.3. Sơ đồ khối

```mermaid
flowchart LR
  UI["Node-RED Dashboard"] <--> NR["Node-RED"]
  NR <-->|MQTT/TLS| MQ["Broker Aedes"]
  MQ <-->|Wi-Fi| ESP["ESP32"]
  RTC["DS3231"] --> ESP
  ESP --> D1["ULN2003 số 1"] --> M1["28BYJ-48 • Khay 1"]
  ESP --> D2["ULN2003 số 2"] --> M2["28BYJ-48 • Khay 2"]
  ESP --> BZ["Còi"]
  BTN["SW1/SW2"] --> ESP
  LC["Load cell"] --> HX["HX711"] --> ESP
```

### 3.4. Kiến trúc hệ thống

ESP32 thực thi máy trạng thái, điều khiển phần cứng và lưu cấu hình trong NVS. Node-RED cung cấp Dashboard và chuyển đổi dữ liệu/lệnh MQTT. Broker Aedes kết nối hai phía qua MQTT/TLS. 7 ngăn chứa thuốc được đánh số 1–7; 1 ngăn trống được dùng làm vị trí nghỉ và không chứa thuốc.

## 4. Thiết kế phần cứng

### 4.1. Danh sách linh kiện

| Linh kiện | Số lượng | Vai trò |
|---|---:|---|
| ESP32 DevKit V1 | 1 | Điều khiển, kết nối Wi-Fi và MQTT |
| Động cơ bước 28BYJ-48, 5 V | 2 | Dẫn động hai khay |
| Module ULN2003 | 2 | Điều khiển hai động cơ |
| DS3231 | 1 | Duy trì thời gian thực |
| HX711 | 1 | Khuếch đại và đọc load cell |
| Load cell | 1 | Phát hiện thay đổi khối lượng |
| Nút nhấn | 2 | Xác nhận lịch cho hai người |
| Còi | 1 | Phát cảnh báo nhắc thuốc |
| AMS1117-3.3 | 1 | Tạo đường nguồn 3,3 V |
| Tụ điện, jack nguồn, đầu nối | Theo bo | Cách ly nhiễu và cấp nguồn |

### 4.2. Tính toán nguồn điện

Nguồn DC 5 V cấp vào ESP32, hai module ULN2003 và ngoại vi thông qua ổn áp. Nguồn 3,3 V cấp cho DS3231, HX711, còi và các khối logic. Cần bố trí tụ gần mạch động cơ và đường nguồn chung; khối rung động cơ phải được cách ly khỏi ngõ vào cảm biến.

### 4.3. Sơ đồ nguyên lý

[Xem sơ đồ nguyên lý](hardware/PB01.pdf), [mở tệp KiCad](hardware/PB01.kicad_sch). Sơ đồ xác định chân GPIO cho động cơ, RTC, HX711, còi và nút nhấn.

### 4.4. Thiết kế PCB

PCB được thiết kế bằng KiCad, tích hợp mạch đấu nối nguồn, ESP32, DS3231, HX711, còi, nút nhấn và hai đầu ra ULN2003. Cần kiểm tra ERC và DRC trước khi chế tạo.

<p align="center">
  <img src="images/pcb.svg" width="800" alt="Bản thiết kế PCB">
</p>

### 4.5. Mạch thực tế

<p align="center">
  <img src="images/real-circuit.png" width="800" alt="Mạch điều khiển thực tế nằm ngang">
</p>

Mạch thực tế đã xoay bố cục hiển thị theo chiều ngang để quan sát đầy đủ ESP32, module điều khiển động cơ, HX711, load cell và các dây nối.

## 5. Thiết kế cơ khí

### 5.1. Thiết kế khay thuốc

Mỗi khay chia thành 8 vị trí quanh trục quay: 7 vị trí chứa thuốc và 1 vị trí trống. Mỗi lần cấp phát quay đúng một vị trí để dừng tại ngăn kế tiếp. Ngăn trống đóng vai trò vị trí nghỉ và hỗ trợ định vị cơ khí, không nạp thuốc.

### 5.2. Tính toán góc quay

Vòng quay 360° chia đều cho 8 vị trí, do đó mỗi vị trí tương ứng 45°. Khi firmware sử dụng nửa bước, một ô tương ứng khoảng 509–510 nửa bước. Sau 8 lệnh liên tiếp, tổng bước được cân bằng để khép kín một vòng quay.

### 5.3. Mô hình 3D

Các bộ phận cơ khí gồm hai bánh chia thuốc và hai thân tủ được thiết kế và xuất ra STL. Người dùng có thể xem trực tiếp tại [trang mô hình 3D PB01](https://23001579-cpu.github.io/iot_dev_app12/).

### 5.4. Sản phẩm sau khi in 3D

<p align="center">
  <img src="images/real-printed-model.png" width="800" alt="Sản phẩm cơ khí sau khi in 3D">
</p>

## 6. Thiết kế phần mềm nhúng

### 6.1. Lưu đồ thuật toán

Hệ thống khởi động, đồng bộ thời gian, kết nối MQTT và đọc trạng thái khay. Khi đến giờ nhắc, còi phát và máy trạng thái chờ nút xác nhận. Khi đủ điều kiện, động cơ quay một ô, cân chờ rung yên, phát hiện vật rơi và chờ vật được lấy ra khỏi đĩa.

### 6.2. Máy trạng thái FSM

Các trạng thái chính gồm `IDLE`, `WAIT`, `MOVE`, `SETTLE`, `CHECK`, `PICK`, `INDEX_ONE` và `JOG`. Máy trạng thái ngăn xử lý hai lệnh quay chồng nhau, quản lý lượt quá hạn và phân biệt lệnh theo lịch với lệnh thủ công.

### 6.3. Điều khiển động cơ bước

Mỗi khay được điều khiển bởi một động cơ 28BYJ-48 qua ULN2003. Hệ thống yêu cầu quay một vị trí 45° tương ứng một ngăn, cập nhật ô kế tiếp và trừ một lượng còn lại sau khi hoàn tất lệnh hợp lệ.

### 6.4. Xử lý tín hiệu cân

HX711 đọc mẫu load cell, ESP32 tính trung bình và vùng dao động. Sau khi động cơ dừng, hệ thống chờ rung cơ khí ổn định trước khi xác nhận vật rơi. Khi tín hiệu trở lại vùng trống, hệ thống ghi nhận đã lấy thuốc.

### 6.5. Quản lý lịch và thời gian

DS3231 cung cấp thời gian khi không có mạng, trong khi NTP đồng bộ lại thời gian khi có Internet. Hồ sơ, giờ nhắc và công tắc nhắc được lưu trong NVS và có thể đồng bộ qua MQTT/Node-RED.

### 6.6. Xử lý sự cố

Hệ thống ghi nhận mất kết nối, sai nút, hết thời gian chờ, không phát hiện vật rơi, không phát hiện vật lấy đi và động cơ đang bận. Các trạng thái lỗi được gửi lên Dashboard để người sử dụng kiểm tra.

## 7. Thiết kế hệ thống IoT

### 7.1. MQTT Broker

Broker Aedes chạy trên máy chủ nội bộ, sử dụng MQTT/TLS. ESP32 và Node-RED dùng tài khoản riêng để publish/subscribe theo tiền tố `pillbox/pb01/`.

### 7.2. Cấu trúc Topic và Payload

- `pillbox/pb01/status`, `state`: trạng thái thiết bị.
- `pillbox/pb01/tray/1`, `tray/2`: số ngăn còn lại và ô kế tiếp.
- `pillbox/pb01/sensor/weight`: kết quả đọc cân.
- `pillbox/pb01/event`: sự kiện lấy thuốc và lỗi.
- `pillbox/pb01/schedule/set`: hồ sơ và lịch nhắc.
- `pillbox/pb01/cmd/*`: lệnh nhả thuốc, vi chỉnh, nạp và tắt còi.

### 7.3. Bảo mật truyền thông

Dữ liệu truyền trong mạng LAN bằng MQTT/TLS. Broker xác thực tài khoản, ESP32 lưu cấu hình kết nối an toàn và Dashboard chỉ thực hiện lệnh qua Node-RED. Mỗi lệnh có dấu thời gian để hạn chế lệnh trùng hoặc lệnh cũ.

### 7.4. Flow Node-RED

Luồng Node-RED xử lý kết nối broker, parse payload MQTT, lưu trạng thái vào context và gửi dữ liệu tới Dashboard. Các nút điều khiển tạo payload lệnh theo khay và loại thao tác.

### 7.5. Dashboard

Dashboard gồm trang trang chủ, khay thuốc, cân, lịch và người dùng, điều khiển và lịch sử lấy thuốc. Mỗi khay hiển thị 7 ngăn chứa thuốc và 1 ngăn trống.

## 8. Thi công và triển khai hệ thống

### 8.1. Lắp ráp phần cứng

- Hàn hoặc gắn module ESP32, ULN2003, DS3231, HX711 và nguồn lên PCB.
- Đấu dây động cơ, load cell, còi và nút nhấn theo sơ đồ chân.
- Lắp khay thuốc, động cơ, đĩa nhận và cảm biến khối lượng vào thân tủ.
- Kiểm tra nối mass chung và nguồn 5 V/3,3 V trước khi cấp nguồn.

### 8.2. Cài đặt phần mềm

- Nạp firmware PB1-45P hoặc firmware tương ứng lên ESP32.
- Cài Node-RED, FlowFuse Dashboard và broker Aedes.
- Tải luồng `demo/flows.json`, cấu hình MQTT/TLS và khởi động dịch vụ.
- Kiểm tra đồng bộ RTC, lịch nhắc và kết nối Wi-Fi.

### 8.3. Sản phẩm hoàn thiện

Sản phẩm gồm tủ cơ khí, PCB điều khiển, hai khay 7 ngăn thuốc + 1 ngăn trống, đĩa nhận load cell, Dashboard giám sát và hệ thống MQTT nội bộ.

## 9. Kết quả thực nghiệm

### 9.1. Đánh giá động cơ

Kết quả cần đối chiếu vị trí thực tế sau mỗi lần quay. Một chu kỳ 8 vị trí tương ứng 360°, gồm 7 vị trí cấp thuốc và 1 vị trí nghỉ.

### 9.2. Đánh giá cảm biến

Kiểm tra mốc trống, tín hiệu khi vật rơi và tín hiệu sau khi vật được lấy khỏi đĩa. Các phép thử cần ghi lại độ lệch ADC, thời gian ổn định và sai số do rung động cơ.

### 9.3. Đánh giá kết nối IoT

Kiểm tra trạng thái kết nối MQTT, độ trễ lệnh, khả năng nhận lịch sau khi khởi động lại và hành vi khi mất mạng hoặc broker ngừng hoạt động.

### 9.4. Kiểm thử toàn hệ thống

Kiểm thử nhắc đúng giờ, xác nhận sai nút, xác nhận đúng nút, nạp đủ 7 ngăn, giữ ngăn trống, nhả thủ công, bỏ lỡ lịch, cấp phát nhiều lần và mất điện trong lúc chạy động cơ.

## 10. Chi phí thực hiện

| Nhóm | Nội dung chi phí |
|---|---|
| Vi điều khiển và truyền thông | ESP32, nguồn và cấu hình mạng |
| Phần cứng điều khiển | Động cơ bước, ULN2003, DS3231, HX711, load cell, còi, nút nhấn |
| PCB và linh kiện | Fabric PCB, ổn áp, tụ điện, jack và dây nối |
| Cơ khí | Nhựa in 3D, bánh chia thuốc, thân khay và thân tủ |
| Phần mềm và triển khai | Máy chủ Node-RED, MQTT Broker và công cụ thiết kế/lập trình |

## 11. Kết luận và hướng phát triển

### 11.1. Kết quả đạt được

Đề tài đã xây dựng được mô hình tủ thuốc thông minh với hai khay, mỗi khay gồm 7 ngăn chứa thuốc và 1 ngăn trống. Hệ thống sử dụng ESP32, cảm biến khối lượng, động cơ bước và nền tảng Node-RED Dashboard. Hệ thống hỗ trợ quản lý lịch nhắc độc lập cho hai người dùng, cấp phát thuốc, giám sát trạng thái và lưu trữ lịch sử lấy thuốc thông qua giao thức MQTT.

Mô hình bước đầu đáp ứng các mục tiêu thiết kế và thể hiện tiềm năng ứng dụng công nghệ IoT trong lĩnh vực chăm sóc sức khỏe tại gia đình.

### 11.2. Hạn chế

- Chưa có cảm biến xác định vị trí gốc của khay thuốc.
- Cảm biến khối lượng còn chịu ảnh hưởng của rung động cơ.
- Khả năng giám sát từ xa còn giới hạn trong mạng nội bộ.
- Chưa có nguồn điện dự phòng cho toàn bộ hệ thống.
- Chưa xác nhận được hành vi uống thuốc thực tế, chỉ xác nhận lượng thuốc rời khỏi đĩa.

### 11.3. Hướng phát triển

- Tích hợp cảm biến vị trí nhằm nâng cao độ chính xác của cơ cấu cấp phát.
- Cải tiến thuật toán lọc nhiễu và hiệu chuẩn cảm biến khối lượng.
- Phát triển ứng dụng di động và hệ thống giám sát từ xa trên nền tảng Cloud.
- Tích hợp cảnh báo bằng giọng nói và gửi thông báo đến người thân khi bỏ lỡ lịch.
- Bổ sung nguồn điện dự phòng và cơ chế chống cấp phát nhiều lần.
- Ứng dụng AI để phân tích thói quen lấy thuốc và phát hiện hành vi bất thường.
- Mở rộng số lượng khay, người sử dụng và khung giờ nhắc trong ngày.
- Tối ưu thiết kế cơ khí, chi phí chế tạo và độ ổn định.

## 12. Tài liệu tham khảo

- Espressif Systems. ESP32 Series Datasheet.
- Analog Devices. DS3231 Extremely Accurate I²C-Integrated RTC/TCXO/Crystal.
- Texas Instruments. ULN2003A Darlington Transistor Arrays.
- Avia Semiconductor. HX711 24-Bit Analog-to-Digital Converter.
- AccelStepper: https://www.airspayce.com/mikem/arduino/AccelStepper/
- Node-RED: https://nodered.org/docs/
- FlowFuse Dashboard: https://dashboard.flowfuse.com/
- MQTT.org: https://mqtt.org/
- KiCad: https://www.kicad.org/

## 13. Phụ lục

### 13.1. Hình ảnh linh kiện

| ESP32 | 28BYJ-48 | ULN2003 |
|:---:|:---:|:---:|
| <img src="images/linh-kien/esp32.png" width="240" alt="ESP32"> | <img src="images/linh-kien/28byj-48.png" width="240" alt="Động cơ bước"> | <img src="images/linh-kien/uln2003.png" width="240" alt="ULN2003"> |

| DS3231 | HX711 và load cell | Còi |
|:---:|:---:|:---:|
| <img src="images/linh-kien/ds3231.png" width="240" alt="DS3231"> | <img src="images/linh-kien/hx711-load-cell.png" width="240" alt="HX711 và load cell"> | <img src="images/linh-kien/buzzer.png" width="240" alt="Còi"> |

### 13.2. Sơ đồ và PCB

- [Sơ đồ nguyên lý PDF](hardware/PB01.pdf)
- [Sơ đồ nguyên lý SVG](images/PB01.svg)
- [Bản vẽ PCB SVG](images/pcb.svg)
- [Tệp KiCad schematic](hardware/PB01.kicad_sch)
- [Tệp KiCad PCB](hardware/PB01.kicad_pcb)

### 13.3. Mô hình 3D

| Bộ phận | Tệp STL |
|---|---|
| Bánh chia thuốc tầng 1 | [Tải/Xem STL](https://github.com/23001579-cpu/iot_dev_app12/blob/main/fingure%203d/bánh%20chia%20thuốc%20tầng%201.stl) |
| Bánh chia thuốc tầng 2 | [Tải/Xem STL](https://github.com/23001579-cpu/iot_dev_app12/blob/main/fingure%203d/bánh%20chia%20thuốc%20tầng%202.stl) |
| Thân tủ thuốc tầng 1 | [Tải/Xem STL](https://github.com/23001579-cpu/iot_dev_app12/blob/main/fingure%203d/thân%20tủ%20thuốc%20tầng%201.stl) |
| Thân tủ thuốc tầng 2 | [Tải/Xem STL](https://github.com/23001579-cpu/iot_dev_app12/blob/main/fingure%203d/thân%20tủ%20thuốc%20tầng%202.stl) |

### 13.4. Kết quả Dashboard

| Trang | Hình minh họa |
|---|---|
| Trang chủ | <img src="images/home.png" width="800" alt="Trang chủ Dashboard"> |
| Khay thuốc | <img src="images/trays-demo.png" width="800" alt="Khay thuốc 7 ngăn chứa và 1 ngăn trống"> |
| Cân | <img src="images/scale-demo.png" width="800" alt="Kết quả đọc cân"> |
| Lịch và người dùng | <img src="images/schedule.png" width="800" alt="Trang lịch và người dùng"> |
| Điều khiển | <img src="images/controls.png" width="800" alt="Trang điều khiển"> |
| Lịch sử lấy thuốc | <img src="images/history-demo.png" width="800" alt="Lịch sử lấy thuốc"> |
