# Noel_demo1 - Multi-Star Animation Engine

Dự án này biến một dải LED duy nhất thành một hệ thống nhiều ngôi sao băng (shooting stars) hoạt động độc lập. Mặc dù chạy trên một lõi xử lý duy nhất, mỗi ngôi sao băng có thể có tốc độ, màu sắc, độ dài đuôi và độ trễ xuất phát hoàn toàn khác nhau.

## 📸 Demo & Hình ảnh

### Hình ảnh lắp đặt
![Sơ đồ lắp đặt](./image.png)

### Video Demo sản phẩm
[![Video Demo](https://img.youtube.com/vi/YOUR_VIDEO_ID/0.jpg)](https://youtube.com/shorts/Rc0EueXO4NM)
*(Thay thế `YOUR_VIDEO_ID` bằng ID video Youtube của bạn)*

---

## ✨ Tính năng nổi bật

- **Pseudo-Multitasking**: Điều khiển nhiều thực thể (stars) độc lập trên một dải LED chỉ với 1 lõi CPU.
- **8 Chế độ hoạt ảnh**: Bao gồm sao băng rơi, nhỏ giọt, lấp đầy, nảy, và nhiều hiệu ứng ngẫu nhiên khác.
- **Tham số ngẫu nhiên thông minh**:
    - Tốc độ rơi (`speedBoost`).
    - Độ trễ xuất phát (`delayStart`).
    - Độ dài đuôi (`changeTail`).
    - Màu sắc (`changeColorStar` / `changeColorStrip`).
- **Hệ thống tự phục hồi**: Tự động phát hiện lỗi logic và khởi động lại hoạt ảnh để đảm bảo chạy ổn định 24/7.
- **Tối ưu hóa cho ESP32-C3**: Sử dụng bộ tạo số ngẫu nhiên phần cứng (RNG) để đảm bảo hiệu ứng không bao giờ lặp lại.

## 🛠 Phần cứng yêu cầu

- **Board**: ESP32-C3 Super Mini (hoặc bất kỳ board Arduino nào như Nano, Uno, ESP8266).
- **LED**: Dải LED địa chỉ (WS2812B, UCS1903, v.v.).
- **Nguồn**: 5V DC phù hợp với số lượng LED.

## 💻 Phần mềm yêu cầu

- **Arduino IDE**
- **Thư viện FastLED**: Cài đặt thông qua Library Manager.

## 🚀 Cấu hình nhanh

Mở file `Noel_demo1.ino` và tùy chỉnh các thông số sau:

```cpp
#define LED_PIN 5        // Chân dữ liệu LED
#define NUM_LEDS 105     // Tổng số bóng LED trên dải
#define starLength 15    // Độ dài vùng quản lý của mỗi ngôi sao
#define timeMode 10      // Thời gian chuyển mode (giây)
```

## 🧠 Logic hoạt động

Chương trình sử dụng một cấu trúc dữ liệu `starState` để lưu trữ trạng thái riêng biệt của từng cụm LED. Thay vì sử dụng hàm `delay()` gây chặn luồng, hệ thống sử dụng cơ chế `freeze` và biến đếm vòng lặp để giả lập việc thay đổi tốc độ cho từng ngôi sao, cho phép dải LED hiển thị nhiều hoạt ảnh phức tạp cùng lúc.

---
*Dự án được phát triển để trang trí Noel và các sự kiện lễ hội.*
