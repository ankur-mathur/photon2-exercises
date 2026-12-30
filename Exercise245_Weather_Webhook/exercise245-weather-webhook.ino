#include "Particle.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

SerialLogHandler logHandler(LOG_LEVEL_INFO);

SYSTEM_MODE(AUTOMATIC);
SYSTEM_THREAD(ENABLED);

int led1 = D0;

// Configurable location: Gulmarg, India
//float latitude  = 34.048;
//float longitude = 74.380;


// Configurable location: Jodhpur, India
//float latitude  = 26.288;
//float longitude = 73.047;

// Configurable location: Sonmarg, India
float latitude  = 34.306;
float longitude = 75.293;

// Weather request interval: 2 minutes
const unsigned long REQUEST_INTERVAL = 120000;
unsigned long lastRequest = 0;

// =================================
// Logic decision state (drives the RGB LED)
// =================================
enum WeatherState { WX_NONE, WX_NORMAL, WX_ALERT, WX_CRITICAL };
volatile WeatherState wxState = WX_NONE;
unsigned long wxStateStart = 0;

// Event handler declarations
void weatherLogicHandler(const char *event, const char *data);
void weatherHandler(const char *event, const char *data);

// =================================
// Called when Logic publishes weather_normal / weather_alert / weather_critical
// =================================
void weatherLogicHandler(const char *event, const char *data)
{
    Log.info("Received Logic event: %s", event);
    Log.info("Received data: %s", data ? data : "(none)");

    if (strcmp(event, "weather_normal") == 0) {
        Log.info("DECISION: Normal weather");
        wxState = WX_NORMAL;
    }
    else if (strcmp(event, "weather_alert") == 0) {
        Log.warn("DECISION: Weather alert received");
        wxState = WX_ALERT;
    }
    else if (strcmp(event, "weather_critical") == 0) {
        Log.error("DECISION: Critical weather alert!");
        wxState = WX_CRITICAL;
    }
    else {
        return;   // ignore other weather_ events, such as your own weather_req
    }

    wxStateStart = millis();
}

// =================================
// Shows the Logic decision on the RGB LED (non-blocking)
// =================================
void updateWeatherLed()
{
    if (wxState == WX_NONE) return;

    unsigned long elapsed = millis() - wxStateStart;

    // After 10 seconds, give the LED back to the system
    if (elapsed > 10000) {
        RGB.control(false);
        wxState = WX_NONE;
        return;
    }

    RGB.control(true);
    RGB.brightness(255);

    if (wxState == WX_NORMAL) {
        RGB.color(255, 255, 0);            // steady yellow
    }
    else if (wxState == WX_ALERT) {
        RGB.color(255, 100, 0);          // steady orange
    }
    else if (wxState == WX_CRITICAL) {
        // blink red 4 times per second
        if ((elapsed / 125) % 2 == 0) RGB.color(255, 0, 0);
        else                          RGB.color(0, 0, 0);
    }
}

// =================================
// Weather response callback (webhook response)
// =================================
void weatherHandler(const char *event, const char *data)
{
    if (data == NULL) {
        Serial.println("No weather response received");
        return;
    }

    Serial.print("Webhook response: ");
    Serial.println(data);

    // Find current object
    const char *current = strstr(data, "\"current\"");

    if (current != NULL)
    {
        // Find weather_code inside current object
        const char *code = strstr(current, "\"weather_code\"");

        if (code != NULL)
        {
            // Find colon
            code = strchr(code, ':');

            if (code != NULL)
            {
                code++;

                // Convert JSON value to integer
                int weatherCode = atoi(code);

                Serial.print("Weather Code: ");
                Serial.println(weatherCode);

                if (weatherCode == 0)      Serial.println("Clear sky");
                else if (weatherCode == 1) Serial.println("Mainly clear");
                else if (weatherCode == 2) Serial.println("Partly cloudy");
                else if (weatherCode == 3) Serial.println("Overcast");

                digitalWrite(led1, HIGH);
            }
        }
        else
        {
            Serial.println("Weather code not found");
        }
    }
    else
    {
        Serial.println("Current object not found");
    }
}

// =================================
// Request weather through webhook
// =================================
void requestWeather()
{
    if (!Particle.connected()) {
        Serial.println("Particle Cloud not connected");
        return;
    }

    char payload[80];

    snprintf(payload, sizeof(payload),
             "{\"lat\":%.4f,\"lon\":%.4f}",
             latitude, longitude);

    Serial.println("Requesting current weather...");

    bool result = Particle.publish(
        "weather_req",
        payload,
        PRIVATE
    );

    if (result) {
        Serial.println("Weather request published");
        lastRequest = millis();
    } else {
        Serial.println("Weather request failed");
    }
}

// =================================
// Setup
// =================================
void setup()
{
    Serial.begin(115200);
    waitFor(Serial.isConnected, 10000);   // lets you see early prints
    pinMode(led1, OUTPUT);

    // Subscribe to all events starting with weather_ (Logic decisions)
    bool subscribed = Particle.subscribe("weather_", weatherLogicHandler);

    if (subscribed) {
        Log.info("Subscribed to Particle Logic weather events");
    } else {
        Log.error("Weather event subscription failed");
    }

    // Subscribe to the webhook response
    Particle.subscribe("hook-response/weather_req", weatherHandler, MY_DEVICES);

    Serial.println("Photon 2 Weather Application Started");
}

// =================================
// Main loop
// =================================
void loop()
{
    updateWeatherLed();

    if (!Particle.connected()) {
        return;
    }

    if (lastRequest == 0 ||
        millis() - lastRequest >= REQUEST_INTERVAL) {

        requestWeather();
    }
}