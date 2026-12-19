/**
 * MIT License
 *
 * @file 04_Joystick2DKY023.ino
 * @brief Read a KY-023 style analog joystick with a radial scaled deadzone.
 *
 * @author Little Man Builds (Darren Osborne)
 * @date 2026-06-02
 * @copyright Copyright © 2026 Little Man Builds
 *
 * A joystick is just two analog inputs that share one idea of "center". PotIO
 * reads both axes, applies calibration, removes the small wobbly zone around
 * center, and reports x/y values that are easier for a control layer to use.
 */

#include <PotIO.h>

#include <Arduino.h>

using namespace PotIO;

#if defined(ARDUINO_ARCH_ESP32)
// Connect GND to GND, module supply to 3V3, VRX to GPIO4 and VRY to
// GPIO5 on the ESP32-S3. Leave SW disconnected. This assumes a passive
// KY-023 module. Keep both inputs within the board's ADC voltage limits.
const int kPinX = 4;
const int kPinY = 5;
#elif defined(ARDUINO_ARCH_ESP8266)
const int kPinX = A0;
const int kPinY = A0; // Compile fallback only; most ESP8266 boards expose one ADC pin.
#else
const int kPinX = A0;
const int kPinY = A1;
#endif

// Watch raw_x/raw_y while holding each end and while the stick is released.
// Copy the low/center/high counts into the corresponding calibration.
const PotCalib xCalibration{};
const PotCalib yCalibration{};

static Joystick2D<> makeJoystick()
{
    Joystick2D<>::Config config;
    config.readX = ArduinoAnalogRead(kPinX);
    config.readY = ArduinoAnalogRead(kPinY);
    config.calX = xCalibration;
    config.calY = yCalibration;
    config.invert_y = false; // Set true if increasing Y should point the other way.
    config.deadzone = Deadzone::RadialScaled; // Scale smoothly outside a round neutral region.
    config.deadzone_size = 0.12f; // Tune from repeated returns to center.
    config.geometry = JoystickGeometry::MagnitudeClamp; // Use Square for full diagonal axis travel.
    return Joystick2D<>(config);
}

auto joystick = makeJoystick();

void setup()
{
#if defined(ARDUINO_ARCH_ESP32)
    analogReadResolution(12);
    analogSetAttenuation(ADC_11db);
#endif
    Serial.begin(115200);
    delay(100);

    Serial.println();
    Serial.println("PotIO 04 - Joystick2D KY-023");
    Serial.println("Move the joystick and watch x/y/magnitude/angle.");
    Serial.println("For a simpler stick with assumed calibration, see AnalogStick in the README.");
#if defined(ARDUINO_ARCH_ESP8266)
    Serial.println("ESP8266 note: most boards need an external ADC or another board for true two-axis joystick input.");
#endif
}

void loop()
{
    joystick.update();

    const auto s = joystick.state();
    if (!s.status.valid)
    {
        Serial.println("joystick sample invalid - output unavailable; previous values retained");
        delay(20);
        return;
    }

    Serial.print("raw_x=");
    Serial.print(s.raw_x);
    Serial.print("  raw_y=");
    Serial.print(s.raw_y);
    Serial.print("  x=");
    Serial.print(s.x, 3);
    Serial.print("  y=");
    Serial.print(s.y, 3);
    Serial.print("  mag=");
    Serial.print(s.mag, 3);
    Serial.print("  angle_deg=");
    if (joystick.angleValid())
        Serial.println(joystick.angleDeg(), 1);
    else
        Serial.println("n/a");

    delay(20);
}
