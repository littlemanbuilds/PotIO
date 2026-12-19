/**
 * MIT License
 *
 * @file 08_SteppedPotModeKnob.ino
 * @brief Convert one potentiometer into a stable 5-position mode knob.
 *
 * @author Little Man Builds (Darren Osborne)
 * @date 2026-06-02
 * @copyright Copyright © 2026 Little Man Builds
 *
 * SteppedPot is useful when a cheap analog pot should behave like a selector:
 * Eco / Normal / Sport, menu pages, brightness presets, tuning profiles, etc.
 *
 * Hysteresis keeps the output from flickering when the ADC value sits near a
 * boundary between two steps.
 */

#include <PotIO.h>

#include <Arduino.h>

using namespace PotIO;

#if defined(ARDUINO_ARCH_ESP32)
// GPIO4 is used here because it is a simple ADC-capable example pin on
// ESP32-S3 boards. If your board routes ADC differently, change this pin.
const int kPotPin = 4;
#else
const int kPotPin = A0;
#endif

// Use the wiring in example 01. This selector has five stable positions.
auto modeKnob = makeSteppedPot<5>(kPotPin);
static bool showedMode = false;

static const char *modeName(int step)
{
    switch (step)
    {
    case 0:
        return "Eco";
    case 1:
        return "Normal";
    case 2:
        return "Sport";
    case 3:
        return "Setup";
    case 4:
        return "Debug";
    default:
        return "Unknown";
    }
}

void setup()
{
#if defined(ARDUINO_ARCH_ESP32)
    analogReadResolution(12);
#endif
    Serial.begin(115200);
    delay(100);

    Serial.println();
    Serial.println("PotIO 08 - SteppedPot mode knob");
    Serial.println("Turn the pot until it crosses into a new stable step.");
}

void loop()
{
    modeKnob.update();

    const auto s = modeKnob.state();
    if (!s.status.valid)
    {
        showedMode = false;
        Serial.println("sample invalid - mode unavailable");
        delay(20);
        return;
    }

    if (!showedMode || s.changed)
    {
        showedMode = true;
        Serial.print("mode=");
        Serial.print(s.step);
        Serial.print(" (");
        Serial.print(modeName(s.step));
        Serial.print(")  v01=");
        Serial.print(s.v01, 3);
        // The sequence retains evidence of transitions between display polls.
        Serial.print("  change_sequence=");
        Serial.println(s.change_sequence);
    }

    delay(20);
}
