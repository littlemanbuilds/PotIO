/**
 * MIT License
 *
 * @brief Two-axis joystick with explicit validity, calibration, geometry, deadzones, shaping, filtering, and slew limiting.
 *
 * @file PotIO_Joystick2D.h
 * @author Little Man Builds (Darren Osborne)
 * @date 2026-06-02
 * @copyright Copyright © 2026 Little Man Builds
 */

#pragma once

#include <stdint.h>
#include <math.h>

#include "PotIO_Detail.h"
#include "PotIO_Filters.h"
#include "PotIO_RateLimit.h"
#include "PotIO_Shaping.h"
#include "PotIO_Arduino.h"

namespace PotIO
{
    /**
     * @brief Two-axis joystick with calibrated output in [-1,1].
     *
     * @details
     * Both axes form one acquisition. If either reader fails, neither axis
     * advances its processing history. The last good X/Y output is retained and
     * State::status.valid becomes false.
     */
    template <typename ReadX = ArduinoAnalogRead, typename ReadY = ArduinoAnalogRead,
              typename FilterX = EMAFilter, typename FilterY = EMAFilter,
              typename RateX = NoRateLimit, typename RateY = NoRateLimit,
              typename ShapeX = ShapeIdentity, typename ShapeY = ShapeIdentity,
              bool ComputeMag = true, bool ComputeAngle = true>
    class Joystick2D
    {
    public:
        /** @brief Configuration bundle for Joystick2D. */
        struct Config
        {
            ReadX readX{};                                                              ///< X-axis reader.
            ReadY readY{};                                                              ///< Y-axis reader.
            PotCalib calX{};                                                            ///< X-axis calibration.
            PotCalib calY{};                                                            ///< Y-axis calibration.
            CalibrationPolicy calibration_policy{CalibrationPolicy::PermissiveDefault}; ///< Calibration failure policy.
            uint16_t min_calibration_span{1u};                                          ///< Minimum raw span each side of center.
            Deadzone deadzone{Deadzone::RadialScaled};                                  ///< Deadzone strategy.
            float deadzone_size{0.12f};                                                 ///< Deadzone fraction in [0,0.95].
            JoystickGeometry geometry{JoystickGeometry::Square};                        ///< Input transform and published output geometry.
            float angle_min_magnitude{0.001f};                                          ///< Magnitude below which angle is semantically invalid.
            float max_dt_s{0.5f};                                                       ///< Largest accepted processing gap in seconds.
            InvalidSamplePolicy invalid_sample_policy{InvalidSamplePolicy::HoldState};  ///< Recovery-history policy.
            FilterX fx{};                                                               ///< X filter.
            FilterY fy{};                                                               ///< Y filter.
            RateX rx{};                                                                 ///< X rate limiter.
            RateY ry{};                                                                 ///< Y rate limiter.
            ShapeX sx{};                                                                ///< X response shaper.
            ShapeY sy{};                                                                ///< Y response shaper.
            RawBounds raw_bounds_x{}; ///< Optional inclusive X raw plausibility envelope.
            RawBounds raw_bounds_y{}; ///< Optional inclusive Y raw plausibility envelope.
            bool invert_x{false};     ///< Reverse the calibrated X direction.
            bool invert_y{false};     ///< Reverse the calibrated Y direction.
        };

        /** @brief Public state produced by update(). */
        struct State
        {
            float x{0.f};            ///< Retained X output in [-1,1].
            float y{0.f};            ///< Retained Y output in [-1,1].
            float mag{0.f};          ///< Retained vector length when enabled, capped at one for square geometry.
            float angle{0.f};        ///< Retained angle in radians when enabled and meaningful.
            bool angle_valid{false}; ///< True when angle represents a non-neutral vector.
            uint32_t t_ms{0};        ///< Timestamp of the latest update attempt.
            SampleStatus status{};   ///< Validity, sample timestamp, sequence, and quality.
            uint16_t raw_x{0};        ///< X reading used for the retained frame.
            uint16_t raw_y{0};        ///< Y reading used for the retained frame.
            bool input_neutral{false}; ///< Both calibrated inputs are zero after deadzone, before processing.
        };

        using Frame = State; ///< POD-style latest-state frame.

        /**
         * @brief Construct an unseeded device with default configuration and cache its reader range.
         */
        Joystick2D() noexcept(noexcept(Config{})) { precompute_(); }

        /**
         * @brief Copy configuration into an unseeded device.
         *
         * @param c Configuration; validity is checked during update().
         */
        explicit Joystick2D(const Config &c) : cfg_(c) { precompute_(); }

