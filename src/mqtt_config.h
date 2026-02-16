#include <ESP8266WiFi.h>
#include <PubSubClient.h>

const char* ssid = "iPhone (Даніель)";
const char* password = "12345678";
const char* mqtt_server = "172.20.10.7";

WiFiClient espClient;
PubSubClient client(espClient);

void setup_wifi() {
  delay(10);
  Serial.println();
  Serial.print("Connecting to ");
  Serial.println(ssid);

  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("");
  Serial.println("WiFi connected");
  Serial.println("IP address: ");
  Serial.println(WiFi.localIP());
}

unsigned long lastReconnectAttempt = 0; 

boolean reconnect() {
  if (client.connect("ESP8266_Lab3_Client")) {
    Serial.println("MQTT Connected!");
  }
  return client.connected();
}

void sendSensorData(float temp, float hum, int servoAngle, String statusMsg) {
  if (!client.connected()) {
    reconnect();
  }
  client.loop();

  String json = "{";
  json += "\"temperature\": " + String(temp, 1) + ",";
  json += "\"humidity\": " + String(hum, 1) + ",";
  json += "\"servo_angle\": " + String(servoAngle) + ",";
  json += "\"status\": \"" + statusMsg + "\"";
  json += "}";

  client.publish("lab3/sensors", json.c_str());
  Serial.println("Data sent via MQTT: " + json);
}