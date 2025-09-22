#include <Wire.h>
#include <U8x8lib.h>
#include <Adafruit_MPU6050.h>
#include <WiFi.h>
#include <HTTPClient.h> // Для будущих HTTP-запросов

// --- НАСТРОЙКИ СЕТИ ---
// Используйте эти данные для подключения к Wokwi Private IoT Gateway
const char* ssid = "Wokwi-WiFi"; 
const char* password = ""; 
// Адрес локального Python-сервера (host.wokwi.internal)
const char* serverUrl = "http://host.wokwi.internal:5000/status";

// --- НАСТРОЙКИ ПИНОВ ---
// I2C пины для ESP32
#define I2C_SDA 21
#define I2C_SCL 22
// Пин для NTC-термистора (GPIO 34)
const int ntcPin = 34; 
// Константы для расчета температуры NTC 
const float BETA = 3950;
// Константа для 12-битного АЦП ESP32
const float ADC_MAX_VALUE = 4095.0; 

// --- ГЛОБАЛЬНЫЕ ОБЪЕКТЫ ---
U8X8_SSD1306_128X64_NONAME_HW_I2C u8x8(/* reset=*/ U8X8_PIN_NONE);
Adafruit_MPU6050 mpu;

// Переменная для хранения статуса обнаружения человека
String personStatus = "WAITING..."; 
unsigned long lastRequestTime = 0;
const long requestInterval = 5000; // Запрос раз в 5 секунд

// --- ФУНКЦИЯ ДЛЯ HTTP-ЗАПРОСА ---
void getPersonStatus() {
  if (WiFi.status() == WL_CONNECTED) {
    HTTPClient http;
    http.begin(serverUrl);
    int httpCode = http.GET();

    if (httpCode > 0) {
      String payload = http.getString();
      Serial.print("HTTP Code: ");
      Serial.println(httpCode);
      Serial.print("Server Response: ");
      Serial.println(payload);

      // В реальном проекте здесь будет парсинг JSON-ответа: 
      // if (payload.indexOf("person_found") != -1) { personStatus = "PERSON DETECTED!"; }
      // else if (payload.indexOf("low_light") != -1) { personStatus = "LOW LIGHT!"; }
      // else { personStatus = "NO PERSON"; }
      
      // Заглушка для демонстрации
      if (httpCode == 200) {
          personStatus = "SERVER OK"; // Замените на реальный парсинг JSON
      } else {
          personStatus = "HTTP ERROR";
      }
      
    } else {
      Serial.printf("HTTP GET failed, error: %s\n", http.errorToString(httpCode).c_str());
      personStatus = "CONN ERROR";
    }
    http.end();
  } else {
    personStatus = "NO WIFI";
  }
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
  // -------------------------

  // Инициализация Wire (I2C) с указанием пинов ESP32
  Wire.begin(I2C_SDA, I2C_SCL); 

  // --- Инициализация OLED-дисплея ---
  u8x8.begin();
  u8x8.setFont(u8x8_font_5x8_r); 
  u8x8.clearDisplay();

  // --- Инициализация MPU6050 ---
  if (!mpu.begin()) {
    Serial.println("Не удалось найти MPU6050!");
    while (true);
  }
  Serial.println("MPU6050 инициализирован.");
  Serial.println("Инициализация завершена.");
}

void loop() {
  // --- Условное выполнение HTTP-запроса ---
  if (millis() - lastRequestTime >= requestInterval) {
    getPersonStatus();
    lastRequestTime = millis();
  }

  // --- Чтение данных с MPU6050 ---
  sensors_event_t a, g, temp;
  mpu.getEvent(&a, &g, &temp);

  float accX = a.acceleration.x;
  float accY = a.acceleration.y;
  float accZ = a.acceleration.z;
  float mpuTemp = temp.temperature;

  // --- Чтение данных с NTC-термистора (адаптировано для ESP32) ---
  int analogValue = analogRead(ntcPin);
  // Используем ADC_MAX_VALUE = 4095.0
  float temperatureNTC = 1 / (log(1 / (ADC_MAX_VALUE / analogValue - 1)) / BETA + 1.0 / 298.15) - 273.15;

  // --- Вывод полученных данных в Serial Monitor ---
  Serial.print("Status: "); Serial.print(personStatus); Serial.print(" | ");
  Serial.print("T(NTC): "); Serial.print(temperatureNTC, 1); Serial.print(" C | ");
  Serial.print("Acc Z: "); Serial.print(accZ, 2); Serial.println(" g");


  // --- Обновление информации на OLED-дисплее ---
  u8x8.clearDisplay();
  
  // Строка 0: Статус обнаружения (приоритетная информация)
  u8x8.setCursor(0, 0);
  u8x8.print("STATUS:"); 
  u8x8.setCursor(7, 0);
  u8x8.print(personStatus);

  // Выводим данные датчиков только если 'personStatus' - человек обнаружен (или другой нужный статус)
  // Пока что выводим всегда, для отладки. В финале будет if (personStatus.indexOf("PERSON") != -1)
  
  u8x8.setCursor(0, 2);
  u8x8.print("T(NTC): ");
  u8x8.print(temperatureNTC, 1);
  u8x8.print("C");

  u8x8.setCursor(0, 3);
  u8x8.print("T(MPU): ");
  u8x8.print(mpuTemp, 1);
  u8x8.print("C");

  u8x8.setCursor(0, 5);
  u8x8.print("Acc X:"); u8x8.print(accX, 2);
  u8x8.setCursor(0, 6);
  u8x8.print("Acc Y:"); u8x8.print(accY, 2);
  u8x8.setCursor(0, 7);
  u8x8.print("Acc Z:"); u8x8.print(accZ, 2);

  delay(100); // Немного уменьшаем задержку для лучшей отзывчивости
}