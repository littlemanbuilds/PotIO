/**
 * MIT License
 *
 * @brief Run the calibration example with valid and reversed ADC positions.
 *
 * @file test_calibration_example.cpp
 * @author Little Man Builds (Darren Osborne)
 * @date 2026-11-27
 * @copyright Copyright © 2026 Little Man Builds
 */

#include <PotIO.h>

#include <Arduino.h>
#include <cassert>
#include <cstring>
#include <string>

void setup();

namespace
{
const int *positions;
int position;
int availabilityChecks;
int sample;
bool noisy;
bool copyPrompt;
bool rejection;

void checkAdcInitialization()
{
    static std::string calls;
    static adc_attenuation_t common = ADC_0db;
    static adc_attenuation_t rawChannel = ADC_0db;
    potIOAnalogInput = [] { calls += 'r'; return rawChannel == ADC_2_5db ? 0 : 410; };
    potIOMillivoltInput = []() -> std::uint32_t {
        calls += 'm';
        return common == ADC_6db ? 1650u : 2500u;
    };
    potIOAttenuation = [](int pin, adc_attenuation_t attenuation) {
        if (pin == -1)
        {
            // A common update also overwrites the attenuation of an attached raw channel.
            rawChannel = common = attenuation;
            calls += 'a';
            return;
        }
        assert(pin == 4 && attenuation == ADC_2_5db);
        assert(!calls.empty() && calls.back() == 'r');
        rawChannel = attenuation;
        calls += 'p';
    };

    analogSetAttenuation(ADC_6db);
    assert(calls == "a");
    calls.clear();
    auto raw = PotIO::makePotAnalog(4u, 3);
    auto mv = PotIO::makePotMilliVolts<3300>(5u);
    auto legacy = PotIO::makePotMilliVolts<3300>(5u, PotIO::PotCalib{0u, 1650u, 3300u}, 11);
    assert(calls.empty());
    raw.update(1u);
    mv.update(1u);
    legacy.update(1u);
    assert(calls == "rprmm");
    assert(raw.valid() && raw.state().raw == 0u);
    assert(mv.valid() && mv.state().raw == 1650u && !mv.state().status.calibration_valid);
    assert(legacy.valid() && legacy.state().raw == 1650u && legacy.state().status.calibration_valid);
    raw.update(2u);
    mv.update(2u);
    assert(calls == "rprmmrm");
    assert(raw.valid() && raw.state().raw == 0u);
    assert(common == ADC_6db && rawChannel == ADC_2_5db);

    potIOAttenuation = nullptr;
    potIOMillivoltInput = nullptr;
}

void recordLine(const char *line)
{
    if (std::strcmp(line, "Press ENTER when ready.") == 0)
    {
        ++position;
        availabilityChecks = 0;
        sample = 0;
    }
    copyPrompt |= std::strstr(line, "Copy this line") != nullptr;
    rejection |= std::strstr(line, "Calibration rejected") != nullptr;
}

void capture(const int (&adc)[3], bool valid, bool moving = false)
{
    positions = adc;
    position = -1;
    noisy = moving;
    copyPrompt = false;
    rejection = false;
    setup();
    assert(position == (moving ? 0 : 2));
    assert(copyPrompt == valid);
    assert(rejection != valid);
}
}

int main()
{
    checkAdcInitialization();
    Serial.onLine = recordLine;
    Serial.inputAvailable = [] { return ++availabilityChecks == 2 ? 1 : 0; };
    Serial.readInput = []() -> int { return '\n'; };
    potIOAnalogInput = [] {
        assert(position >= 0 && position < 3);
        return positions[position] + (noisy && ++sample % 2 == 0 ? 100 : 0);
    };

    const int valid[] = {100, 2000, 4000};
    const int reversed[] = {4000, 2000, 100};
    const int tooShort[] = {1700, 1950, 2200};
    capture(valid, true);
    capture(reversed, false);
    capture(tooShort, false);
    capture(valid, false, true);
}
