// =============================================================================
// webserver.cpp — ESPAsyncWebServer + WebSocket real-time streaming
// Serves dashboard from LittleFS; REST API for experiment control & reports
// =============================================================================

#include "webserver.h"
#include <WiFi.h>
#include <ESPmDNS.h>
#include <LittleFS.h>
#include <SD.h>
#include <ArduinoJson.h>

static AsyncWebServer server(80);
static AsyncWebSocket ws("/ws");
static WebServerManager *g_instance = nullptr;

bool WebServerManager::begin(DataLogger *logger) {
    _logger = logger;
    g_instance = this;

    if (!LittleFS.begin(true)) {
        Serial.println("[WEB] LittleFS mount failed");
        return false;
    }

    ws.onEvent([](AsyncWebSocket *s, AsyncWebSocketClient *c,
                  AwsEventType t, void *a, uint8_t *d, size_t l) {
        if (g_instance) {
            g_instance->onWsEvent(s, c, t, a, d, l);
        }
    });
    server.addHandler(&ws);

    setupRoutes();
    server.begin();

    if (MDNS.begin("pressurelogger")) {
        MDNS.addService("http", "tcp", 80);
        Serial.println("[WEB] mDNS: http://pressurelogger.local");
    }
    return true;
}

void WebServerManager::setupRoutes() {
    server.serveStatic("/", LittleFS, "/").setDefaultFile("index.html");
    server.serveStatic("/style.css", LittleFS, "/style.css");
    server.serveStatic("/app.js", LittleFS, "/app.js");

    server.on("/reports", HTTP_GET, [](AsyncWebServerRequest *req) {
        req->send(LittleFS, "/reports.html", "text/html");
    });

    server.on("/api/experiments", HTTP_GET, [this](AsyncWebServerRequest *req) {
        String json;
        if (!_logger->listExperiments(json, 8192)) {
            req->send(500, "application/json", "{\"error\":\"SD read failed\"}");
            return;
        }
        req->send(200, "application/json", json);
    });

    server.on("/api/download/csv", HTTP_GET, [this](AsyncWebServerRequest *req) {
        if (!req->hasParam("file")) {
            req->send(400, "text/plain", "Missing file param");
            return;
        }
        String file = req->getParam("file")->value();
        if (file.indexOf("..") >= 0 || file.indexOf('/') >= 0) {
            req->send(403);
            return;
        }

        char path[96];
        snprintf(path, sizeof(path), "%s/%s", EXPERIMENTS_DIR, file.c_str());
        if (!_logger->fileExists(path)) {
            req->send(404);
            return;
        }

        req->send(SD, path, "text/csv", true);
    });

    server.on("/api/download/json", HTTP_GET, [this](AsyncWebServerRequest *req) {
        if (!req->hasParam("file")) {
            req->send(400, "text/plain", "Missing file param");
            return;
        }
        String file = req->getParam("file")->value();
        if (file.indexOf("..") >= 0 || file.indexOf('/') >= 0) {
            req->send(403);
            return;
        }

        char path[96];
        snprintf(path, sizeof(path), "%s/%s", EXPERIMENTS_DIR, file.c_str());
        if (!_logger->fileExists(path)) {
            req->send(404);
            return;
        }

        req->send(SD, path, "application/json", true);
    });

    server.on("/api/experiment/start", HTTP_POST,
        [](AsyncWebServerRequest *req) {},
        NULL,
        [this](AsyncWebServerRequest *req, uint8_t *data, size_t len, size_t, size_t) {
            JsonDocument doc;
            if (deserializeJson(doc, data, len)) {
                req->send(400, "application/json", "{\"ok\":false,\"error\":\"Bad JSON\"}");
                return;
            }

            ExperimentMeta meta = {};
            strlcpy(meta.experimentName, doc["experiment_name"] | "Unnamed", sizeof(meta.experimentName));
            strlcpy(meta.operatorName, doc["operator"] | "", sizeof(meta.operatorName));
            strlcpy(meta.batchNumber, doc["batch_number"] | "", sizeof(meta.batchNumber));
            strlcpy(meta.notes, doc["notes"] | "", sizeof(meta.notes));

            struct tm timeinfo;
            if (getLocalTime(&timeinfo)) {
                snprintf(meta.startTime, sizeof(meta.startTime),
                         "%04d-%02d-%02d %02d:%02d:%02d",
                         timeinfo.tm_year + 1900, timeinfo.tm_mon + 1, timeinfo.tm_mday,
                         timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);
            }

            if (!_logger->startExperiment(meta)) {
                req->send(500, "application/json", "{\"ok\":false,\"error\":\"Logger start failed\"}");
                return;
            }
            req->send(200, "application/json", "{\"ok\":true}");
        });

    server.on("/api/experiment/stop", HTTP_POST, [this](AsyncWebServerRequest *req) {
        float peak = _live.peakPressureBar;
        if (!_logger->stopExperiment(peak)) {
            req->send(500, "application/json", "{\"ok\":false}");
            return;
        }
        req->send(200, "application/json", "{\"ok\":true}");
    });

    server.onNotFound([](AsyncWebServerRequest *req) {
        req->send(404, "text/plain", "Not found");
    });
}

void WebServerManager::setLiveData(const LiveData &data) {
    _live = data;
}

void WebServerManager::broadcast() {
    if (ws.count() == 0) {
        return;
    }

    JsonDocument doc;
    doc["type"] = "live";
    doc["pressure_bar"] = _live.pressureBar;
    doc["peak_pressure_bar"] = _live.peakPressureBar;
    doc["experiment_running"] = _live.experimentRunning;
    doc["experiment_name"] = _live.experimentName;
    doc["operator"] = _live.operatorName;
    doc["batch_number"] = _live.batchNumber;
    doc["notes"] = _live.notes;
    doc["start_time"] = _live.startTime;
    doc["sensor_ok"] = _live.sensorOk;
    doc["sd_ok"] = _live.sdOk;
    doc["wifi_ok"] = _live.wifiOk;
    doc["elapsed_ms"] = (_live.experimentRunning && _live.experimentStartMs > 0)
                            ? (uint64_t)(millis() - _live.experimentStartMs)
                            : (uint64_t)0;

    String msg;
    serializeJson(doc, msg);
    ws.textAll(msg);
}

void WebServerManager::onWsEvent(AsyncWebSocket *server, AsyncWebSocketClient *client,
                                  AwsEventType type, void *arg, uint8_t *data, size_t len) {
    (void)server;
    (void)arg;
    (void)data;
    (void)len;

    switch (type) {
        case WS_EVT_CONNECT:
            Serial.printf("[WS] Client #%u connected\n", client->id());
            broadcast();
            break;
        case WS_EVT_DISCONNECT:
            Serial.printf("[WS] Client #%u disconnected\n", client->id());
            break;
        default:
            break;
    }
}
