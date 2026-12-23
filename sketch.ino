
#include <WiFi.h>
#include <HTTPClient.h>
#include <DHT.h>
#include <FS.h>
#include <LittleFS.h>
#include <time.h>

// ---------- SENSOR ----------
#define DHTPIN 15
#define DHTTYPE DHT22
DHT dht(DHTPIN, DHTTYPE);

// ---------- WIFI ----------
const char* ssid = "Wokwi-GUEST";
const char* password = "";

// ---------- THINGSPEAK ----------
const char* server = "http://api.thingspeak.com/update";
const char* writeAPIKey = "YOUR_WRITE_API_KEY";

// ---------- TIMING ----------
unsigned long lastSensorRead = 0;
unsigned long lastUpload = 0;

const unsigned long sensorInterval = 2000;
const unsigned long uploadInterval = 20000;

float temperature = 0;
float humidity = 0;

bool wifiConnected = false;
bool fsReady = false;

// ---------- WIFI CONNECTION ----------
void connectWiFi() {
  Serial.println("\nConnecting to WiFi...");

  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password, 6);

  int attempts = 0;

  while (WiFi.status() != WL_CONNECTED && attempts < 30) {
    delay(500);
    Serial.print(".");
    attempts++;
  }

  if (WiFi.status() == WL_CONNECTED) {
    wifiConnected = true;
    Serial.println("\nWiFi Connected!");
    Serial.print("IP Address: ");
    Serial.println(WiFi.localIP());
  } else {
    wifiConnected = false;
    Serial.println("\nWiFi Connection Failed!");
  }
}

// ---------- TIME ----------
void setupTime() {
  configTime(19800, 0, "pool.ntp.org", "time.google.com");

  struct tm timeinfo;

  Serial.println("Syncing time...");

  if (getLocalTime(&timeinfo, 10000)) {
    Serial.println("Time synchronized!");
    Serial.println(&timeinfo, "%Y-%m-%d %H:%M:%S");
  } else {
    Serial.println("NTP synchronization failed.");
  }
}

// ---------- FILE SYSTEM ----------
void setupFileSystem() {
  Serial.println("Starting LittleFS...");

  // Formatting can erase existing files if mounting fails.
  if (!LittleFS.begin(true)) {
    Serial.println("LittleFS initialization failed!");
    fsReady = false;
    return;
  }

  fsReady = true;
  Serial.println("LittleFS Mounted!");

  if (!LittleFS.exists("/log.csv")) {
    File file = LittleFS.open("/log.csv", FILE_WRITE);

    if (file) {
      file.println("Millis,DateTime,Temperature,Humidity");
      file.close();
      Serial.println("CSV File Created!");
    }
  }
}

// ---------- CSV LOGGING ----------
void saveToCSV() {
  if (!fsReady) {
    Serial.println("LittleFS unavailable. Logging skipped.");
    return;
  }

  File file = LittleFS.open("/log.csv", FILE_APPEND);

  if (!file) {
    Serial.println("CSV open failed!");
    return;
  }

  struct tm timeinfo;
  char dateTime[25] = "Time_Not_Available";

  if (getLocalTime(&timeinfo, 100)) {
    strftime(dateTime, sizeof(dateTime),
             "%Y-%m-%d %H:%M:%S", &timeinfo);
  }

  file.print(millis());
  file.print(",");
  file.print(dateTime);
  file.print(",");
  file.print(temperature, 2);
  file.print(",");
  file.println(humidity, 2);

  file.close();

  Serial.println("Data Saved to CSV!");
}

// ---------- THINGSPEAK UPLOAD ----------
void uploadToThingSpeak() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi disconnected. Upload skipped.");
    return;
  }

  HTTPClient http;

  char url[250];

  snprintf(url, sizeof(url),
    "%s?api_key=%s&field1=%.2f&field2=%.2f",
    server, writeAPIKey, temperature, humidity);

  Serial.println("\nUploading to ThingSpeak...");

  http.setTimeout(10000);

  if (!http.begin(url)) {
    Serial.println("HTTP Begin Failed!");
    return;
  }

  int httpCode = http.GET();

  if (httpCode > 0) {
    Serial.print("HTTP Response Code: ");
    Serial.println(httpCode);

    String response = http.getString();

    Serial.print("ThingSpeak Entry ID: ");
    Serial.println(response);

    if (httpCode == HTTP_CODE_OK && response.toInt() > 0) {
      Serial.println("Upload Successful!");
    } else {
      Serial.println("Upload not confirmed. Check channel/key.");
    }
  } else {
    Serial.print("HTTP Error: ");
    Serial.println(http.errorToString(httpCode));
  }

  http.end();
}

// ---------- SETUP ----------
void setup() {
  Serial.begin(115200);
  delay(1500);

  Serial.println("\n==============================");
  Serial.println("ESP32 TEMPERATURE LOGGER");
  Serial.println("WEEK 3 FINAL PROJECT");
  Serial.println("==============================");

  dht.begin();
  Serial.println("DHT22 Started!");

  connectWiFi();

  if (wifiConnected) {
    setupTime();
  }

  setupFileSystem();

  Serial.println("\nSetup Completed!");
}

// ---------- LOOP ----------
void loop() {
  unsigned long currentMillis = millis();

  // Read sensor every 2 seconds
  if (currentMillis - lastSensorRead >= sensorInterval) {
    lastSensorRead = currentMillis;

    float newTemperature = dht.readTemperature();
    float newHumidity = dht.readHumidity();

    if (isnan(newTemperature) || isnan(newHumidity)) {
      Serial.println("DHT22 Reading Failed!");
    } else {
      temperature = newTemperature;
      humidity = newHumidity;

      Serial.println("\n----- SENSOR DATA -----");

      Serial.print("Temperature: ");
      Serial.print(temperature);
      Serial.println(" C");

      Serial.print("Humidity: ");
      Serial.print(humidity);
      Serial.println(" %");

      saveToCSV();
    }
  }

  // Upload every 20 seconds
  if (currentMillis - lastUpload >= uploadInterval) {
    lastUpload = currentMillis;

    if (!isnan(temperature) && !isnan(humidity)) {
      uploadToThingSpeak();
    } else {
      Serial.println("No valid sensor data for upload.");
    }
  }

  // Reconnect WiFi if disconnected
  if (WiFi.status() != WL_CONNECTED) {
    wifiConnected = false;
  } else {
    wifiConnected = true;
  }

  delay(10);
}
