#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <HX711.h>


// --- CAU HINH WIFI & HIVEMQ ---
const char* ssid = "Wokwi-GUEST";
const char* password = "";
const char* mqtt_server = "0694b5df33a14accb0faf487c2d69f4e.s1.eu.hivemq.cloud";
const int mqtt_port = 8883;
const char* mqtt_user = "N06_MayChoThuCungAn";
const char* mqtt_password = "Aa123456";


const char* TOPIC_TELEMETRY = "nhom06/maychoan/dulieu";
const char* TOPIC_COMMAND   = "nhom06/maychoan/lenh";
const char* TOPIC_ALERT     = "nhom06/maychoan/canhbao";


WiFiClientSecure espClient;
PubSubClient client(espClient);
HX711 scale;


// --- CAU HINH PHAN CUNG ---
const int SERVO_PIN     = 18;
const int LED_PIN       = 2;
const int HX711_DT_PIN  = 16;
const int HX711_SCK_PIN = 4;


// Wokwi Load Cell 5kg co tin hieu tho 420 / 1kg va buoc keo toi thieu 0.1kg.
// Dat 42.0 de anh xa muot dai keo 0.0 - 5.0kg thanh 0 - 50g khop voi khay.
// (Neu muon doc gram goc khong chia ty le, doi thanh 0.42).
const float HX711_SCALE = 42.0;


const int PWM_FREQ       = 50;
const int PWM_RESOLUTION = 16;
const int PWM_CHANNEL    = 0;
const int DUTY_0_DEGREE  = 1638;
const int DUTY_90_DEGREE = 4915;


// --- CAC NGUONG LOGIC ---
const float EMPTY_THRESHOLD        = 9.0;
const float FULL_THRESHOLD         = 50.0;
const unsigned long MAX_FEEDING_TIME = 8000;


// --- MAY TRANG THAI & TIMER ---
enum SystemState { STATE_IDLE, STATE_FEEDING, STATE_COOLDOWN };
SystemState currentState = STATE_IDLE;


unsigned long lastPublishTime = 0;
unsigned long actionStartTime = 0;
bool isEmptyAlertSent = false;


// --- BIEN CAN LAI (HX711 + CAN AO) ---
float hx711Weight         = 0.0;
float virtualWeight       = 0.0;
float totalWeight         = 0.0;
float targetWeight        = 0.0;
float simulationIncrement = 0.5; // 0.0 = gia lap ket dong co


void setServoAngle(int angle) {
  if (angle == 0) ledcWrite(PWM_CHANNEL, DUTY_0_DEGREE);
  else if (angle == 90) ledcWrite(PWM_CHANNEL, DUTY_90_DEGREE);
}


void updateWeight() {
  if (scale.is_ready()) {
    float reading = scale.get_units(1);
    if (reading < 0.0) reading = 0.0;
    hx711Weight = reading;
  }
  totalWeight = hx711Weight + virtualWeight;
}


// --- HAM XU LY LENH TU CLOUD (DOWNLINK) ---
void mqttCallback(char* topic, byte* payload, unsigned int length) {
  String msg = "";
  for (unsigned int i = 0; i < length; i++) {
    msg += (char)payload[i];
  }


  Serial.print("[DOWNLINK] Nhan lenh tu Cloud: ");
  Serial.println(msg);


  updateWeight();


  if (String(topic) == TOPIC_COMMAND && msg.startsWith("XAHAT")) {
    if (currentState == STATE_IDLE) {
      float addAmount = 0.0;


      int colonIndex = msg.indexOf(':');
      if (colonIndex > 0) {
        addAmount = msg.substring(colonIndex + 1).toFloat();
      } else {
        addAmount = FULL_THRESHOLD - totalWeight;
      }


      if (addAmount <= 0 || totalWeight >= FULL_THRESHOLD) {
        Serial.println("[WARN] Khay da day, khong the xa them!");
        String fullWarn = "{\"weight\": " + String(totalWeight, 1) + ", \"state\": \"WARNING_FULL\"}";
        client.publish(TOPIC_ALERT, fullWarn.c_str());
        return;
      }


      targetWeight = totalWeight + addAmount;
      if (targetWeight > FULL_THRESHOLD) {
        targetWeight = FULL_THRESHOLD;
        Serial.println("[INFO] So gram vuot the tich khay, cat giam chong tran.");
      }


      Serial.printf("[ACTION] Yeu cau xa them %.1fg. Muc tieu can dat: %.1fg. Dang mo van...\n", addAmount, targetWeight);
      setServoAngle(90);
      actionStartTime = millis();
      currentState = STATE_FEEDING;
    } else {
      Serial.println("[WARN] He thong dang ban, bo qua lenh.");
    }
  } else if (String(topic) == TOPIC_COMMAND && msg == "RESET") {
    virtualWeight = 0.0;
    updateWeight();
    Serial.printf("[ACTION] Meo da an het! Reset can ao ve 0 (Tong hien tai: %.1fg).\n", totalWeight);
  } else if (String(topic) == TOPIC_COMMAND && msg == "JAM") {
    simulationIncrement = (simulationIncrement > 0.0) ? 0.0 : 0.5;
    if (simulationIncrement == 0.0) {
      Serial.println("[SIM] Da BAT che do gia lap ket dong co (hat khong roi).");
    } else {
      Serial.println("[SIM] Da TAT che do gia lap ket dong co (hoat dong binh thuong).");
    }
  }
}


