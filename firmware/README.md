# Firmware PB01 cho ESP32

1. Cài ESP32 Arduino Core 3.3.8 và các thư viện WiFiManager, RTClib, HX711, AccelStepper, ArduinoJson. Chọn ESP32 Dev Module.
2. Trong PB01, sao chép LocalConfig.example.h thành LocalConfig.h. Điền IP LAN của máy chạy broker vào LOCAL_HOST, mật khẩu MQTT của tài khoản esp vào LOCAL_PASS và mật khẩu Wi-Fi cấu hình từ 8 đến 63 ký tự vào AP_PASS. Giữ LocalConfig.h riêng trên máy.
3. Cổng MQTT là 8883. Mẫu chứa chứng chỉ CA công khai của PB01. Nếu dùng broker khác, thay LOCAL_CA bằng CA tương ứng và sửa tên pb01.local trong Pillbox.h cho khớp chứng chỉ.
4. Mở PB01/PB01.ino và biên dịch. Khi cần cấu hình Wi-Fi, giữ cả hai nút GPIO32 và GPIO33 lúc khởi động, kết nối TuThuoc-PB01 trong 180 giây. Đặt thông tin MQTT trong mã trước khi biên dịch vì khi khởi động firmware đọc cấu hình từ mã.
5. Thử với vật mẫu. Lệnh nhả tay quay một ô và bỏ qua kiểm tra cân.
