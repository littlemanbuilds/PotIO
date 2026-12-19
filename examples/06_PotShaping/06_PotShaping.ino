/**
 * MIT License
 *
 * @file 06_PotShaping.ino
 * @brief Compare two response curves for analog controls.
 *
 * @author Little Man Builds (Darren Osborne)
 * @date 2026-06-02
 * @copyright Copyright © 2026 Little Man Builds
 *
 * Shaping changes the feel of a control after it has been calibrated and
 * centered. Cubic expo reduces sensitivity near center for finer control; the
 * tanh curve increases center sensitivity and flattens toward the edges.
 *
 * Use one pot wired as in example 01. Both curves transform the same reading.
 */

#include <PotIO.h>

#include <Arduino.h>

using namespace PotIO;

#if defined(ARDUINO_ARCH_ESP32)
const int kPotPin = 4;
#else
const int kPotPin = A0;
#endif

auto pot = makePotAnalog<NoFilter>(kPotPin);
ShapeCubicExpo expo;
ShapeSoftZone soft;

void setup()
{
#if defined(ARDUINO_ARCH_ESP32)
    analogReadResolution(12);
#endif
    Serial.begin(115200);
    expo.a = 0.6f;
    soft.k = 4.f;
    Serial.println("PotIO 06 - Compare two curves on the same input.");
}

void loop()
{
    pot.update();
    if (pot.valid())
    {
        const float input = pot.centered();
        Serial.print("input=");
        Serial.print(input, 3);
        Serial.print("  expo=");
        Serial.print(expo(input), 3);
        Serial.print("  soft=");
        Serial.println(soft(input), 3);
    }
    else
        Serial.println("Input unavailable");

    delay(20);
}
