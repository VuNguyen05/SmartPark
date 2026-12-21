#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <SPI.h>
#include <MFRC522.h>
#include <ESP32Servo.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// 0. CẤU HÌNH WI-FI & MQTT
const char* WIFI_SSID   = "Anh Hoa";
const char* WIFI_PASS   = "66668888";
const char* MQTT_BROKER = "broker.emqx.io";
const int   MQTT_PORT   = 1883;

const char* TOPIC_STATUS  = "smartpark/slots/status";
const char* TOPIC_BARRIER = "smartpark/barrier/cmd";
const char* TOPIC_RESERVE = "smartpark/reservation";
const char* TOPIC_PIN     = "smartpark/pin";
const char* TOPIC_ALERT   = "smartpark/alert";


// 1. ĐỊNH NGHĨA CHÂN KẾT NỐI
#define RST_PIN          4
#define SS_IN_PIN        5
#define SS_OUT_PIN       15
#define BUZZER_PIN       12
#define FLAME_PIN        27
#define FLAME_DETECTED   LOW   
#define TRIG_1_PIN       13
#define ECHO_1_PIN       34  
#define TRIG_2_PIN       14
#define ECHO_2_PIN       35  
#define LED1_R_PIN       16
#define LED1_G_PIN       17
#define LED2_R_PIN       33
#define LED2_G_PIN       32
#define SERVO_IN_PIN     25
#define SERVO_OUT_PIN    26
#define SERVO_IN_CLOSE   0
#define SERVO_IN_OPEN    90
#define SERVO_OUT_CLOSE  180
#define SERVO_OUT_OPEN   90


// 2. KHỞI TẠO ĐỐI TƯỢNG VÀ BIẾN TOÀN CỤC
WiFiClient espClient;
PubSubClient mqtt(espClient);
MFRC522 rfidIn(SS_IN_PIN, RST_PIN);
MFRC522 rfidOut(SS_OUT_PIN, RST_PIN);
Servo servoIn;
Servo servoOut;
LiquidCrystal_I2C lcd(0x27, 16, 2); 

enum SlotState { EMPTY, RESERVED, OCCUPIED };

struct ParkingSlot {
  SlotState state = EMPTY;
  String reservedPlate = "";
  String reservedPin = "";
  unsigned long reserveExpireTime = 0;
  bool authorizedEntry = false;
  bool poachingAlerted = false;
};

ParkingSlot slots[2];

const int MAX_CARS = 10;
String parkedCars[MAX_CARS];
int currentCars = 0;
int totalEntries = 0;
int totalExits = 0;
bool flameDetected = false;
bool emergencyMode = false;

String lastScannedUid = "Chua quet";
String lastScanGate   = "---";

// Biến quản lý thời gian đa nhiệm (Non-blocking)
unsigned long lastSensorRead = 0;
unsigned long lastFlameRead = 0;
unsigned long lastMqttPublish = 0;
unsigned long lastMqttReconnect = 0;
unsigned long servoInOpenTime = 0;
unsigned long servoOutOpenTime = 0;
unsigned long lcdMessageClearTime = 0;
unsigned long lastBuzzerToggle = 0;

bool isServoInOpen = false;
bool isServoOutOpen = false;
bool isShowingMessage = false;
bool buzzerState = false;
int flameHitCount = 0;

const int SERVO_OPEN_DURATION = 5000;  
const int CAR_DETECT_CM = 10;          
const int FLAME_DEBOUNCE_COUNT = 3;   


// 3. CÁC HÀM XỬ LÝ CHỨC NĂNG
void beepSuccess() {
  digitalWrite(BUZZER_PIN, HIGH);
  delay(150);
  digitalWrite(BUZZER_PIN, LOW);
}

void beepAlarm() {
  for (int i = 0; i < 3; i++) {
    digitalWrite(BUZZER_PIN, HIGH);
    delay(100);
    digitalWrite(BUZZER_PIN, LOW);
    delay(100);
  }
}

String stateToString(SlotState s) {
  if (s == OCCUPIED) return "OCCUPIED";
  if (s == RESERVED) return "RESERVED";
  return "EMPTY";
}

