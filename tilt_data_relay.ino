#include <Arduino.h>
#include <NimBLEDevice.h>
#include <NimBLEAdvertisedDevice.h>
#include "NimBLEBeacon.h"
#include <WiFi.h>
#include "Ticker.h"
#include <InfluxDbClient.h>

// Include the external configurations
#include "config.h"

const int POST_DATA_SECONDS = 900;  // 15 minutes

int scanTime = 5 * 1000;  // In milliseconds
NimBLEScan* pBLEScan;

// Official Tilt Hydrometer UUID definitions
const std::unordered_map<std::string, std::string> tiltColors = {
  { "a495bb10-c5b1-4b44-b512-1370f02d74de", "Red" },
  { "a495bb20-c5b1-4b44-b512-1370f02d74de", "Green" },
  { "a495bb30-c5b1-4b44-b512-1370f02d74de", "Black" },
  { "a495bb40-c5b1-4b44-b512-1370f02d74de", "Purple" },
  { "a495bb50-c5b1-4b44-b512-1370f02d74de", "Orange" },
  { "a495bb60-c5b1-4b44-b512-1370f02d74de", "Blue" },
  { "a495bb70-c5b1-4b44-b512-1370f02d74de", "Yellow" },
  { "a495bb80-c5b1-4b44-b512-1370f02d74de", "Pink" }
};

Ticker postData;
volatile bool shouldPost = true;  // Set volatile for ISR safety

// Volatile variables to pass data from BLE callback safely to main loop
volatile bool tiltFound = false;
uint16_t sharedTempF = 0;
float sharedGravity = 0.0;
String sharedColor = "";

// OPTIMIZATION: Initialized using variables from config.h
InfluxDBClient client(INFLUXDB_URL, INFLUXDB_ORG, INFLUXDB_BUCKET, INFLUXDB_TOKEN);
Point sensor(probeName);

void triggerDataPost() {
  shouldPost = true;
}

class ScanCallbacks : public NimBLEScanCallbacks {
  void onResult(const NimBLEAdvertisedDevice* advertisedDevice) override {
    if (advertisedDevice->haveManufacturerData()) {
      std::string strManufacturerData = advertisedDevice->getManufacturerData();
      if (strManufacturerData.length() == 25 && strManufacturerData[0] == 0x4C && strManufacturerData[1] == 0x00) {
        NimBLEBeacon oBeacon = NimBLEBeacon();
        oBeacon.setData(reinterpret_cast<const uint8_t*>(strManufacturerData.data()), strManufacturerData.length());

        auto it = tiltColors.find(oBeacon.getProximityUUID().toString());
        if (it != tiltColors.end()) {
          uint16_t rawTemp = oBeacon.getMajor();
          uint16_t tempF = ((rawTemp & 0x00FF) << 8) | ((rawTemp & 0xFF00) >> 8);

          uint16_t rawGravity = oBeacon.getMinor();
          uint16_t gravityCorrected = ((rawGravity & 0x00FF) << 8) | ((rawGravity & 0xFF00) >> 8);
          float gravity = gravityCorrected / 1000.0;

          // Stage readings safely for the main loop to execute network operations
          sharedTempF = tempF;
          sharedGravity = gravity;
          sharedColor = it->second.c_str();
          tiltFound = true;
        }
      }
    }
  }
} scanCallbacks;

void setup() {
  Serial.begin(115200);
  
  // Utilizes variables from config.h
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  WiFi.setHostname(probeName.c_str());
  Serial.println("Connecting WiFi...");

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("\nReady");
  WiFi.mode(WIFI_STA);

  NimBLEDevice::init("Beacon-scanner");
  pBLEScan = BLEDevice::getScan();
  pBLEScan->setScanCallbacks(&scanCallbacks);
  pBLEScan->setActiveScan(true);
  pBLEScan->setInterval(100);
  pBLEScan->setWindow(100);

  postData.attach(POST_DATA_SECONDS, triggerDataPost);
}

void loop() {
  if (shouldPost) {
    Serial.println("Scanning....");
    pBLEScan->start(scanTime, false);
    pBLEScan->clearResults();
    shouldPost = false;
    tiltFound = false;  // Reset finding flag before scan
  }

  // Handle database writing safely outside the BLE callback stack
  if (tiltFound) {
    Serial.println("\n=============================");
    Serial.println("   PROCESSING TILT TELEMETRY ");
    Serial.println("=============================");
    Serial.print("Sensor Color:     ");
    Serial.println(sharedColor);
    Serial.print("Temperature:      ");
    Serial.print(sharedTempF);
    Serial.println(" °F");
    Serial.print("Specific Gravity: ");
    Serial.println(sharedGravity, 3);
    Serial.println("=============================\n");

    if (WiFi.status() != WL_CONNECTED) {
      Serial.println("WiFi dropped. Reconnecting...");
      while (WiFi.status() != WL_CONNECTED) {
        delay(500);
      }
    }

    // MEMORY OPTIMIZATION: Clear old data fields before appending new ones
    sensor.clearFields();
    sensor.clearTags();

    sensor.addTag("color", sharedColor);
    sensor.addField("temperature", sharedTempF);
    sensor.addField("gravity", sharedGravity);

    Serial.print("Writing: ");
    Serial.println(sensor.toLineProtocol());

    if (!client.writePoint(sensor)) {
      Serial.print("InfluxDB write failed: ");
      Serial.println(client.getLastErrorMessage());
    } else {
      Serial.println("InfluxDB update successful.");
    }
    tiltFound = false;
    shouldPost = false;
  }

  delay(10);
}