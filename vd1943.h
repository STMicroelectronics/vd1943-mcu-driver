/**
 ******************************************************************************
 * @file    vd1943.h
 * @author  IMD Software Team
 * @brief   Driver of the VD1943 global shutter image sensor.
 ******************************************************************************
 * @attention
 *
 * Copyright (c) 2026 STMicroelectronics.
 * All rights reserved.
 *
 * This software is licensed under terms that can be found in the LICENSE file
 * in the root directory of this software component.
 * If no LICENSE file comes with this software, it is provided AS-IS.
 *
 * Some of the content of this file contains AI generated output.
 ******************************************************************************
 */

#ifndef VD1943_H
#define VD1943_H

/**
 * @file vd1943.h
 * @brief ST VD1943 image sensor driver — low-level API.
 *
 * This header exposes the sensor-specific implementation of the
 * @ref img_sensor_ctx_t virtual-table for the ST VD1943 image sensor.
 * It provides:
 *   - A constructor (@ref vd1943_new) that wires every callback into
 *     the generic context.
 *   - All low-level functions that implement the @ref ll_img_sensor.h
 *     interface (init, stream control, pixel format, ROI, timing,
 *     exposure / gain, unit conversion, generic controls).
 *
 * The driver communicates with the sensor over I²C and outputs image
 * data over MIPI CSI-2.
 */

#include "ll_img_sensor.h"
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief VD1943 optical revision (colour-filter variant).
 */
typedef enum {
    VD1943_OPTICAL_REV_MONO,    /**< Monochrome (no CFA) */
    VD1943_OPTICAL_REV_RGBNIR,  /**< RGB + NIR CFA */
} vd1943_optical_rev_t;

/**
 * @brief VD1943 driver-private context.
 *
 * Stored in @c img_sensor_ctx_t::private_data.  Allocated by the caller and
 * zeroed by @ref vd1943_new.
 */
typedef struct ll_img_sensor_vd1943_ctx {
    vd1943_optical_rev_t optical_rev; /**< Optical revision read at boot */
    uint32_t pixel_clock_hz;          /**< Pixel clock (Hz) */
    uint64_t context_sequence;        /**< 2bit for each stream, used for frame sync in multi stream scenario */
    uint8_t context_sequence_size;    /**< number of stream sequence used, e.g., 1 for single stream, 2 for dual stream, etc. */
} ll_img_sensor_vd1943_ctx_t;

/**
 * @brief Firmware error code read via @ref LL_IMG_SENSOR_CTRL_FW_ERROR.
 */
typedef uint16_t ll_img_sensor_vd1943_ctrl_fw_error_t;


/**
 * @brief Shutter mode for the VD1943 (Rolling Shutter or Global Shutter).
 */
 typedef enum {
    VD1943_GLOBAL_SHUTTER = 0,
    VD1943_ROLLING_SHUTTER = 1,
} vd1943_shutter_type_t;

typedef struct {
    ll_img_sensor_stream_id_t stream_id;
    vd1943_shutter_type_t type;
}ll_img_sensor_vd1943_ctrl_shutter_mode_t;

typedef struct {
    ll_img_sensor_stream_id_t stream_id;
    img_sensor_pixel_pattern_t pixel_pattern;
} ll_img_sensor_vd1943_ctrl_pixel_pattern_t;

typedef enum {
    LL_IMG_SENSOR_CFA_BLENDER_NORMAL = 0, /**< Normal mode for CFA blender */
    LL_IMG_SENSOR_CFA_BLENDER_DAMPER = 1, /**< Damper mode for CFA blender */
    LL_IMG_SENSOR_CFA_BLENDER_ZERO = 2,   /**< Zero mode for CFA blender */
} ll_img_sensor_vd1943_cfa_blender_mode_t;

typedef struct {
    ll_img_sensor_vd1943_cfa_blender_mode_t mode; /**< CFA blender mode */
    uint16_t alpha_r; /**< alpha red of the CFA blender effect */
    uint16_t alpha_b; /**< alpha blue of the CFA blender effect */
    uint16_t alpha_gib; /**< alpha green in blue of the CFA blender effect */
} ll_img_sensor_vd1943_ctrl_cfa_blender_t;



