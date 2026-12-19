/**
 * MIT License
 *
 * @file 05_ESP32ADC.ino
 * @brief ESP32-only ADC attenuation and millivolt-reader example.
 *
 * @author Little Man Builds (Darren Osborne)
 * @date 2026-06-02
 * @copyright Copyright © 2026 Little Man Builds
 *
 * This is intentionally more technical than the earlier examples. ESP32 ADCs
 * have attenuation and millivolt helpers that are not part of generic Arduino.
 * Keep those details here so the beginner examples stay clean.
 */

#include <PotIO.h>

#include <Arduino.h>

using namespace PotIO;

#if !defined(ARDUINO_ARCH_ESP32)
#error "This example is ESP32-only."
#endif

// GPIO4 is used here because it is a simple ADC-capable example pin on
// ESP32-S3 boards. If your board routes ADC differently, change this pin.
const int kPotPin = 4;

// 11 dB is a common Arduino-ESP32 attenuation choice for reading a wider range.
// Always check your board and sensor wiring: ADC pins are not 5 V tolerant.
// See the README for ESP32-S3 startup precautions and ADC range limits.
const int kFullScaleMv = 3300;

const ArduinoAnalogRead rawReader(kPotPin);
const ArduinoAnalogReadMilliVolts<kFullScaleMv> mvReader(kPotPin);

void setup()
{
    Serial.begin(115200);
    delay(100);

    // Set the common attenuation before either reader opens the channel.
    // Arduino's calibrated millivolt conversion uses the common setting.
    analogReadResolution(12);
    analogSetAttenuation(ADC_11db);

    Serial.println();
    Serial.println("PotIO 05 - ESP32 ADC raw-count vs millivolt reader");
    Serial.println("Use the wiring from example 01. Each row has two successive conversions.");
    Serial.println("4095 is the 12-bit count ceiling. A wide attenuation range still may saturate below 3V3.");
}

void loop()
{
    Serial.print("raw_count=");
    const int raw = rawReader();
    const int mv = mvReader();
    Serial.print(raw);
    Serial.print("  calibrated_mV=");
    Serial.println(mv);

    delay(20);
}
