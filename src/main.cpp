#include <Wire.h>
#include <U8x8lib.h>
#include <Adafruit_MPU6050.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include "config.h" 

// --- НАСТРОЙКИ СЕТИ ---
const char* ssid = WIFI_SSID; 
const char* password = WIFI_PASSWORD; 
const char* serverUrl = SERVER_URL;

// --- НАСТРОЙКИ ПИНОВ ---
#define I2C_SDA 21
#define I2C_SCL 22
const int ntcPin = 34; 
const float BETA = 3950;
const float ADC_MAX_VALUE = 4095.0; 

// --- ГЛОБАЛЬНЫЕ ОБЪЕКТЫ ---
U8X8_SSD1306_128X64_NONAME_HW_I2C u8x8(/* reset=*/ U8X8_PIN_NONE);
Adafruit_MPU6050 mpu;

// State variables
bool personDetected = false;
bool systemActive = false;
bool displayNeedsUpdate = true; // Флаг для обновления дисплея
unsigned long lastRequestTime = 0;
const long requestInterval = 5000; // Check every 5 seconds

// Переменные для хранения предыдущих значений сенсоров
float lastNtcTemp = -100;
float lastMpuTemp = -100;
float lastAccX = -100, lastAccY = -100, lastAccZ = -100;

// --- ФУНКЦИЯ ДЛЯ ПРОВЕРКИ ОБНАРУЖЕНИЯ ЧЕЛОВЕКА ---
void checkPersonDetection() {
  if (WiFi.status() == WL_CONNECTED) {
    HTTPClient http;
    http.begin(serverUrl);
    int httpCode = http.GET();

    if (httpCode == 200) {
      String payload = http.getString();
      Serial.print("Server Response: ");
      Serial.println(payload);

      JsonDocument doc;
      DeserializationError error = deserializeJson(doc, payload);
      
      if (!error) {
        if (doc["content"]["is_portrait"].is<bool>()) {
          bool newPersonStatus = doc["content"]["is_portrait"];
          Serial.print("Person detected: ");
          Serial.println(newPersonStatus ? "YES" : "NO");
          
          if (newPersonStatus != personDetected) {
            personDetected = newPersonStatus;
            systemActive = personDetected;
            displayNeedsUpdate = true; // Данные изменились - нужно обновить дисплей
            
            if (systemActive) {
              Serial.println("=== SYSTEM ACTIVATED ===");
            } else {
              Serial.println("=== SYSTEM STANDBY ===");
            }
          }
        } else {
          Serial.println("JSON missing 'is_portrait' field");
        }
      } else {
        Serial.print("JSON parsing failed: ");
        Serial.println(error.c_str());
      }
    } else {
      Serial.printf("HTTP GET failed, error: %s\n", http.errorToString(httpCode).c_str());
    }
    http.end();
  } else {
    Serial.println("WiFi not connected");
  }
}

// --- ФУНКЦИЯ ОТОБРАЖЕНИЯ РЕЖИМА АКТИВНОСТИ ---
void displayActiveMode() {
  u8x8.clearDisplay();
  u8x8.setCursor(0, 0);
  u8x8.print("PERSON DETECTED");
  
  u8x8.setCursor(0, 2);
  u8x8.print("T(NTC): ");
  u8x8.print(lastNtcTemp, 1);
  u8x8.print("C");

  u8x8.setCursor(0, 3);
  u8x8.print("T(MPU): ");
  u8x8.print(lastMpuTemp, 1);
  u8x8.print("C");

  u8x8.setCursor(0, 5);
  u8x8.print("Acc X:"); u8x8.print(lastAccX, 2);
  u8x8.setCursor(0, 6);
  u8x8.print("Acc Y:"); u8x8.print(lastAccY, 2);
  u8x8.setCursor(0, 7);
  u8x8.print("Acc Z:"); u8x8.print(lastAccZ, 2);
}