typedef struct {
    ll_img_sensor_stream_id_t stream_id; /**< Stream ID associated with this GPIO */
    int8_t start_delay; /**< Start delay after VSYNC */
    int8_t end_delay;   /**< End delay after VSYNC */
} ll_img_sensor_vd1943_ctrl_gpio_vsync_t;

typedef struct {
    ll_img_sensor_stream_id_t stream_id; /**< Stream ID associated with this GPIO */
    int8_t start_delay; /**< Start delay after strobe signal */
    int8_t end_delay;   /**< End delay after strobe signal */
} ll_img_sensor_vd1943_ctrl_gpio_strobe_t;

typedef struct {
    ll_img_sensor_stream_id_t stream_id; /**< Stream ID associated with this GPIO */
    uint8_t duty_cycle; /**< PWM duty cycle (1-15) */
    uint32_t clk_divisor; /**< Clock divisor for PWM signal */
} ll_img_sensor_vd1943_ctrl_gpio_pwm_t;

typedef struct {
    uint8_t index; /**< GPIO identifier */
    uint8_t value; /**< GPIO read value (low/high) */
} ll_img_sensor_vd1943_ctrl_gpio_read_t;


typedef uint16_t ll_img_sensor_vd1943_ctrl_interpacket_delay_t;
/**
 * @brief Construct a VD1943 driver instance ("virtual-table wiring").
 *
 * Zeroes @p vd1943_ctx, stores it in @c ctx->private_data, and populates
 * every function pointer of @p ctx with the VD1943 implementation.  After
 * this call the context is ready to be used.
 *
 * @param[in,out] ctx         Generic sensor context to populate.
 * @param[in,out] vd1943_ctx  Driver-private storage (caller-allocated, zeroed
 *                            by this function).
 * @return IMG_SENSOR_ERROR_NONE on success.
 * @retval IMG_SENSOR_ERROR_INVALID_PARAMETER  @p ctx or @p vd1943_ctx is NULL.
 */
img_sensor_error_t vd1943_new(img_sensor_ctx_t *ctx, ll_img_sensor_vd1943_ctx_t *vd1943_ctx);

/**
 * @brief Initialise the VD1943 sensor hardware.
 *
 * Performs the full boot sequence: XSHUTDOWN toggle, model-ID verification,
 * MCU boot, PLL / clock setup, optical-revision detection, GPIO init, and
 * MIPI CSI-2 lane configuration.  On success the context transitions to
 * @c LL_IMG_SENSOR_STATE_READY.
 *
 * @param[in,out] ctx        Sensor context (populated by @ref vd1943_new).
 * @param[in]     hw_config  Board-level hardware configuration.
 * @param[in]     io_ctrl    Platform I/O callbacks.
 * @return IMG_SENSOR_ERROR_NONE on success.
 */
img_sensor_error_t vd1943_init(img_sensor_ctx_t *ctx, const img_sensor_hw_config_t *hw_config,
                               const img_sensor_io_t *io_ctrl);

/**
 * @brief De-initialise the VD1943 and power it down via XSHUTDOWN.
 *
 * @pre The sensor must be in READY state and **not** streaming.
 *
 * @param[in,out] ctx  Sensor context.
 * @return IMG_SENSOR_ERROR_NONE on success.
 */
img_sensor_error_t vd1943_deinit(img_sensor_ctx_t *ctx);

/**
 * @brief List the streams exposed by the VD1943.
 *
 * @param[in]  ctx          Sensor context.
 * @param[out] capabilities Filled with stream descriptors.
 * @return IMG_SENSOR_ERROR_NONE on success.
 */
img_sensor_error_t vd1943_get_capabilities(img_sensor_ctx_t *ctx, ll_img_sensor_capabilities_t *capabilities);

/**
 * @brief Query the capabilities of a specific VD1943 stream.
 *
 * @pre The sensor must be in READY state.
 *
 * @param[in]  ctx                 Sensor context.
 * @param[in]  stream_id           Target stream.
 * @param[out] stream_capabilities Filled with the stream's ranges.
 * @return IMG_SENSOR_ERROR_NONE on success.
 */
