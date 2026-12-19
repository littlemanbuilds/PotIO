/**
 * MIT License
 *
 * @file 07_PotSteering.ino
 * @brief Use a potentiometer as steering-style normalized input.
 *
 * @author Little Man Builds (Darren Osborne)
 * @date 2026-06-02
 * @copyright Copyright © 2026 Little Man Builds
 *
 * This example is about input interpretation, not motor control. PotIO reads a
 * steering-style pot and gives a clean centered value:
 *
 *   -1.0 = left side of calibrated travel
 *    0.0 = calibrated center
 *   +1.0 = right side of calibrated travel
 *
 * The consuming application decides whether and how to use the input.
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

// Use the wiring in example 01. Replace these defaults with the PotCalib line
// from example 02 and, optionally, measured electrical bounds around that travel.
// Strict mode reports CalibrationInvalid until measured calibration is supplied.
static const PotCalib steeringCalibration{};
static const RawBounds steeringBounds{};

using SteeringPot = LinearPot<ArduinoAnalogRead,
                                     EMAFilter,
                                     SlewRate,
                                     ShapeIdentity>;

static SteeringPot makeSteeringPot()
{
    SteeringPot::Config cfg;
    cfg.reader = ArduinoAnalogRead(kPotPin, 11);
    cfg.calib = steeringCalibration;
    cfg.calibration_policy = CalibrationPolicy::RequireValid;
    // Bounds screen raw readings before mapping. For example, with measured
    // travel of 200–3900 counts, explicitly chosen bounds of 100–4000 allow
    // for margin. A wiring fault can still produce a reading in range.
    cfg.raw_bounds = steeringBounds;

    // A little smoothing removes ADC twitch without hiding the live input.
    cfg.filter.alpha = 0.12f;

    // Slew limiting prevents sudden jumps in the interpreted input value.
    // It does not drive a motor and it is not a safety system.
    cfg.rate.units_per_s = 5.0f;

    return SteeringPot(cfg);
}

static int toDisplayPercent(float centered)
{
    const float t = clamp01((centered + 1.0f) * 0.5f);
    return static_cast<int>((t * 100.0f) + 0.5f);
}

static SteeringPot steering = makeSteeringPot();
static RollingJitterStats<50> jitter;
static bool measuringJitter = false;

void setup()
{
#if defined(ARDUINO_ARCH_ESP32)
    analogReadResolution(12);
#endif
    Serial.begin(115200);
    delay(100);

    Serial.println();
    Serial.println("PotIO 07 - Steering-style input");
    Serial.println("Paste measured calibration from example 02 before reading steering input.");
    Serial.println("Hold the pot still and send j for a 50-sample raw jitter measurement.");
}

void loop()
{
    if (Serial.available() > 0 && Serial.read() == 'j')
    {
        jitter.reset();
        measuringJitter = true;
    }

    steering.update();
    const auto s = steering.state();
    if (!s.status.valid)
    {
        if (measuringJitter)
            Serial.println("Jitter measurement interrupted. Hold still and send j to retry.");
        measuringJitter = false;
        Serial.print("Input unavailable. Error code: ");
        Serial.println(static_cast<int>(s.status.error));
        delay(20);
        return;
    }

    if (measuringJitter)
    {
        jitter.observe(s.raw);
        if (jitter.full())
        {
            measuringJitter = false;
            Serial.print("Stationary peak-to-peak ADC counts: ");
            Serial.println(jitter.peak_to_peak());
        }
    }

    Serial.print("centered=");
    Serial.print(s.centered, 3);
    Serial.print("  display_percent=");
    Serial.println(toDisplayPercent(s.centered));

    delay(20);
}
