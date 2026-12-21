# SmartPark-IoT: Bãi Đỗ Xe Thông Minh Tích Hợp Đặt Chỗ Qua Gmail & Cảnh Báo Khẩn Cấp

[![PlatformIO](https://img.shields.io/badge/PlatformIO-ESP32-orange?logo=platformio)](https://platformio.org/)
[![Framework](https://img.shields.io/badge/Framework-Arduino-00979D?logo=arduino)](https://www.arduino.cc/)
[![Protocol](https://img.shields.io/badge/Protocol-MQTT%20(EMQX)-660066?logo=mqtt)](https://www.emqx.io/)
[![Dashboard](https://img.shields.io/badge/Dashboard-Node--RED-8F0000?logo=nodered)](https://nodered.org/)
[![Notification](https://img.shields.io/badge/Email-Gmail%20SMTP-EA4335?logo=gmail)](https://mail.google.com/)

> **Đề tài cuối kỳ môn học:** Phát triển ứng dụng IoT  
> **Giảng viên hướng dẫn:** Nguyễn Anh Tuấn  
> **Sinh viên thực hiện:** Nguyễn Tuấn Vũ — MSSV: `23001639`  
> **Kho mã nguồn:** [VuNguyen05/SmartPark](https://github.com/VuNguyen05/SmartPark)  
> **Nền tảng sử dụng:** ESP32 DevKit V1 · PlatformIO · MQTT (`broker.emqx.io`) · Node-RED Dashboard

---

## Mục Lục

1. [Đặt Bài Toán & Mục Tiêu Đề Tài](#1-đặt-bài-toán--mục-tiêu-đề-tài)
2. [Tính Sáng Tạo & Điểm Mới](#2-tính-sáng-tạo--điểm-mới)
3. [Kiến Trúc Hệ Thống & Sơ Đồ Kết Nối](#3-kiến-trúc-hệ-thống--sơ-đồ-kết-nối)
   - [3.1. Sơ đồ khối hệ thống](#31-sơ-đồ-khối-hệ-thống)
   - [3.2. Sơ đồ chân kết nối chi tiết (Pinout)](#32-sơ-đồ-chân-kết-nối-chi-tiết-pinout)
   - [3.3. Thay đổi về linh kiện](#33-thay-đổi-về-linh-kiện)
4. [Thư Viện Hình Ảnh Linh Kiện](#4-thư-viện-hình-ảnh-linh-kiện)
5. [Giao Thức MQTT & Trao Đổi Dữ Liệu](#5-giao-thức-mqtt--trao-đổi-dữ-liệu)
   - [5.1. Cấu hình kết nối Broker](#51-cấu-hình-kết-nối-broker)
   - [5.2. Danh sách các kênh truyền](#52-danh-sách-các-kênh-truyền)
   - [5.3. Nội dung dữ liệu trao đổi trên từng kênh](#53-nội-dung-dữ-liệu-trao-đổi-trên-từng-kênh)
6. [Giao Diện Node-RED Dashboard](#6-giao-diện-node-red-dashboard)
7. [Kết Quả](#7-kết-quả)
8. [Hạn Chế Hiện Tại & Hướng Phát Triển](#8-hạn-chế-hiện-tại--hướng-phát-triển)
   - [8.1. Hạn chế hiện tại](#81-hạn-chế-hiện-tại)
   - [8.2. Hướng phát triển](#82-hướng-phát-triển)

---

## 1. Đặt Bài Toán & Mục Tiêu Đề Tài

Tại các trung tâm thương mại, bệnh viện và tòa nhà văn phòng ở đô thị, việc tìm chỗ đỗ xe thủ công gây lãng phí thời gian, nhiên liệu và dễ dẫn đến ùn tắc cục bộ. Các bãi xe truyền thống tồn tại ba điểm nghẽn lớn:

- **Thiếu dữ liệu thời gian thực:** Tài xế không biết bãi còn bao nhiêu ô trống trước khi vào cổng.
- **Không kiểm soát được chỗ đặt trước:** Dễ xảy ra tình trạng xe khác chiếm chỗ đã đăng ký mà hệ thống không cảnh báo được.
- **Ứng phó cháy nổ thụ động:** Barrier cố định và thiếu cơ chế xả trạm tự động làm chậm thoát hiểm khi có hỏa hoạn.

**Mục tiêu đề tài:** Thiết kế và triển khai hoàn chỉnh mô hình bãi đỗ xe thông minh 2 ô đỗ (có khả năng mở rộng) dựa trên vi điều khiển ESP32 và giao thức MQTT, kết hợp:

- Xác thực kép thẻ từ RFID (cho khách vãng lai) và mã PIN 4 số gửi tự động qua Gmail (cho khách đặt trước).
- Giám sát trạng thái từng ô đỗ theo thời gian thực qua cảm biến siêu âm HC-SR04 và đèn LED RGB KY-009.
- Cảnh báo đỗ sai vị trí và xả trạm khẩn cấp tự động khi cảm biến lửa phát hiện tia lửa.
- Giám sát, thống kê, đặt chỗ trước và điều khiển cổng trực tiếp trên giao diện Node-RED Dashboard.

---

## 2. Tính Sáng Tạo & Điểm Mới

1. **Xác thực kép tại cổng (RFID + PIN 4 số qua Gmail):**
   - **Khách vãng lai:** Sử dụng 2 đầu đọc RFID RC522 tách biệt cổng VÀO/RA dùng chung bus SPI, chống quẹt trùng thẻ đang ở trong bãi và chặn vào khi hết chỗ trống.
   - **Khách đặt chỗ trước:** Đăng ký bằng biển số xe, chọn ô đỗ (Slot 1/2), thời gian giữ chỗ và địa chỉ Gmail bất kỳ. Node-RED tự động sinh mã PIN 4 số, đồng bộ xuống ESP32 qua MQTT và gửi email xác nhận tự động qua SMTP Gmail.
2. **Giám sát ô đỗ bằng HC-SR04 & LED RGB KY-009 3 trạng thái:**
   - **Xanh lá:** Ô đỗ trống, sẵn sàng nhận xe hoặc đặt trước.
   - **Vàng:** Ô đỗ đang được giữ chỗ trước và đếm ngược thời gian hết hạn.
   - **Đỏ:** Ô đỗ đã có xe (khoảng cách đo được dưới 10 cm).
3. **Đặt chỗ linh hoạt có tự động hủy quá hạn:** Ô đỗ được giữ theo thời gian khách đã đăng ký (mặc định 120 giây). Nếu hết giờ mà chủ xe chưa nhập PIN vào bãi, ESP32 tự động trả ô về trạng thái trống, chuyển đèn LED về xanh lá và đồng bộ lên Dashboard.
4. **Chống chiếm chỗ sai quy định (Anti-Poaching Protection):** Nếu có xe đỗ vào ô đang được đặt trước mà chưa xác thực mã PIN hợp lệ tại cổng VÀO, còi Buzzer phát cảnh báo 3 tiếng, màn hình LCD báo sai chỗ kèm số thứ tự ô và gửi cảnh báo vi phạm tức thời lên Dashboard.
5. **Chế độ Xả trạm khẩn cấp (Smart Evacuation Mode):** Sử dụng cảm biến lửa hồng ngoại có lọc nhiễu phần mềm (kiểm tra mỗi 0,3 giây, phải phát hiện lửa liên tiếp 3 lần — khoảng 0,9 giây — mới kích hoạt báo cháy). Khi xác nhận có lửa hoặc bấm nút khẩn cấp trên Dashboard:
   - Cả 2 thanh chắn Barrier tự động mở lên góc 90° để giải phóng phương tiện.
   - Còi Buzzer hú ngắt quãng liên tục theo chu kỳ 0,25 giây.
   - Màn hình LCD chuyển sang thông báo báo cháy và xả trạm khẩn cấp, đồng thời Dashboard bật băng rôn và cửa sổ cảnh báo đỏ.
   - Tự động duy trì hoặc kích hoạt lại báo động nếu ngọn lửa chưa được dập hẳn.

---

## 3. Kiến Trúc Hệ Thống & Sơ Đồ Kết Nối

### 3.1. Sơ đồ khối hệ thống

```mermaid
flowchart TB
    subgraph INPUT["Đầu vào / Cảm biến"]
        R1["RFID RC522 - Cổng VÀO (SPI, SS=5)"]
        R2["RFID RC522 - Cổng RA (SPI, SS=15)"]
        U1["HC-SR04 Slot 1 (Trig=13, Echo=34)"]
        U2["HC-SR04 Slot 2 (Trig=14, Echo=35)"]
        FL["Cảm biến lửa LM393 (DO=27)"]
    end

    MCU["Vi điều khiển trung tâm<br/>ESP32 DevKit V1 (Wi-Fi 2.4GHz)"]

    subgraph OUTPUT["Thiết bị thực thi & Hiển thị"]
        SV1["Servo SG90 Cổng VÀO (PWM=25)"]
        SV2["Servo SG90 Cổng RA (PWM=26)"]
        L1["LED RGB KY-009 Slot 1 (16, 17)"]
        L2["LED RGB KY-009 Slot 2 (33, 32)"]
        LCD["LCD 1602 I2C (SDA=21, SCL=22)"]
        BZ["Buzzer cảnh báo (GPIO 12)"]
    end

    BROKER["MQTT Broker<br/>broker.emqx.io:1883"]
    NR["Node-RED Server<br/>(Xử lý luồng & Sinh mã PIN)"]
    UI["Node-RED Dashboard (/ui)<br/>Máy tính / Điện thoại"]
    MAIL["Gmail SMTP (smtp.gmail.com:465)<br/>Gửi mã PIN tới email khách hàng"]

    INPUT --> MCU
    MCU --> OUTPUT
    MCU <-->|"JSON qua Wi-Fi/MQTT"| BROKER
    BROKER <-->|"Subscribe / Publish"| NR
    NR <--> UI
    NR -->|"node-red-node-email"| MAIL
```

### 3.2. Sơ đồ chân kết nối chi tiết (Pinout)

| Linh kiện | Loại | Chân ESP32 kết nối | Chức năng / Ghi chú |
| :--- | :--- | :--- | :--- |
| **ESP32 DevKit V1** | Vi điều khiển | — | Bộ xử lý trung tâm, kết nối Wi-Fi **2.4GHz** & MQTT |
| **RFID RC522 (IN)** | Đầu đọc thẻ | `SCK: 18`, `MISO: 19`, `MOSI: 23`, `RST: 4`, **`SS/SDA: 5`** | Quẹt thẻ khách vãng lai cổng VÀO |
| **RFID RC522 (OUT)** | Đầu đọc thẻ | `SCK: 18`, `MISO: 19`, `MOSI: 23`, `RST: 4`, **`SS/SDA: 15`** | Quẹt thẻ khách vãng lai cổng RA |
| **HC-SR04 (Slot 1)** | Cảm biến siêu âm | `TRIG: 13`, `ECHO: 34` | Phát hiện xe tại Slot 1 (ngưỡng `< 10 cm`) |
| **HC-SR04 (Slot 2)** | Cảm biến siêu âm | `TRIG: 14`, `ECHO: 35` | Phát hiện xe tại Slot 2 (ngưỡng `< 10 cm`) |
| **Cảm biến lửa** | Cảm biến hồng ngoại | `VCC: 3.3V`, `GND: GND`, **`DO: 27`** *(bỏ trống `AO`)* | Phát hiện tia lửa (kích mức `LOW`, `INPUT_PULLUP`) |
| **KY-009 RGB (Slot 1)** | LED RGB 3 trạng thái | `R: 16`, `G: 17`, `GND: GND` | Báo trạng thái Slot 1 (Xanh / Vàng / Đỏ) |
| **KY-009 RGB (Slot 2)** | LED RGB 3 trạng thái | `R: 33`, `G: 32`, `GND: GND` | Báo trạng thái Slot 2 (Xanh / Vàng / Đỏ) |
| **Servo SG90 (IN)** | Động cơ Servo | `PWM: 25` | Barrier cổng VÀO (`Đóng: 0°` · `Mở: 90°`) |
| **Servo SG90 (OUT)** | Động cơ Servo | `PWM: 26` | Barrier cổng RA (`Đóng: 180°` · `Mở: 90°`) |
| **LCD 1602 I2C** | Màn hình hiển thị | `SDA: 21`, `SCL: 22` | Hiển thị số xe, trạng thái lửa, thông báo thẻ/PIN (địa chỉ `0x27` hoặc `0x3F`) |
| **Buzzer** | Còi báo | `Pin: 12` | Tiếng bíp xác thực, cảnh báo đỗ sai & hú báo cháy |

### 3.3. Thay đổi về linh kiện

- **Cảm biến lửa vs DHT11:** Hệ thống bản mới đã thay cảm biến nhiệt độ DHT11 cũ bằng module cảm biến lửa trên chân `GPIO 27` để phản ứng tức thời hơn khi mô phỏng cháy bằng bật lửa.

  
- Thay DHT11 thành cảm biến lửa vì chờ DHT11 đạt đến ngưỡng nhiệt độ báo cháy sẽ mất một khoảng thời gian nhất định, thay vào đó cảm biến lửa có thể phát hiện ngọn lửa ngay tức thì. Vì vậy sử dụng cảm biến lửa sẽ an toàn hơn.

---

## 4. Thư Viện Hình Ảnh Linh Kiện

| 1. ESP32 DevKit V1 | 2. RFID RC522 | 3. HC-SR04 | 4. Cảm biến lửa |
| :---: | :---: | :---: | :---: |
| <img width="100%" src="https://github.com/user-attachments/assets/6c3218fa-9bf8-40f7-a460-95329e9f7be1" alt="ESP32 DevKit V1" /> | <img width="100%" src="https://github.com/user-attachments/assets/d34d79f6-f44f-48aa-87a5-9f69e9fb5c1e" alt="RFID RC522" /> | <img width="100%" src="https://github.com/user-attachments/assets/af1ace36-b7ef-4aa8-9838-ff1983bd36ef" alt="HC-SR04" /> | <img width="100%" src="https://github.com/user-attachments/assets/19523dd3-4eb1-4108-a818-53688c3157b9" /> |

| 5. Module LED RGB KY-009 | 6. Servo SG90 | 7. LCD 1602 I2C | 8. Buzzer cảnh báo |
| :---: | :---: | :---: | :---: |
| <img width="100%" src="https://github.com/user-attachments/assets/36558aff-7b20-4271-83fc-7265cd71a886" alt="Module LED RGB" /> | <img width="100%" src="https://github.com/user-attachments/assets/d47ab87e-b3ff-437a-8ab5-c6640e55371b" alt="Servo SG90" /> | <img width="100%" src="https://github.com/user-attachments/assets/f18101f2-e105-4c1a-b39e-5cfd38cf8b1e" alt="LCD 1602 I2C" /> | <img width="100%" src="https://github.com/user-attachments/assets/4630b5b6-5509-4ce8-8792-2f8421c9caf1" alt="Buzzer cảnh báo" /> |

- Ngoài các linh kiện trên, hệ thống còn sử dụng bộ nguồn ngoài (adapter 5V/2A) để cung cấp dòng điện ổn định và tránh tình trạng sụt áp khi vận hành.

  
---


## 5. Giao Thức MQTT & Trao Đổi Dữ Liệu

<img width="494" height="529" alt="image" src="https://github.com/user-attachments/assets/ffbefe48-2552-4ec8-8d9b-5f429ae0fa47" />


### 5.1. Cấu hình kết nối Broker

- **Địa chỉ máy chủ (Broker):** broker.emqx.io
- **Cổng kết nối (Port):** 1883 
- **Định danh thiết bị:** Tự động sinh duy nhất theo địa chỉ MAC của từng bo mạch ESP32 để tránh xung đột phiên kết nối
- **Bộ nhớ đệm gói tin:** Mở rộng lên 512 byte để đảm bảo truyền trọn vẹn dữ liệu trạng thái mà không bị cắt hoặc mất tin

### 5.2. Danh sách các kênh truyền

| Kênh truyền (Topic) | Chiều (từ phía ESP32) | Chức năng |
| :--- | :---: | :--- |
| smartpark/slots/status | Gửi lên | Cập nhật trạng thái toàn bãi xe mỗi 5 giây và ngay khi có thay đổi |
| smartpark/barrier/cmd | Nhận về | Nhận lệnh đóng hoặc mở thanh chắn thủ công từ giao diện quản lý |
| smartpark/reservation | Nhận về | Nhận yêu cầu đặt giữ chỗ kèm biển số, mã PIN hoặc hủy giữ chỗ |
| smartpark/pin | Nhận về | Nhận mã PIN 4 số từ người dùng để xác thực mở cổng vào và ra |
| smartpark/alert | Gửi và nhận | Trao đổi cảnh báo sự cố khẩn cấp, vi phạm đỗ xe và lệnh bật/tắt xả trạm |

### 5.3. Nội dung dữ liệu trao đổi trên từng kênh

- Các bản tin được đóng gói trong ([flows.json](./node-red/flows.json)) gồm các nhóm thông tin sau:

#### Cập nhật trạng thái bãi xe (smartpark/slots/status)

- **Trạng thái từng ô đỗ:** Ghi nhận ô số 1 và ô số 2 đang trống, đã đặt trước hay đã có xe đỗ.
- **Thông tin giữ chỗ:** Lưu biển số xe và mã PIN đang gắn với ô được đặt trước (để trống nếu không có lượt đặt).
- **Thống kê sức chứa:** Tổng số ô của bãi và số ô hiện còn trống để hiển thị nhanh trên giao diện.
- **Cảm biến lửa:** Báo trạng thái an toàn hoặc đang phát hiện tia lửa tại bãi xe.
- **Bộ đếm lượt xe:** Tổng hợp số lượt xe đã vào và đã ra khỏi bãi.
- **Chế độ khẩn cấp:** Cho biết hệ thống đang vận hành bình thường hay đang trong trạng thái xả trạm báo cháy.
- **Lượt xác thực gần nhất:** Lưu mã thẻ RFID hoặc mã PIN vừa sử dụng cùng thông tin cổng vào/ra tương ứng.

#### Điều khiển thanh chắn thủ công (smartpark/barrier/cmd)

- **Cổng điều khiển:** Chỉ định thao tác cho cổng vào, cổng ra hoặc đồng thời cả hai cổng.
- **Lệnh thao tác:** Mở hoặc đóng thanh chắn; thanh chắn giữ nguyên vị trí cho tới khi nhận được lệnh tiếp theo từ giao diện quản lý.

#### Đặt chỗ và hủy giữ chỗ (smartpark/reservation)

- **Loại yêu cầu:** Đăng ký giữ chỗ mới hoặc hủy lượt giữ chỗ đang chờ.
- **Vị trí ô đỗ:** Chọn ô số 1 hoặc ô số 2 trong bãi.
- **Thông tin xác nhận:** Biển số xe và mã PIN 4 số được sinh tự động để gửi qua email khách hàng.
- **Thời gian giữ chỗ:** Thời lượng chờ tính bằng giây; hết thời hạn mà xe chưa vào bãi thì hệ thống tự hủy và trả ô về trạng thái trống.

#### Xác thực mở cổng bằng mã PIN (smartpark/pin)

- **Cổng xác thực:** Xác định yêu cầu mở cổng vào (nhận xe đặt trước) hoặc cổng ra (hoàn tất lượt gửi và giải phóng ô đỗ).
- **Mã xác nhận:** Chuỗi 4 chữ số người dùng nhập theo email đã nhận khi đặt chỗ.

#### Cảnh báo sự cố và chế độ khẩn cấp (smartpark/alert)

- **Chiều từ ESP32 gửi lên:** Thông báo kèm nội dung chi tiết khi phát hiện tia lửa báo cháy, khi có xe chiếm vào ô đã đặt trước mà chưa xác thực mã PIN (kèm số thứ tự ô), hoặc khi người dùng nhập sai mã PIN, mã đã hết hạn, mã đã dùng để vào bãi hay chưa vào bãi đã yêu cầu ra.
- **Chiều từ Node-RED gửi xuống:** Lệnh bật chế độ xả trạm khẩn cấp (mở đồng loạt cả hai cổng và hú còi liên tục) hoặc lệnh tắt báo động để đưa hệ thống về trạng thái vận hành bình thường.

## 6. Giao Diện Node-RED Dashboard

Dashboard (`/ui`) được chia thành 5 khu vực trực quan, tương thích cả máy tính lẫn điện thoại:

| Khu vực | Chức năng chính |
| :--- | :--- |
| **1. Sơ đồ bãi xe Real-time** | Thẻ trực quan Slot 1 & Slot 2 đổi màu theo trạng thái (Xanh: `TRỐNG`, Vàng: `ĐÃ ĐẶT TRƯỚC` kèm biển số + PIN, Đỏ: `CÓ XE`), kèm banner cảnh báo đỏ khi xả trạm khẩn cấp. |
| **2. Thống kê & An toàn** | Hiển thị trạng thái **Cảm biến lửa** (`An toàn` màu xanh / `PHÁT HIỆN LỬA!` màu đỏ), số chỗ trống (`free / 2`) và tổng lượt xe `Vào | Ra`. |
| **3. Đặt chỗ trước (Gửi Mã PIN qua Gmail)** | Form nhập Biển số xe, Slot (1/2), Thời gian giữ chỗ (giây), Email nhận mã PIN; tự hiển thị vé vừa cấp; có nút **Hủy đặt Slot 1 / Slot 2**. |
| **4. Nhập Mã PIN Mở Cổng** | Ô nhập mã PIN 4 số kèm 2 nút **Mở Cổng VÀO (IN)** / **Mở Cổng RA (OUT)**, hiển thị mã xác thực và chi tiết lượt gần nhất. |
| **5. Điều khiển Cổng & Khẩn cấp** | 4 nút mở/đóng thủ công từng cổng (giữ nguyên trạng thái) và 2 nút **XẢ TRẠM KHẨN CẤP** / **Tắt Báo Động**, kết hợp popup thông báo (`ui_toast`) khi có vi phạm/sự cố. |

---

## 7. Kết quả 

### 1. Mô hình sau khi hoàn thành

https://github.com/user-attachments/assets/fc5a18ea-9feb-4600-b95f-bd9be9d0799c

### 2. Giao diện dashboard

<img width="1366" height="642" alt="image" src="https://github.com/user-attachments/assets/939bc7e0-053e-4431-9ceb-1cf77c21857d" />


### 3. Xe vào/ra bằng RFID

- **Thao tác:** Quẹt thẻ tại RC522 IN → đặt vật trước HC-SR04 → quẹt tại RC522 OUT.
- **Kết quả kỳ vọng:** Bíp 1 tiếng, Servo IN mở `5 s`, Slot đổi sang Đỏ trên LED & Web; khi ra Servo OUT mở `5 s` và trả về Xanh.

**Video demo:**

https://github.com/user-attachments/assets/805dd9b7-bcbd-437a-8fc9-d0cfafcc0bed

---

### 4. Chặn vào khi quẹt trùng thẻ

- **Thao tác:** Quẹt cùng 1 thẻ 2 lần liên tiếp ở cổng IN.
- **Kết quả kỳ vọng:** Còi báo 3 tiếng, LCD hiện `Loi: Xe da vao!`, cổng không mở.

**Video demo:**

https://github.com/user-attachments/assets/6f2211d9-458a-43a4-9dfa-452874bc72a8

---

### 5. Đặt chỗ & gửi mã PIN qua Gmail

- **Thao tác:** Nhập biển số, Slot 1, thời gian giữ chỗ `120 s`, Gmail bất kỳ → bấm **Đặt chỗ & Gửi PIN**.
- **Kết quả kỳ vọng:** Slot 1 đổi Vàng trên LED & Dashboard; nhận đúng email chứa mã PIN 4 số (kiểm tra cả Spam lần đầu).

**Video demo:**

https://github.com/user-attachments/assets/861fafcc-8dc3-4fb9-b49d-cf118b623381

---

### 6. Nhập PIN mở cổng IN / OUT

- **Thao tác:** Nhập mã PIN hợp lệ vào mục 4 → bấm **Mở Cổng VÀO (IN)** (và sau đó **Mở Cổng RA (OUT)**).
- **Kết quả kỳ vọng:** Bíp gọn, Servo nâng dứt khoát đủ **`5 s`** không rung/giật, không tự đóng sớm; lúc OUT ô trở về Xanh.

**Video demo:**

https://github.com/user-attachments/assets/07070930-3c8e-4722-ab76-b6f1e7edff2c

- **Khi nhập sai mã pin:**
**Video demo:**

https://github.com/user-attachments/assets/6cf4135a-fd92-41e6-9da7-fde02541b8bf

---

### 7. Tự động hủy đặt chỗ quá hạn

- **Thao tác:** Đặt chỗ với `duration = 10` giây và không nhập PIN.
- **Kết quả kỳ vọng:** Sau `10 s`, LED Slot tắt vàng về xanh lá, Dashboard tự chuyển về `TRỐNG`.

**Video demo:**

https://github.com/user-attachments/assets/85c418a0-6f62-4fd7-bfcf-5970b68e3eea

---

### 8. Chống đỗ sai vị trí (Anti-Poaching)

- **Thao tác:** Đặt Slot 1 nhưng đưa xe vào chắn HC-SR04 Slot 1 khi chưa nhập PIN.
- **Kết quả kỳ vọng:** Còi kêu 3 tiếng, LCD hiện `SAI CHO SLOT 1`, Dashboard hiện popup đỏ `VI PHẠM ĐỖ XE`.

**Video demo:**

https://github.com/user-attachments/assets/43220633-8c64-4532-9879-95c02ddfc8ce

---

### 9. Báo cháy & Xả trạm khẩn cấp

- **Thao tác:** Đưa bật lửa cách cảm biến lửa `10–20 cm` trong hơn `1 s`.
- **Kết quả kỳ vọng:** 2 Servo đồng loạt mở `90°`, còi hú liên tục, LCD hiện `!! BAO CHAY !!`, Web hiện `PHÁT HIỆN LỬA!` + banner đỏ.

**Video demo:**

https://github.com/user-attachments/assets/30a49aad-b7ab-4da3-b391-dfef80810c76

---

### 10. Khôi phục sau báo cháy

- **Thao tác:** Dập tắt lửa → bấm **Tắt Báo Động** trên Dashboard.
- **Kết quả kỳ vọng:** Còi tắt, 2 cổng đóng lại, LCD & Dashboard trở về trạng thái bình thường.

**Video demo:**

https://github.com/user-attachments/assets/9f05002b-ad00-453a-a79b-cd3ec5308ae1

---

### 11. Các nút bấm chủ động
- **Thao tác:** Có thể chủ động bật tắt dào chắn trên dashboard.

**Video demo:**

https://github.com/user-attachments/assets/c0f768c2-dfda-43fa-a103-10d4e77dd332

---

## 8. Hạn Chế Hiện Tại & Hướng Phát Triển

### 8.1. Hạn chế hiện tại

- **Quy mô mô hình còn nhỏ:** Hệ thống mới triển khai trên 2 ô đỗ xe với một cặp cổng vào và ra duy nhất
- **Bảo mật kết nối MQTT chưa cao:** Hệ thống đang sử dụng máy chủ MQTT công cộng (broker.emqx.io, cổng 1883) không mã hóa và không yêu cầu tài khoản xác thực, nên có nguy cơ trùng tên kênh truyền hoặc bị thiết bị lạ gửi lệnh điều khiển trái phép.
- **Lưu trữ dữ liệu mang tính tạm thời:** Danh sách xe trong bãi, thông tin đặt chỗ và bộ đếm lượt ra/vào hiện chỉ lưu trên bộ nhớ tạm của vi điều khiển nên sẽ bị mất khi ngắt nguồn hoặc khởi động lại hệ thống; chưa hỗ trợ tra cứu lịch sử gửi xe.
- **Thiếu bàn phím vật lý và cảm biến chống kẹt tại cổng:** Việc nhập mã PIN hiện thực hiện trực tiếp trên giao diện Dashboard thay vì bàn phím cứng đặt ngay tại cổng vào và cổng ra; ngoài ra, thanh chắn đóng tự động sau 5 giây chưa có cảm biến vật cản bên dưới nên có thể hạ trúng khi xe di chuyển chậm.
- **Giới hạn của cảm biến lửa đơn lẻ và nguồn dự phòng:** Cảm biến lửa hồng ngoại chỉ nhận diện được tia lửa hở trong tầm ngắn và dễ bị nhiễu bởi ánh sáng mạnh hoặc nắng gắt, chưa phát hiện sớm được khói hay sự gia tăng nhiệt độ âm ỉ trước khi bùng cháy; dù đã trang bị bộ nguồn ngoài 5V/2A ổn định, hệ thống vẫn chưa có nguồn điện dự phòng khi mất điện lưới.
- **Chưa tự động hóa khâu đối chiếu biển số và tính phí:** Biển số xe mới chỉ nhập thủ công để ghi chú kèm lượt đặt chỗ, chưa có cơ chế tự động kiểm tra xe vào đúng biển số đã đăng ký hay tính tiền gửi xe theo thời gian thực.

### 8.2. Hướng phát triển

- **Nâng cấp bảo mật và máy chủ MQTT riêng:** Chuyển sang máy chủ MQTT có xác thực tài khoản và mã hóa TLS (như HiveMQ Cloud hoặc EMQX tự triển khai), đồng thời bổ sung tiền tố định danh riêng cho từng kênh truyền dữ liệu.
- **Tích hợp cơ sở dữ liệu và tính phí tự động:** Kết nối hệ thống với cơ sở dữ liệu (như SQLite, MongoDB hoặc Google Sheets) để lưu trữ bền vững lịch sử xe vào/ra, thông tin đặt trước, tự động tính cước theo thời lượng gửi xe và xuất báo cáo doanh thu.
- **Hoàn thiện an toàn phần cứng tại cổng:** Bổ sung bàn phím ma trận để khách nhập mã PIN trực tiếp tại làn xe, lắp thêm cảm biến hồng ngoại chống kẹt dưới thanh chắn trước khi tự động đóng và tích hợp bộ lưu điện dự phòng nhằm duy trì hoạt động khi mất điện.
- **Kết hợp đa cảm biến báo cháy và cảnh báo đa kênh:** Phối hợp cảm biến lửa hiện có với cảm biến khói/khí gas và cảm biến nhiệt độ để phát hiện sớm nguy cơ hỏa hoạn đồng thời giảm báo động giả; mở rộng kênh gửi cảnh báo khẩn cấp qua email, thông báo đẩy hoặc Telegram cho ban quản lý.
- **Nhận diện biển số tự động và mở rộng quy mô:** Tích hợp camera (như ESP32-CAM hoặc camera IP kết hợp mô hình nhận diện biển số) để tự động đối chiếu với biển số đã đặt trước và mở cổng; thiết kế hệ thống theo mô hình nhiều nút vi điều khiển để quản lý nhiều khu vực hoặc nhiều tầng đỗ.
- **Phát triển ứng dụng di động và thanh toán không tiền mặt:** Xây dựng ứng dụng di động hiển thị sơ đồ chỉ dẫn tới ô trống, đếm ngược thời gian giữ chỗ và tích hợp thanh toán trực tuyến trước khi xe rời bãi.

---