        /**
         * @brief Select the clock used by update().
         *
         * @param fn Millisecond clock, or nullptr for Arduino millis() (zero on a host).
         */
        void setTimeSource(TimeFn fn) noexcept
        {
            if (time_fn_ == fn)
                return;
            time_fn_ = fn;
            dt_ = detail::DtState{};
            detail::mark_failure(st_.status, ReadError::NoSample, false, QualityNone);
            st_.angle_valid = false;
        }

        /** @brief Update using the configured/default time source. */
        void update() noexcept { update(detail::time_now_ms(time_fn_)); }

        /**
         * @brief Update using elapsed time since the preceding timestamp-only call.
         *
         * @param now_ms Current millisecond tick; first call uses zero elapsed time.
         * @note The attempt clock advances even on failure. Explicit-dt calls do not advance it.
         */
        void update(uint32_t now_ms) noexcept { update(now_ms, dt_.step(now_ms)); }

        /**
         * @brief Acquire and process one two-axis sample.
         *
         * @param now_ms Current millisecond timestamp.
         * @param dt_s Elapsed processing seconds, finite and in [0,max_dt_s].
         * @note Does not advance the internal timestamp-only clock. Failure retains output values.
         */
        void update(uint32_t now_ms, float dt_s) noexcept
        {
            st_.t_ms = now_ms;

            const bool cal_x_ok = detail::calibration_valid(cfg_.calX, fs_x_, cfg_.min_calibration_span);
            const bool cal_y_ok = detail::calibration_valid(cfg_.calY, fs_y_, cfg_.min_calibration_span);
            const bool calibration_ok = cal_x_ok && cal_y_ok;
            const uint16_t quality = calibration_ok ? QualityNone : QualityCalibrationFallback;

            const ReadError config_error = validate_config_();
            if (config_error != ReadError::None)
            {
                fail_(config_error, calibration_ok, quality);
                return;
            }
            if (!calibration_ok && cfg_.calibration_policy == CalibrationPolicy::RequireValid)
            {
                fail_(ReadError::CalibrationInvalid, false, QualityNone);
                return;
            }

            const ReadError timing_error = detail::validate_dt(dt_s, cfg_.max_dt_s);
            if (timing_error != ReadError::None)
            {
                fail_(timing_error, calibration_ok, quality);
                return;
            }

            const RawSample sample_x = detail::acquire(cfg_.readX, fs_x_, cfg_.raw_bounds_x);
            const RawSample sample_y = detail::acquire(cfg_.readY, fs_y_, cfg_.raw_bounds_y);
            if (!sample_x.valid || !sample_y.valid)
            {
                fail_(!sample_x.valid ? sample_x.error : sample_y.error, calibration_ok, quality);
                return;
            }

            float x = detail::to_centered(detail::map_raw_to_01(sample_x.raw, cfg_.calX, fs_x_, cal_x_ok));
            float y = detail::to_centered(detail::map_raw_to_01(sample_y.raw, cfg_.calY, fs_y_, cal_y_ok));
            if (cfg_.invert_x)
                x = -x;
            if (cfg_.invert_y)
                y = -y;

            apply_deadzone_(x, y);
            const bool input_neutral = x == 0.f && y == 0.f;
            apply_geometry_(x, y);
            const bool circular = cfg_.geometry != JoystickGeometry::Square;
            const bool has_previous_output = has_processing_sample_;

            detail::PolicyTrial<ShapeX> shape_x(cfg_.sx);
            detail::PolicyTrial<ShapeY> shape_y(cfg_.sy);
            detail::PolicyTrial<FilterX> filter_x(cfg_.fx);
            detail::PolicyTrial<FilterY> filter_y(cfg_.fy);
            detail::PolicyTrial<RateX> rate_x(cfg_.rx);
            detail::PolicyTrial<RateY> rate_y(cfg_.ry);
            const float shaped_x = shape_x.value()(clamp11(x));
            const float shaped_y = shape_y.value()(clamp11(y));
            if (!detail::finite_float(shaped_x) || !detail::finite_float(shaped_y))
            {
                fail_(ReadError::InvalidConfiguration, calibration_ok, quality);
                return;
            }

            float filtered_x = shaped_x;
            float filtered_y = shaped_y;
            if (has_previous_output)
            {
                filtered_x = filter_x.value()(filtered_x_, shaped_x);
                filtered_y = filter_y.value()(filtered_y_, shaped_y);
                if (!detail::finite_float(filtered_x) || !detail::finite_float(filtered_y))
                {
                    fail_(ReadError::InvalidConfiguration, calibration_ok, quality);
                    return;
                }
            }

            float output_x = filtered_x;
            float output_y = filtered_y;
            if (circular)
            {
                output_x = clamp11(output_x);
                output_y = clamp11(output_y);
                clamp_magnitude_(output_x, output_y);
            }
            if (has_previous_output)
            {
                output_x = rate_x.value()(st_.x, output_x, dt_s);
                output_y = rate_y.value()(st_.y, output_y, dt_s);
                if (!detail::finite_float(output_x) || !detail::finite_float(output_y))
                {
                    fail_(ReadError::InvalidConfiguration, calibration_ok, quality);
                    return;
                }
            }

            shape_x.commit();
            shape_y.commit();
            filter_x.commit();
            filter_y.commit();
            rate_x.commit();
            rate_y.commit();
            filtered_x_ = clamp11(filtered_x);
            filtered_y_ = clamp11(filtered_y);
            has_processing_sample_ = true;

            output_x = clamp11(output_x);
            output_y = clamp11(output_y);
            if (circular && has_previous_output)
                constrain_step_(output_x, output_y);
            st_.x = output_x;
            st_.y = output_y;

            st_.raw_x = static_cast<uint16_t>(sample_x.raw);
            st_.raw_y = static_cast<uint16_t>(sample_y.raw);
            st_.input_neutral = input_neutral;

            const float vector_mag = sqrt(st_.x * st_.x + st_.y * st_.y);
            st_.mag = ComputeMag ? ((vector_mag > 1.f) ? 1.f : vector_mag) : 0.f;

            if (ComputeAngle && vector_mag > cfg_.angle_min_magnitude)
            {
                st_.angle = atan2(st_.y, st_.x);
                st_.angle_valid = true;
            }
            else
            {
                st_.angle = 0.f;
                st_.angle_valid = false;
            }

            detail::mark_success(st_.status, now_ms, calibration_ok, quality);
        }