img_sensor_error_t vd1943_get_stream_capabilities(img_sensor_ctx_t *ctx, ll_img_sensor_stream_id_t stream_id,
                                                  ll_img_sensor_stream_capabilities_t *stream_capabilities);

/**
 * @brief Start streaming on the VD1943.
 *
 * @pre READY state, not already streaming.
 *
 * @param[in,out] ctx  Sensor context.
 * @return IMG_SENSOR_ERROR_NONE on success.
 */
img_sensor_error_t vd1943_start(img_sensor_ctx_t *ctx);

/**
 * @brief Stop streaming on the VD1943.
 *
 * @pre The sensor must be currently streaming.
 *
 * @param[in,out] ctx  Sensor context.
 * @return IMG_SENSOR_ERROR_NONE on success.
 */
img_sensor_error_t vd1943_stop(img_sensor_ctx_t *ctx);

/**
 * @brief Configure the MIPI output for a VD1943 stream.
 *
 * @pre READY state, **not** streaming.
 *
 * @param[in] ctx        Sensor context.
 * @param[in] stream_id  Target stream.
 * @param[in] config     Desired MIPI output settings.
 * @return IMG_SENSOR_ERROR_NONE on success.
 */
img_sensor_error_t vd1943_set_stream_ctrl(img_sensor_ctx_t *ctx, ll_img_sensor_stream_id_t stream_id,
                                          ll_img_sensor_stream_ctrl_t config);

/**
 * @brief Read the current MIPI output configuration of a VD1943 stream.
 *
 * @param[in]  ctx        Sensor context.
 * @param[in]  stream_id  Target stream.
 * @param[out] config     Current MIPI output settings.
 * @return IMG_SENSOR_ERROR_NONE on success.
 */
img_sensor_error_t vd1943_get_stream_ctrl(img_sensor_ctx_t *ctx, ll_img_sensor_stream_id_t stream_id,
                                          ll_img_sensor_stream_ctrl_t *config);

/**
 * @brief Get the pixel pattern of a VD1943 stream.
 *
 * @param[in]  ctx            Sensor context.
 * @param[in]  stream_id      Target stream.
 * @param[out] pixel_pattern  Current pixel pattern.
 * @return IMG_SENSOR_ERROR_NONE on success.
 */
img_sensor_error_t vd1943_get_pixel_pattern(img_sensor_ctx_t *ctx, ll_img_sensor_stream_id_t stream_id,
                                            img_sensor_pixel_pattern_t *pixel_pattern);

/**
 * @brief Set the pixel bit-depth on a stream.
 *
 * @pre READY state, not streaming.
 *
 * @param[in] ctx          Sensor context.
 * @param[in] stream_id    Target stream.
 * @param[in] pixel_depth  Desired pixel depth.
 * @return IMG_SENSOR_ERROR_NONE on success.
 */
img_sensor_error_t vd1943_set_pixel_depth(img_sensor_ctx_t *ctx, ll_img_sensor_stream_id_t stream_id,
                                          img_sensor_pixel_depth_t pixel_depth);

/**
 * @brief Get the current pixel bit-depth.
 *
 * @param[in]  ctx          Sensor context.
 * @param[in]  stream_id    Target stream.
 * @param[out] pixel_depth  Current depth.
 * @return IMG_SENSOR_ERROR_NONE on success.
 */
img_sensor_error_t vd1943_get_pixel_depth(img_sensor_ctx_t *ctx, ll_img_sensor_stream_id_t stream_id,
                                          img_sensor_pixel_depth_t *pixel_depth);

/**
 * @brief Set the ROI, binning and sub-sampling for a VD1943 stream.
 *
 * @pre READY state, not streaming.
 *
 * @param[in] ctx              Sensor context.
 * @param[in] stream_id        Target stream.
 * @param[in] selection_config ROI + binning / sub-sampling settings.
 * @return IMG_SENSOR_ERROR_NONE on success.
 */
img_sensor_error_t vd1943_set_selection(img_sensor_ctx_t *ctx, ll_img_sensor_stream_id_t stream_id,
                                        ll_img_sensor_selection_t selection_config);

