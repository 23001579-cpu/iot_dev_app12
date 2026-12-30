# Cài đặt tủ thuốc thông minh

Mô hình dùng vật mẫu. Trước khi vận hành, đối chiếu dây nối với bảng chân ở [mục 3.4 của báo cáo](../README.md) và kiểm tra chiều quay khi khay trống.

## Kết nối nhanh trên Windows

1. Cài Node.js 22 và PlatformIO. Giải nén dự án, chạy `Mo-Dashboard.cmd`. Khi được hỏi, nhập IPv4 của máy tính cùng mạng với ESP32. Nếu có nhiều IP, đối chiếu với `ipconfig`. Không dùng IP của ESP32 hoặc của VPN.
2. Điền tên và mật khẩu Wi-Fi trong `WifiPrivate.h` trên máy cá nhân, lưu và nạp ESP32 theo mục 2. Dùng cùng thư mục dự án để khởi động Aedes và nạp ESP32.
3. Xem Serial 115200 sau khi nhấn EN. IP 0.0.0.0 nghĩa là chưa có địa chỉ mạng. Nếu hiện Waiting for NTP or RTC, kiểm tra giờ RTC hoặc mạng cho NTP. Nếu có IP và giờ đúng nhưng MQTT lỗi, đối chiếu IP máy chủ, chứng chỉ và TCP 8883.
4. Kiểm tra cửa sổ máy chủ. `pb01-dashboard` là Node-RED, `pb01-device` là ESP32. Cả hai cần kết nối. Khi đổi IP, đổi máy hoặc mất thư mục .runtime, tạo lại cấu hình và nạp lại firmware. Không chia sẻ mật khẩu hoặc khóa riêng.

## 1. Chuẩn bị máy chủ

Dùng Node.js 22, npm và PlatformIO Core. Kết nối máy tính và ESP32 vào cùng mạng nội bộ. Trên Windows, chạy `ipconfig` trong Terminal để xem địa chỉ IPv4 của máy tính. Mở Terminal tại thư mục chứa `package.json`, thay địa chỉ ví dụ bên dưới bằng IPv4 vừa tìm.

```sh
npm ci --ignore-scripts
npm run setup -- 192.168.1.20
npm start
```

