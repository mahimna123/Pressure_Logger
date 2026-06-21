#pragma once
// =============================================================================
// webserver.h — Async HTTP + WebSocket dashboard server
// =============================================================================

#include <Arduino.h>
#include <ESPAsyncWebServer.h>
#include "logger.h"

struct LiveData {
    float pressureBar;
    float peakPressureBar;
    bool experimentRunning;
    char experimentName[64];
    char operatorName[64];
    char batchNumber[32];
    char notes[256];
    char startTime[24];
    uint64_t experimentStartMs;
    bool sensorOk;
    bool sdOk;
    bool wifiOk;
};

class WebServerManager {
public:
    bool begin(DataLogger *logger);
    void setLiveData(const LiveData &data);
    void broadcast();

private:
    DataLogger *_logger = nullptr;
    LiveData _live = {};

    void setupRoutes();
    void onWsEvent(AsyncWebSocket *server, AsyncWebSocketClient *client,
                   AwsEventType type, void *arg, uint8_t *data, size_t len);
};
