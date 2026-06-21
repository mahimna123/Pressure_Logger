// =============================================================================
// main.cpp — ESP32-S3 Pressure Test Logger
// Reads WIKA O-10 (4-20mA) via ADS1115, logs to SD, streams via WebSocket
// =============================================================================

#include <Arduino.h>
#include <WiFi.h>
#include <time.h>
#include "secrets.h"
#include "sensor.h"
#include "logger.h"
#include "webserver.h"

static const uint32_t SAMPLE_INTERVAL_MS = 100;

static PressureSensor g_sensor;
static DataLogger g_logger;
static WebServerManager g_web;

static float g_pressureBar = 0.0f;
static float g_peakPressureBar = 0.0f;
static bool g_wasLogging = false;
static LiveData g_live = {};

static void initTime() {
    setenv("TZ", TIMEZONE, 1);
    tzset();
    configTime(0, 0, "pool.ntp.org", "time.nist.gov");
    struct tm ti;
    for (int i = 0; i < 20; i++) {
        if (getLocalTime(&ti)) {
            break;
        }
        delay(500);
    }
}

static void connectWiFi() {
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    Serial.printf("[WIFI] Connecting to %s", WIFI_SSID);

    uint8_t attempts = 0;
    while (WiFi.status() != WL_CONNECTED && attempts < 60) {
        delay(500);
        Serial.print(".");
        attempts++;
    }
    Serial.println();

    if (WiFi.status() == WL_CONNECTED) {
        Serial.printf("[WIFI] Connected: %s\n", WiFi.localIP().toString().c_str());
    } else {
        Serial.println("[WIFI] Connection failed");
    }
}

static void updateLiveData() {
    const ExperimentMeta &meta = g_logger.currentMeta();
    const bool logging = g_logger.isLogging();

    g_live.pressureBar = g_pressureBar;
    g_live.peakPressureBar = g_peakPressureBar;
    g_live.experimentRunning = logging;
    g_live.sensorOk = g_sensor.isHealthy();
    g_live.sdOk = g_logger.isHealthy();
    g_live.wifiOk = (WiFi.status() == WL_CONNECTED);
    g_live.experimentStartMs = logging ? meta.startTimeMs : 0;

    if (logging) {
        strlcpy(g_live.experimentName, meta.experimentName, sizeof(g_live.experimentName));
        strlcpy(g_live.operatorName, meta.operatorName, sizeof(g_live.operatorName));
        strlcpy(g_live.batchNumber, meta.batchNumber, sizeof(g_live.batchNumber));
        strlcpy(g_live.notes, meta.notes, sizeof(g_live.notes));
        strlcpy(g_live.startTime, meta.startTime, sizeof(g_live.startTime));
    } else {
        g_live.experimentName[0] = '\0';
        g_live.operatorName[0] = '\0';
        g_live.batchNumber[0] = '\0';
        g_live.notes[0] = '\0';
        g_live.startTime[0] = '\0';
    }

    g_web.setLiveData(g_live);
}

void setup() {
    Serial.begin(115200);
    delay(1000);
    Serial.println("\n=== Pressure Test Logger v1.0 ===");

    if (!g_sensor.begin()) {
        Serial.println("[SENSOR] ADS1115 init FAILED");
    } else {
        Serial.println("[SENSOR] ADS1115 OK");
    }

    if (!g_logger.begin()) {
        Serial.println("[LOGGER] SD card init FAILED");
    } else {
        Serial.println("[LOGGER] SD card OK");
    }

    connectWiFi();
    initTime();

    if (!g_web.begin(&g_logger)) {
        Serial.println("[WEB] Server init FAILED");
    } else {
        Serial.println("[WEB] Server OK");
    }

    g_wasLogging = g_logger.isLogging();
}

void loop() {
    static uint32_t lastSample = 0;
    uint32_t now = millis();

    if (now - lastSample >= SAMPLE_INTERVAL_MS) {
        lastSample = now;

        float bar = 0.0f;
        if (g_sensor.readPressure(bar)) {
            g_pressureBar = bar;
            if (bar > g_peakPressureBar) {
                g_peakPressureBar = bar;
            }
        }

        const bool logging = g_logger.isLogging();

        if (logging && !g_wasLogging) {
            g_peakPressureBar = g_pressureBar;
        }
        g_wasLogging = logging;

        if (logging) {
            uint64_t ts = millis() - g_logger.currentMeta().startTimeMs;
            g_logger.logSample(ts, g_pressureBar);
        }

        updateLiveData();
        g_web.broadcast();
    }

    delay(1);
}