String getCardUID(byte *buffer, byte bufferSize) {
  String uidStr = "";
  for (byte i = 0; i < bufferSize; i++) {
    if (buffer[i] < 0x10) uidStr += "0";
    uidStr += String(buffer[i], HEX);
  }
  uidStr.toUpperCase();
  return uidStr;
}

bool isCarParked(String id) {
  for (int i = 0; i < MAX_CARS; i++) {
    if (parkedCars[i] == id) return true;
  }
  return false;
}

bool parkCar(String id) {
  for (int i = 0; i < MAX_CARS; i++) {
    if (parkedCars[i] == "") {
      parkedCars[i] = id;
      currentCars++;
      totalEntries++;
      return true;
    }
  }
  return false;
}

void removeCar(String id) {
  for (int i = 0; i < MAX_CARS; i++) {
    if (parkedCars[i] == id) {
      parkedCars[i] = "";
      currentCars--;
      totalExits++;
      break;
    }
  }
}

int countFreeSlots() {
  int freeCount = 0;
  for (int i = 0; i < 2; i++) {
    if (slots[i].state == EMPTY) freeCount++;
  }
  return freeCount;
}

long measureDistanceCm(int trigPin, int echoPin) {
  digitalWrite(trigPin, LOW);
  delayMicroseconds(2);
  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin, LOW);
  long duration = pulseIn(echoPin, HIGH, 25000);
  if (duration == 0) return 999;
  return duration * 0.034 / 2;
}

void updateSlotLED(int slotId) {
  int idx = slotId - 1;
  int rPin = (slotId == 1) ? LED1_R_PIN : LED2_R_PIN;
  int gPin = (slotId == 1) ? LED1_G_PIN : LED2_G_PIN;

  if (slots[idx].state == EMPTY) {
    digitalWrite(rPin, LOW);
    digitalWrite(gPin, HIGH);
  } else if (slots[idx].state == RESERVED) {
    digitalWrite(rPin, HIGH);
    digitalWrite(gPin, HIGH);
  } else {
    digitalWrite(rPin, HIGH);
    digitalWrite(gPin, LOW);
  }
}

void updateLcdBaseInfo() {
  lcd.setCursor(0, 0);
  if (emergencyMode) {
    lcd.print("!! BAO CHAY !!  ");
    return;
  }
  String line = "Xe:" + String(currentCars) + "/" + String(MAX_CARS) + (flameDetected ? " LUA:CO" : " LUA:OK");
  while (line.length() < 16) line += " ";
  lcd.print(line.substring(0, 16));
}

void showLcdMessage(String msg) {
  lcd.setCursor(0, 1);
  lcd.print("                ");
  lcd.setCursor(0, 1);
  lcd.print(msg.substring(0, 16));
  isShowingMessage = true;
  lcdMessageClearTime = millis();
}


// 4. HÀM GIAO TIẾP MQTT
void publishAlert(const char* type, const char* msg, int slotNum = 0) {
  if (!mqtt.connected()) return;
  JsonDocument doc;
  doc["type"] = type;
  doc["message"] = msg;
  if (slotNum > 0) doc["slot"] = slotNum;
  char buffer[256];
  serializeJson(doc, buffer, sizeof(buffer));
  mqtt.publish(TOPIC_ALERT, buffer);
}

void publishStatus() {
  if (!mqtt.connected()) return;
  JsonDocument doc;
  doc["slot1"] = stateToString(slots[0].state);
  doc["slot2"] = stateToString(slots[1].state);
  doc["slot1_info"] = slots[0].reservedPlate.length() > 0 ? (slots[0].reservedPlate + " | PIN: " + slots[0].reservedPin) : "";
  doc["slot2_info"] = slots[1].reservedPlate.length() > 0 ? (slots[1].reservedPlate + " | PIN: " + slots[1].reservedPin) : "";
  doc["free"] = countFreeSlots();
  doc["total"] = 2;
  doc["flame"] = flameDetected;
  doc["entries"] = totalEntries;
  doc["exits"] = totalExits;
  doc["emergency"] = emergencyMode;
  doc["last_uid"] = lastScannedUid;
  doc["last_gate"] = lastScanGate;

  char buffer[450];
  size_t len = serializeJson(doc, buffer, sizeof(buffer));
  bool ok = mqtt.publish(TOPIC_STATUS, buffer);
  Serial.printf("PUB %s (%u bytes)\n", ok ? "OK" : "FAIL", (unsigned)len);
}

