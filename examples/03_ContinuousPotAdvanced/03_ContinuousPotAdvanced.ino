/**
 * MIT License
 *
 * @file 03_ContinuousPotAdvanced.ino
 * @brief Use a cyclic analog knob with phase, wrap tracking, and unwrapped angle.
 *
 * @author Little Man Builds (Darren Osborne)
 * @date 2026-06-02
 * @copyright Copyright © 2026 Little Man Builds
 *
 * ContinuousPot is for controls where crossing the 0/1 boundary should be
 * treated as moving into the next turn. It can feel like a jog wheel or rotary
 * control. Use a cyclic analog position sensor whose voltage returns across
 * the phase seam each revolution. A limited-travel mechanical pot cannot
 * qualify wrap tracking.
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

// Sticky is a friendly preset: a little smoothing and a soft response curve.
// Other presets are shown in setup() so the beginner can discover them without
// turning the first line into template soup.
auto knob = makeKnobSticky(kPotPin);

// Match the signed 32-bit turn counter stored in the device state.
static int32_t lastTurns = 0;

void setup()
{
#if defined(ARDUINO_ARCH_ESP32)
    analogReadResolution(12);
#endif
    Serial.begin(115200);
    delay(100);

    Serial.println();
    Serial.println("PotIO 03 - ContinuousPot advanced");
    Serial.println("Watch phase, turns, and unwrapped angle.");
    Serial.println("Use an endless cyclic sensor and turn it slowly to observe the seam.");
    Serial.println();
    Serial.println("Other useful presets:");
    Serial.println("  makeKnobSmooth(pin)");
    Serial.println("  makeKnobJog(pin)");
}

void loop()
{
    // Send r only at a known reference. This demonstration labels that turn zero.
    if (Serial.available() > 0 && Serial.read() == 'r')
    {
        knob.resynchronizeTurns(0);
        lastTurns = 0;
    }

    knob.update();
    const auto s = knob.state();

    if (!s.status.valid)
    {
        Serial.println("sample invalid - output unavailable; previous values retained");

        if (s.status.error == ReadError::Discontinuity)
            Serial.println("Turns uncertain. Return to a known reference, then send r to seed turn zero.");

        delay(20);
        return;
    }

    const int32_t turns = s.turns;
    if (turns != lastTurns)
    {
        Serial.print("wrap detected: ");
        Serial.println((turns > lastTurns) ? "+1 turn" : "-1 turn");
        lastTurns = turns;
    }

    Serial.print("raw=");
    Serial.print(s.raw);
    Serial.print("  phase01=");
    Serial.print(s.phase01, 3);
    Serial.print("  centered=");
    Serial.print(s.centered, 3);
    Serial.print("  turns=");
    Serial.print(static_cast<long>(turns));
    Serial.print("  angle_deg=");
    Serial.println(knob.angleUnwrappedDeg(), 1);

    delay(20);
}
