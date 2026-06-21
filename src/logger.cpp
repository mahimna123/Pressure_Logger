// =============================================================================
// logger.cpp — MicroSD experiment logging
// Files: /experiments/exp_YYYYMMDD_HHMMSS.csv
//        /experiments/exp_YYYYMMDD_HHMMSS.json
// CSV format: timestamp_ms,pressure_bar
// =============================================================================

#include "logger.h"
#include <SPI.h>
#include <SD.h>
#include <ArduinoJson.h>

static SPIClass sdSPI(FSPI);

bool DataLogger::begin() {
    _sdOk = false;
    _logging = false;
    _linesWritten = 0;
    _lastError[0] = '\0';

    sdSPI.begin(SD_SCK_PIN, SD_MISO_PIN, SD_MOSI_PIN, SD_CS_PIN);

    if (!SD.begin(SD_CS_PIN, sdSPI, 25000000)) {
        strlcpy(_lastError, "SD mount failed", sizeof(_lastError));
        return false;
    }

    uint8_t cardType = SD.cardType();
    if (cardType == CARD_NONE) {
        strlcpy(_lastError, "No SD card", sizeof(_lastError));
        return false;
    }

    _sdOk = ensureExperimentsDir();
    if (!_sdOk) {
        strlcpy(_lastError, "Cannot create /experiments", sizeof(_lastError));
    }
    return _sdOk;
}

bool DataLogger::isHealthy() const {
    return _sdOk;
}

bool DataLogger::ensureExperimentsDir() {
    if (!SD.exists(EXPERIMENTS_DIR)) {
        return SD.mkdir(EXPERIMENTS_DIR);
    }
    return true;
}

void DataLogger::buildFilenames(char *csvOut, char *jsonOut, size_t len) {
    struct tm timeinfo;
    if (!getLocalTime(&timeinfo)) {
        uint64_t ms = millis();
        snprintf(csvOut, len, "exp_%llu.csv", (unsigned long long)ms);
        snprintf(jsonOut, len, "exp_%llu.json", (unsigned long long)ms);
        return;
    }
    snprintf(csvOut, len, "exp_%04d%02d%02d_%02d%02d%02d.csv",
             timeinfo.tm_year + 1900, timeinfo.tm_mon + 1, timeinfo.tm_mday,
             timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);
    snprintf(jsonOut, len, "exp_%04d%02d%02d_%02d%02d%02d.json",
             timeinfo.tm_year + 1900, timeinfo.tm_mon + 1, timeinfo.tm_mday,
             timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);
}

bool DataLogger::startExperiment(const ExperimentMeta &meta) {
    if (!_sdOk || _logging) {
        return false;
    }

    _meta = meta;
    buildFilenames(_meta.csvFilename, _meta.jsonFilename, sizeof(_meta.csvFilename));

    char csvPath[80];
    snprintf(csvPath, sizeof(csvPath), "%s/%s", EXPERIMENTS_DIR, _meta.csvFilename);

    _csvFile = SD.open(csvPath, FILE_WRITE);
    if (!_csvFile) {
        strlcpy(_lastError, "Cannot open CSV", sizeof(_lastError));
        return false;
    }

    _csvFile.println("timestamp_ms,pressure_bar");
    _csvFile.flush();

    _logging = true;
    _linesWritten = 0;
    _meta.peakPressureBar = 0.0f;
    _meta.startTimeMs = millis();
    _meta.endTimeMs = 0;

    return writeMetadataJson(false);
}

bool DataLogger::logSample(uint64_t timestampMs, float pressureBar) {
    if (!_logging || !_csvFile) {
        return false;
    }

    _csvFile.printf("%llu,%.4f\n", (unsigned long long)timestampMs, pressureBar);
    _linesWritten++;

    if (pressureBar > _meta.peakPressureBar) {
        _meta.peakPressureBar = pressureBar;
    }

    if (_linesWritten % 10 == 0) {
        _csvFile.flush();
    }
    return true;
}

