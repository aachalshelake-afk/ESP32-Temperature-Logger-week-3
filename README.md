ESP32 Temperature Logger – Week 3

Project Overview

Week 3 focuses on connecting the ESP32 Temperature Logger to Wi-Fi and developing a web-based temperature and humidity monitoring dashboard.

The project uses an ESP32 and DHT22 sensor to collect environmental data. The readings are intended to be displayed on a web dashboard and shared through a JSON endpoint.

Hardware Components

1. ESP32 DevKit C V4
2. DHT22 Temperature and Humidity Sensor
3. Jumper Wires

Software and Technologies

1. Wokwi Simulator
2. Arduino C++
3. Wi-Fi
4. WebServer Library
5. HTTPClient Library
6. ThingSpeak IoT Platform

Week 3 Tasks

- Connect ESP32 to Wi-Fi.
- Read temperature and humidity using the DHT22 sensor.
- Develop a web dashboard to display sensor readings.
- Create a JSON endpoint for sensor data.
- Send sensor readings to ThingSpeak.
- Display temperature and humidity data using charts.

Dashboard Features

- Real-time temperature monitoring.
- Real-time humidity monitoring.
- Graphical representation of sensor readings.
- JSON data endpoint.

ThingSpeak Integration

ThingSpeak is used as an online IoT platform to receive and visualize sensor readings.

- Field 1: Temperature
- Field 2: Humidity

Sensor readings are intended to be uploaded periodically using HTTP requests.

Wokwi Simulation

The project is developed and tested using the Wokwi ESP32 simulator.

Note: Wokwi's free simulation environment has limitations when accessing a web server hosted on the simulated ESP32. ThingSpeak is used as an alternative for online data visualization.

Learning Outcomes

- Understanding ESP32 Wi-Fi connectivity.
- Learning HTTP communication.
- Understanding web server implementation.
- Creating JSON data endpoints.
- Learning IoT cloud platform integration.
- Understanding sensor data visualization.

Project Status

Week 3 implementation is in progress. Web dashboard and cloud integration are being developed and tested.

Project Files
sketch.ino – Main ESP32 program.
diagram.json – Circuit diagram and connections.
libraries.txt – Required library information.
partitions.csv – ESP32 flash partition configuration.

Wokwi Simulation

Click here to view the ESP32 Temperature Logger project
https://wokwi.com/projects/484188686751577089

Author

Aachal Shelake