        /**
         * @brief Get a reference to the latest state.
         *
         * @return Internal state, changed by subsequent updates or resets; check status.valid for freshness.
         */
        POTIO_NODISCARD const State &state() const noexcept { return st_; }

        /**
         * @brief Copy the latest state for application-owned storage.
         *
         * @return State snapshot including validity and retained values; concurrent access requires synchronization.
         */
        POTIO_NODISCARD Frame frame() const noexcept { return st_; }

        /**
         * @brief Check whether the latest update produced usable data.
         *
         * @return True for a successful latest update, false initially or after failure.
         */
        POTIO_NODISCARD bool valid() const noexcept { return st_.status.valid; }

        /**
         * @brief Get latest X-axis value.
         *
         * @return Retained X output in [-1,1]; check valid() for freshness.
         */
        POTIO_NODISCARD float x() const noexcept { return st_.x; }

        /**
         * @brief Get latest Y-axis value.
         *
         * @return Retained Y output in [-1,1]; check valid() for freshness.
         */
        POTIO_NODISCARD float y() const noexcept { return st_.y; }

        /**
         * @brief Get latest radial magnitude.
         *
         * @return Retained magnitude clamped to [0,1], or zero when ComputeMag is false.
         */
        POTIO_NODISCARD float magnitude() const noexcept { return st_.mag; }

        /**
         * @brief True when angleRad()/angleDeg() is meaningful.
         *
         * @return True for a valid non-neutral vector when ComputeAngle is enabled.
         */
        POTIO_NODISCARD bool angleValid() const noexcept { return st_.angle_valid; }

        /**
         * @brief Get latest angle in radians; check angleValid() at neutral.
         *
         * @return Angle in [-pi,pi]; zero for neutral/disabled angle on a successful update. Check angleValid().
         */
        POTIO_NODISCARD float angleRad() const noexcept { return st_.angle; }

        /**
         * @brief Get latest angle in degrees; check angleValid() at neutral.
         *
         * @return Angle in [-180,180]; check angleValid() before interpreting it.
         */
        POTIO_NODISCARD float angleDeg() const noexcept { return rad2deg(st_.angle); }

        /**
         * @brief Replace configuration.
         *
         * @param c New configuration bundle.
         * @param reset_state Clear public state as well as processing history.
         */
        void setConfig(const Config &c, bool reset_state = false) noexcept
        {
            const bool coordinates_changed = !detail::calib_equal(cfg_.calX, c.calX) ||
                                             !detail::calib_equal(cfg_.calY, c.calY) ||
                                             cfg_.calibration_policy != c.calibration_policy ||
                                             cfg_.min_calibration_span != c.min_calibration_span ||
                                             cfg_.invert_x != c.invert_x || cfg_.invert_y != c.invert_y ||
                                             cfg_.geometry != c.geometry || cfg_.deadzone != c.deadzone ||
                                             cfg_.deadzone_size != c.deadzone_size;
            cfg_ = c;
            precompute_();
            detail::mark_failure(st_.status, ReadError::NoSample, false, QualityNone);
            st_.angle_valid = false;
            if (reset_state)
                resetState();
            else if (coordinates_changed)
                reset_processing_();
        }