- Giữ cửa sổ này mở. Truy cập [Dashboard](http://127.0.0.1:1882/dashboard/page1) trên chính máy tính đó. Khi chưa có ESP32, giao diện báo chưa kết nối.
- Aedes nhận kết nối MQTT/TLS tại cổng TCP 8883. Nếu tường lửa chặn ESP32, chỉ cho phép thiết bị truy cập cổng này trên mạng riêng. Không cần mở cổng 1882 ra mạng.
- Lệnh `setup` tạo chứng chỉ, tài khoản MQTT riêng cho hai phía và tệp `firmware/PB01/Network.h`. Nếu chỉ chạy `npm start` khi chưa cấu hình, broker chỉ nghe tại `127.0.0.1`.
- Giữ riêng thư mục `.runtime`, `Network.h`, `WifiPrivate.h` và các bản firmware đã biên dịch. Chúng có thể chứa thông tin đăng nhập hoặc lịch sử dùng thử. Các đường dẫn này đã được loại khỏi Git.
- Khi IP máy chủ thay đổi, dừng máy chủ bằng Ctrl+C, chạy lại `npm run setup -- IPv4_mới`, khởi động lại và nạp lại ESP32. Nên cố định IP nội bộ của máy tính trên bộ định tuyến.

## 2. Cấu hình và nạp ESP32

Mở cửa sổ Terminal thứ hai tại thư mục gốc dự án. Sao chép [WifiPrivate.example.h](PB01/WifiPrivate.example.h) thành `firmware/PB01/WifiPrivate.h` rồi điền tên và mật khẩu Wi-Fi 2,4 GHz vào `WIFI_SSID` và `WIFI_PASSWORD`. Kiểm tra cả `Network.h` và `WifiPrivate.h` đều nằm cạnh [PB01.ino](PB01/PB01.ino). Khi thiếu cấu hình, chương trình có thể biên dịch ở chế độ ngoại tuyến.

```sh
pio run -d firmware
pio device list
pio run -d firmware -t upload --upload-port COM5
pio device monitor -p COM5 -b 115200
```

Thay `COM5` bằng cổng của bo mạch. [platformio.ini](platformio.ini) khai báo bo `esp32dev` cùng các thư viện cần thiết. Chương trình điều khiển nằm trong [PB01Core.h](PB01/PB01Core.h).

Đồng hồ DS3231 lưu giờ UTC. ESP32 dùng NTP để cập nhật giờ, hiển thị lịch theo UTC+7. Nếu RTC chưa có giờ hợp lệ, lần đầu cần có Internet để đồng bộ trước khi kết nối MQTT/TLS. Đồng hồ máy tính cũng cần đúng giờ để thiết bị chấp nhận lệnh.

## 3. Chuẩn bị cân và khay

Bước 1–2 chỉ cần khi theo dõi bằng cân. Để thử nhả thủ công, có thể thực hiện bước 3, 4 và 6 khi chưa kết nối cân. Mỗi lần nhả có thể cấp thêm một ngăn.

1. Để trống đĩa nhận sau mỗi lần bật nguồn. Vào **Cân**, mở dòng **Khối lượng hiện tại** trong phần **Hiệu chuẩn**, chờ tín hiệu ổn định và chọn **Lấy mốc đĩa trống**.
2. Lần đầu hoặc sau khi thay đổi kết cấu, đặt vật chuẩn lên đĩa. Nhập khối lượng đã biết theo gam trong khoảng 1–1.000 g và trong giới hạn tải của cảm biến. Chờ ổn định rồi chọn **Hiệu chuẩn**. Lấy vật ra, kiểm tra số đọc trở về gần 0 g. Hệ số hiệu chuẩn được lưu trong NVS.
3. Khi bộ đếm bằng 0 và khay trống, dùng **Vi chỉnh −20** hoặc **Vi chỉnh +20** để căn ngăn rơi tại cửa ra. Kiểm tra chiều quay, vị trí thực và độ lệch sau mỗi lần chỉnh. Tủ chưa có cảm biến vị trí gốc.
4. Nạp đủ bảy vật mẫu rồi chọn **Xác nhận nạp đủ 7 ô** cho đúng khay. Thao tác này đặt lại bộ đếm và mở khóa khay, không quay động cơ.
5. Trong **Lịch & Người dùng**, điền tên, giờ, ngưỡng của cả hai khay và chọn **Lưu thay đổi**. Có thể tắt nhắc cho khay chưa dùng. Chọn lần lượt **Khay 1** và **Khay 2** ở trang **Cân** để đối chiếu ngưỡng sau khi ESP32 xác nhận.
6. Chọn **Nhả thuốc 1** hoặc **Nhả thuốc 2** để thử với vật mẫu. Theo lịch, còi kêu một hoặc hai tiếng theo khay. Nhấn SW1 hoặc SW2 tương ứng rồi lấy mẫu khỏi đĩa khi cân đã nhận biết mẫu.

## 4. Khi có bất thường

| Biểu hiện | Việc cần làm |
|---|---|
| Dashboard báo chưa kết nối | Kiểm tra IP trong cấu hình, mạng Wi-Fi, TCP 8883, đồng hồ, cửa sổ Node-RED và Serial 115200 |
| Tín hiệu cân không sẵn sàng | Kiểm tra HX711, DT ở GPIO25, SCK ở GPIO26, mốc không tải và vật chuẩn |
| Khay quay nhưng không phát hiện mẫu | Không nhả tiếp. Kiểm tra máng, đĩa, ngưỡng và vị trí khay. Lấy hết mẫu, căn lại và chỉ xác nhận sau khi nạp đủ |
| Mất điện khi đang quay | Khay giữ khóa. Đối chiếu trực tiếp ngăn rơi, lấy mốc cân sau khi bật lại và căn lại khay trước khi nạp |
| Muốn kiểm tra logic Dashboard | Chạy `npm test` ở thư mục gốc. Các phép thử chạy trong bộ nhớ, không điều khiển động cơ |

Bộ đếm ghi nhận số lần hoàn tất chuỗi bước. Chỉ sự kiện `TAKEN` cho biết đĩa đã trở về trạng thái không tải sau khi phát hiện mẫu. Chưa thể suy ra người dùng đã uống thuốc.
