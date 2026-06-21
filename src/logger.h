#pragma once
// =============================================================================
// logger.h — SD card CSV logging and experiment metadata (JSON)
// =============================================================================

#include <Arduino.h>
#include <FS.h>

#define SD_CS_PIN    10
#define SD_MOSI_PIN  11
#define SD_SCK_PIN   12
#define SD_MISO_PIN  13

#define EXPERIMENTS_DIR "/experiments"

struct ExperimentMeta {
    char experimentName[64];
    char operatorName[64];
    char batchNumber[32];
    char notes[256];
    char startTime[24];
    char endTime[24];
    char csvFilename[48];
    char jsonFilename[48];
    uint64_t startTimeMs;
    uint64_t endTimeMs;
    float peakPressureBar;
};

struct LoggerStatus {
    bool sdOk;
    bool logging;
    char lastError[64];
    uint32_t linesWritten;
};

class DataLogger {
public:
    bool begin();
    bool isHealthy() const;

    bool startExperiment(const ExperimentMeta &meta);
    bool stopExperiment(float peakPressureBar);
    bool logSample(uint64_t timestampMs, float pressureBar);

    bool listExperiments(String &jsonOut, size_t maxLen);
    bool readFile(const char *path, String &content);
    bool fileExists(const char *path);

    bool isLogging() const { return _logging; }
    const ExperimentMeta &currentMeta() const { return _meta; }
    LoggerStatus getStatus() const;

private:
    bool _sdOk = false;
    bool _logging = false;
    char _lastError[64] = {};
    uint32_t _linesWritten = 0;
    ExperimentMeta _meta = {};
    File _csvFile;

    bool ensureExperimentsDir();
    void buildFilenames(char *csvOut, char *jsonOut, size_t len);
    bool writeMetadataJson(bool finalise);
    String metaToJson(bool includeEnd) const;
};
