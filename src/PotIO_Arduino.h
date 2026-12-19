/**
 * MIT License
 *
 * @brief Arduino platform readers and helpers (analog read, ESP32 attenuation).
 *
 * @file PotIO_Arduino.h
 * @author Little Man Builds (Darren Osborne)
 * @date 2026-06-02
 * @copyright Copyright © 2026 Little Man Builds
 */

#pragma once

#include <limits.h>
#include <stdint.h>

#include "PotIO_Compatibility.h"

#if defined(ARDUINO_ARCH_ESP32)
#include <esp32-hal-adc.h>
#endif

namespace PotIO
{
    /**
     * @brief Initialize an ESP32 ADC channel and set its attenuation after Arduino startup.
     *
     * @param pin ADC pin in Arduino numbering.
     * @param attn_db Requested attenuation (0, 3, 6 or 11 dB).
     */
    inline void setEsp32PinAttenuation(uint8_t pin, int attn_db) noexcept;

#if defined(ARDUINO_ARCH_ESP32)
    namespace detail
    {
        /**
         * @brief Convert a requested attenuation to the Arduino ESP32 setting.
         *
         * @param db Requested attenuation in dB.
         * @return Corresponding supported attenuation.
         */
        inline adc_attenuation_t esp32_attenuation(int db) noexcept
        {
            if (db >= 11)
                return ADC_11db;
            if (db >= 6)
                return ADC_6db;
            if (db >= 3)
                return ADC_2_5db;
            return ADC_0db;
        }
    } ///< namespace detail
#endif

    /**
     * @brief Reader adapter around Arduino analogRead().
     *
     * @details
     * On Arduino cores where analogReadResolution() can be configured, the default full-scale
     * may not match your runtime resolution. For best results:
     *  - define POTIO_ARDUINO_ADC_FULLSCALE, or
     *  - create your own Reader with a correct `kFullScale`.
     */
    struct ArduinoAnalogRead
    {
        static constexpr int kFullScale = POTIO_ARDUINO_ADC_FULLSCALE; ///< Default full-scale in raw units.

        uint8_t pin{0}; ///< ADC pin (Arduino numbering).

        /**
         * @brief Construct an Arduino analog reader for one pin.
         *
         * @param p ADC pin in Arduino numbering.
         */
        explicit ArduinoAnalogRead(uint8_t p = 0) noexcept : pin(p) {}

        /**
         * @brief Select an ESP32 pin attenuation to apply before the first reported reading.
         *
         * @param p ADC pin in Arduino numbering.
         * @param attenuation_db Requested attenuation, or a negative value to keep the current setting.
         */
        ArduinoAnalogRead(uint8_t p, int attenuation_db) noexcept
            : pin(p)
        {
#if defined(ARDUINO_ARCH_ESP32)
            pending_attenuation_ = attenuation_db;
#else
            (void)attenuation_db;
#endif
        }

        /**
         * @brief Perform a raw ADC read.
         *
         * @return Raw ADC value, or a negative reader failure outside Arduino builds.
         */
        int operator()() const noexcept
        {
#if defined(ARDUINO)
#if defined(ARDUINO_ARCH_ESP32)
            if (pending_attenuation_ >= 0)
            {
                setEsp32PinAttenuation(pin, pending_attenuation_);
                pending_attenuation_ = -1;
            }
#endif
            return static_cast<int>(::analogRead(pin));
#else
            return -1;
#endif
        }

#if defined(ARDUINO_ARCH_ESP32)
    private:
        mutable int pending_attenuation_{-1};
#endif
    };

#if defined(ARDUINO_ARCH_ESP32)
    /**
     * @brief ESP32 reader adapter returning millivolts via analogReadMilliVolts().
     *
     * @details
     * Configure common attenuation in the application before reading. The ESP32
     * core uses that setting when creating its millivolt calibration handle.
     *
     * @tparam FullScaleMv Full-scale in mV (used as kFullScale for calibration).
     */
    template <int FullScaleMv = 3300>
    struct ArduinoAnalogReadMilliVolts
    {
        static constexpr int kFullScale = FullScaleMv; ///< Full-scale in mV.
        uint8_t pin{0};                                ///< ADC pin (Arduino numbering).

        /**
         * @brief Construct an ESP32 millivolt reader for one pin.
         *
         * @param p ADC pin in Arduino numbering.
         */
        explicit ArduinoAnalogReadMilliVolts(uint8_t p = 0) noexcept : pin(p) {}

        /**
         * @brief Perform an ADC read in millivolts.
         *
         * @return ADC value in mV, or a negative failure if it cannot fit in int.
         */
        int operator()() const noexcept
        {
            const uint32_t mv = ::analogReadMilliVolts(pin);
            return mv > static_cast<uint32_t>(INT_MAX) ? -1 : static_cast<int>(mv);
        }
    };
#endif

    /**
     * @brief Prime an ESP32 ADC channel, then apply its pin attenuation (no-op elsewhere).
     *
     * @param pin ADC pin.
     * @param attn_db Attenuation in dB (0, 3, 6, 11 typical).
     */
    inline void setEsp32PinAttenuation(uint8_t pin, int attn_db) noexcept
    {
#if defined(ARDUINO_ARCH_ESP32)
        // Arduino-ESP32 3.3.8 ignores per-pin attenuation before the first read
        // has attached the ADC channel. The priming conversion is discarded.
        (void)::analogRead(pin);
        ::analogSetPinAttenuation(pin, detail::esp32_attenuation(attn_db));
#else
        (void)pin;
        (void)attn_db;
#endif
    }

} ///< namespace PotIO
