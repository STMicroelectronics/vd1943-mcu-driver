# Changelog


## [2.1.0] - 2026-12-03

### Added
- CFA blender control: normal, damper or zero mode, with red, blue and
  green-in-blue alpha coefficients.
- GPIO controls: pin control, VSYNC, PWM and strobe outputs, pin read-back and
  sync mode. The follower sync mode requires exactly one GPIO in FSYNC input
  mode.

### Changed
- Requires [mcu-img-sensor](https://github.com/STMicroelectronics/mcu-img-sensor) 1.2.0 or later.

### Fixed
- Bayer pixel pattern reported for the flip + mirror orientation (GBRG).


## [2.0.0] - 2026-06-15

First implementation of the VD1943 driver compatible with the
[mcu-img-sensor](https://github.com/STMicroelectronics/mcu-img-sensor) `ll_img_sensor.h` API.

### Added
- Full `ll_img_sensor.h` vtable implementation for the VD1943 global-shutter
  sensor.
- Compatible sensor variants: Mono and RGBNIR, with CFA and ROM revision
  auto-detection.
- IMG and ISL stream support, with up to 4 concurrent contexts (ROI A/B/C/D).
- Global Shutter / Rolling Shutter selection per stream.
- Pixel depth selection (8 / 10 / 12 bpp) on the IMG stream.
- ROI selection and 2×2 sub-sampling.
- Manual exposure and gain control (analog and digital), latched atomically via
  group-parameter-hold.
- Line-length / frame-length configuration with MIPI-bandwidth-aware minimum
  line length.
- Unit-conversion helpers (gain float ↔ register, µs ↔ lines).
- Per-stream MIPI CSI-2 output configuration (virtual-channel, data-type).
- Generic controls: firmware error readback, image flip / mirror, shutter mode,
  MIPI inter-packet delay and pixel pattern.
