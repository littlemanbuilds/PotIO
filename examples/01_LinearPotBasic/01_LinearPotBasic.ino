/**
 * MIT License
 *
 * @file 01_LinearPotBasic.ino
 * @brief Read one potentiometer and print beginner-friendly normalized values.
 *
 * @author Little Man Builds (Darren Osborne)
 * @date 2026-06-02
 * @copyright Copyright © 2026 Little Man Builds
 *
 * This is the "hello world" example for PotIO. The important idea is that the
 * library turns a noisy board-specific ADC count into values that are easier to
 * reason about:
 *
 *   raw01    = 0.0 .. 1.0
 *   centered = -1.0 .. +1.0
 *
 * PotIO does not decide what the value means. Your project decides whether this
 * is a throttle, trim knob, steering input, menu control, or something else.
 */

#include <PotIO.h>
#include <Arduino.h>

using namespace PotIO;

// Little Man Builds projects currently develop on the ESP32-S3 DevKitC-1.
// GPIO4 is used here because it is a simple ADC-capable example pin on
// ESP32-S3 boards. If your board routes ADC differently, change this pin.
#if defined(ARDUINO_ARCH_ESP32)
const int kPotPin = 4;
#else
const int kPotPin = A0;
#endif

// Connect the wiper to GPIO4, one outer terminal to 3V3 and the other to GND
// on the ESP32-S3. This example assumes the ADC range. Use example 02 to
// measure the endpoints and center of your own pot.
// Follow the README's ESP32-S3 ADC startup precautions when powering the control.
auto pot = makePotAnalog(kPotPin);

void setup()
{
#if defined(ARDUINO_ARCH_ESP32)
    analogReadResolution(12);
#endif
    Serial.begin(115200);
    delay(100);

    Serial.println();
    Serial.println("PotIO 01 - Basic linear potentiometer");
    Serial.println("Move the pot and watch raw01 and centered change.");
}

void loop()
{
    // The first update initializes the ESP32 ADC channel. Later updates use
    // one reading each and store a complete latest state.
    pot.update();

    const auto s = pot.state();
    if (!s.status.valid)
    {
        Serial.println("sample invalid - output unavailable; previous values retained");
        delay(20);
        return;
    }

    Serial.print("raw01=");
    Serial.print(s.raw01, 3);
    Serial.print("  centered=");
    Serial.println(s.centered, 3);

    delay(20);
}