void setEmergencyMode(bool active, const char* reason) {
  emergencyMode = active;
  if (active) {
    servoIn.write(SERVO_IN_OPEN);
    servoOut.write(SERVO_OUT_OPEN);
    isServoInOpen = false;
    isServoOutOpen = false;
    updateLcdBaseInfo();
    showLcdMessage("XA TRAM KHAN CAP");
    publishAlert("FIRE", reason);
  } else {
    servoIn.write(SERVO_IN_CLOSE);
    servoOut.write(SERVO_OUT_CLOSE);
    digitalWrite(BUZZER_PIN, LOW);
    updateLcdBaseInfo();
    showLcdMessage("Da tat bao dong");
  }
  publishStatus();
}

void mqttCallback(char* topic, byte* payload, unsigned int length) {
  JsonDocument doc;
  if (deserializeJson(doc, payload, length)) return;

  String t = String(topic);

  // 1. Điều khiển Barrier thủ công từ Node-RED (Giữ nguyên trạng thái)
  if (t == TOPIC_BARRIER) {
    String gate = doc["gate"] | "";
    String action = doc["action"] | "";

    if (gate == "IN" || gate == "ALL") {
      servoIn.write(action == "OPEN" ? SERVO_IN_OPEN : SERVO_IN_CLOSE);
      isServoInOpen = false;
    }
    if (gate == "OUT" || gate == "ALL") {
      servoOut.write(action == "OPEN" ? SERVO_OUT_OPEN : SERVO_OUT_CLOSE);
      isServoOutOpen = false;
    }
    showLcdMessage("Remote: " + gate + " " + action);
  }

  // 2. Đặt chỗ trước bằng Biển số xe + Mã PIN 4 số
  else if (t == TOPIC_RESERVE) {
    int slotNum = doc["slot"] | 0;
    String action = doc["action"] | "";
    String plate = doc["plate"] | "";
    String pin = doc["pin"] | "";
    plate.toUpperCase();
    unsigned long durationSec = doc["duration"] | 120;

    if (slotNum >= 1 && slotNum <= 2) {
      int idx = slotNum - 1;
      if (action == "RESERVE" && slots[idx].state == EMPTY) {
        slots[idx].state = RESERVED;
        slots[idx].reservedPlate = plate;
        slots[idx].reservedPin = pin;
        slots[idx].reserveExpireTime = millis() + (durationSec * 1000UL);
        slots[idx].authorizedEntry = false;
        slots[idx].poachingAlerted = false;
        updateSlotLED(slotNum);
        showLcdMessage("Dat S" + String(slotNum) + " PIN:" + pin);
        publishStatus();
      } else if (action == "CANCEL" && slots[idx].state == RESERVED) {
        slots[idx].state = EMPTY;
        slots[idx].reservedPlate = "";
        slots[idx].reservedPin = "";
        slots[idx].authorizedEntry = false;
        updateSlotLED(slotNum);
        showLcdMessage("Huy dat Slot " + String(slotNum));
        publishStatus();
      }
    }
  }

  // 3. Mở cổng VÀO / RA bằng Mã PIN 4 số (Đã tách xung dòng Wi-Fi & Buzzer khỏi Servo)
  else if (t == TOPIC_PIN) {
    String gate = doc["gate"] | "";
    String pin = doc["pin"] | "";
    pin.trim();
    String pinKey = "PIN-" + pin;

    if (gate == "IN") {
      int matchedIdx = -1;
      for (int i = 0; i < 2; i++) {
        if (slots[i].state == RESERVED && slots[i].reservedPin == pin) {
          matchedIdx = i;
          break;
        }
      }

      if (isCarParked(pinKey)) {
        showLcdMessage("Loi: PIN da vao!");
        beepAlarm();
        publishAlert("INVALID_PIN", "Ma PIN nay da duoc su dung de vao bai!");
      } else if (matchedIdx != -1 && parkCar(pinKey)) {
        slots[matchedIdx].authorizedEntry = true;
        lastScannedUid = "PIN: " + pin;
        lastScanGate = "Cong VAO (" + slots[matchedIdx].reservedPlate + ")";
        showLcdMessage("IN:" + slots[matchedIdx].reservedPlate);
        updateLcdBaseInfo();

        publishStatus();
        mqtt.loop();
        beepSuccess();
        delay(150);

        if (!emergencyMode) {
          servoIn.write(SERVO_IN_OPEN);
          isServoInOpen = true;
          servoInOpenTime = millis();
        }
      } else {
        showLcdMessage("Sai/Het han PIN!");
        beepAlarm();
        publishAlert("INVALID_PIN", "Ma PIN khong hop le hoac da het han dat cho!");
      }
    }
    else if (gate == "OUT") {
      if (isCarParked(pinKey)) {
        removeCar(pinKey);
        for (int i = 0; i < 2; i++) {
          if (slots[i].reservedPin == pin) {
            slots[i].state = EMPTY;
            slots[i].reservedPlate = "";
            slots[i].reservedPin = "";
            slots[i].authorizedEntry = false;
            updateSlotLED(i + 1);
          }
        }
        lastScannedUid = "PIN: " + pin;
        lastScanGate = "Cong RA (Hop le)";
        showLcdMessage("OUT PIN:Tam biet");
        updateLcdBaseInfo();

        publishStatus();
        mqtt.loop();
        beepSuccess();
        delay(150);

        if (!emergencyMode) {
          servoOut.write(SERVO_OUT_OPEN);
          isServoOutOpen = true;
          servoOutOpenTime = millis();
        }
      } else {
        showLcdMessage("Loi: PIN chua vao");
        beepAlarm();
        publishAlert("INVALID_PIN", "Ma PIN chua check-in vao bai!");
      }
    }
  }

  // 4. Bật / Tắt chế độ Khẩn cấp từ Dashboard
  else if (t == TOPIC_ALERT) {
    String type = doc["type"] | "";
    if (type == "EMERGENCY_ON" && !emergencyMode) {
      setEmergencyMode(true, "Kich hoat xa tram tu Dashboard!");
    } else if (type == "EMERGENCY_OFF" && emergencyMode) {
      setEmergencyMode(false, "Da khoi phuc trang thai binh thuong.");
    }
  }
}

