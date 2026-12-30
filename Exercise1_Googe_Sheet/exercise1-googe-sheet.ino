


#include "Particle.h"


SYSTEM_MODE(AUTOMATIC);


//Weather related
SerialLogHandler logHandler(LOG_LEVEL_INFO);

const unsigned long SEND_INTERVAL = 60000;
unsigned long lastSendTime = 0;  

int rssi; // Wi-Fi RSSI Value 



void setup()
{
   
    Serial.begin(115200);
    waitFor(Serial.isConnected, 10000);
    delay(1000);
    
    
    Log.info("Photon 2 Exercise 1: Google_Sheet started");
    
}

void loop()
{
    if (!Particle.connected()) {
        return;
    }

    if (millis() - lastSendTime >= SEND_INTERVAL) {

        lastSendTime = millis();
        rssi = (int8_t)WiFi.RSSI();

        // Example sensor values
        // Replace these with actual sensor readings
        float temperature = 30.5;
        float humidity = 65.2;
        int num=-78;

        
        // Create JSON telemetry payload with RSSI value
        String payload = String::format(
            "{\"temperature_c\":%.2f,"
            "\"humidity_pct\":%.2f,"
            "\"uptime_ms\":%lu,"
            "\"rssi\":%d}",
         //   "\"num\":%d}",
            temperature,
            humidity,
            (unsigned long)millis(),
            rssi
         //   num
        ); 
        

        // Publish event to Particle Cloud
        bool result = Particle.publish(
            "google_telemetry",
            payload,
            PRIVATE
        );

        if (result) {
            Log.info("Telemetry published: %s",
                     payload.c_str());
        } else {
            Log.error("Telemetry publish failed");
        }
        
        // Publish event (Sending the location in a request) 
        
        // double lat, lon;
        // Initialize lat and lon here!
        //Particle.publish(EVENT_NAME, String::format("{\"lat\":%lf,\"lon\":%lf}", lat, lon), PRIVATE);
        
    }
}