bool DataLogger::stopExperiment(float peakPressureBar) {
    if (!_logging) {
        return false;
    }

    _meta.peakPressureBar = peakPressureBar;
    _meta.endTimeMs = millis();

    struct tm timeinfo;
    if (getLocalTime(&timeinfo)) {
        snprintf(_meta.endTime, sizeof(_meta.endTime),
                 "%04d-%02d-%02d %02d:%02d:%02d",
                 timeinfo.tm_year + 1900, timeinfo.tm_mon + 1, timeinfo.tm_mday,
                 timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);
    }

    if (_csvFile) {
        _csvFile.flush();
        _csvFile.close();
    }

    _logging = false;
    return writeMetadataJson(true);
}

String DataLogger::metaToJson(bool includeEnd) const {
    JsonDocument doc;
    doc["experiment_name"] = _meta.experimentName;
    doc["operator"] = _meta.operatorName;
    doc["batch_number"] = _meta.batchNumber;
    doc["notes"] = _meta.notes;
    doc["start_time"] = _meta.startTime;
    doc["csv_file"] = _meta.csvFilename;
    doc["json_file"] = _meta.jsonFilename;
    doc["peak_pressure_bar"] = _meta.peakPressureBar;
    doc["lines_written"] = _linesWritten;

    if (includeEnd) {
        doc["end_time"] = _meta.endTime;
        doc["duration_ms"] = (uint64_t)(_meta.endTimeMs - _meta.startTimeMs);
    }

    String out;
    serializeJson(doc, out);
    return out;
}

bool DataLogger::writeMetadataJson(bool finalise) {
    char jsonPath[80];
    snprintf(jsonPath, sizeof(jsonPath), "%s/%s", EXPERIMENTS_DIR, _meta.jsonFilename);

    File f = SD.open(jsonPath, FILE_WRITE);
    if (!f) {
        strlcpy(_lastError, "Cannot write JSON", sizeof(_lastError));
        return false;
    }

    String json = metaToJson(finalise);
    f.print(json);
    f.close();
    return true;
}

bool DataLogger::listExperiments(String &jsonOut, size_t maxLen) {
    if (!_sdOk) {
        return false;
    }

    File dir = SD.open(EXPERIMENTS_DIR);
    if (!dir) {
        return false;
    }

    JsonDocument doc;
    JsonArray arr = doc["experiments"].to<JsonArray>();

    File entry;
    while ((entry = dir.openNextFile())) {
        if (entry.isDirectory()) {
            entry.close();
            continue;
        }

        String name = entry.name();
        entry.close();

        if (!name.endsWith(".csv")) {
            continue;
        }

        JsonObject obj = arr.add<JsonObject>();
        obj["csv"] = name;

        String jsonName = name;
        jsonName.replace(".csv", ".json");
        obj["json"] = jsonName;

        char jsonPath[80];
        snprintf(jsonPath, sizeof(jsonPath), "%s/%s", EXPERIMENTS_DIR, jsonName.c_str());
        if (SD.exists(jsonPath)) {
            File jf = SD.open(jsonPath);
            if (jf) {
                JsonDocument metaDoc;
                if (deserializeJson(metaDoc, jf) == DeserializationError::Ok) {
                    obj["experiment_name"] = metaDoc["experiment_name"] | "";
                    obj["start_time"] = metaDoc["start_time"] | "";
                    obj["peak_pressure_bar"] = metaDoc["peak_pressure_bar"] | 0.0;
                }
                jf.close();
            }
        }
    }
    dir.close();

    serializeJson(doc, jsonOut);
    if (jsonOut.length() > maxLen) {
        jsonOut = jsonOut.substring(0, maxLen);
    }
    return true;
}

bool DataLogger::readFile(const char *path, String &content) {
    if (!_sdOk) {
        return false;
    }
    File f = SD.open(path);
    if (!f) {
        return false;
    }
    content = f.readString();
    f.close();
    return true;
}

bool DataLogger::fileExists(const char *path) {
    return _sdOk && SD.exists(path);
}

LoggerStatus DataLogger::getStatus() const {
    LoggerStatus st;
    st.sdOk = _sdOk;
    st.logging = _logging;
    st.linesWritten = _linesWritten;
    strlcpy(st.lastError, _lastError[0] ? _lastError : "OK", sizeof(st.lastError));
    return st;
}
