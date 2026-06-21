// =============================================================================
// sensor.cpp — Reads ADS1115 A0, converts 4-20mA loop to Bar
//
// Electrical: WIKA- -> A0, 100 Ohm A0->GND
//   4mA  => 0.4V => 0 Bar
//   20mA => 2.0V => 25 Bar
//
// Formula:
//   Current_mA = (Voltage / 100.0) * 1000.0
//   Pressure_bar = ((Current_mA - 4.0) * 25.0) / 16.0
// =============================================================================

#include "sensor.h"
#include <Wire.h>
#include <Adafruit_ADS1X15.h>

static Adafruit_ADS1115 g_ads;

bool PressureSensor::begin() {
    Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN);
    Wire.setClock(400000);

    _adsOk = g_ads.begin(0x48);
    if (_adsOk) {
        g_ads.setGain(GAIN_ONE);
    }

    _lastReadOk = false;
    _lastVoltage = 0.0f;
    _lastCurrentMa = 0.0f;
    _errorCount = 0;
    _consecutiveErrors = 0;

    return _adsOk;
}

float PressureSensor::voltageToCurrentMa(float voltage) {
    return (voltage / SHUNT_OHMS) * 1000.0f;
}

float PressureSensor::currentMaToPressureBar(float currentMa) {
    if (currentMa < CURRENT_MIN_MA) {
        return 0.0f;
    }
    if (currentMa > CURRENT_MAX_MA) {
        currentMa = CURRENT_MAX_MA;
    }
    return ((currentMa - CURRENT_MIN_MA) * PRESSURE_MAX_BAR) / PRESSURE_SPAN_MA;
}

bool PressureSensor::readPressure(float &pressureBar) {
    if (!_adsOk) {
        _lastReadOk = false;
        _errorCount++;
        _consecutiveErrors++;
        return false;
    }

    int16_t raw = g_ads.readADC_SingleEnded(ADS_CHANNEL);
    if (raw < 0) {
        _lastReadOk = false;
        _errorCount++;
        _consecutiveErrors++;
        return false;
    }

    _lastVoltage = g_ads.computeVolts(raw);

    if (_lastVoltage < 0.05f || _lastVoltage > 3.3f) {
        _lastReadOk = false;
        _errorCount++;
        _consecutiveErrors++;
        return false;
    }

    _lastCurrentMa = voltageToCurrentMa(_lastVoltage);
    pressureBar = currentMaToPressureBar(_lastCurrentMa);

    _lastReadOk = true;
    _consecutiveErrors = 0;
    return true;
}

bool PressureSensor::isHealthy() const {
    return _adsOk && (_consecutiveErrors < MAX_CONSECUTIVE_ERRORS);
}

SensorStatus PressureSensor::getStatus() const {
    return {_adsOk, _lastReadOk, _lastVoltage, _lastCurrentMa, _errorCount};
}
