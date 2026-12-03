#include <Arduino.h>
#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <PubSubClient.h>
#include <Update.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <time.h>

#include "config.h"

namespace {

WiFiClientSecure tlsClient;
PubSubClient mqttClient(tlsClient);

unsigned long lastTelemetryMs = 0;
constexpr unsigned long TELEMETRY_INTERVAL_MS = 10000;

void connectWiFi() {
  if (WiFi.status() == WL_CONNECTED) {
    return;
  }

  Serial.printf("[WiFi] Conectando a %s", WIFI_SSID);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.printf("\n[WiFi] Conectado. IP: %s\n", WiFi.localIP().toString().c_str());
}

void syncClock() {
  configTime(0, 0, "pool.ntp.org", "time.nist.gov");
  Serial.print("[NTP] Sincronizando hora");
  time_t now = time(nullptr);
  int retries = 0;
  while (now < 1700000000 && retries < 20) {
    delay(500);
    Serial.print(".");
    now = time(nullptr);
    retries++;
  }
  Serial.println();
}

bool performOTA(const char* url, const char* targetVersion) {
  Serial.printf("[OTA] Nueva version disponible: %s\n", targetVersion);
  Serial.printf("[OTA] Descargando desde: %s\n", url);

  WiFiClientSecure downloadClient;
  // La URL firmada de S3 cambia de certificado raiz respecto al broker Let's Encrypt
  downloadClient.setInsecure();

  HTTPClient http;
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  if (!http.begin(downloadClient, url)) {
    Serial.println("[OTA] Error al iniciar conexion HTTP");
    return false;
  }

  const int httpCode = http.GET();
  if (httpCode != HTTP_CODE_OK) {
    Serial.printf("[OTA] Error HTTP %d al descargar firmware\n", httpCode);
    http.end();
    return false;
  }

  const int contentLength = http.getSize();
  if (contentLength <= 0 || !Update.begin(contentLength)) {
    Serial.printf("[OTA] Espacio insuficiente o tamano invalido (%d)\n", contentLength);
    http.end();
    return false;
  }

  WiFiClient* stream = http.getStreamPtr();
  const size_t written = Update.writeStream(*stream);
  if (written != static_cast<size_t>(contentLength)) {
    Serial.printf("[OTA] Escritura incompleta: %u/%d bytes\n",
                  static_cast<unsigned>(written), contentLength);
    Update.abort();
    http.end();
    return false;
  }

  if (!Update.end(true)) {
    Serial.printf("[OTA] Fallo al finalizar Update: %s\n", Update.errorString());
    http.end();
    return false;
  }

  http.end();
  Serial.printf("[OTA] Actualizacion a %s completada. Reiniciando...\n", targetVersion);
  delay(1000);
  ESP.restart();
  return true;
}

void mqttCallback(char* topic, byte* payload, unsigned int length) {
  Serial.printf("[MQTT] Mensaje recibido en [%s] (%u bytes)\n", topic, length);

  if (strcmp(topic, OTA_TOPIC) != 0) {
    return;
  }

  StaticJsonDocument<1024> doc;
  const DeserializationError err = deserializeJson(doc, payload, length);
  if (err) {
    Serial.printf("[OTA] JSON invalido: %s\n", err.c_str());
    return;
  }

  const char* newVersion = doc["version"];
  const char* firmwareUrl = doc["url"];
  if (!newVersion || !firmwareUrl) {
    Serial.println("[OTA] Payload sin campos 'version' o 'url'");
    return;
  }

  if (strcmp(newVersion, FIRMWARE_VERSION) == 0) {
    Serial.printf("[OTA] Ya ejecutando version %s; se omite\n", FIRMWARE_VERSION);
    return;
  }

  performOTA(firmwareUrl, newVersion);
}

void ensureMQTTConnected() {
  if (strlen(MQTT_SERVER) == 0 || mqttClient.connected()) {
    return;
  }

  Serial.printf("[MQTT] Conectando a %s:%d...\n", MQTT_SERVER, MQTT_PORT);
  const String clientId = "esp32s3-" + WiFi.macAddress();

  bool connected = false;
  if (strlen(MQTT_USER) > 0) {
    connected = mqttClient.connect(clientId.c_str(), MQTT_USER, MQTT_PASSWORD);
  } else {
    connected = mqttClient.connect(clientId.c_str());
  }

  if (connected) {
    Serial.println("[MQTT] Conectado.");
    mqttClient.subscribe(OTA_TOPIC, 1);
    Serial.printf("[MQTT] Suscrito a: %s\n", OTA_TOPIC);
  } else {
    Serial.printf("[MQTT] Error rc=%d. Reintentando en 5s...\n", mqttClient.state());
    delay(5000);
  }
}

}  // namespace

void setup() {
  Serial.begin(115200);
  delay(1000);

  Serial.println("\n========================================");
  Serial.println("  ESP32-S3 OTA Firmware (AWS S3 + MQTT)");
  Serial.printf("  Version actual: %s\n", FIRMWARE_VERSION);
  Serial.printf("  Ubicacion: %s/%s/%s\n", COUNTRY, STATE, CITY);
  Serial.println("========================================");

  connectWiFi();
  syncClock();

  if (strlen(MQTT_SERVER) > 0) {
    tlsClient.setCACert(ROOT_CA_CERT);
    mqttClient.setServer(MQTT_SERVER, MQTT_PORT);
    mqttClient.setCallback(mqttCallback);
    mqttClient.setBufferSize(1024);
  } else {
    Serial.println("[MQTT] MQTT_SERVER vacio; modo solo compilacion/local.");
  }
}

void loop() {
  connectWiFi();
  ensureMQTTConnected();
  mqttClient.loop();

  const unsigned long now = millis();
  if (now - lastTelemetryMs >= TELEMETRY_INTERVAL_MS) {
    lastTelemetryMs = now;
    Serial.printf("[SYS] Vivo | Firmware: %s | Heap libre: %u bytes\n",
                  FIRMWARE_VERSION, ESP.getFreeHeap());
  }
}