        /** @brief Clear public state, timing, and processing history. */
        void resetState() noexcept
        {
            st_ = State{};
            dt_ = detail::DtState{};
            reset_processing_();
        }

        /**
         * @brief Get X reader full-scale.
         *
         * @return Positive X reader maximum, or one for an invalid declaration rejected on update.
         */
        POTIO_NODISCARD int fullScaleX() const noexcept { return fs_x_; }

        /**
         * @brief Get Y reader full-scale.
         *
         * @return Positive Y reader maximum, or one for an invalid declaration rejected on update.
         */
        POTIO_NODISCARD int fullScaleY() const noexcept { return fs_y_; }

    private:
        /**
         * @brief Cache the reader range, substituting one for an invalid declaration.
         * Invalid declarations still cause update() to reject the configuration.
         */
        void precompute_() noexcept
        {
            const int declared_x = detail::FullScale<ReadX>::value;
            const int declared_y = detail::FullScale<ReadY>::value;
            full_scale_valid_ = declared_x > 0 && declared_y > 0;
            fs_x_ = (declared_x > 0) ? declared_x : 1;
            fs_y_ = (declared_y > 0) ? declared_y : 1;
        }

        /**
         * @brief Validate device settings and available policy validation hooks.
         *
         * @return InvalidConfiguration for unusable settings, otherwise None; calibration is checked separately.
         */
        ReadError validate_config_() const noexcept
        {
            if (!full_scale_valid_ || cfg_.min_calibration_span == 0u)
                return ReadError::InvalidConfiguration;
            if (!detail::raw_bounds_valid(cfg_.raw_bounds_x, fs_x_, cfg_.calX, cfg_.min_calibration_span) ||
                !detail::raw_bounds_valid(cfg_.raw_bounds_y, fs_y_, cfg_.calY, cfg_.min_calibration_span))
                return ReadError::InvalidConfiguration;
            if (!detail::valid_calibration_policy(cfg_.calibration_policy) ||
                !detail::valid_invalid_sample_policy(cfg_.invalid_sample_policy) ||
                !detail::valid_deadzone(cfg_.deadzone) ||
                !detail::valid_geometry(cfg_.geometry))
                return ReadError::InvalidConfiguration;
            if (!detail::finite_float(cfg_.deadzone_size) || cfg_.deadzone_size < 0.f || cfg_.deadzone_size > 0.95f)
                return ReadError::InvalidConfiguration;
            if (!detail::finite_float(cfg_.angle_min_magnitude) || cfg_.angle_min_magnitude < 0.f || cfg_.angle_min_magnitude > 1.f)
                return ReadError::InvalidConfiguration;
            if (!detail::finite_float(cfg_.max_dt_s) || cfg_.max_dt_s <= 0.f)
                return ReadError::InvalidConfiguration;
            if (!detail::policy_valid(cfg_.fx) || !detail::policy_valid(cfg_.fy) ||
                !detail::policy_valid(cfg_.rx) || !detail::policy_valid(cfg_.ry) ||
                !detail::policy_valid(cfg_.sx) || !detail::policy_valid(cfg_.sy))
                return ReadError::InvalidConfiguration;
            return ReadError::None;
        }

        /**
         * @brief Apply the configured deadzone before geometry and shaping.
         *
         * @param x Finite centered X coordinate, modified in place.
         * @param y Finite centered Y coordinate, modified in place.
         */
        void apply_deadzone_(float &x, float &y) const noexcept
        {
            const float dz = cfg_.deadzone_size;

            if (cfg_.deadzone == Deadzone::None)
                return;

            if (cfg_.deadzone == Deadzone::Axial || cfg_.deadzone == Deadzone::AxialScaled)
            {
                x = detail::axial_deadzone(x, dz, cfg_.deadzone == Deadzone::AxialScaled);
                y = detail::axial_deadzone(y, dz, cfg_.deadzone == Deadzone::AxialScaled);
                return;
            }

            const float m = sqrt(x * x + y * y);
            if (m <= dz)
            {
                x = 0.f;
                y = 0.f;
                return;
            }

            if (cfg_.deadzone == Deadzone::RadialScaled && m > kEps)
            {
                // Only scale the unit-circle portion. Square-corner vectors with
                // magnitude > 1 are never amplified by the radial remap.
                const float bounded_m = (m > 1.f) ? 1.f : m;
                const float scaled_m = (bounded_m - dz) / (1.f - dz);
                const float scale = (m > 1.f) ? 1.f : (scaled_m / m);
                x *= scale;
                y *= scale;
            }
        }