/**
 * @brief Read the current ROI selection of a VD1943 stream.
 *
 * @param[in]  ctx              Sensor context.
 * @param[in]  stream_id        Target stream.
 * @param[out] selection_config Current ROI + binning / sub-sampling.
 * @return IMG_SENSOR_ERROR_NONE on success.
 */
img_sensor_error_t vd1943_get_selection(img_sensor_ctx_t *ctx, ll_img_sensor_stream_id_t stream_id,
                                        ll_img_sensor_selection_t *selection_config);

/**
 * @brief Set the line length for a stream.
 *
 * @pre READY state, not streaming.
 *
 * @param[in] ctx          Sensor context.
 * @param[in] stream_id    Target stream.
 * @param[in] line_length  Line length in pixel-clock units.
 * @return IMG_SENSOR_ERROR_NONE on success.
 */
img_sensor_error_t vd1943_set_line_length(img_sensor_ctx_t *ctx, ll_img_sensor_stream_id_t stream_id,
                                          uint32_t line_length);

/**
 * @brief Get the current line length.
 *
 * @param[in]  ctx          Sensor context.
 * @param[in]  stream_id    Target stream.
 * @param[out] line_length  Current line length in pixel-clock units.
 * @return IMG_SENSOR_ERROR_NONE on success.
 */
img_sensor_error_t vd1943_get_line_length(img_sensor_ctx_t *ctx, ll_img_sensor_stream_id_t stream_id,
                                          uint32_t *line_length);

/**
 * @brief Set the frame length for a stream.
 *
 * @pre READY state, not streaming.
 *
 * @param[in] ctx           Sensor context.
 * @param[in] stream_id     Target stream.
 * @param[in] frame_length  Frame length in line units.
 * @return IMG_SENSOR_ERROR_NONE on success.
 */
img_sensor_error_t vd1943_set_frame_length(img_sensor_ctx_t *ctx, ll_img_sensor_stream_id_t stream_id,
                                           uint32_t frame_length);

/**
 * @brief Get the current frame length.
 *
 * @param[in]  ctx           Sensor context.
 * @param[in]  stream_id     Target stream.
 * @param[out] frame_length  Current frame length in line units.
 * @return IMG_SENSOR_ERROR_NONE on success.
 */
img_sensor_error_t vd1943_get_frame_length(img_sensor_ctx_t *ctx, ll_img_sensor_stream_id_t stream_id,
                                           uint32_t *frame_length);

/**
 * @brief Set the exposure and gain for a stream.
 *
 * @pre READY state.
 *
 * @param[in] ctx          Sensor context.
 * @param[in] stream_id    Target stream.
 * @param[in] expo_config  Exposure mode + gain / time in sensor-native units.
 * @return IMG_SENSOR_ERROR_NONE on success.
 */
img_sensor_error_t vd1943_set_exposure(img_sensor_ctx_t *ctx, ll_img_sensor_stream_id_t stream_id,
                                       ll_img_sensor_expo_gain_t expo_config);

/**
 * @brief Read the current exposure and gain.
 *
 * @param[in]  ctx          Sensor context.
 * @param[in]  stream_id    Target stream.
 * @param[out] expo_config  Current exposure configuration.
 * @return IMG_SENSOR_ERROR_NONE on success.
 */
img_sensor_error_t vd1943_get_exposure(img_sensor_ctx_t *ctx, ll_img_sensor_stream_id_t stream_id,
                                       ll_img_sensor_expo_gain_t *expo_config);

/**
 * @brief Convert a linear analog gain ratio to the VD1943 register value.
 *
 * @param[in]  ctx      Sensor context.
 * @param[in]  gain     Analog gain as a linear ratio.
 * @param[out] reg_val  Resulting register value.
 * @param[out] rounded  true if the value was clamped or rounded.
 * @return IMG_SENSOR_ERROR_NONE on success.
 */
img_sensor_error_t vd1943_analog_gain_to_reg(img_sensor_ctx_t *ctx, float gain, uint32_t *reg_val, bool *rounded);

/**
 * @brief Convert a VD1943 analog gain register value to a linear ratio.
 *
 * @param[in]  ctx      Sensor context.
 * @param[in]  reg_val  Register value.
 * @param[out] gain     Resulting linear gain ratio.
 * @return IMG_SENSOR_ERROR_NONE on success.
 */
