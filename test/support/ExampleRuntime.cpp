/**
 * MIT License
 *
 * @brief Runtime definitions for PotIO example syntax checks.
 *
 * @file ExampleRuntime.cpp
 * @author Little Man Builds (Darren Osborne)
 * @date 2026-08-07
 * @copyright Copyright © 2026 Little Man Builds
 */
#include <Arduino.h>
#include <esp32-hal-adc.h>

PotIOSerialMock Serial;
int (*potIOAnalogInput)() = nullptr;
std::uint32_t (*potIOMillivoltInput)() = nullptr;
void (*potIOAttenuation)(int, adc_attenuation_t) = nullptr;