void reconnectMQTT() {
  if (WiFi.status() != WL_CONNECTED) return;
  String clientId = "SmartPark-" + WiFi.macAddress();
  if (mqtt.connect(clientId.c_str())) {
    Serial.println("MQTT CONNECTED!");
    mqtt.subscribe(TOPIC_BARRIER);
    mqtt.subscribe(TOPIC_RESERVE);
    mqtt.subscribe(TOPIC_PIN);
    mqtt.subscribe(TOPIC_ALERT);
    publishStatus();
  } else {
    Serial.print("MQTT FAIL, state=");
    Serial.println(mqtt.state());
  }
}


// 5. HÀM SETUP
void setup() {
  Serial.begin(115200);

  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);
  pinMode(FLAME_PIN, INPUT_PULLUP);
  pinMode(TRIG_1_PIN, OUTPUT);
  pinMode(ECHO_1_PIN, INPUT);
  pinMode(TRIG_2_PIN, OUTPUT);
  pinMode(ECHO_2_PIN, INPUT);
  pinMode(LED1_R_PIN, OUTPUT);
  pinMode(LED1_G_PIN, OUTPUT);
  pinMode(LED2_R_PIN, OUTPUT);
  pinMode(LED2_G_PIN, OUTPUT);

  updateSlotLED(1);
  updateSlotLED(2);

  // Khởi tạo Servo ở vị trí đóng thực tế
  servoIn.attach(SERVO_IN_PIN);
  servoOut.attach(SERVO_OUT_PIN);
  servoIn.write(SERVO_IN_CLOSE);
  servoOut.write(SERVO_OUT_CLOSE);

  SPI.begin();
  rfidIn.PCD_Init();
  rfidOut.PCD_Init();

  Wire.begin(21, 22);
  lcd.init();
  lcd.backlight();

  for (int i = 0; i < MAX_CARS; i++) parkedCars[i] = "";

  lcd.setCursor(0, 0);
  lcd.print("He thong IoT...");
  lcd.setCursor(0, 1);
  lcd.print("Connecting WiFi");

  WiFi.begin(WIFI_SSID, WIFI_PASS);
  unsigned long wifiStart = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - wifiStart < 10000) {
    delay(300);
  }

  mqtt.setServer(MQTT_BROKER, MQTT_PORT);
  mqtt.setCallback(mqttCallback);
  mqtt.setBufferSize(512); 

  digitalWrite(BUZZER_PIN, HIGH); delay(100); digitalWrite(BUZZER_PIN, LOW); delay(50);
  digitalWrite(BUZZER_PIN, HIGH); delay(100); digitalWrite(BUZZER_PIN, LOW);

  lcd.clear();
  updateLcdBaseInfo();
  showLcdMessage(WiFi.status() == WL_CONNECTED ? "WiFi OK! Ready" : "San sang! (Off)");
}


