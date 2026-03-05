#include <WiFi.h>
#include <WiFiManager.h>
#include <PubSubClient.h>

static const int TRIGGER_PIN = 2;          // Change to a suitable GPIO for your ESP32-S3 SuperMini
static const int TRIGGER_MS = 200;

static const char *MQTT_HOST = "192.168.1.50";   // Change to your broker IP or hostname
static const uint16_t MQTT_PORT = 1883;

static const char *MQTT_USER = "";         // Set if your broker requires it
static const char *MQTT_PASS = "";         // Set if your broker requires it

static const char *MQTT_CLIENT_ID = "esp32s3-supermini-01";
static const char *MQTT_TOPIC_SUB = "devices/supermini/trigger";

WiFiClient wifiClient;
PubSubClient mqttClient(wifiClient);

static uint32_t lastMqttAttemptMs = 0;

const char *getUniqueApName()
{
    static char apName[40];
    uint64_t chipid = ESP.getEfuseMac();
    uint32_t suffix = (uint32_t)(chipid & 0xFFFFFF);
    snprintf(apName, sizeof(apName), "ESP32S3-Setup-%06lX", (unsigned long)suffix);
    return apName;
}

static void pulseTrigger()
{
    digitalWrite(TRIGGER_PIN, HIGH);
    delay(TRIGGER_MS);
    digitalWrite(TRIGGER_PIN, LOW);
}

static void onMqttMessage(char *topic, byte *payload, unsigned int length)
{
    (void)payload;
    (void)length;

    if (strcmp(topic, MQTT_TOPIC_SUB) == 0)
    {
        pulseTrigger();
    }
}

static bool mqttConnectAndSubscribe()
{
    mqttClient.setServer(MQTT_HOST, MQTT_PORT);
    mqttClient.setCallback(onMqttMessage);

    bool ok = false;

    if (strlen(MQTT_USER) > 0)
    {
        ok = mqttClient.connect(MQTT_CLIENT_ID, MQTT_USER, MQTT_PASS);
    }
    else
    {
        ok = mqttClient.connect(MQTT_CLIENT_ID);
    }

    if (!ok)
    {
        return false;
    }

    if (!mqttClient.subscribe(MQTT_TOPIC_SUB, 0))
    {
        mqttClient.disconnect();
        return false;
    }

    return true;
}

static void ensureMqttConnected()
{
    if (mqttClient.connected())
    {
        return;
    }

    uint32_t now = millis();
    if (now - lastMqttAttemptMs < 3000)
    {
        return;
    }
    lastMqttAttemptMs = now;

    mqttConnectAndSubscribe();
}

static void ensureWifiConnectedWithPortal()
{
    WiFi.mode(WIFI_STA);

    WiFiManager wm;

    wm.setConfigPortalTimeout(180);
    wm.setConnectTimeout(20);

    const char *apName = getUniqueApName();

    bool connected = wm.autoConnect(apName);

    if (!connected)
    {
        ESP.restart();
    }
}

void setup()
{
    Serial.begin(115200);
    Serial.print("Working");
    delay(200);

    pinMode(TRIGGER_PIN, OUTPUT);
    digitalWrite(TRIGGER_PIN, LOW);

    ensureWifiConnectedWithPortal();

    mqttClient.setKeepAlive(30);
    mqttConnectAndSubscribe();
}

void loop()
{
    if (WiFi.status() != WL_CONNECTED)
    {
        ensureWifiConnectedWithPortal();
    }

    ensureMqttConnected();
    mqttClient.loop();
}