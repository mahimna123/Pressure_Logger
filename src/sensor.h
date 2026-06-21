#pragma once
// =============================================================================
// sensor.h — ADS1115 4-20mA pressure transducer interface
// =============================================================================

#include <Arduino.h>

#define I2C_SDA_PIN  8
#define I2C_SCL_PIN  9

#define SHUNT_OHMS       100.0f
#define CURRENT_MIN_MA   4.0f
#define CURRENT_MAX_MA   20.0f
#define PRESSURE_MAX_BAR 25.0f
#define PRESSURE_SPAN_MA (CURRENT_MAX_MA - CURRENT_MIN_MA)

#define ADS_CHANNEL 0

struct SensorStatus {
    bool adsOk;
    bool lastReadOk;
    float lastVoltage;
    float lastCurrentMa;
    uint32_t errorCount;
};

class PressureSensor {
public:
    bool begin();
    bool readPressure(float &pressureBar);
    bool isHealthy() const;
    SensorStatus getStatus() const;

    static float voltageToCurrentMa(float voltage);
    static float currentMaToPressureBar(float currentMa);

private:
    bool _adsOk = false;
    bool _lastReadOk = false;
    float _lastVoltage = 0.0f;
    float _lastCurrentMa = 0.0f;
    uint32_t _errorCount = 0;
    uint32_t _consecutiveErrors = 0;

    static constexpr uint32_t MAX_CONSECUTIVE_ERRORS = 10;
};