img_sensor_error_t vd1943_analog_gain_from_reg(img_sensor_ctx_t *ctx, uint32_t reg_val, float *gain);

/**
 * @brief Convert a linear digital gain ratio to the VD1943 register value.
 *
 * @param[in]  ctx      Sensor context.
 * @param[in]  gain     Digital gain as a linear ratio.
 * @param[out] reg_val  Resulting register value.
 * @param[out] rounded  true if the value was clamped or rounded.
 * @return IMG_SENSOR_ERROR_NONE on success.
 */
img_sensor_error_t vd1943_digital_gain_to_reg(img_sensor_ctx_t *ctx, float gain, uint32_t *reg_val, bool *rounded);

/**
 * @brief Convert a VD1943 digital gain register value to a linear ratio.
 *
 * @param[in]  ctx      Sensor context.
 * @param[in]  reg_val  Register value.
 * @param[out] gain     Resulting linear gain ratio.
 * @return IMG_SENSOR_ERROR_NONE on success.
 */
img_sensor_error_t vd1943_digital_gain_from_reg(img_sensor_ctx_t *ctx, uint32_t reg_val, float *gain);

/**
 * @brief Convert a duration in microseconds to a line count.
 *
 * @param[in]  ctx        Sensor context.
 * @param[in]  stream_id  Target stream.
 * @param[in]  time_us    Duration in microseconds.
 * @param[out] lines      Resulting line count.
 * @param[out] rounded    true if integer truncation occurred.
 * @return IMG_SENSOR_ERROR_NONE on success.
 */
img_sensor_error_t vd1943_us_to_lines(img_sensor_ctx_t *ctx, ll_img_sensor_stream_id_t stream_id,
                                      uint32_t time_us, uint32_t *lines, bool *rounded);

/**
 * @brief Convert a line count to a duration in microseconds.
 *
 * @param[in]  ctx        Sensor context.
 * @param[in]  stream_id  Target stream.
 * @param[in]  lines      Line count to convert.
 * @param[out] time_us    Resulting duration in microseconds.
 * @param[out] rounded    true if integer truncation occurred.
 * @return IMG_SENSOR_ERROR_NONE on success.
 */
img_sensor_error_t vd1943_lines_to_us(img_sensor_ctx_t *ctx, ll_img_sensor_stream_id_t stream_id,
                                      uint32_t lines, uint32_t *time_us, bool *rounded);

/**
 * @brief Read a VD1943-specific control.
 *
 * Supported controls:
 * | @p ctrl                         | @p ctrl_data type                             |
 * |---------------------------------|-----------------------------------------------|
 * | @c LL_IMG_SENSOR_CTRL_FW_ERROR  | @ref ll_img_sensor_vd1943_ctrl_fw_error_t *   |
 * | @c LL_IMG_SENSOR_CTRL_FLIP      | @ref ll_img_sensor_flip_mode_t *               |
 *
 * @param[in]     ctx        Sensor context.
 * @param[in]     ctrl       Control identifier.
 * @param[in,out] ctrl_data  Pointer to the control-specific structure.
 * @return IMG_SENSOR_ERROR_NONE on success.
 */
img_sensor_error_t vd1943_get_ctrl(img_sensor_ctx_t *ctx, ll_img_sensor_ctrl_t ctrl, void *ctrl_data);

/**
 * @brief Write a VD1943-specific control.
 *
 * Supported controls:
 * | @p ctrl                     | @p ctrl_data type                             |
 * |-----------------------------|-----------------------------------------------|
 * | @c LL_IMG_SENSOR_CTRL_FLIP  | @ref ll_img_sensor_flip_mode_t *               |
 *
 * @param[in] ctx        Sensor context.
 * @param[in] ctrl       Control identifier.
 * @param[in] ctrl_data  Pointer to the control-specific structure.
 * @return IMG_SENSOR_ERROR_NONE on success.
 */
img_sensor_error_t vd1943_set_ctrl(img_sensor_ctx_t *ctx, ll_img_sensor_ctrl_t ctrl, void *ctrl_data);

#ifdef __cplusplus
}
#endif

#endif /* VD1943_H */