// --- ФУНКЦИЯ ОТОБРАЖЕНИЯ РЕЖИМА ОЖИДАНИЯ ---
void displayStandbyMode() {
  u8x8.clearDisplay();
  u8x8.setCursor(0, 0);
  u8x8.print("STANDBY MODE");
  u8x8.setCursor(0, 2);
  u8x8.print("No person");
  u8x8.setCursor(0, 3);
  u8x8.print("detected");
  u8x8.setCursor(0, 5);
  u8x8.print("Waiting...");
}

void setup() {
  Serial.begin(115200);
  
  // --- Инициализация Wi-Fi ---
  Serial.print("Connecting to WiFi: ");
  Serial.println(ssid);
  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {
    delay(1000);
    Serial.print(".");
  }
  Serial.println("\nWiFi connected!");
  Serial.print("IP address: ");
  Serial.println(WiFi.localIP());

  // Инициализация I2C
  Wire.begin(I2C_SDA, I2C_SCL); 

  // --- Инициализация OLED-дисплея ---
  u8x8.begin();
  u8x8.setFont(u8x8_font_5x8_r); 
  u8x8.clearDisplay();
  u8x8.setCursor(0, 0);
  u8x8.print("Starting System");
  u8x8.setCursor(0, 1);
  u8x8.print("Check detection...");

  // --- Инициализация MPU6050 ---
  if (!mpu.begin()) {
    Serial.println("MPU6050 not found!");
    u8x8.setCursor(0, 2);
    u8x8.print("MPU6050 ERROR!");
  } else {
    Serial.println("MPU6050 initialized");
  }
  
  // Initial check for person detection
  checkPersonDetection();
  
  // Первоначальное отображение статуса
  displayNeedsUpdate = true;
}

void loop() {
  // --- Check for person detection periodically ---
  if (millis() - lastRequestTime >= requestInterval) {
    checkPersonDetection();
    lastRequestTime = millis();
  }

  // --- SYSTEM BEHAVIOR BASED ON DETECTION STATUS ---
  if (systemActive) {
    // === PERSON DETECTED - SHOW SENSOR DATA ===
    sensors_event_t a, g, temp;
    mpu.getEvent(&a, &g, &temp);

    float accX = a.acceleration.x;
    float accY = a.acceleration.y;
    float accZ = a.acceleration.z;
    float mpuTemp = temp.temperature;

    // Read NTC temperature
    int analogValue = analogRead(ntcPin);
    float temperatureNTC = 1 / (log(1 / (ADC_MAX_VALUE / analogValue - 1)) / BETA + 1.0 / 298.15) - 273.15;

    // Проверяем, изменились ли данные сенсоров значительно
    bool sensorsChanged = (abs(temperatureNTC - lastNtcTemp) > 0.1) ||
                         (abs(mpuTemp - lastMpuTemp) > 0.1) ||
                         (abs(accX - lastAccX) > 0.01) ||
                         (abs(accY - lastAccY) > 0.01) ||
                         (abs(accZ - lastAccZ) > 0.01);

    if (sensorsChanged || displayNeedsUpdate) {
      // Обновляем предыдущие значения
      lastNtcTemp = temperatureNTC;
      lastMpuTemp = mpuTemp;
      lastAccX = accX;
      lastAccY = accY;
      lastAccZ = accZ;
      
      // Serial output
      Serial.print("ACTIVE | T(NTC): "); 
      Serial.print(temperatureNTC, 1); 
      Serial.print(" C | Acc Z: "); 
      Serial.print(accZ, 2); 
      Serial.println(" g");

      // Display sensor data
      displayActiveMode();
      displayNeedsUpdate = false;
    }
    
  } else {
    // === NO PERSON DETECTED - STANDBY MODE ===
    if (displayNeedsUpdate) {
      displayStandbyMode();
      displayNeedsUpdate = false;
    }
    
    // Небольшая задержка для экономии энергии
    delay(100);
  }
}