void reconnect() {
  if (!client.connected()) {
    Serial.print("Dang ket noi lai MQTT...");
    String clientId = "ESP32Feeder-";
    clientId += String(random(0xffff), HEX);


    if (client.connect(clientId.c_str(), mqtt_user, mqtt_password)) {
      Serial.println(" Thanh cong!");
      client.subscribe(TOPIC_COMMAND);
    } else {
      Serial.print(" That bai, ma loi=");
      Serial.print(client.state());
      Serial.println(" Thu lai o vong lap sau.");
    }
  }
}


void setup() {
  Serial.begin(115200);
  pinMode(LED_PIN, OUTPUT);


  // Khoi tao cam bien HX711
  scale.begin(HX711_DT_PIN, HX711_SCK_PIN);
  scale.set_scale(HX711_SCALE);
  //scale.tare();
  Serial.println("[SYSTEM] HX711 da khoi tao.");


  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
  }
  Serial.println("\n[SYSTEM] WiFi da ket noi.");


  espClient.setInsecure();
  client.setServer(mqtt_server, mqtt_port);
  client.setCallback(mqttCallback);


  ledcSetup(PWM_CHANNEL, PWM_FREQ, PWM_RESOLUTION);
  ledcAttachPin(SERVO_PIN, PWM_CHANNEL);
  setServoAngle(0);
}


void loop() {
  if (!client.connected()) reconnect();
  client.loop();


  unsigned long currentMillis = millis();
  updateWeight();


  // XU LY MAY TRANG THAI
  switch (currentState) {
    case STATE_IDLE:
      if (totalWeight <= EMPTY_THRESHOLD) {
        if (!isEmptyAlertSent) {
          Serial.println("[ALERT] Khay can! Gui canh bao...");
          String alertPayload = "{\"weight\": " + String(totalWeight, 1) + ", \"state\": \"EMPTY_WARNING\"}";
          client.publish(TOPIC_ALERT, alertPayload.c_str());
          isEmptyAlertSent = true;
        }
      } else {
        isEmptyAlertSent = false;
      }
      break;


    case STATE_FEEDING:
      if (totalWeight < targetWeight) {
        virtualWeight += simulationIncrement;
        totalWeight = hx711Weight + virtualWeight;
      }


      if (totalWeight >= targetWeight || currentMillis - actionStartTime >= MAX_FEEDING_TIME) {
        setServoAngle(0);
        actionStartTime = currentMillis;
        currentState = STATE_COOLDOWN;


        if (totalWeight >= targetWeight) {
          if (hx711Weight < targetWeight) {
            virtualWeight = targetWeight - hx711Weight;
          }
          totalWeight = hx711Weight + virtualWeight;
          Serial.println("[ACTION] Da dat dinh luong yeu cau. Dong van.");
        } else {
          Serial.println("[WARN] Qua thoi gian an toan. Dong van bao ve dong co.");
          String errorPayload = "{\"weight\": " + String(totalWeight, 1) + ", \"state\": \"ERROR_JAMMED\"}";
          client.publish(TOPIC_ALERT, errorPayload.c_str());
        }
      }
      break;


    case STATE_COOLDOWN:
      if (currentMillis - actionStartTime >= 3000) {
        currentState = STATE_IDLE;
      }
      break;
  }


  // UPLINK (PUBLISH TELEMETRY)
  unsigned long publishInterval = (currentState == STATE_FEEDING) ? 1000 : 5000;


  if (currentMillis - lastPublishTime >= publishInterval) {
    lastPublishTime = currentMillis;


    String stateStr = "IDLE";
    if (currentState == STATE_FEEDING) {
      stateStr = "FEEDING";
    } else if (currentState == STATE_COOLDOWN) {
      stateStr = "COOLDOWN";
    } else if (totalWeight <= EMPTY_THRESHOLD) {
      stateStr = "EMPTY_WARNING";
    }


    String payload = "{\"weight\": " + String(totalWeight, 1) + ", \"state\": \"" + stateStr + "\"}";
    client.publish(TOPIC_TELEMETRY, payload.c_str());


    digitalWrite(LED_PIN, HIGH);
    delay(50);
    digitalWrite(LED_PIN, LOW);
  }


  delay(50);
}