        /**
         * @brief Constrain or transform a square-domain vector using the configured geometry.
         *
         * @param x Finite X coordinate, clamped and modified in place.
         * @param y Finite Y coordinate, clamped and modified in place.
         */
        void apply_geometry_(float &x, float &y) const noexcept
        {
            x = clamp11(x);
            y = clamp11(y);

            if (cfg_.geometry == JoystickGeometry::Square)
                return;

            if (cfg_.geometry == JoystickGeometry::MagnitudeClamp)
            {
                clamp_magnitude_(x, y);
                return;
            }

            if (cfg_.geometry == JoystickGeometry::SquareToCircle)
            {
                // Smooth square-to-circle mapping. Independent per-axis calibration
                // can already account for unequal X/Y spans before this transform.
                const float x0 = x;
                const float y0 = y;
                const float x_term = 1.f - 0.5f * y0 * y0;
                const float y_term = 1.f - 0.5f * x0 * x0;
                x = x0 * sqrt((x_term > 0.f) ? x_term : 0.f);
                y = y0 * sqrt((y_term > 0.f) ? y_term : 0.f);
            }
        }

        /**
         * @brief Constrain vector length to one while preserving its direction.
         *
         * @param x X component to scale if necessary.
         * @param y Y component to scale if necessary.
         */
        static void clamp_magnitude_(float &x, float &y) noexcept
        {
            const float m = sqrt(x * x + y * y);
            if (m > 1.f)
            {
                x /= m;
                y /= m;
            }
        }

        /**
         * @brief Clamp to the unit circle within each axis's allowed step.
         *
         * @param x Candidate X component, shortened in place if necessary.
         * @param y Candidate Y component, shortened in place if necessary.
         */
        void constrain_step_(float &x, float &y) const noexcept
        {
            const float length_squared = x * x + y * y;
            if (length_squared <= 1.f)
                return;

            const float length = sqrt(length_squared);
            float circle_x = x / length;
            float circle_y = y / length;
            const float allowed_x = within_step_(circle_x, st_.x, x);
            const float allowed_y = within_step_(circle_y, st_.y, y);

            // If one interval excludes the radial projection, use its nearest
            // endpoint and solve the circle for the other axis. Both intervals
            // cannot exclude it since the previous output is inside the circle.
            if (allowed_x != circle_x)
                circle_y = copysignf(sqrt(1.f - allowed_x * allowed_x), y);
            else if (allowed_y != circle_y)
                circle_x = copysignf(sqrt(1.f - allowed_y * allowed_y), x);
            x = within_step_(circle_x, st_.x, x);
            y = within_step_(circle_y, st_.y, y);
        }

        /**
         * @brief Bound a coordinate between the previous and proposed positions.
         *
         * @param value Candidate coordinate.
         * @param previous Previous published coordinate.
         * @param proposed Coordinate allowed by the rate policy.
         * @return Candidate clipped to the closed step interval.
         */
        static float within_step_(float value, float previous, float proposed) noexcept
        {
            const float low = (previous < proposed) ? previous : proposed;
            const float high = (previous > proposed) ? previous : proposed;
            return (value < low) ? low : (value > high ? high : value);
        }

        /**
         * @brief Mark this attempt invalid and apply the selected history recovery policy.
         *
         * @param error Failure reason.
         * @param calibration_ok Whether configured calibration is usable.
         * @param quality Quality flags for this attempt.
         */
        void fail_(ReadError error, bool calibration_ok, uint16_t quality) noexcept
        {
            detail::mark_failure(st_.status, error, calibration_ok, quality);
            st_.angle_valid = false;
            if (cfg_.invalid_sample_policy == InvalidSamplePolicy::ResetProcessing)
                reset_processing_();
        }

        /**
         * @brief Discard filter history so the next accepted input seeds processing.
         * Public output and the attempt clock are retained.
         */
        void reset_processing_() noexcept
        {
            filtered_x_ = 0.f;
            filtered_y_ = 0.f;
            has_processing_sample_ = false;
        }

        Config cfg_{};
        State st_{};
        int fs_x_{1};
        int fs_y_{1};
        bool full_scale_valid_{true};
        TimeFn time_fn_{nullptr};
        detail::DtState dt_{};
        float filtered_x_{0.f};
        float filtered_y_{0.f};
        bool has_processing_sample_{false};
    };

} ///< namespace PotIO
