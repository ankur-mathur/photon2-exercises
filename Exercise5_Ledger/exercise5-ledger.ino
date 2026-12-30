#include "Particle.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

// Requires Device OS 6.1.0+ and a device that belongs to a Particle product.
SerialLogHandler logHandler(LOG_LEVEL_INFO);

SYSTEM_MODE(AUTOMATIC);
SYSTEM_THREAD(ENABLED);

Ledger weatherConfig;   // Cloud-to-device Ledger

// Active configuration (replaced by Ledger values)
double latitude = 16.274164;
double longitude = 80.42735;
int publishIntervalSec = 300;
int weatherCodeMin = 0;
int weatherCodeMax = 99;

unsigned long lastRequestTime = 0;
bool requestNow = true;      // send a request as soon as possible
bool configReady = false;
bool ackPending = false;     // acknowledgement waiting for a cloud connection

// --------------------------------------------------
// Apply configuration from the on-device copy of the Ledger
// --------------------------------------------------
void applyLedgerConfig(const char *source) {
    LedgerData data = weatherConfig.get();

    if (!data.has("latitude") ||
        !data.has("longitude") ||
        !data.has("publish_interval_sec") ||
        !data.has("weather_code_min") ||
        !data.has("weather_code_max")) {
        Log.warn("[%s] Ledger config missing one or more required keys", source);
        return;
    }

    double newLat = data.get("latitude").toDouble();
    double newLon = data.get("longitude").toDouble();
    int newInterval = data.get("publish_interval_sec").toInt();
    int newMin = data.get("weather_code_min").toInt();
    int newMax = data.get("weather_code_max").toInt();

    if (newLat < -90 || newLat > 90 ||
        newLon < -180 || newLon > 180 ||
        newInterval < 30 || newInterval > 86400 ||
        newMin < 0 || newMax > 99 || newMin > newMax) {
        Log.error("[%s] Invalid Ledger configuration - keeping previous values", source);
        return;
    }

    if (configReady &&
        newLat == latitude && newLon == longitude &&
        newInterval == publishIntervalSec &&
        newMin == weatherCodeMin && newMax == weatherCodeMax) {
        Log.info("[%s] Ledger config unchanged", source);
        return;
    }

    Log.info("LEDGER CONFIG APPLIED (source: %s)", source);
    Log.info("Location: %.6f, %.6f -> %.6f, %.6f", latitude, longitude, newLat, newLon);
    Log.info("Publish interval: %d -> %d seconds", publishIntervalSec, newInterval);
    Log.info("Weather code range: %d..%d -> %d..%d",
             weatherCodeMin, weatherCodeMax, newMin, newMax);

    latitude = newLat;
    longitude = newLon;
    publishIntervalSec = newInterval;
    weatherCodeMin = newMin;
    weatherCodeMax = newMax;

    configReady = true;
    requestNow = true;   // act on the new settings immediately
    ackPending = true;
}

void ledgerSyncCallback(Ledger ledger, void *arg) {
    Log.info("Ledger '%s' synchronized", ledger.name());
    applyLedgerConfig("cloud sync");
}

// Tells the Console which values the device is actually running
void publishAck() {
    char status[220];
    snprintf(status, sizeof(status),
        "{\"latitude\":%.6f,\"longitude\":%.6f,"
        "\"interval_sec\":%d,\"code_min\":%d,\"code_max\":%d}",
        latitude, longitude, publishIntervalSec,
        weatherCodeMin, weatherCodeMax);

    if (Particle.publish("weather_config_applied", status, PRIVATE)) {
        ackPending = false;
    }
}

// --------------------------------------------------
// Webhook response, e.g. {"weather_code":"3"}
// --------------------------------------------------
void weatherResponseHandler(const char *event, const char *data) {
    if (data == NULL) {
        Log.warn("No weather response received");
        return;
    }
    Log.info("Webhook response: %s", data);

    // Full Open-Meteo response first, then the flattened template response
    const char *key = NULL;
    const char *current = strstr(data, "\"current\"");
    if (current != NULL) {
        key = strstr(current, "\"weather_code\"");
    }
    if (key == NULL) {
        key = strstr(data, "\"weather_code\"");
    }
    if (key == NULL) {
        Log.warn("weather_code not found");
        return;
    }

    const char *value = strchr(key, ':');
    if (value == NULL) {
        Log.warn("Invalid weather JSON");
        return;
    }
    value++;
    while (*value == ' ' || *value == '\t' || *value == '"' ||
           *value == '\r' || *value == '\n') {
        value++;
    }

    char *endPtr;
    long code = strtol(value, &endPtr, 10);
    if (value == endPtr) {
        Log.warn("Invalid weather code");
        return;
    }

    bool withinRange = (code >= weatherCodeMin && code <= weatherCodeMax);
    Log.info("Weather code %ld is %s range %d..%d", code,
             withinRange ? "WITHIN" : "OUTSIDE", weatherCodeMin, weatherCodeMax);

    char result[100];
    snprintf(result, sizeof(result),
        "{\"weather_code\":%ld,\"within_range\":%s}",
        code, withinRange ? "true" : "false");
    Particle.publish("weather_result", result, PRIVATE);
}

void requestWeather() {
    char payload[100];
    snprintf(payload, sizeof(payload), "{\"lat\":%.4f,\"lon\":%.4f}",
             latitude, longitude);
    Log.info("Requesting weather: %s", payload);
    Particle.publish("weather_request", payload, PRIVATE);
}

void setup() {
    Serial.begin(115200);
    waitFor(Serial.isConnected, 10000);
    Log.info("Photon 2 Weather Ledger Demo Starting");

    String responseTopic = System.deviceID() + "/hook-response/weather_request/";
    Particle.subscribe(responseTopic, weatherResponseHandler, MY_DEVICES);

    weatherConfig = Particle.ledger("weather-config");
    weatherConfig.onSync(ledgerSyncCallback);

    // Use the copy saved on the device, so a reboot works even if
    // the Ledger has not changed or the cloud is unreachable
    applyLedgerConfig("saved on device");
}

void loop() {
    if (!configReady || !Particle.connected()) {
        return;
    }

    if (ackPending) {
        publishAck();
    }

    unsigned long intervalMs = (unsigned long)publishIntervalSec * 1000UL;
    if (requestNow || millis() - lastRequestTime >= intervalMs) {
        requestNow = false;
        lastRequestTime = millis();
        requestWeather();
    }
}
