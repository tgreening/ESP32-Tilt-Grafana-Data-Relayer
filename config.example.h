#ifndef CONFIG_H
#define CONFIG_H

// Wi-Fi Configuration
const char* WIFI_SSID = "YOUR_WIFI_SSID_HERE";
const char* WIFI_PASSWORD = "YOUR_WIFI_PASSWORD_HERE";

// InfluxDB Configuration
const char* INFLUXDB_URL = "http://YOUR_INFLUXDB_IP_OR_URL:8086";
const char* INFLUXDB_TOKEN = "YOUR_INFLUXDB_TOKEN_HERE";
const char* INFLUXDB_ORG = "YOUR_INFLUXDB_ORG_ID_HERE";
const char* INFLUXDB_BUCKET = "YOUR_INFLUXDB_BUCKET_NAME_HERE";

// Hardware & Probe Configuration
const String probeName = "YOUR_PROBE_NAME_HERE";

#endif // CONFIG_H