// 6. VÒNG LẶP CHÍNH (LOOP)
void loop() {
  // --- DUY TRÌ KẾT NỐI MQTT ---
  if (!mqtt.connected()) {
    if (millis() - lastMqttReconnect >= 5000) {
      lastMqttReconnect = millis();
      reconnectMQTT();
    }
  } else {
    mqtt.loop();
  }

  // --- CÒI HÚ LIÊN TỤC KHI BÁO CHÁY ---
  if (emergencyMode && (millis() - lastBuzzerToggle >= 250)) {
    lastBuzzerToggle = millis();
    buzzerState = !buzzerState;
    digitalWrite(BUZZER_PIN, buzzerState ? HIGH : LOW);
  }

  // --- TÁC VỤ 1: Đưa LCD về thông báo chờ nếu đã quá 3 giây ---
  if (!emergencyMode && isShowingMessage && (millis() - lcdMessageClearTime >= 3000)) {
    showLcdMessage("Quet the / PIN  ");
    isShowingMessage = false;
  }

  // --- TÁC VỤ 2: Tự động đóng cổng Servo sau 5s (khi quẹt thẻ hoặc nhập PIN) ---
  if (!emergencyMode) {
    if (isServoInOpen && (millis() - servoInOpenTime >= SERVO_OPEN_DURATION)) {
      servoIn.write(SERVO_IN_CLOSE);
      isServoInOpen = false;
    }
    if (isServoOutOpen && (millis() - servoOutOpenTime >= SERVO_OPEN_DURATION)) {
      servoOut.write(SERVO_OUT_CLOSE);
      isServoOutOpen = false;
    }
  }

  // --- KIỂM TRA HẾT HẠN ĐẶT CHỖ ---
  for (int i = 0; i < 2; i++) {
    if (slots[i].state == RESERVED && !slots[i].authorizedEntry && (long)(millis() - slots[i].reserveExpireTime) >= 0) {
      slots[i].state = EMPTY;
      slots[i].reservedPlate = "";
      slots[i].reservedPin = "";
      slots[i].authorizedEntry = false;
      updateSlotLED(i + 1);
      publishStatus();
    }
  }

  // --- TÁC VỤ 3: Quét cảm biến chỗ đỗ xe & Chống đỗ sai vị trí (mỗi 0.5 giây) ---
  if (millis() - lastSensorRead >= 500) {
    lastSensorRead = millis();
    long dists[2] = {
      measureDistanceCm(TRIG_1_PIN, ECHO_1_PIN),
      measureDistanceCm(TRIG_2_PIN, ECHO_2_PIN)
    };

    bool changed = false;
    for (int i = 0; i < 2; i++) {
      bool hasCar = (dists[i] < CAR_DETECT_CM);
      if (hasCar) {
        if (slots[i].state == RESERVED) {
          if (slots[i].authorizedEntry) {
            slots[i].state = OCCUPIED;
            slots[i].reservedPlate = "";
            slots[i].reservedPin = "";
            slots[i].authorizedEntry = false;
            changed = true;
          } else if (!slots[i].poachingAlerted) {
            slots[i].poachingAlerted = true;
            beepAlarm();
            showLcdMessage("SAI CHO SLOT " + String(i + 1));
            String alertMsg = "Vi pham: Xe do sai vao Slot " + String(i + 1) + "!";
            publishAlert("POACHING", alertMsg.c_str(), i + 1);
          }
        } else if (slots[i].state == EMPTY) {
          slots[i].state = OCCUPIED;
          changed = true;
        }
      } else {
        slots[i].poachingAlerted = false;
        if (slots[i].state == OCCUPIED) {
          slots[i].state = EMPTY;
          changed = true;
        }
      }
      updateSlotLED(i + 1);
    }
    if (changed) publishStatus();
  }

  // --- TÁC VỤ 4: Đọc cảm biến lửa (mỗi 0.3 giây, lọc nhiễu 3 lần liên tiếp) ---
  if (millis() - lastFlameRead >= 300) {
    lastFlameRead = millis();
    bool isFlameNow = (digitalRead(FLAME_PIN) == FLAME_DETECTED);

    if (isFlameNow) {
      if (flameHitCount < FLAME_DEBOUNCE_COUNT) flameHitCount++;
    } else {
      flameHitCount = 0;
    }

    bool confirmedFlame = (flameHitCount >= FLAME_DEBOUNCE_COUNT);
    if (confirmedFlame != flameDetected) {
      flameDetected = confirmedFlame;
      updateLcdBaseInfo();
      if (flameDetected && !emergencyMode) {
        setEmergencyMode(true, "CANH BAO CHAY! Phat hien tia lua!");
      } else {
        publishStatus();
      }
    } else if (flameDetected && !emergencyMode) {
      setEmergencyMode(true, "CANH BAO CHAY! Phat hien tia lua!");
    }
  }

  // --- ĐỒNG BỘ DỮ LIỆU ĐỊNH KỲ LÊN NODE-RED (mỗi 5 giây) ---
  if (millis() - lastMqttPublish >= 5000) {
    lastMqttPublish = millis();
    publishStatus();
  }

  // --- TÁC VỤ 5: Xử lý thẻ quẹt CỔNG VÀO (Xe vãng lai không đặt chỗ) ---
  if (rfidIn.PICC_IsNewCardPresent() && rfidIn.PICC_ReadCardSerial()) {
    String uid = getCardUID(rfidIn.uid.uidByte, rfidIn.uid.size);
    lastScannedUid = uid;

    if (isCarParked(uid)) {
      lastScanGate = "Cong VAO (Xe da o trong)";
      showLcdMessage("Loi: Xe da vao!");
      beepAlarm();
      publishStatus();
    } else if (countFreeSlots() == 0) {
      lastScanGate = "Cong VAO (Het cho trong)";
      showLcdMessage("Het cho trong!");
      beepAlarm();
      publishStatus();
    } else if (parkCar(uid)) {
      lastScanGate = "Cong VAO (The RFID)";
      showLcdMessage("IN: Moi xe vao");
      updateLcdBaseInfo();

      publishStatus();
      mqtt.loop();
      beepSuccess();
      delay(150);

      if (!emergencyMode) {
        servoIn.write(SERVO_IN_OPEN);
        isServoInOpen = true;
        servoInOpenTime = millis();
      }
    }
    rfidIn.PICC_HaltA();
    rfidIn.PCD_StopCrypto1();
  }

  // --- TÁC VỤ 6: Xử lý thẻ quẹt CỔNG RA (Xe vãng lai) ---
  if (rfidOut.PICC_IsNewCardPresent() && rfidOut.PICC_ReadCardSerial()) {
    String uid = getCardUID(rfidOut.uid.uidByte, rfidOut.uid.size);
    lastScannedUid = uid;

    if (isCarParked(uid)) {
      removeCar(uid);
      lastScanGate = "Cong RA (The RFID)";
      showLcdMessage("OUT: Tam biet!");
      updateLcdBaseInfo();

      publishStatus();
      mqtt.loop();
      beepSuccess();
      delay(150);

      if (!emergencyMode) {
        servoOut.write(SERVO_OUT_OPEN);
        isServoOutOpen = true;
        servoOutOpenTime = millis();
      }
    } else {
      lastScanGate = "Cong RA (The chua vao)";
      showLcdMessage("Loi: Xe chua vao");
      beepAlarm();
      publishStatus();
    }
    rfidOut.PICC_HaltA();
    rfidOut.PCD_StopCrypto1();
  }
}