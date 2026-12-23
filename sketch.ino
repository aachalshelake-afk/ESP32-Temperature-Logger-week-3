#include <WiFi.h>
#include <WebServer.h>
#include <HTTPClient.h>
#include <DHT.h>
#include <time.h>

// ---------- SENSOR ----------
#define DHTPIN 15
#define DHTTYPE DHT22
DHT dht(DHTPIN, DHTTYPE);

// ---------- WIFI ----------
const char* ssid = "Wokwi-GUEST";
const char* password = "";

// ---------- WEB SERVER ----------
WebServer server(80);

// ---------- THINGSPEAK ----------
const char* tsHost = "https://thingspeak.com";
const char* writeAPIKey = "YOUR_WRITE_API_KEY"; // तुझी खरी API Key येथे टाक

// ---------- TIMING ----------
unsigned long lastSensorRead = 0;
unsigned long lastUpload = 0;

const unsigned long sensorInterval = 2000;
const unsigned long uploadInterval = 20000;

float temperature = 0;
float humidity = 0;

bool wifiConnected = false;

// ---------- HTML DASHBOARD ----------
const char index_html[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>ESP32 Weather Dashboard</title>
  <script src="https://cloudflare.com"></script>
  <style>
    body { font-family: Arial, sans-serif; text-align: center; background: #f4f7f6; margin: 0; padding: 20px; }
    .cards { display: flex; justify-content: center; gap: 20px; margin-bottom: 20px; flex-wrap: wrap; }
    .card { background: white; padding: 20px 30px; border-radius: 10px; box-shadow: 0 2px 5px rgba(0,0,0,0.1); min-width: 150px; }
    .val { font-size: 2rem; font-weight: bold; color: #007bff; }
    .chart-box { max-width: 700px; margin: auto; background: white; padding: 20px; border-radius: 10px; box-shadow: 0 2px 5px rgba(0,0,0,0.1); }
  </style>
</head>
<body>
  <h2>ESP32 Live Sensor Dashboard</h2>
  <div class="cards">
    <div class="card">
      <div>Temperature</div>
      <div class="val"><span id="temp">--</span> &deg;C</div>
    </div>
    <div class="card">
      <div>Humidity</div>
      <div class="val"><span id="hum">--</span> %</div>
    </div>
  </div>
  <div class="chart-box">
    <canvas id="sensorChart"></canvas>
  </div>

  <script>
    const ctx = document.getElementById('sensorChart').getContext('2d');
    const chart = new Chart(ctx, {
      type: 'line',
      data: {
        labels: [],
        datasets: [
          { label: 'Temperature (C)', borderColor: '#ff6384', data: [], fill: false },
          { label: 'Humidity (%)', borderColor: '#36a2eb', data: [], fill: false }
        ]
      },
      options: { responsive: true }
    });

    async function fetchData() {
      try {
        const res = await fetch('/data');
        const json = await res.json();
        document.getElementById('temp').innerText = json.temperature.toFixed(2);
        document.getElementById('hum').innerText = json.humidity.toFixed(2);

        const now = new Date().toLocaleTimeString();
        if (chart.data.labels.length > 15) {
          chart.data.labels.shift();
          chart.data.datasets[0].data.shift();
          chart.data.datasets[1].data.shift();
        }
        chart.data.labels.push(now);
        chart.data.datasets[0].data.push(json.temperature);
        chart.data.datasets[1].data.push(json.humidity);
        chart.update();
      } catch (e) { console.error(e); }
    }

    setInterval(fetchData, 2000);
    fetchData();
  </script>
</body>
</html>
)rawliteral";

// ---------- WEB SERVER HANDLERS ----------
void handleRoot() {
  server.send(200, "text/html", index_html);
}

void handleData() {
  char json[100];
  snprintf(json, sizeof(json), "{\"temperature\":%.2f,\"humidity\":%.2f}", temperature, humidity);
  server.send(200, "application/json", json);
}

void setupWebServer() {
  server.on("/", HTTP_GET, handleRoot);
  server.on("/data", HTTP_GET, handleData);
  server.begin();
  Serial.println("HTTP WebServer started on port 80!");
  Serial.println("Endpoints: '/' (Dashboard), '/data' (JSON)");
}

// ---------- WIFI CONNECTION ----------
void connectWiFi() {
  Serial.println("\nConnecting to WiFi...");
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);

  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 100) {
    delay(250);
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
  configTime(19800, 0, "pool.ntp.org", "https://google.com");
  struct tm timeinfo;
  Serial.println("Syncing time...");
  if (getLocalTime(&timeinfo, 10000)) {
    Serial.println("Time synchronized!");
    Serial.println(&timeinfo, "%Y-%m-%d %H:%M:%S");
  } else {
    Serial.println("NTP synchronization failed.");
  }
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
    "http://%s/update?api_key=%s&field1=%.2f&field2=%.2f",
    tsHost, writeAPIKey, temperature, humidity);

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
  } else {
    Serial.print("HTTP Error: ");
    Serial.println(http.errorToString(httpCode));
  }
  http.end();
}

// ---------- SETUP ----------
void setup() {
  Serial.begin(115200);
  delay(1000);

  Serial.println("\n==============================");
  Serial.println("ESP32 WEATHER WEB DASHBOARD");
  Serial.println("==============================");

  dht.begin();
  Serial.println("DHT22 Started!");

  connectWiFi();

  if (wifiConnected) {
    setupTime();
    setupWebServer();
  }

  Serial.println("\nSetup Completed!");
}

// ---------- LOOP ----------
void loop() {
  if (wifiConnected) {
    server.handleClient();
  }

  unsigned long currentMillis = millis();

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
    }
  }

  if (currentMillis - lastUpload >= uploadInterval) {
    lastUpload = currentMillis;
    if (!isnan(temperature) && !isnan(humidity)) {
      uploadToThingSpeak();
    }
  }

  wifiConnected = (WiFi.status() == WL_CONNECTED);
  delay(10);
}
