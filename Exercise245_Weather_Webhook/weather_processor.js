import Particle from 'particle:core';

export default function weatherProcessor({ event }) {

    // Step 1: Make sure the event carries data
    if (!event.eventData) {
        throw new Error("Event has no eventData");
    }

    // Step 2: Parse the webhook response
    let weather;
    try {
        weather = JSON.parse(event.eventData);
    } catch (err) {
        console.error("Invalid webhook JSON:", event.eventData);
        throw err;
    }

    console.log("Parsed weather object:", JSON.stringify(weather));

    // Step 3: Extract the weather code (accepts both response shapes)
    const rawCode = weather.current?.weather_code ?? weather.weather_code;

    if (rawCode === undefined) {
        throw new Error("weather_code missing. Received: " + JSON.stringify(weather));
    }

    const code = Number(rawCode);

    // Step 4: Evaluate the weather condition
    let condition = "Unknown";
    let severity = "Normal";
    let action = "No action required";
    let outputEvent = "weather_normal";

    if (code === 0) {
        condition = "Clear sky";
    }
    else if (code >= 1 && code <= 3) {
        condition = "Cloudy";
    }
    else if (code === 45 || code === 48) {
        condition = "Fog";
        severity = "Warning";
        action = "Drive carefully";
        outputEvent = "weather_alert";
    }
    else if (code >= 51 && code <= 67) {
        condition = "Rain";
        severity = "Warning";
        action = "Carry an umbrella";
        outputEvent = "weather_alert";
    }
    else if (code >= 71 && code <= 77) {
        condition = "Snow";
        severity = "Warning";
        action = "Check road conditions";
        outputEvent = "weather_alert";
    }
    else if (code >= 80 && code <= 82) {
        condition = "Rain showers";
        severity = "Warning";
        action = "Avoid outdoor activities";
        outputEvent = "weather_alert";
    }
    else if (code === 85 || code === 86) {
        condition = "Snow showers";
        severity = "Warning";
        action = "Check local conditions";
        outputEvent = "weather_alert";
    }
    else if ([95, 96, 99].includes(code)) {
        condition = "Thunderstorm";
        severity = "Critical";
        action = "Seek safe shelter";
        outputEvent = "weather_critical";
    }

    // Step 5: Build the result (kept small, event data limit is about 1 KB)
    const result = {
        weather_code: code,
        condition: condition,
        severity: severity,
        recommended_action: action,
        latitude: weather.latitude,
        longitude: weather.longitude,
        source: "Open-Meteo",
        processed_at: new Date().toISOString()
    };

    // Step 6: Log the decision
    console.log("Weather code:", code);
    console.log("Condition:", condition);
    console.log("Severity:", severity);
    console.log("Selected event:", outputEvent);

    // Step 7: Publish the result to the device
Particle.publish(outputEvent, JSON.stringify(result), {
    productId: event.productId ?? null
});
    }