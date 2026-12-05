# 🐾 Hệ thống Máy cho thú cưng ăn

![ESP32](https://img.shields.io/badge/ESP32-PlatformIO-blue?logo=espressif)
![Wokwi](https://img.shields.io/badge/Simulation-Wokwi-green)
![MQTT](https://img.shields.io/badge/Protocol-MQTTS%20(TLS%208883)-orange)
![Node-RED](https://img.shields.io/badge/Middleware-Node--RED-red?logo=nodered)
![SQLite](https://img.shields.io/badge/Database-SQLite3-lightgrey?logo=sqlite)

Đồ án môn học **Internet of Things (IoT)** xây dựng mô hình máy cho thú cưng ăn tự động và giám sát từ xa theo kiến trúc 4 tầng. Hệ thống kết hợp mô phỏng phần cứng ESP32 trên **Wokwi**, truyền tải bảo mật qua **HiveMQ Cloud (MQTTS)**, xử lý logic và hẹn giờ thông minh bằng **Node-RED**, lưu trữ lịch sử cục bộ trên **SQLite** và điều khiển trực quan qua giao diện web có xác thực đăng nhập.

---

## ✨ Tính năng nổi bật

- **Điều khiển xả định lượng từ xa:** Hỗ trợ xả nhanh theo mức `10g`, `20g`, `Xả đầy` và đặt lại trạng thái khay (`RESET`) trực tiếp trên Web Dashboard.
- **Bảo vệ chống tràn & Nghỉ van an toàn:** Tự động từ chối mở van khi khay đạt ngưỡng đầy (`50g`), cắt giảm mục tiêu nếu yêu cầu vượt sức chứa, và áp dụng thời gian nghỉ `3 giây` (`COOLDOWN`) sau mỗi lần xả để tránh nhận lệnh trùng.
- **Hẹn giờ thông minh theo ngữ cảnh:** Tự động xả thức ăn vào 3 khung giờ (`07:00`, `12:00`, `18:00`) nhưng kiểm tra lượng thức ăn hiện có trong khay trước — chỉ xả khi khay `< 40g` và tự bỏ qua nếu khay còn đầy.
- **Giám sát sự cố & Bảo vệ động cơ:**
  - Tự động phát hiện khay cạn (`<= 9g`) kèm cờ chống gửi lặp cảnh báo.
  - Tự động ngắt Servo bảo vệ động cơ nếu quá `8 giây` không tăng khối lượng (hỗ trợ lệnh giả lập kẹt hạt `JAM` để kiểm thử).
  - Giữ cố định khung cảnh báo đỏ trên Dashboard khi xảy ra lỗi kẹt để người dùng không bỏ sót.
- **Lưu trữ bền vững & Biểu đồ trực quan:** Ghi nhận toàn bộ lịch sử hoạt động vào SQLite theo múi giờ Việt Nam (`UTC+7`), tự động nạp lại `200` điểm dữ liệu gần nhất lên biểu đồ khi khởi động lại Node-RED.
- **Bảo mật đa tầng:** Mã hóa đường truyền bằng TLS qua cổng `8883`, phân quyền tài khoản MQTT Broker và khóa truy cập Dashboard bằng `HTTP Basic Auth`.

---

## 🏗️ Kiến trúc hệ thống (4 tầng)

```mermaid
flowchart LR
    subgraph L1["Tầng 1: Thiết bị (Wokwi & ESP32)"]
        HX711["Cảm biến HX711<br/>(Cân lai + Cân ảo)"]
        ESP32["ESP32 Firmware<br/>(FSM 3 trạng thái)"]
        ACT["Servo (Van xả) & LED"]
        HX711 --> ESP32 --> ACT
    end

    subgraph L2["Tầng 2: Truyền thông"]
        MQTT["HiveMQ Cloud<br/>MQTTS (TLS :8883)"]
    end

    subgraph L3["Tầng 3: Xử lý & Lưu trữ"]
        NR["Node-RED Middleware<br/>(Context, Hẹn giờ, Cảnh báo)"]
        DB[("SQLite<br/>feeder_history.db")]
        NR <--> DB
    end

    subgraph L4["Tầng 4: Ứng dụng"]
        UI["Node-RED Dashboard<br/>(HTTP Basic Auth)"]
    end

    ESP32 <-->|"JSON Uplink / Plain Text Downlink"| MQTT
    MQTT <--> NR
    NR <--> UI
```

---

## 🔌 Phần cứng mô phỏng & Thông số kỹ thuật

### Sơ đồ chân kết nối (ESP32 trên Wokwi)

| Linh kiện | Chân GPIO | Thông số & Chức năng |
| :--- | :---: | :--- |
| **Load Cell + HX711 (DT)** | `GPIO 16` | Đọc dữ liệu khối lượng (`HX711_SCALE = 42.0`, ánh xạ dải kéo `0–5 kg` thành `0–50g`) |
| **Load Cell + HX711 (SCK)** | `GPIO 4` | Xung nhịp giao tiếp cảm biến HX711 |
| **Động cơ Servo** | `GPIO 18` | Điều khiển PWM `50 Hz` (`16-bit`): `1638` ($0^\circ$ đóng van), `4915` ($90^\circ$ mở van) |
| **Đèn LED báo hiệu** | `GPIO 2` | Nháy `50 ms` mỗi khi gửi gói tin Telemetry lên Cloud |

### Các ngưỡng logic & Định thời (`millis()` Non-blocking)

| Thông số | Giá trị | Mô tả |
| :--- | :---: | :--- |
| Ngưỡng khay đầy (`FULL_THRESHOLD`) | `50.0 g` | Chặn xả thêm và kích hoạt cảnh báo `WARNING_FULL` |
| Ngưỡng hẹn giờ tự động | `< 40.0 g` | Chỉ xả theo lịch `07:00 / 12:00 / 18:00` khi khay dưới mức này |
| Ngưỡng khay cạn (`EMPTY_THRESHOLD`) | `<= 9.0 g` | Gửi cảnh báo `EMPTY_WARNING` một lần duy nhất (chống spam) |
| Chu kỳ gửi dữ liệu (Telemetry) | `5s` / `1s` | `5 giây/lần` khi chờ (`IDLE`), tăng lên `1 giây/lần` khi đang xả (`FEEDING`) |
| Thời gian quá giờ an toàn (`MAX_FEEDING_TIME`) | `8000 ms` | Tự đóng van bảo vệ động cơ và bắn lỗi `ERROR_JAMMED` |
| Thời gian nghỉ van (`STATE_COOLDOWN`) | `3000 ms` | Tạm khóa nhận lệnh mới ngay sau khi đóng van |

> **Lưu ý thiết kế:** Firmware chủ động **không gọi `scale.tare()`** trong `setup()` để giữ nguyên khối lượng thức ăn đang có sẵn trên khay nếu ESP32 bị khởi động lại đột ngột, tránh xả tràn.

---

## 📡 Giao thức & Chủ đề MQTT (Topics)

- **Broker:** HiveMQ Cloud — Port `8883` (MQTTS / TLS), `QoS 0`.

| Chủ đề (Topic) | Chiều truyền | Định dạng | Ví dụ Payload |
| :--- | :---: | :---: | :--- |
| `nhom06/maychoan/dulieu` | ESP32 → Node-RED | JSON | `{"weight": 20.0, "state": "IDLE"}` |
| `nhom06/maychoan/canhbao` | ESP32 → Node-RED | JSON | `{"weight": 50.0, "state": "WARNING_FULL"}`<br>`{"weight": 0.0, "state": "EMPTY_WARNING"}`<br>`{"weight": 20.0, "state": "ERROR_JAMMED"}` |
| `nhom06/maychoan/lenh` | Node-RED → ESP32 | Plain Text | `XAHAT:10`, `XAHAT:20`, `XAHAT`, `RESET`, `JAM` |

---

## 📸 Giao diện & Minh họa

<!-- Thay đường dẫn ảnh chụp màn hình thực tế của nhóm vào thư mục assets/ -->
| Giao diện Web Dashboard | Mô phỏng mạch trên Wokwi |
| :---: | :---: |
| <img width="941" height="910" alt="image" src="https://github.com/user-attachments/assets/62683651-0aad-4d68-9728-cc0d906b1477" />
 | <img width="657" height="462" alt="image" src="https://github.com/user-attachments/assets/6fbf6f6f-989e-4492-8966-a0305551e1c4" />|

**Luồng xử lý Node-RED:**
<img width="1376" height="800" alt="image" src="https://github.com/user-attachments/assets/2b2f7664-86ef-4cca-b5de-0ed908d002a7" />

---

## 📂 Cấu trúc thư mục gợi ý

```text
smart-pet-feeder-iot/
├── firmware/
│   ├── src/main.cpp            # Mã nguồn ESP32 (PlatformIO / Arduino)
│   ├── platformio.ini          # Cấu hình thư viện (PubSubClient, HX711)
│   ├── diagram.json            # Sơ đồ nối dây Wokwi
│   └── wokwi.toml              # Cấu hình mô phỏng Wokwi trên VS Code
├── nodered/
│   └── flows_N06.json          # File export luồng xử lý Node-RED
├── assets/                     # Ảnh chụp Dashboard, Wokwi, Node-RED
└── README.md
```

---

## 🚀 Hướng dẫn cài đặt & Chạy thử

### 1. Chuẩn bị HiveMQ Cloud
1. Tạo một cluster miễn phí trên [HiveMQ Cloud](https://www.hivemq.com/mqtt-cloud-broker/).
2. Trong mục **Access Management**, tạo tài khoản thiết bị (`Username` / `Password`) với quyền Publish & Subscribe.

### 2. Chạy mô phỏng ESP32 (VS Code + PlatformIO + Wokwi)
1. Mở thư mục `firmware/` bằng VS Code (đã cài extension **PlatformIO** và **Wokwi Simulator**).
2. Cập nhật thông tin kết nối trong `src/main.cpp`:
   ```cpp
   const char* mqtt_server   = "<YOUR_HIVEMQ_HOST>";
   const char* mqtt_user     = "<YOUR_MQTT_USERNAME>";
   const char* mqtt_password = "<YOUR_MQTT_PASSWORD>";
   ```
3. Build dự án bằng PlatformIO và nhấn **Start Simulation** trên Wokwi.

### 3. Thiết lập Node-RED & SQLite
1. Cài đặt Node.js và Node-RED, sau đó cài đặt các gói bổ sung trong **Manage Palette**:
   - `node-red-dashboard`
   - `node-red-node-sqlite`
   - `node-red-node-ui-table`
2. Import file `nodered/flows_N06.json` vào Node-RED Editor.
3. Cấu hình lại thông tin Broker HiveMQ trong các node MQTT và kiểm tra đường dẫn file cơ sở dữ liệu SQLite (`feeder_history.db`).
4. *(Tùy chọn bảo mật)* Bật `httpNodeAuth` trong file `settings.js` của Node-RED để yêu cầu đăng nhập `HTTP Basic Auth` cho trang Dashboard.
5. Nhấn **Deploy** và truy cập giao diện tại `http://127.0.0.1:1880/ui/`.

---

## 🧪 Kịch bản kiểm thử chính

| STT | Kịch bản | Kết quả mong đợi | Trạng thái |
| :-: | :--- | :--- | :---: |
| 1 | Xác thực truy cập Dashboard | Yêu cầu nhập tài khoản/mật khẩu qua `HTTP Basic Auth` | ✅ Đạt |
| 2 | Xả định lượng (`10g` / `20g`) | Van mở $90^\circ$, nhịp Telemetry `1s/lần`, đủ mức tự đóng và nghỉ `3s` | ✅ Đạt |
| 3 | Chống tràn khay (`>= 50g`) | Từ chối mở van, đẩy cảnh báo `WARNING_FULL` lên Dashboard | ✅ Đạt |
| 4 | Cảnh báo khay cạn (`<= 9g`) | Hiển thị `EMPTY_WARNING` đúng 1 lần duy nhất (không spam) | ✅ Đạt |
| 5 | Hẹn giờ thông minh (`07:00/12:00/18:00`) | Chỉ xả khi khay `< 40g`, tự bỏ qua nếu khay `>= 40g` | ✅ Đạt |
| 6 | Giả lập kẹt động cơ (`JAM`) | Tự đóng van sau `8s`, khóa khung cảnh báo `ERROR_JAMMED` | ✅ Đạt |
| 7 | Lưu trữ & Khôi phục SQLite | Lưu chuẩn giờ `UTC+7`, nạp lại `200` điểm biểu đồ khi khởi động lại | ✅ Đạt |

---

## 🔐 Lưu ý bảo mật & Hướng phát triển

- **Nâng cấp bảo mật truyền tải:** Thay thế `espClient.setInsecure()` bằng xác thực chứng chỉ gốc **Root CA** của HiveMQ Cloud để chống tấn công trung gian (MITM).
- **Lịch hẹn giờ động trên giao diện:** Bổ sung mục chọn giờ cho ăn trực tiếp trên Dashboard (lưu cấu hình xuống SQLite) để chủ nuôi tùy chỉnh linh hoạt không cần sửa luồng Node-RED.
- **Triển khai phần cứng & máy chủ thực tế:** Lắp đặt Load Cell `1kg` cùng cơ cấu trục vít, bổ sung cảm biến siêu âm `HC-SR04` đo lượng hạt còn trong bình chứa, gửi thông báo qua Telegram/Email và đưa Node-RED lên Raspberry Pi/VPS chạy HTTPS 24/7.

---

## 👥 Thành viên thực hiện (Nhóm 06)

| Thành viên | Phụ trách chính |
| :--- | :--- |
| **Tống Lạc Lan Viên** | Tầng 3 & 4: Luồng Node-RED, cơ sở dữ liệu SQLite, Web Dashboard, xác thực bảo mật |
| **Lê Ngọc Phương Quỳnh** | Tầng 1 & 2: Mô phỏng mạch Wokwi, Firmware ESP32 (FSM, PWM, HX711), kết nối HiveMQ MQTTS |
