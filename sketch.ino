
#include <WiFi.h>
#include <WebServer.h>
#include <HTTPClient.h>
#include <DHT.h>
#include <FS.h>
#include <LittleFS.h>
#include <time.h>

// ========== DHT22 ==========
#define DHTPIN 15
#define DHTTYPE DHT22
DHT dht(DHTPIN, DHTTYPE);

// ========== WIFI ==========
const char* ssid = "Wokwi-GUEST";
const char* password = "";

// ========== THINGSPEAK ==========
const char* thingspeakURL =
  "http://api.thingspeak.com/update";

const char* writeAPIKey = "YOUR_WRITE_API_KEY";

// ========== WEB SERVER ==========
WebServer webServer(80);

// ========== TIMING ==========
unsigned long lastSensorRead = 0;
unsigned long lastUpload = 0;

const unsigned long sensorInterval = 2000;
const unsigned long uploadInterval = 20000;

// ========== SENSOR DATA ==========
float temperature = 0;
float humidity = 0;

bool validReading = false;
bool fsReady = false;

// Store last 20 readings for chart
const int HISTORY_SIZE = 20;

float tempHistory[HISTORY_SIZE];
float humHistory[HISTORY_SIZE];

int historyCount = 0;
int historyIndex = 0;

// ========== DASHBOARD HTML ==========
const char dashboardHTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>ESP32 Temperature Dashboard</title>

  <style>
    body {
      font-family: Arial;
      background: #eef2f7;
      text-align: center;
      margin: 0;
      padding: 15px;
    }

    h2 { color: #17365d; }

    .card {
      background: white;
      padding: 20px;
      margin: 15px auto;
      border-radius: 12px;
      max-width: 450px;
      box-shadow: 0 2px 8px #cccccc;
    }

    .value {
      font-size: 30px;
      font-weight: bold;
      color: #1769aa;
    }

    canvas {
      width: 100%;
      max-width: 450px;
      height: 220px;
    }

    .status {
      color: #278044;
      font-weight: bold;
    }
  </style>
</head>

<body>

  <h2>ESP32 Temperature Logger</h2>
  <p class="status">Live Sensor Dashboard</p>

  <div class="card">
    <h3>Temperature</h3>
    <div class="value" id="temp">-- °C</div>
  </div>

  <div class="card">
    <h3>Humidity</h3>
    <div class="value" id="hum">-- %</div>
  </div>

  <div class="card">
    <h3>Temperature History</h3>
    <canvas id="chart" width="450" height="220"></canvas>
  </div>

  <p id="status">Connecting to ESP32...</p>

<script>
const canvas = document.getElementById("chart");
const ctx = canvas.getContext("2d");

async function updateDashboard() {
  try {
    const response = await fetch("/json");
    if (!response.ok) throw new Error("HTTP error");

    const data = await response.json();

    document.getElementById("temp").textContent =
      data.temperature.toFixed(2) + " °C";

    document.getElementById("hum").textContent =
      data.humidity.toFixed(2) + " %";

    document.getElementById("status").textContent =
      "Data updated successfully";

    drawChart(data.temperatureHistory);

  } catch (error) {
    document.getElementById("status").textContent =
      "Waiting for sensor data...";
  }
}

function drawChart(values) {
  ctx.clearRect(0, 0, canvas.width, canvas.height);

  if (!values || values.length === 0) return;

  const minValue = Math.min(...values) - 2;
  const maxValue = Math.max(...values) + 2;
  const range = Math.max(maxValue - minValue, 1);

  ctx.beginPath();
  ctx.strokeStyle = "#1769aa";
  ctx.lineWidth = 3;

  values.forEach((value, index) => {
    const x = 20 + index * (410 / Math.max(values.length - 1, 1));
    const y = 190 - ((value - minValue) / range) * 160;

    if (index === 0) ctx.moveTo(x, y);
    else ctx.lineTo(x, y);
  });

  ctx.stroke();

  ctx.fillStyle = "#17365d";
  ctx.font = "12px Arial";
  ctx.fillText("Temperature (°C)", 15, 15);
}

updateDashboard();
setInterval(updateDashboard, 2000);
</script>

</body>
</html>
)rawliteral";

// ========== WIFI CONNECTION ==========
void connectWiFi() {
  Serial.println("Connecting to WiFi...");

  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password, 6);

  int attempts = 0;

  while (WiFi.status() != WL_CONNECTED && attempts < 30) {
    delay(500);
    Serial.print(".");
    attempts++;
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nWiFi Connected!");
    Serial.print("IP Address: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("\nWiFi Connection Failed!");
  }
}

// ========== NTP TIME ==========
void setupTime() {
  configTime(19800, 0, "pool.ntp.org", "time.google.com");

  struct tm timeinfo;

  if (getLocalTime(&timeinfo, 10000)) {
    Serial.println("NTP Time Synchronized!");
    Serial.println(&timeinfo, "%Y-%m-%d %H:%M:%S");
  } else {
    Serial.println("NTP Sync Failed!");
  }
}

