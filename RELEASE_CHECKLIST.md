# PotIO v2.0.0 Release Checklist

Use this checklist for the v2.0.0 working candidate and the separate exact-commit release.

## Working candidate

- [ ] `POTIO_VERSION`, its numeric macros, manifests, README and changelog agree.
- [ ] The migration guide covers calibration provenance, ADC ownership, tracking, frame freshness and persistence.
- [ ] Public declarations and sketches remain C++11 compatible and keep their original creation dates.
- [ ] Reader, configuration and calibration failures preserve last-good sample identity and report invalid status.
- [ ] Regression checks cover hold/reset policies, joystick geometry and atomicity, cyclic tracking and stepped event history.
- [ ] GCC, Clang, reader full-scale checks, ASan/UBSan, and sketch syntax and runtime checks pass.
- [ ] The portable sketch builds on every environment in `platformio.ini`.
- [ ] All eight public sketches build for the pinned ESP32-S3 environment.
- [ ] Arduino keyword entries use the required tab delimiter and reflect the public API.
- [ ] The working public inventory matches `test/package_inventory.txt` and passes the repository checks.
- [ ] The working-copy PlatformIO preview matches the expected files and bytes, and the portable sketch and all eight examples build against the unpacked package.

## Recorded bench qualification

| Scope | Disposition |
|---|---|
| ESP32-S3 ADC and guarded LinearPot | The isolated bench verified the selected ADC lifecycle, calibration, mapping and full guarded travel. |
| Joystick2D, AnalogStick and switch | Physical returns, geometry, settling and the corrected active-low switch were observed. Both joystick ADC axes clipped at the endpoints. |
| Five-position SteppedPot | Physical sweeps reached every step in both directions. Target regressions covered exact thresholds and reader rejection. |
| Electrical plausibility | Protected low and high rails were rejected and normal operation recovered after reconnection. All 400 settled open-wiper samples were accepted within bounds. Sensor integrity requires separate means when the application must detect that fault. |
| ContinuousPot on ESP32-S3 | Target regression tests used injected readers. A genuine cyclic sensor has yet to be physically qualified. |
| Exact calibration and ADC teaching sketches | The bench used a dedicated qualification application. The public calibration sketch was exercised with modeled inputs. Physical observations cover the bench setup described in the README. |

Keep the hardware disposition tied to the measured board, sensors, circuit and ADC settings.
Any release applicability decision about deferred physical cyclic or sketch-specific
qualification belongs with the exact release review.

## Exact release commit and distributions

- [ ] Final release date, commit, tag and release notes are reconciled.
- [ ] CI is green for the exact release commit.
- [ ] The full Git index and committed bytes and modes match the approved public tree.
- [ ] GitHub source ZIP/TAR, PlatformIO TAR and Arduino ZIP references pass exact-commit inventory and byte checks.
- [ ] Every final distribution digest and applicable hardware record is bound to the independent release review.
- [ ] A separately authorized publication has been followed by verification of each actual public download.
