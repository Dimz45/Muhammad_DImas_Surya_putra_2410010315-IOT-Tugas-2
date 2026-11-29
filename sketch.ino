// LEVEL 1 - ESP32 + DHT22 + LED + MQTT (broker.emqx.io)
#include <WiFi.h>
#include <PubSubClient.h>
#include <DHT.h>

#define NIM "2410010315"

#define DHT_PIN  15
#define DHT_TYPE DHT22
#define LED_PIN  2

const char* WIFI_SSID = "Wokwi-GUEST";
const char* WIFI_PASS = "";
const char* MQTT_HOST = "broker.emqx.io";
const int   MQTT_PORT = 1883;

String TOPIC_SUHU       = String("iot/") + NIM + "/sensor/suhu";
String TOPIC_LED_CMD    = String("iot/") + NIM + "/aktuator/led";
String TOPIC_LED_STATUS = String("iot/") + NIM + "/status/led";

WiFiClient espClient;
PubSubClient client(espClient);
DHT dht(DHT_PIN, DHT_TYPE);

unsigned long lastPublish = 0;
const unsigned long PUBLISH_INTERVAL = 5000; // 5 detik

void publishLedStatus(bool on) {
  client.publish(TOPIC_LED_STATUS.c_str(), on ? "ON" : "OFF", true); // retained
  Serial.print("[PUBLISH] ");
  Serial.print(TOPIC_LED_STATUS);
  Serial.print(" -> ");
  Serial.println(on ? "ON" : "OFF");
}

void callback(char* topic, byte* payload, unsigned int length) {
  String msg;
  for (unsigned int i = 0; i < length; i++) msg += (char)payload[i];
  msg.trim();
  msg.toUpperCase();

  Serial.print("[RECEIVE] ");
  Serial.print(topic);
  Serial.print(" <- ");
  Serial.println(msg);

  if (String(topic) == TOPIC_LED_CMD) {
    if (msg == "ON") {
      digitalWrite(LED_PIN, HIGH);
      publishLedStatus(true);
    } else if (msg == "OFF") {
      digitalWrite(LED_PIN, LOW);
      publishLedStatus(false);
    }
  }
}

void connectWifi() {
  Serial.print("Connecting WiFi");
  WiFi.begin(WIFI_SSID, WIFI_PASS, 6);
  while (WiFi.status() != WL_CONNECTED) {
    delay(300);
    Serial.print(".");
  }
  Serial.println(" connected");
}

void connectMqtt() {
  while (!client.connected()) {
    String clientId = String("esp32-") + NIM + "-" + String(random(0xffff), HEX);
    Serial.print("Connecting MQTT...");
    if (client.connect(clientId.c_str())) {
      Serial.println(" connected");
      client.subscribe(TOPIC_LED_CMD.c_str());
      publishLedStatus(digitalRead(LED_PIN) == HIGH);
    } else {
      Serial.print(" failed rc=");
      Serial.println(client.state());
      delay(2000);
    }
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);
  dht.begin();
  connectWifi();
  client.setServer(MQTT_HOST, MQTT_PORT);
  client.setCallback(callback);
}

void loop() {
  if (!client.connected()) connectMqtt();
  client.loop();

  unsigned long now = millis();
  if (now - lastPublish >= PUBLISH_INTERVAL) {
    lastPublish = now;
    float t = dht.readTemperature();
    if (isnan(t)) {
      Serial.println("Gagal membaca DHT22");
      return;
    }
    char buf[12];
    dtostrf(t, 1, 1, buf);
    client.publish(TOPIC_SUHU.c_str(), buf);
    Serial.print("[PUBLISH] ");
    Serial.print(TOPIC_SUHU);
    Serial.print(" -> ");
    Serial.println(buf);
  }
}