// ========== LITTLEFS ==========
void setupFileSystem() {
  Serial.println("Starting LittleFS...");

  if (!LittleFS.begin(true)) {
    Serial.println("LittleFS Failed!");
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
      Serial.println("CSV Created!");
    }
  }
}

// ========== SAVE CSV ==========
void saveToCSV() {
  if (!fsReady) return;

  File file = LittleFS.open("/log.csv", FILE_APPEND);

  if (!file) {
    Serial.println("CSV Open Failed!");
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

// ========== STORE HISTORY ==========
void storeHistory() {
  tempHistory[historyIndex] = temperature;
  humHistory[historyIndex] = humidity;

  historyIndex = (historyIndex + 1) % HISTORY_SIZE;

  if (historyCount < HISTORY_SIZE) {
    historyCount++;
  }
}

// ========== JSON ENDPOINT ==========
void handleJSON() {
  String json = "{";

  json += "\"temperature\":";
  json += String(temperature, 2);

  json += ",\"humidity\":";
  json += String(humidity, 2);

  json += ",\"temperatureHistory\":[";

  int start = (historyIndex - historyCount + HISTORY_SIZE)
              % HISTORY_SIZE;

  for (int i = 0; i < historyCount; i++) {
    int index = (start + i) % HISTORY_SIZE;

    json += String(tempHistory[index], 2);

    if (i < historyCount - 1) {
      json += ",";
    }
  }

  json += "]}";

  webServer.sendHeader("Access-Control-Allow-Origin", "*");
  webServer.send(200, "application/json", json);
}

// ========== DASHBOARD ROUTE ==========
void handleDashboard() {
  webServer.send_P(
    200,
    "text/html",
    dashboardHTML
  );
}

// ========== START WEB SERVER ==========
void startWebServer() {
  webServer.on("/", HTTP_GET, handleDashboard);
  webServer.on("/json", HTTP_GET, handleJSON);

  webServer.onNotFound([]() {
    webServer.send(404, "text/plain", "Page Not Found");
  });

  webServer.begin();

  Serial.println("Web Server Started!");
  Serial.println("Dashboard route: /");
  Serial.println("JSON route: /json");
}

// ========== THINGSPEAK UPLOAD ==========
void uploadToThingSpeak() {
  if (WiFi.status() != WL_CONNECTED || !validReading) {
    Serial.println("Upload skipped!");
    return;
  }

  HTTPClient http;
  char url[250];

  snprintf(
    url,
    sizeof(url),
    "%s?api_key=%s&field1=%.2f&field2=%.2f",
    thingspeakURL,
    writeAPIKey,
    temperature,
    humidity
  );

  Serial.println("Uploading to ThingSpeak...");

  http.setTimeout(10000);

  if (!http.begin(url)) {
    Serial.println("HTTP Begin Failed!");
    return;
  }

  int httpCode = http.GET();

  if (httpCode > 0) {
    String response = http.getString();

    Serial.print("HTTP Code: ");
    Serial.println(httpCode);

    Serial.print("ThingSpeak Entry ID: ");
    Serial.println(response);

    if (httpCode == HTTP_CODE_OK && response.toInt() > 0) {
      Serial.println("ThingSpeak Upload Successful!");
    } else {
      Serial.println("ThingSpeak Upload Not Confirmed!");
    }
  } else {
    Serial.print("HTTP Error: ");
    Serial.println(http.errorToString(httpCode));
  }

  http.end();
}

// ========== SETUP ==========
void setup() {
  Serial.begin(115200);
  delay(1500);

  Serial.println("\nESP32 TEMPERATURE LOGGER - WEEK 3");

  dht.begin();
  Serial.println("DHT22 Started!");

  connectWiFi();

  if (WiFi.status() == WL_CONNECTED) {
    setupTime();
    startWebServer();
  }

  setupFileSystem();

  Serial.println("Setup Completed!");
}

// ========== LOOP ==========
void loop() {
  if (WiFi.status() == WL_CONNECTED) {
    webServer.handleClient();
  }

  unsigned long currentMillis = millis();

  // Sensor reading every 2 seconds
  if (currentMillis - lastSensorRead >= sensorInterval) {
    lastSensorRead = currentMillis;

    float newTemperature = dht.readTemperature();
    float newHumidity = dht.readHumidity();

    if (isnan(newTemperature) || isnan(newHumidity)) {
      Serial.println("DHT22 Reading Failed!");
    } else {
      temperature = newTemperature;
      humidity = newHumidity;
      validReading = true;

      storeHistory();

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

  // ThingSpeak upload every 20 seconds
  if (currentMillis - lastUpload >= uploadInterval) {
    lastUpload = currentMillis;
    uploadToThingSpeak();
  }

  delay(2);
}
