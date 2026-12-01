/**
 ******************************************************************************
 * @file    vd1943.c
 * @author  IMD Software Team
 * @brief   Driver of the VD1943 global shutter image sensor,
 *          implementation.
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

#include "vd1943.h"
#include "img_sensor_type.h"
#include "ll_img_sensor.h"
#include <stdint.h>
#include <string.h>

#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define MIN(a, b) ((a) < (b) ? (a) : (b))

//  Sensor constants
#define VD1943_MODEL_ID_1_4    UINT32_C(0x53393431)
#define VD1943_ROM_REVISION_14 UINT16_C(0x0540)

// Register map — STATUS block
#define VD1943_REG_STATUS         UINT16_C(0x0000)
#define VD1943_REG_MODEL_ID       (VD1943_REG_STATUS + UINT16_C(0x0000))
#define VD1943_REG_REVISION       (VD1943_REG_STATUS + UINT16_C(0x0004))
#define VD1943_REG_UI_REVISION    (VD1943_REG_STATUS + UINT16_C(0x0008))
#define VD1943_REG_DEVICE_VARIANT (VD1943_REG_STATUS + UINT16_C(0x000A))
#define VD1943_REG_ROM_REVISION   (VD1943_REG_STATUS + UINT16_C(0x000C))
#define VD1943_REG_CFA_SELECTION  (VD1943_REG_STATUS + UINT16_C(0x000E))
#define VD1943_REG_SYSTEM_FSM     (VD1943_REG_STATUS + UINT16_C(0x0044))
#define VD1943_REG_WARNING_CODE   (VD1943_REG_STATUS + UINT16_C(0x0046))
#define VD1943_REG_ERROR_CODE     (VD1943_REG_STATUS + UINT16_C(0x0048))
#define VD1943_REG_GPIO_STATUS    (VD1943_REG_STATUS + UINT16_C(0x00B9))

#define VD1943_GPIO_STATUS_MASK(gpio)       (UINT8_C(1) << (gpio))
#define VD1943_GPIO_STATUS_STATE(reg, gpio) (((reg) & VD1943_GPIO_STATUS_MASK(gpio)) >> (gpio))

// FSM states
#define VD1943_SYSTEM_FSM_HW_STBY   UINT8_C(0x00)
#define VD1943_SYSTEM_FSM_SYSTEM_UP UINT8_C(0x01)
#define VD1943_SYSTEM_FSM_BOOT      UINT8_C(0x02)
#define VD1943_SYSTEM_FSM_SW_STBY   UINT8_C(0x03)
#define VD1943_SYSTEM_FSM_STREAMING UINT8_C(0x04)
#define VD1943_SYSTEM_FSM_HALT      UINT8_C(0x06)

// CFA
#define VD1943_CFA_MONO   UINT8_C(0x01)
#define VD1943_CFA_RGBNIR UINT8_C(0x00)

// Register map — CMD block
#define VD1943_REG_CMD           UINT16_C(0x0514)
#define VD1943_REG_CMD_SYSTEM_UP (VD1943_REG_CMD + UINT16_C(0x0000))
#define VD1943_REG_CMD_BOOT      (VD1943_REG_CMD + UINT16_C(0x0001))
#define VD1943_REG_CMD_SW_STBY   (VD1943_REG_CMD + UINT16_C(0x0002))
#define VD1943_REG_CMD_STREAMING (VD1943_REG_CMD + UINT16_C(0x0003))

#define VD1943_CMD_ACK             UINT8_C(0x00)
#define VD1943_CMD_START_SENSOR    UINT8_C(0x01)
#define VD1943_CMD_END_BOOT        UINT8_C(0x10)
#define VD1943_CMD_START_STREAMING UINT8_C(0x01)
#define VD1943_CMD_STOP_STREAMING  UINT8_C(0x01)

// Register map — sensor settings
#define VD1943_REG_SENSOR_SETTINGS UINT16_C(0x0734)
#define VD1943_REG_EXT_CLOCK       (VD1943_REG_SENSOR_SETTINGS + UINT16_C(0x0000))
#define VD1943_REG_MIPI_DATA_RATE  (VD1943_REG_SENSOR_SETTINGS + UINT16_C(0x0004))
#define VD1943_REG_LANE_NB_SEL     (VD1943_REG_SENSOR_SETTINGS + UINT16_C(0x000F))
#define VD1943_LANE_NB_SEL_4       UINT8_C(0x00)
#define VD1943_LANE_NB_SEL_2       UINT8_C(0x01)
#define VD1943_LANE_NB_SEL_1       UINT8_C(0x02)

// Register map — stream statics
// Note ROI A -> ctx 0 , ROI B -> ctx 1, ROI C -> ctx 2, ROI D -> ctx 3
#define VD1943_REG_STREAM_STATICS           UINT16_C(0x090C)
#define VD1943_BASE_ROI_A                   UINT16_C(0x0000)
#define VD1943_BASE_ROI_B                   UINT16_C(0x000A)
#define VD1943_BASE_ROI_C                   UINT16_C(0x0014)
#define VD1943_BASE_ROI_D                   UINT16_C(0x001E)
#define VD1943_REG_ROI_x_WIDTH_OFFSET(ctx)  (VD1943_REG_STREAM_STATICS + (UINT16_C(0x000A) * ctx) + UINT16_C(0x0000))
#define VD1943_REG_ROI_x_HEIGHT_OFFSET(ctx) (VD1943_REG_STREAM_STATICS + (UINT16_C(0x000A) * ctx) + UINT16_C(0x0002))
#define VD1943_REG_ROI_x_WIDTH(ctx)         (VD1943_REG_STREAM_STATICS + (UINT16_C(0x000A) * ctx) + UINT16_C(0x0004))
#define VD1943_REG_ROI_x_HEIGHT(ctx)        (VD1943_REG_STREAM_STATICS + (UINT16_C(0x000A) * ctx) + UINT16_C(0x0006))
#define VD1943_REG_ROI_x_DT(ctx)            (VD1943_REG_STREAM_STATICS + (UINT16_C(0x000A) * ctx) + UINT16_C(0x0008))
#define VD1943_REG_LINE_LENGTH              (VD1943_REG_STREAM_STATICS + UINT16_C(0x0028))
#define VD1943_REG_ORIENTATION              (VD1943_REG_STREAM_STATICS + UINT16_C(0x002B))
#define VD1943_REG_PATGEN_CTRL              (VD1943_REG_STREAM_STATICS + UINT16_C(0x002C))
#define VD1943_REG_OIF_LANE_PHY_MAP         (VD1943_REG_STREAM_STATICS + UINT16_C(0x002E))
#define VD1943_REG_OIF_LANE_PHY_SWAP        (VD1943_REG_STREAM_STATICS + UINT16_C(0x002F))
#define VD1943_REG_OIF_INTERPACKET_DELAY    (VD1943_REG_STREAM_STATICS + UINT16_C(0x0030))
#define VD1943_REG_VT_CTRL                  (VD1943_REG_STREAM_STATICS + UINT16_C(0x01BA))
#define VD1943_REG_OIF_ISL_ENABLE           (VD1943_REG_STREAM_STATICS + UINT16_C(0x01BB))
#define VD1943_REG_OIF_STATUS_LINE_CFG      (VD1943_REG_STREAM_STATICS + UINT16_C(0x01BC))
#define VD1943_REG_VSYNC_START_DELAY        (VD1943_REG_STREAM_STATICS + UINT16_C(0x01BD))
#define VD1943_REG_VSYNC_END_DELAY          (VD1943_REG_STREAM_STATICS + UINT16_C(0x01BE))
#define VD1943_REG_STROBE_START_DELAY       (VD1943_REG_STREAM_STATICS + UINT16_C(0x01BF))
#define VD1943_REG_STROBE_END_DELAY         (VD1943_REG_STREAM_STATICS + UINT16_C(0x01C0))
#define VD1943_REG_PWM_CTRL                 (VD1943_REG_STREAM_STATICS + UINT16_C(0x01C4))
#define VD1943_REG_OIF_DT_ISL               (VD1943_REG_STREAM_STATICS + UINT16_C(0x01F0))
#define VD1943_REG_CONTEXT_SWITCH_SEQUENCES_VECTOR(i) \
    (VD1943_REG_STREAM_STATICS + (i) * UINT16_C(0x0004) + UINT16_C(0x01D0))
#define VD1943_REG_CONTEXT_SWITCH_LOOP_ELEMENT (VD1943_REG_STREAM_STATICS + UINT16_C(0x01D8))
#define VD1943_REG_OIF_DT_STAT                 (VD1943_REG_STREAM_STATICS + UINT16_C(0x01E8))
#define VD1943_REG_CFA_BLENDER_ALPHA_CTRL      (VD1943_REG_STREAM_STATICS + UINT16_C(0x1e1))
#define VD1943_REG_CFA_BLENDER_ALPHA_R         (VD1943_REG_STREAM_STATICS + UINT16_C(0x1ea))
#define VD1943_REG_CFA_BLENDER_ALPHA_B         (VD1943_REG_STREAM_STATICS + UINT16_C(0x1ec))
#define VD1943_REG_CFA_BLENDER_ALPHA_GIB       (VD1943_REG_STREAM_STATICS + UINT16_C(0x1ee))

#define VD1943_CFA_BLENDER_ALPHA_CTRL_MODE_MASK UINT8_C(0x3)
#define VD1943_REG_GPIO_x_CTRL(x)               (VD1943_REG_STREAM_STATICS + UINT16_C(0x01C8) + (uint16_t)(x))

// gpio
#define VD1943_GPIO_MAX               UINT8_C(4u)
#define VD1943_GPIO_MODE_MASK         UINT8_C(0xf)
#define VD1943_GPIO_MODE_OFFSET       UINT8_C(0)
#define VD1943_GPIO_MODE_STROBE       UINT8_C(0u)
#define VD1943_GPIO_MODE_PWM_STROBE   UINT8_C(1u)
#define VD1943_GPIO_MODE_PWM          UINT8_C(2u)
#define VD1943_GPIO_MODE_GP_IN        UINT8_C(3u)
#define VD1943_GPIO_MODE_GP_OUT       UINT8_C(4u)
#define VD1943_GPIO_MODE_FSYNC_IN     UINT8_C(5u)
#define VD1943_GPIO_MODE_FSYNC_OUT    UINT8_C(7u)
#define VD1943_GPIO_VALUE_MASK        UINT8_C(0x10)
#define VD1943_GPIO_VALUE_OFFSET      UINT8_C(4)
#define VD1943_GPIO_VALUE_LOW         UINT8_C(0u)
#define VD1943_GPIO_VALUE_HIGH        UINT8_C(1u)
#define VD1943_GPIO_POLARITY_MASK     UINT8_C(0x20)
#define VD1943_GPIO_POLARITY_OFFSET   UINT8_C(5)
#define VD1943_GPIO_POLARITY_NORMAL   UINT8_C(0u)
#define VD1943_GPIO_POLARITY_INVERTED UINT8_C(1u)
#define VD1943_GPIO_ENABLE            UINT8_C(1)

// PWM control register masks and offsets
#define VD1943_PWM_CTRL_DUTY_CYCLE_MASK   UINT8_C(0x0f)
#define VD1943_PWM_CTRL_DUTY_CYCLE_OFFSET UINT8_C(0)
#define VD1943_PWM_CTRL_CLK_DIV_MASK      UINT32_C(0xffff0000)
#define VD1943_PWM_CTRL_CLK_DIV_OFFSET    UINT8_C(16)

// Register map - stream ctx static
#define VD1943_REG_STREAM_CTX_STATICS(ctx)     UINT16_C(0x0B40 + (ctx) * UINT16_C(0x0048))
#define VD1943_REG_SENSOR_CONFIGURATION(ctx)   (VD1943_REG_STREAM_CTX_STATICS(ctx) + UINT16_C(0x0000))
#define VD1943_REG_VIRTUAL_CHANNEL(ctx)        (VD1943_REG_STREAM_CTX_STATICS(ctx) + UINT16_C(0x0004))
#define VD1943_REG_FRAME_LENGTH(ctx)           (VD1943_REG_STREAM_CTX_STATICS(ctx) + UINT16_C(0x0006))
#define VD1943_REG_ROI_SELECTION(ctx)          (VD1943_REG_STREAM_CTX_STATICS(ctx) + UINT16_C(0x0008))
#define VD1943_REG_GPIO_CTRL_ENABLE(ctx)       (VD1943_REG_STREAM_CTX_STATICS(ctx) + UINT16_C(0x0009))
#define VD1943_REG_STAT_ROI_WIDTH_OFFSET(ctx)  (VD1943_REG_STREAM_CTX_STATICS(ctx) + UINT16_C(0x000E))
#define VD1943_REG_STAT_ROI_HEIGHT_OFFSET(ctx) (VD1943_REG_STREAM_CTX_STATICS(ctx) + UINT16_C(0x0010))
#define VD1943_REG_STAT_ROI_WIDTH(ctx)         (VD1943_REG_STREAM_CTX_STATICS(ctx) + UINT16_C(0x0012))
#define VD1943_REG_STAT_ROI_HEIGHT(ctx)        (VD1943_REG_STREAM_CTX_STATICS(ctx) + UINT16_C(0x0014))

// Register map - stream ctx dynamic
#define VD1943_REG_STREAM_CTX_DYNAMIC(ctx)       UINT16_C(0x0C78 + (ctx) * UINT16_C(0x0028))
#define VD1943_REG_GROUP_PARAMETER_HOLD(ctx)     (VD1943_REG_STREAM_CTX_DYNAMIC(ctx) + UINT16_C(0x0000))
#define VD1943_REG_ANALOG_GAIN(ctx)              (VD1943_REG_STREAM_CTX_DYNAMIC(ctx) + UINT16_C(0x0001))
#define VD1943_REG_INTEGRATION_TIME_PRIMARY(ctx) (VD1943_REG_STREAM_CTX_DYNAMIC(ctx) + UINT16_C(0x0002))
#define VD1943_REG_INTEGRATION_TIME_P4(ctx)      (VD1943_REG_STREAM_CTX_DYNAMIC(ctx) + UINT16_C(0x0004))
#define VD1943_REG_INTEGRATION_TIME_SHORT(ctx)   (VD1943_REG_STREAM_CTX_DYNAMIC(ctx) + UINT16_C(0x0006))
#define VD1943_REG_DIGITAL_GAIN_P1(ctx)          (VD1943_REG_STREAM_CTX_DYNAMIC(ctx) + UINT16_C(0x0008))
#define VD1943_REG_DIGITAL_GAIN_P4(ctx)          (VD1943_REG_STREAM_CTX_DYNAMIC(ctx) + UINT16_C(0x000A))
#define VD1943_REG_DIGITAL_GAIN_P2(ctx)          (VD1943_REG_STREAM_CTX_DYNAMIC(ctx) + UINT16_C(0x000C))
#define VD1943_REG_DIGITAL_GAIN_P3(ctx)          (VD1943_REG_STREAM_CTX_DYNAMIC(ctx) + UINT16_C(0x000E))

// GROUP_PARAMETER_HOLD register values
#define VD1943_GROUP_PARAMETER_HOLD_ENABLE  UINT8_C(0x01)
#define VD1943_GROUP_PARAMETER_HOLD_DISABLE UINT8_C(0x00)

// Pixel array: adjust to actual VD1943 values
#define VD1943_MAX_WIDTH  2564u
#define VD1943_MAX_HEIGHT 1984u

#define VD1943_VBLANK_MIN 238u // Minimum vertical blanking in lines — adjust as needed

#define VD1943_LINE_LENGTH_MIN  UINT32_C(3372)
// Datasheet defines max recommended Line_length = 5060.
// Higher value is possible (especially with "small" receivers) but could impact Image Quality.
#define VD1943_LINE_LENGTH_MAX  UINT32_C(VD1943_LINE_LENGTH_MIN * 3)
#define VD1943_LINE_LENGTH_STEP UINT32_C(4)

// MIPI LP-HS-LP transition overhead added to every line on the MIPI in nanoseconds
#define VD1943_MIPI_LP_HS_LP_NS              250u
#define VD1943_OIF_INTERPACKET_DELAY_DEFAULT 20u

#define VD1943_FIFO_LINE_NB_MAX 400u

// Frame length / integration time margins
#define VD1943_GS_INT_LINES_MIN     4u  // GS: min integration time = 4 lines
#define VD1943_GS_INT_MARGIN        28u // GS: int_time_max = FL - 28
#define VD1943_RS_INT_LINES_MIN     1u  // RS: min integration time = 1 line + offset
#define VD1943_RS_SDR_INT_MARGIN    10u // RS SDR: int_time_max = FL - 10
#define VD1943_RS_HDR_INT_MARGIN    13u // RS HDR: (short + primary)_max = FL - 13
#define VD1943_RS_HDR_FL_VBLANK_MIN 63u // RS HDR: FL - height - it_short > 62

// Analog gain [1, 4] : gain = 16/(16 - reg), reg in [0, 12]
#define VD1943_ANALOG_GAIN_MIN 0u
#define VD1943_ANALOG_GAIN_MAX 12u
// Digital gain [0.0, 31.99] coded as Fixed Point 5.8, register range [0x0000, 0x1FFF]
#define VD1943_DIGITAL_GAIN_MIN 0x0000u
#define VD1943_DIGITAL_GAIN_MAX 0x1FFFu

// sync mode
#define VD1943_SYNC_MODE_MASK   UINT8_C(3u)
#define VD1943_SYNC_MODE_MASTER UINT8_C(0u)
#define VD1943_SYNC_MODE_SLAVE  UINT8_C(1u)

// Number of streams per context
#define VD1943_CTX_ACTIVE     2u
#define VD1943_STREAMS_BY_CTX 2u // IMG + ISL ( HISTOGRAM is not implemented yet)
#if LL_IMG_MAX_STREAMS < (VD1943_CTX_ACTIVE * VD1943_STREAMS_BY_CTX)
#error "Please update LL_IMG_MAX_STREAMS to support VD1943_CTX_ACTIVE * VD1943_STREAMS_BY_CTX"
#endif

// sequence management for multi-stream synchronization in multi-context scenario
#define VD1943_CTX_SEQUENCE_REG_NB  2u
#define VD1943_CTX_SEQUENCE_SLOT_NB 32u
#define VD1943_CTX_SLOTS_PER_REG    16u
#define VD1943_CTX_SLOT_BITS        2u
#define VD1943_CTX_SLOT_MASK        0x3u
#define VD1943_CTX_NB_MAX           4u // HW: 4 contexts -> 2-bit ctx_id

typedef struct {
    uint8_t slot[VD1943_CTX_SEQUENCE_SLOT_NB];
    uint8_t active_count;
} vd1943_sequence_t;

// stream config :
#define VD1943_CONFIG_GS_RGBNIR_RAW8           0x01 // CONFIG 1 - Global shutter single exposure RGBNIR RAW8
#define VD1943_CONFIG_GS_RGBNIR_RAW10          0x02 // CONFIG 2 - Global shutter single exposure RGBNIR RAW10
#define VD1943_CONFIG_GS_SPLIT_RGBNIR_RAW8     0x03 // CONFIG 3 - Global shutter split exposure RGBNIR RAW8
#define VD1943_CONFIG_GS_SPLIT_RGBNIR_RAW10    0x04 // CONFIG 4 - Global shutter split exposure RGBNIR RAW10
#define VD1943_CONFIG_GS_RGB_RAW8              0x05 // CONFIG 5 - Global shutter single exposure RGB RAW8
#define VD1943_CONFIG_GS_RGB_RAW10             0x06 // CONFIG 6 - Global shutter single exposure RGB RAW10
#define VD1943_CONFIG_GS_IR_SUB2_RAW8          0x09 // CONFIG 9 - Global shutter single exposure IR subsampling x2 RAW8
#define VD1943_CONFIG_GS_IR_SUB2_RAW10         0x0a // CONFIG 10 - Global shutter single exposure IR subsampling x2 RAW10
#define VD1943_CONFIG_GS_IR_SUB4_RAW8          0x0b // CONFIG 11 - Global shutter single exposure IR subsampling x4 RAW8
#define VD1943_CONFIG_GS_IR_SUB4_RAW10         0x0c // CONFIG 12 - Global shutter single exposure IR subsampling x4 RAW10
#define VD1943_CONFIG_GS_IR_SUB32_RAW8         0x0d // CONFIG 13 - Global shutter single exposure IR subsampling x32 RAW8
#define VD1943_CONFIG_GS_IR_SUB32_RAW10        0x0e // CONFIG 14 - Global shutter single exposure IR subsampling x32 RAW10
#define VD1943_CONFIG_GS_IR_SMART_UPSCALE_RAW8 0x0f // CONFIG 15 - Global shutter single exposure IR smart upscale RAW8
#define VD1943_CONFIG_GS_IR_SMART_UPSCALE_RAW10 \
    0x10 // CONFIG 16 - Global shutter single exposure IR smart upscale RAW10
#define VD1943_CONFIG_GS_SPLIT_IR_SMART_UPSCALE_RAW8 \
    0x11 // CONFIG 17 - Global shutter split exposure IR smart upscale RAW8
#define VD1943_CONFIG_GS_SPLIT_IR_SMART_UPSCALE_RAW10 \
    0x12                                       // CONFIG 18 - Global shutter Split exposure IR smart upscale RAW10
#define VD1943_CONFIG_RS_RGBNIR_RAW8      0x1a // CONFIG 26 - Rolling shutter SDR RGBNIR RAW8
#define VD1943_CONFIG_RS_RGBNIR_RAW10     0x1b // CONFIG 27 - Rolling shutter SDR RGBNIR RAW10
#define VD1943_CONFIG_RS_RGBNIR_RAW12     0x1c // CONFIG 28 - Rolling shutter SDR RGBNIR RAW12
#define VD1943_CONFIG_RS_RGB_RAW8         0x1d // CONFIG 29 - Rolling shutter SDR RGB RAW8
#define VD1943_CONFIG_RS_RGB_RAW10        0x1e // CONFIG 30 - Rolling shutter SDR RGB RAW10
#define VD1943_CONFIG_RS_RGB_RAW12        0x1f // CONFIG 31 - Rolling shutter SDR RGB RAW12
#define VD1943_CONFIG_RS_HDR_RGBNIR_RAW10 0x20 // CONFIG 32 - Rolling shutter HDR RGBNIR RAW10
#define VD1943_CONFIG_RS_HDR_RGBNIR_RAW12 0x21 // CONFIG 33 - Rolling shutter HDR RGBNIR RAW12
#define VD1943_CONFIG_RS_HDR_RGB_RAW10    0x22 // CONFIG 34 - Rolling shutter HDR RGB RAW10
#define VD1943_CONFIG_RS_HDR_RGB_RAW12    0x23 // CONFIG 35 - Rolling shutter HDR RGB RAW12

#define VD1943_CONFIG_GS_MONO_RAW8        0x1  // CONFIG 1  - Global shutter single exposure MONO RAW8
#define VD1943_CONFIG_GS_MONO_RAW10       0x2  // CONFIG 2  - Global shutter single exposure MONO RAW10
#define VD1943_CONFIG_GS_SPLIT_MONO_RAW8  0x3  // CONFIG 3  - Global shutter Split exposure MONO RAW8
#define VD1943_CONFIG_GS_SPLIT_MONO_RAW10 0x4  // CONFIG 4  - Global shutter Split exposure MONO RAW10
#define VD1943_CONFIG_GS_MONO_SUB2_RAW8   0x9  // CONFIG 9  - Global shutter single exposure MONO subsampling x2 RAW8
#define VD1943_CONFIG_GS_MONO_SUB2_RAW10  0xa  // CONFIG 10 - Global shutter single exposure MONO subsampling x2 RAW10
#define VD1943_CONFIG_GS_MONO_SUB4_RAW8   0xb  // CONFIG 11 - Global shutter single exposure MONO subsampling x4 RAW8
#define VD1943_CONFIG_GS_MONO_SUB4_RAW10  0xc  // CONFIG 12 - Global shutter single exposure MONO subsampling x4 RAW10
#define VD1943_CONFIG_GS_MONO_SUB32_RAW8  0xd  // CONFIG 13 - Global shutter single exposure MONO subsampling x32 RAW8
#define VD1943_CONFIG_GS_MONO_SUB32_RAW10 0xe  // CONFIG 14 - Global shutter single exposure MONO subsampling x32 RAW10
#define VD1943_CONFIG_RS_MONO_RAW8        0x1a // CONFIG 26 - Rolling shutter SDR MONO RAW8
#define VD1943_CONFIG_RS_MONO_RAW10       0x1b // CONFIG 27 - Rolling shutter SDR MONO RAW10
#define VD1943_CONFIG_RS_MONO_RAW12       0x1c // CONFIG 28 - Rolling shutter SDR MONO RAW12
#define VD1943_CONFIG_RS_HDR_MONO_RAW10   0x20 // CONFIG 32 - Rolling shutter HDR MONO RAW10
#define VD1943_CONFIG_RS_HDR_MONO_RAW12   0x21 // CONFIG 33 - Rolling shutter HDR MONO RAW12

#define VD1943_IS_OUT_CAPABILITY_RANGE(var, capability) (((var) < (capability).min) || ((var) > (capability).max))

#define VD1943_DEFAULT_LINE_LENGTH  UINT16_C(4180)
#define VD1943_DEFAULT_FRAME_LENGTH UINT16_C(2991)

typedef enum {
    VD1943_DYNAMIC_RANGE_SDR = 0,
    VD1943_DYNAMIC_RANGE_HDR = 1,
} vd1943_dynamic_range_t;

typedef struct {
    vd1943_shutter_type_t shutter_type;
    img_sensor_pixel_depth_t pixel_depth;
    img_sensor_pixel_pattern_t pixel_pattern;
    img_sensor_subsampling_t subsampling;
    vd1943_dynamic_range_t dynamic_range;
    bool upscaling;
    bool split_exposure;
} vd1943_stream_ctx_config_t;

typedef struct {
    vd1943_stream_ctx_config_t config;
    uint32_t reg_value;
} vd1943_stream_lut_entry_t;

static const vd1943_stream_lut_entry_t g_stream_lut_mono[] = {
    // mono configurations
    { .config = { .shutter_type = VD1943_GLOBAL_SHUTTER,
                  .pixel_depth = IMG_SENSOR_PIXEL_DEPTH_8,
                  .pixel_pattern = IMG_SENSOR_PIXEL_PATTERN_MONO, // aka mono
                  .subsampling = IMG_SENSOR_SUBSAMPLING_OFF,
                  .dynamic_range = VD1943_DYNAMIC_RANGE_SDR,
                  .upscaling = false,
                  .split_exposure = false },
      .reg_value = VD1943_CONFIG_GS_MONO_RAW8 },
    { .config = { .shutter_type = VD1943_GLOBAL_SHUTTER,
                  .pixel_depth = IMG_SENSOR_PIXEL_DEPTH_10,
                  .pixel_pattern = IMG_SENSOR_PIXEL_PATTERN_MONO, // aka mono
                  .subsampling = IMG_SENSOR_SUBSAMPLING_OFF,
                  .dynamic_range = VD1943_DYNAMIC_RANGE_SDR,
                  .upscaling = false,
                  .split_exposure = false },
      .reg_value = VD1943_CONFIG_GS_MONO_RAW10 },
    { .config = { .shutter_type = VD1943_GLOBAL_SHUTTER,
                  .pixel_depth = IMG_SENSOR_PIXEL_DEPTH_8,
                  .pixel_pattern = IMG_SENSOR_PIXEL_PATTERN_MONO, // aka mono
                  .subsampling = IMG_SENSOR_SUBSAMPLING_OFF,
                  .dynamic_range = VD1943_DYNAMIC_RANGE_SDR,
                  .upscaling = false,
                  .split_exposure = true },
      .reg_value = VD1943_CONFIG_GS_SPLIT_MONO_RAW8 },
    { .config = { .shutter_type = VD1943_GLOBAL_SHUTTER,
                  .pixel_depth = IMG_SENSOR_PIXEL_DEPTH_10,
                  .pixel_pattern = IMG_SENSOR_PIXEL_PATTERN_MONO, // aka mono
                  .subsampling = IMG_SENSOR_SUBSAMPLING_OFF,
                  .dynamic_range = VD1943_DYNAMIC_RANGE_SDR,
                  .upscaling = false,
                  .split_exposure = true },
      .reg_value = VD1943_CONFIG_GS_SPLIT_MONO_RAW10 },
    { .config = { .shutter_type = VD1943_GLOBAL_SHUTTER,
                  .pixel_depth = IMG_SENSOR_PIXEL_DEPTH_8,
                  .pixel_pattern = IMG_SENSOR_PIXEL_PATTERN_MONO, // aka mono
                  .subsampling = IMG_SENSOR_SUBSAMPLING_2x2,
                  .dynamic_range = VD1943_DYNAMIC_RANGE_SDR,
                  .upscaling = false,
                  .split_exposure = false },
      .reg_value = VD1943_CONFIG_GS_MONO_SUB2_RAW8 },
    { .config = { .shutter_type = VD1943_GLOBAL_SHUTTER,
                  .pixel_depth = IMG_SENSOR_PIXEL_DEPTH_10,
                  .pixel_pattern = IMG_SENSOR_PIXEL_PATTERN_MONO, // aka mono
                  .subsampling = IMG_SENSOR_SUBSAMPLING_2x2,
                  .dynamic_range = VD1943_DYNAMIC_RANGE_SDR,
                  .upscaling = false,
                  .split_exposure = false },
      .reg_value = VD1943_CONFIG_GS_MONO_SUB2_RAW10 },
    { .config = { .shutter_type = VD1943_GLOBAL_SHUTTER,
                  .pixel_depth = IMG_SENSOR_PIXEL_DEPTH_8,
                  .pixel_pattern = IMG_SENSOR_PIXEL_PATTERN_MONO, // aka mono
                  .subsampling = IMG_SENSOR_SUBSAMPLING_4x4,
                  .dynamic_range = VD1943_DYNAMIC_RANGE_SDR,
                  .upscaling = false,
                  .split_exposure = false },
      .reg_value = VD1943_CONFIG_GS_MONO_SUB4_RAW8 },
    { .config = { .shutter_type = VD1943_GLOBAL_SHUTTER,
                  .pixel_depth = IMG_SENSOR_PIXEL_DEPTH_10,
                  .pixel_pattern = IMG_SENSOR_PIXEL_PATTERN_MONO, // aka mono
                  .subsampling = IMG_SENSOR_SUBSAMPLING_4x4,
                  .dynamic_range = VD1943_DYNAMIC_RANGE_SDR,
                  .upscaling = false,
                  .split_exposure = false },
      .reg_value = VD1943_CONFIG_GS_MONO_SUB4_RAW10 },
    { .config = { .shutter_type = VD1943_GLOBAL_SHUTTER,
                  .pixel_depth = IMG_SENSOR_PIXEL_DEPTH_8,
                  .pixel_pattern = IMG_SENSOR_PIXEL_PATTERN_MONO, // aka mono
                  .subsampling = IMG_SENSOR_SUBSAMPLING_32x32,
                  .dynamic_range = VD1943_DYNAMIC_RANGE_SDR,
                  .upscaling = false,
                  .split_exposure = false },
      .reg_value = VD1943_CONFIG_GS_MONO_SUB32_RAW8 },
    { .config = { .shutter_type = VD1943_GLOBAL_SHUTTER,
                  .pixel_depth = IMG_SENSOR_PIXEL_DEPTH_10,
                  .pixel_pattern = IMG_SENSOR_PIXEL_PATTERN_MONO, // aka mono
                  .subsampling = IMG_SENSOR_SUBSAMPLING_32x32,
                  .dynamic_range = VD1943_DYNAMIC_RANGE_SDR,
                  .upscaling = false,
                  .split_exposure = false },
      .reg_value = VD1943_CONFIG_GS_MONO_SUB32_RAW10 },
    { .config = { .shutter_type = VD1943_ROLLING_SHUTTER,
                  .pixel_depth = IMG_SENSOR_PIXEL_DEPTH_8,
                  .pixel_pattern = IMG_SENSOR_PIXEL_PATTERN_MONO, // aka mono
                  .subsampling = IMG_SENSOR_SUBSAMPLING_OFF,
                  .dynamic_range = VD1943_DYNAMIC_RANGE_SDR,
                  .upscaling = false,
                  .split_exposure = false },
      .reg_value = VD1943_CONFIG_RS_MONO_RAW8 },
    { .config = { .shutter_type = VD1943_ROLLING_SHUTTER,
                  .pixel_depth = IMG_SENSOR_PIXEL_DEPTH_10,
                  .pixel_pattern = IMG_SENSOR_PIXEL_PATTERN_MONO, // aka mono
                  .subsampling = IMG_SENSOR_SUBSAMPLING_OFF,
                  .dynamic_range = VD1943_DYNAMIC_RANGE_SDR,
                  .upscaling = false,
                  .split_exposure = false },
      .reg_value = VD1943_CONFIG_RS_MONO_RAW10 },
    { .config = { .shutter_type = VD1943_ROLLING_SHUTTER,
                  .pixel_depth = IMG_SENSOR_PIXEL_DEPTH_12,
                  .pixel_pattern = IMG_SENSOR_PIXEL_PATTERN_MONO, // aka mono
                  .subsampling = IMG_SENSOR_SUBSAMPLING_OFF,
                  .dynamic_range = VD1943_DYNAMIC_RANGE_SDR,
                  .upscaling = false,
                  .split_exposure = false },
      .reg_value = VD1943_CONFIG_RS_MONO_RAW12 },
    { .config = { .shutter_type = VD1943_ROLLING_SHUTTER,
                  .pixel_depth = IMG_SENSOR_PIXEL_DEPTH_10,
                  .pixel_pattern = IMG_SENSOR_PIXEL_PATTERN_MONO, // aka mono
                  .subsampling = IMG_SENSOR_SUBSAMPLING_OFF,
                  .dynamic_range = VD1943_DYNAMIC_RANGE_HDR,
                  .upscaling = false,
                  .split_exposure = false },
      .reg_value = VD1943_CONFIG_RS_HDR_MONO_RAW10 },
    { .config = { .shutter_type = VD1943_ROLLING_SHUTTER,
                  .pixel_depth = IMG_SENSOR_PIXEL_DEPTH_12,
                  .pixel_pattern = IMG_SENSOR_PIXEL_PATTERN_MONO, // aka mono
                  .subsampling = IMG_SENSOR_SUBSAMPLING_OFF,
                  .dynamic_range = VD1943_DYNAMIC_RANGE_HDR,
                  .upscaling = false,
                  .split_exposure = false },
      .reg_value = VD1943_CONFIG_RS_HDR_MONO_RAW12 }
};

static const vd1943_stream_lut_entry_t g_stream_lut_rgbnir[] = {
    // RGB-NIR configurations
    { .config = { .shutter_type = VD1943_GLOBAL_SHUTTER,
                  .pixel_depth = IMG_SENSOR_PIXEL_DEPTH_8,
                  .pixel_pattern = IMG_SENSOR_PIXEL_PATTERN_RGBNIR, // aka rgbnir
                  .subsampling = IMG_SENSOR_SUBSAMPLING_OFF,
                  .dynamic_range = VD1943_DYNAMIC_RANGE_SDR,
                  .upscaling = false,
                  .split_exposure = false },
      .reg_value = VD1943_CONFIG_GS_RGBNIR_RAW8 },
    { .config = { .shutter_type = VD1943_GLOBAL_SHUTTER,
                  .pixel_depth = IMG_SENSOR_PIXEL_DEPTH_10,
                  .pixel_pattern = IMG_SENSOR_PIXEL_PATTERN_RGBNIR, // aka rgbnir
                  .subsampling = IMG_SENSOR_SUBSAMPLING_OFF,
                  .dynamic_range = VD1943_DYNAMIC_RANGE_SDR,
                  .upscaling = false,
                  .split_exposure = false },
      .reg_value = VD1943_CONFIG_GS_RGBNIR_RAW10 },
    { .config = { .shutter_type = VD1943_GLOBAL_SHUTTER,
                  .pixel_depth = IMG_SENSOR_PIXEL_DEPTH_8,
                  .pixel_pattern = IMG_SENSOR_PIXEL_PATTERN_RGBNIR, // aka rgbnir
                  .subsampling = IMG_SENSOR_SUBSAMPLING_OFF,
                  .dynamic_range = VD1943_DYNAMIC_RANGE_SDR,
                  .upscaling = false,
                  .split_exposure = true },
      .reg_value = VD1943_CONFIG_GS_SPLIT_RGBNIR_RAW8 },
    { .config = { .shutter_type = VD1943_GLOBAL_SHUTTER,
                  .pixel_depth = IMG_SENSOR_PIXEL_DEPTH_10,
                  .pixel_pattern = IMG_SENSOR_PIXEL_PATTERN_RGBNIR, // aka rgbnir
                  .subsampling = IMG_SENSOR_SUBSAMPLING_OFF,
                  .dynamic_range = VD1943_DYNAMIC_RANGE_SDR,
                  .upscaling = false,
                  .split_exposure = true },
      .reg_value = VD1943_CONFIG_GS_SPLIT_RGBNIR_RAW10 },
    { .config = { .shutter_type = VD1943_GLOBAL_SHUTTER,
                  .pixel_depth = IMG_SENSOR_PIXEL_DEPTH_8,
                  .pixel_pattern = IMG_SENSOR_PIXEL_PATTERN_GBRG, // aka gbrg
                  .subsampling = IMG_SENSOR_SUBSAMPLING_OFF,
                  .dynamic_range = VD1943_DYNAMIC_RANGE_SDR,
                  .upscaling = false,
                  .split_exposure = false },
      .reg_value = VD1943_CONFIG_GS_RGB_RAW8 },
    { .config = { .shutter_type = VD1943_GLOBAL_SHUTTER,
                  .pixel_depth = IMG_SENSOR_PIXEL_DEPTH_10,
                  .pixel_pattern = IMG_SENSOR_PIXEL_PATTERN_GBRG, // aka gbrg
                  .subsampling = IMG_SENSOR_SUBSAMPLING_OFF,
                  .dynamic_range = VD1943_DYNAMIC_RANGE_SDR,
                  .upscaling = false,
                  .split_exposure = false },
      .reg_value = VD1943_CONFIG_GS_RGB_RAW10 },
    { .config = { .shutter_type = VD1943_GLOBAL_SHUTTER,
                  .pixel_depth = IMG_SENSOR_PIXEL_DEPTH_8,
                  .pixel_pattern = IMG_SENSOR_PIXEL_PATTERN_IR, // aka ir
                  .subsampling = IMG_SENSOR_SUBSAMPLING_2x2,
                  .dynamic_range = VD1943_DYNAMIC_RANGE_SDR,
                  .upscaling = false,
                  .split_exposure = false },
      .reg_value = VD1943_CONFIG_GS_IR_SUB2_RAW8 },
    { .config = { .shutter_type = VD1943_GLOBAL_SHUTTER,
                  .pixel_depth = IMG_SENSOR_PIXEL_DEPTH_10,
                  .pixel_pattern = IMG_SENSOR_PIXEL_PATTERN_IR, // aka ir
                  .subsampling = IMG_SENSOR_SUBSAMPLING_2x2,
                  .dynamic_range = VD1943_DYNAMIC_RANGE_SDR,
                  .upscaling = false,
                  .split_exposure = false },
      .reg_value = VD1943_CONFIG_GS_IR_SUB2_RAW10 },
    { .config = { .shutter_type = VD1943_GLOBAL_SHUTTER,
                  .pixel_depth = IMG_SENSOR_PIXEL_DEPTH_8,
                  .pixel_pattern = IMG_SENSOR_PIXEL_PATTERN_IR, // aka ir
                  .subsampling = IMG_SENSOR_SUBSAMPLING_4x4,
                  .dynamic_range = VD1943_DYNAMIC_RANGE_SDR,
                  .upscaling = false,
                  .split_exposure = false },
      .reg_value = VD1943_CONFIG_GS_IR_SUB4_RAW8 },
    { .config = { .shutter_type = VD1943_GLOBAL_SHUTTER,
                  .pixel_depth = IMG_SENSOR_PIXEL_DEPTH_10,
                  .pixel_pattern = IMG_SENSOR_PIXEL_PATTERN_IR, // aka ir
                  .subsampling = IMG_SENSOR_SUBSAMPLING_4x4,
                  .dynamic_range = VD1943_DYNAMIC_RANGE_SDR,
                  .upscaling = false,
                  .split_exposure = false },
      .reg_value = VD1943_CONFIG_GS_IR_SUB4_RAW10 },
    { .config = { .shutter_type = VD1943_GLOBAL_SHUTTER,
                  .pixel_depth = IMG_SENSOR_PIXEL_DEPTH_8,
                  .pixel_pattern = IMG_SENSOR_PIXEL_PATTERN_IR, // aka ir
                  .subsampling = IMG_SENSOR_SUBSAMPLING_32x32,
                  .dynamic_range = VD1943_DYNAMIC_RANGE_SDR,
                  .upscaling = false,
                  .split_exposure = false },
      .reg_value = VD1943_CONFIG_GS_IR_SUB32_RAW8 },
    { .config = { .shutter_type = VD1943_GLOBAL_SHUTTER,
                  .pixel_depth = IMG_SENSOR_PIXEL_DEPTH_10,
                  .pixel_pattern = IMG_SENSOR_PIXEL_PATTERN_IR, // aka ir
                  .subsampling = IMG_SENSOR_SUBSAMPLING_32x32,
                  .dynamic_range = VD1943_DYNAMIC_RANGE_SDR,
                  .upscaling = false,
                  .split_exposure = false },
      .reg_value = VD1943_CONFIG_GS_IR_SUB32_RAW10 },
    { .config = { .shutter_type = VD1943_GLOBAL_SHUTTER,
                  .pixel_depth = IMG_SENSOR_PIXEL_DEPTH_8,
                  .pixel_pattern = IMG_SENSOR_PIXEL_PATTERN_IR, // aka ir
                  .subsampling = IMG_SENSOR_SUBSAMPLING_OFF,
                  .dynamic_range = VD1943_DYNAMIC_RANGE_SDR,
                  .upscaling = true,
                  .split_exposure = false },
      .reg_value = VD1943_CONFIG_GS_IR_SMART_UPSCALE_RAW8 },
    { .config = { .shutter_type = VD1943_GLOBAL_SHUTTER,
                  .pixel_depth = IMG_SENSOR_PIXEL_DEPTH_10,
                  .pixel_pattern = IMG_SENSOR_PIXEL_PATTERN_IR, // aka ir
                  .subsampling = IMG_SENSOR_SUBSAMPLING_OFF,
                  .dynamic_range = VD1943_DYNAMIC_RANGE_SDR,
                  .upscaling = true,
                  .split_exposure = false },
      .reg_value = VD1943_CONFIG_GS_IR_SMART_UPSCALE_RAW10 },
    { .config = { .shutter_type = VD1943_GLOBAL_SHUTTER,
                  .pixel_depth = IMG_SENSOR_PIXEL_DEPTH_8,
                  .pixel_pattern = IMG_SENSOR_PIXEL_PATTERN_IR, // aka ir
                  .subsampling = IMG_SENSOR_SUBSAMPLING_OFF,
                  .dynamic_range = VD1943_DYNAMIC_RANGE_SDR,
                  .upscaling = true,
                  .split_exposure = true },
      .reg_value = VD1943_CONFIG_GS_SPLIT_IR_SMART_UPSCALE_RAW8 },
    { .config = { .shutter_type = VD1943_GLOBAL_SHUTTER,
                  .pixel_depth = IMG_SENSOR_PIXEL_DEPTH_10,
                  .pixel_pattern = IMG_SENSOR_PIXEL_PATTERN_IR, // aka ir
                  .subsampling = IMG_SENSOR_SUBSAMPLING_OFF,
                  .dynamic_range = VD1943_DYNAMIC_RANGE_SDR,
                  .upscaling = true,
                  .split_exposure = true },
      .reg_value = VD1943_CONFIG_GS_SPLIT_IR_SMART_UPSCALE_RAW10 },
    { .config = { .shutter_type = VD1943_ROLLING_SHUTTER,
                  .pixel_depth = IMG_SENSOR_PIXEL_DEPTH_8,
                  .pixel_pattern = IMG_SENSOR_PIXEL_PATTERN_RGBNIR, // aka rgbnir
                  .subsampling = IMG_SENSOR_SUBSAMPLING_OFF,
                  .dynamic_range = VD1943_DYNAMIC_RANGE_SDR,
                  .upscaling = false,
                  .split_exposure = false },
      .reg_value = VD1943_CONFIG_RS_RGBNIR_RAW8 },
    { .config = { .shutter_type = VD1943_ROLLING_SHUTTER,
                  .pixel_depth = IMG_SENSOR_PIXEL_DEPTH_10,
                  .pixel_pattern = IMG_SENSOR_PIXEL_PATTERN_RGBNIR,
                  .subsampling = IMG_SENSOR_SUBSAMPLING_OFF,
                  .dynamic_range = VD1943_DYNAMIC_RANGE_SDR,
                  .upscaling = false,
                  .split_exposure = false },
      .reg_value = VD1943_CONFIG_RS_RGBNIR_RAW10 },
    { .config = { .shutter_type = VD1943_ROLLING_SHUTTER,
                  .pixel_depth = IMG_SENSOR_PIXEL_DEPTH_12,
                  .pixel_pattern = IMG_SENSOR_PIXEL_PATTERN_RGBNIR,
                  .subsampling = IMG_SENSOR_SUBSAMPLING_OFF,
                  .dynamic_range = VD1943_DYNAMIC_RANGE_SDR,
                  .upscaling = false,
                  .split_exposure = false },
      .reg_value = VD1943_CONFIG_RS_RGBNIR_RAW12 },
    { .config = { .shutter_type = VD1943_ROLLING_SHUTTER,
                  .pixel_depth = IMG_SENSOR_PIXEL_DEPTH_8,
                  .pixel_pattern = IMG_SENSOR_PIXEL_PATTERN_GBRG,
                  .subsampling = IMG_SENSOR_SUBSAMPLING_OFF,
                  .dynamic_range = VD1943_DYNAMIC_RANGE_SDR,
                  .upscaling = false,
                  .split_exposure = false },
      .reg_value = VD1943_CONFIG_RS_RGB_RAW8 },
    { .config = { .shutter_type = VD1943_ROLLING_SHUTTER,
                  .pixel_depth = IMG_SENSOR_PIXEL_DEPTH_10,
                  .pixel_pattern = IMG_SENSOR_PIXEL_PATTERN_GBRG,
                  .subsampling = IMG_SENSOR_SUBSAMPLING_OFF,
                  .dynamic_range = VD1943_DYNAMIC_RANGE_SDR,
                  .upscaling = false,
                  .split_exposure = false },
      .reg_value = VD1943_CONFIG_RS_RGB_RAW10 },
    { .config = { .shutter_type = VD1943_ROLLING_SHUTTER,
                  .pixel_depth = IMG_SENSOR_PIXEL_DEPTH_12,
                  .pixel_pattern = IMG_SENSOR_PIXEL_PATTERN_GBRG,
                  .subsampling = IMG_SENSOR_SUBSAMPLING_OFF,
                  .dynamic_range = VD1943_DYNAMIC_RANGE_SDR,
                  .upscaling = false,
                  .split_exposure = false },
      .reg_value = VD1943_CONFIG_RS_RGB_RAW12 },
    { .config = { .shutter_type = VD1943_ROLLING_SHUTTER,
                  .pixel_depth = IMG_SENSOR_PIXEL_DEPTH_10,
                  .pixel_pattern = IMG_SENSOR_PIXEL_PATTERN_RGBNIR,
                  .subsampling = IMG_SENSOR_SUBSAMPLING_OFF,
                  .dynamic_range = VD1943_DYNAMIC_RANGE_HDR,
                  .upscaling = false,
                  .split_exposure = false },
      .reg_value = VD1943_CONFIG_RS_HDR_RGBNIR_RAW10 },
    { .config = { .shutter_type = VD1943_ROLLING_SHUTTER,
                  .pixel_depth = IMG_SENSOR_PIXEL_DEPTH_12,
                  .pixel_pattern = IMG_SENSOR_PIXEL_PATTERN_RGBNIR,
                  .subsampling = IMG_SENSOR_SUBSAMPLING_OFF,
                  .dynamic_range = VD1943_DYNAMIC_RANGE_HDR,
                  .upscaling = false,
                  .split_exposure = false },
      .reg_value = VD1943_CONFIG_RS_HDR_RGBNIR_RAW12 },
    { .config = { .shutter_type = VD1943_ROLLING_SHUTTER,
                  .pixel_depth = IMG_SENSOR_PIXEL_DEPTH_10,
                  .pixel_pattern = IMG_SENSOR_PIXEL_PATTERN_GBRG,
                  .subsampling = IMG_SENSOR_SUBSAMPLING_OFF,
                  .dynamic_range = VD1943_DYNAMIC_RANGE_HDR,
                  .upscaling = false,
                  .split_exposure = false },
      .reg_value = VD1943_CONFIG_RS_HDR_RGB_RAW10 },
    { .config = { .shutter_type = VD1943_ROLLING_SHUTTER,
                  .pixel_depth = IMG_SENSOR_PIXEL_DEPTH_12,
                  .pixel_pattern = IMG_SENSOR_PIXEL_PATTERN_GBRG,
                  .subsampling = IMG_SENSOR_SUBSAMPLING_OFF,
                  .dynamic_range = VD1943_DYNAMIC_RANGE_HDR,
                  .upscaling = false,
                  .split_exposure = false },
      .reg_value = VD1943_CONFIG_RS_HDR_RGB_RAW12 },
};

//  Internal helpers
static img_sensor_error_t vd1943_system_fsm_ctrl(img_sensor_ctx_t *ctx, uint16_t reg, uint8_t cmd, bool wait_ack,
                                                 uint8_t expected_state, uint32_t timeout_ms);
static img_sensor_error_t vd1943_system_fsm_wait_state(img_sensor_ctx_t *ctx, uint8_t state, uint32_t timeout_ms);
static img_sensor_error_t vd1943_is_valid_stream(img_sensor_ctx_t *ctx, ll_img_sensor_stream_id_t stream_id);

static img_sensor_error_t vd1943_identify(img_sensor_ctx_t *ctx);
static img_sensor_error_t vd1943_setup_mipi(img_sensor_ctx_t *ctx);
static img_sensor_error_t vd1943_get_stream_lut(const ll_img_sensor_vd1943_ctx_t *vd1943_ctx,
                                                const vd1943_stream_lut_entry_t **lut, uint32_t *lut_size);
static img_sensor_error_t vd1943_get_stream_config(img_sensor_ctx_t *ctx, ll_img_sensor_stream_id_t stream_id,
                                                   vd1943_stream_ctx_config_t *out_config);
static img_sensor_error_t vd1943_set_stream_config(img_sensor_ctx_t *ctx, ll_img_sensor_stream_id_t stream_id,
                                                   vd1943_stream_ctx_config_t config);

static img_sensor_error_t vd1943_sequence_read(img_sensor_ctx_t *ctx, vd1943_sequence_t *sequence);
static img_sensor_error_t vd1943_sequence_write(img_sensor_ctx_t *ctx, const vd1943_sequence_t *sequence);

static img_sensor_error_t vd1943_ctrl_get_fw_error(img_sensor_ctx_t *ctx,
                                                   ll_img_sensor_vd1943_ctrl_fw_error_t *error_fw);

static img_sensor_error_t vd1943_ctrl_get_shutter_mode(img_sensor_ctx_t *ctx,
                                                       ll_img_sensor_vd1943_ctrl_shutter_mode_t *shutter_mode);
static img_sensor_error_t vd1943_ctrl_set_shutter_mode(img_sensor_ctx_t *ctx,
                                                       ll_img_sensor_vd1943_ctrl_shutter_mode_t *shutter_mode);
static img_sensor_error_t vd1943_ctrl_get_flip(img_sensor_ctx_t *ctx, ll_img_sensor_flip_mode_t *mode);
static img_sensor_error_t vd1943_ctrl_set_flip(img_sensor_ctx_t *ctx, ll_img_sensor_flip_mode_t *mode);
static img_sensor_error_t vd1943_ctrl_get_gpio(img_sensor_ctx_t *ctx, ll_img_sensor_ctrl_gpio_t *gpio);
static img_sensor_error_t vd1943_ctrl_set_gpio(img_sensor_ctx_t *ctx, ll_img_sensor_ctrl_gpio_t *gpio);
static img_sensor_error_t vd1943_ctrl_get_gpio_read(img_sensor_ctx_t *ctx, ll_img_sensor_vd1943_ctrl_gpio_read_t *data);
static img_sensor_error_t vd1943_ctrl_get_gpio_vsync(img_sensor_ctx_t *ctx,
                                                     ll_img_sensor_vd1943_ctrl_gpio_vsync_t *config);
static img_sensor_error_t vd1943_ctrl_set_gpio_vsync(img_sensor_ctx_t *ctx,
                                                     ll_img_sensor_vd1943_ctrl_gpio_vsync_t *config);
static img_sensor_error_t vd1943_ctrl_get_gpio_pwm(img_sensor_ctx_t *ctx, ll_img_sensor_vd1943_ctrl_gpio_pwm_t *config);
static img_sensor_error_t vd1943_ctrl_set_gpio_pwm(img_sensor_ctx_t *ctx, ll_img_sensor_vd1943_ctrl_gpio_pwm_t *config);
static img_sensor_error_t vd1943_ctrl_get_gpio_strobe(img_sensor_ctx_t *ctx,
                                                      ll_img_sensor_vd1943_ctrl_gpio_strobe_t *config);
static img_sensor_error_t vd1943_ctrl_set_gpio_strobe(img_sensor_ctx_t *ctx,
                                                      ll_img_sensor_vd1943_ctrl_gpio_strobe_t *config);
static img_sensor_error_t vd1943_ctrl_get_sync_mode(img_sensor_ctx_t *ctx, ll_img_sensor_sync_mode_t *mode);
static img_sensor_error_t vd1943_ctrl_set_sync_mode(img_sensor_ctx_t *ctx, ll_img_sensor_sync_mode_t mode);

static img_sensor_error_t vd1943_ctrl_set_pixel_pattern(img_sensor_ctx_t *ctx,
                                                        ll_img_sensor_vd1943_ctrl_pixel_pattern_t *pixel_pattern);

static img_sensor_error_t vd1943_ctrl_get_cfa_blender(img_sensor_ctx_t *ctx,
                                                      ll_img_sensor_vd1943_ctrl_cfa_blender_t *cfa_blender);
static img_sensor_error_t vd1943_ctrl_set_cfa_blender(img_sensor_ctx_t *ctx,
                                                      ll_img_sensor_vd1943_ctrl_cfa_blender_t *cfa_blender);

static img_sensor_error_t
vd1943_ctrl_get_interpacket_delay(img_sensor_ctx_t *ctx,
                                  ll_img_sensor_vd1943_ctrl_interpacket_delay_t *interpacket_delay);
static img_sensor_error_t
vd1943_ctrl_set_interpacket_delay(img_sensor_ctx_t *ctx,
                                  ll_img_sensor_vd1943_ctrl_interpacket_delay_t *interpacket_delay);

img_sensor_error_t vd1943_new(img_sensor_ctx_t *ctx, ll_img_sensor_vd1943_ctx_t *vd1943_ctx) {
    if (!ctx || !vd1943_ctx) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    memset(vd1943_ctx, 0, sizeof(*vd1943_ctx));
    ctx->private_data = vd1943_ctx;

    ctx->init = vd1943_init;
    ctx->deinit = vd1943_deinit;
    ctx->get_capabilities = vd1943_get_capabilities;
    ctx->get_stream_capabilities = vd1943_get_stream_capabilities;
    ctx->start = vd1943_start;
    ctx->stop = vd1943_stop;
    ctx->set_stream_ctrl = vd1943_set_stream_ctrl;
    ctx->get_stream_ctrl = vd1943_get_stream_ctrl;
    ctx->get_pixel_pattern = vd1943_get_pixel_pattern;
    ctx->set_pixel_depth = vd1943_set_pixel_depth;
    ctx->get_pixel_depth = vd1943_get_pixel_depth;
    ctx->set_selection = vd1943_set_selection;
    ctx->get_selection = vd1943_get_selection;
    ctx->set_line_length = vd1943_set_line_length;
    ctx->get_line_length = vd1943_get_line_length;
    ctx->set_frame_length = vd1943_set_frame_length;
    ctx->get_frame_length = vd1943_get_frame_length;
    ctx->set_exposure = vd1943_set_exposure;
    ctx->get_exposure = vd1943_get_exposure;
    ctx->conv.analog_gain_to_reg = vd1943_analog_gain_to_reg;
    ctx->conv.analog_gain_from_reg = vd1943_analog_gain_from_reg;
    ctx->conv.digital_gain_to_reg = vd1943_digital_gain_to_reg;
    ctx->conv.digital_gain_from_reg = vd1943_digital_gain_from_reg;
    ctx->conv.us_to_lines = vd1943_us_to_lines;
    ctx->conv.lines_to_us = vd1943_lines_to_us;
    ctx->get_ctrl = vd1943_get_ctrl;
    ctx->set_ctrl = vd1943_set_ctrl;
    ctx->state = LL_IMG_SENSOR_STATE_NONE;
    return IMG_SENSOR_ERROR_NONE;
}

img_sensor_error_t vd1943_init(img_sensor_ctx_t *ctx, const img_sensor_hw_config_t *hw_config,
                               const img_sensor_io_t *io_ctrl) {
    img_sensor_error_t ret = IMG_SENSOR_ERROR_NONE;
    uint32_t cold_boot_delay_ms = 0;
    ll_img_sensor_vd1943_ctx_t *vd1943_ctx = NULL;
    uint32_t ext_clock_reg_val = 0;
    uint32_t ndiv = 0;
    uint8_t roi_mapping_reg_val = 0;
    uint32_t default_reg_val = 0;
    uint16_t default_line_length = VD1943_DEFAULT_LINE_LENGTH;
    uint16_t default_frame_length = VD1943_DEFAULT_FRAME_LENGTH;

    if (!ctx || !hw_config || !io_ctrl) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    if (ctx->state != LL_IMG_SENSOR_STATE_NONE) {
        return IMG_SENSOR_ERROR_INVALID_STATE;
    }

    vd1943_ctx = (ll_img_sensor_vd1943_ctx_t *)ctx->private_data;

    ctx->hw_config = *hw_config;
    ctx->io = *io_ctrl;

    if (ctx->hw_config.ext_clock < 12000000 || ctx->hw_config.ext_clock > 50000000) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }

    // Reset sensor via XSHUTDOWN
    ret = ctx->io.control_pin(ctx, IMG_SENSOR_PIN_ID_XSHUT, IMG_SENSOR_PIN_STATE_LOW);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }

    ret = ctx->io.delay(ctx, 2);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    ret = ctx->io.control_pin(ctx, IMG_SENSOR_PIN_ID_XSHUT, IMG_SENSOR_PIN_STATE_HIGH);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }

    cold_boot_delay_ms = (150 * 1000000) / (ctx->hw_config.ext_clock); // in milliseconds
    cold_boot_delay_ms = MAX(cold_boot_delay_ms, 10);                  // minimum 10ms delay
    ret = ctx->io.delay(ctx, cold_boot_delay_ms);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }

    // verify model ID
    ret = vd1943_identify(ctx);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }

    // Wait for FSM to reach SYSTEM_UP
    ret = vd1943_system_fsm_wait_state(ctx, VD1943_SYSTEM_FSM_SYSTEM_UP, 100);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }

    // setup ext clock
    ext_clock_reg_val = ctx->hw_config.ext_clock;
    ret = ctx->io.write(ctx, VD1943_REG_EXT_CLOCK, (uint8_t *)&ext_clock_reg_val, sizeof(ext_clock_reg_val));
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }

    // compute pixel clock
    if (ctx->hw_config.ext_clock <= 27000000U) {
        // floor(1500 / (ext_clock / 1e6)) == floor(1500e6 / ext_clock)
        ndiv = (1500U * 1000000U) / ctx->hw_config.ext_clock;
    } else {
        // floor(3000 / (ext_clock / 1e6)) == floor(3000e6 / ext_clock)
        ndiv = (3000U * 1000000U) / ctx->hw_config.ext_clock;
    }
    vd1943_ctx->pixel_clock_hz = (ctx->hw_config.ext_clock * ndiv) / 16;

    // Boot MCU
    ret = vd1943_system_fsm_ctrl(ctx, VD1943_REG_CMD_SYSTEM_UP, VD1943_CMD_START_SENSOR, true, VD1943_SYSTEM_FSM_BOOT,
                                 1000);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }

    // end boot
    ret = vd1943_system_fsm_ctrl(ctx, VD1943_REG_CMD_BOOT, VD1943_CMD_END_BOOT, true, VD1943_SYSTEM_FSM_SW_STBY, 5000);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }

    // MIPI CSI-2 lane configuration
    ret = vd1943_setup_mipi(ctx);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }

    // setup default stream : mapping ROI A to CTX0, ROI B to CTX1, ROI C to CTX2 and ROI D to CTX3
    for (uint8_t ctx_id = 0; ctx_id < VD1943_CTX_ACTIVE; ctx_id++) {
        roi_mapping_reg_val = (uint8_t)(1u << ctx_id); // bit 0 for CTX0, bit 1 for CTX1, bit 2 for CTX2, bit 3 for CTX3
        ret = ctx->io.write(ctx, VD1943_REG_ROI_SELECTION(ctx_id), &roi_mapping_reg_val, sizeof(roi_mapping_reg_val));
        if (ret != IMG_SENSOR_ERROR_NONE) {
            return ret;
        }
    }

    if (vd1943_ctx->optical_rev == VD1943_OPTICAL_REV_MONO) {
        // setup default mono stream configuration : RS, RGB, RAW10, no subsampling, SDR, no upscaling, no split
        // exposure
        default_reg_val = VD1943_CONFIG_RS_MONO_RAW10;
    } else if (vd1943_ctx->optical_rev == VD1943_OPTICAL_REV_RGBNIR) {
        // setup default RGB-NIR stream configuration : RS, RGB-NIR, RAW10, no subsampling, SDR, no upscaling, no split
        // exposure
        default_reg_val = VD1943_CONFIG_RS_RGB_RAW10;
    } else {
        return IMG_SENSOR_ERROR_INVALID_DEVICE;
    }

    for (uint8_t ctx_id = 0; ctx_id < VD1943_CTX_ACTIVE; ctx_id++) {
        ret = ctx->io.write(ctx, VD1943_REG_SENSOR_CONFIGURATION(ctx_id), (uint8_t *)&default_reg_val,
                            sizeof(default_reg_val));
        if (ret != IMG_SENSOR_ERROR_NONE) {
            return ret;
        }
    }

    ret = ctx->io.write(ctx, VD1943_REG_LINE_LENGTH, (uint8_t *)&default_line_length, sizeof(default_line_length));
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }

    for (uint8_t ctx_id = 0; ctx_id < VD1943_CTX_ACTIVE; ctx_id++) {
        ret = ctx->io.write(ctx, VD1943_REG_FRAME_LENGTH(ctx_id), (uint8_t *)&default_frame_length,
                            sizeof(default_frame_length));
        if (ret != IMG_SENSOR_ERROR_NONE) {
            return ret;
        }
    }
    ctx->state |= LL_IMG_SENSOR_STATE_READY;
    return IMG_SENSOR_ERROR_NONE;
}

img_sensor_error_t vd1943_deinit(img_sensor_ctx_t *ctx) {
    img_sensor_error_t ret = IMG_SENSOR_ERROR_NONE;

    if (!ctx) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    if (!(ctx->state & LL_IMG_SENSOR_STATE_READY)) {
        return IMG_SENSOR_ERROR_INVALID_STATE;
    }
    if (ctx->state & LL_IMG_SENSOR_STATE_STREAM) {
        return IMG_SENSOR_ERROR_INVALID_STATE;
    }

    ret = ctx->io.control_pin(ctx, IMG_SENSOR_PIN_ID_XSHUT, IMG_SENSOR_PIN_STATE_LOW);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }

    ctx->state = LL_IMG_SENSOR_STATE_NONE;
    return IMG_SENSOR_ERROR_NONE;
}

img_sensor_error_t vd1943_get_capabilities(img_sensor_ctx_t *ctx, ll_img_sensor_capabilities_t *capabilities) {
    if (!ctx || !capabilities) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }

    capabilities->total_streams = VD1943_CTX_ACTIVE * VD1943_STREAMS_BY_CTX;
    for (uint8_t ctx_id = 0; ctx_id < VD1943_CTX_ACTIVE; ctx_id++) {
        capabilities->stream[ctx_id * VD1943_STREAMS_BY_CTX].id = ctx_id;
        capabilities->stream[ctx_id * VD1943_STREAMS_BY_CTX].type = LL_IMG_SENSOR_STREAM_TYPE_IMG;
        capabilities->stream[ctx_id * VD1943_STREAMS_BY_CTX + 1].id = ctx_id;
        capabilities->stream[ctx_id * VD1943_STREAMS_BY_CTX + 1].type = LL_IMG_SENSOR_STREAM_TYPE_ISL;
        // histogram are not implemented yet
        // capabilities->stream[ctx_id * VD1943_STREAMS_BY_CTX + 2].id = ctx_id;
        // capabilities->stream[ctx_id * VD1943_STREAMS_BY_CTX + 2].type = LL_IMG_SENSOR_STREAM_TYPE_HISTOGRAM;
    }
    return IMG_SENSOR_ERROR_NONE;
}

img_sensor_error_t vd1943_get_stream_capabilities(img_sensor_ctx_t *ctx, ll_img_sensor_stream_id_t stream_id,
                                                  ll_img_sensor_stream_capabilities_t *stream_capabilities) {
    img_sensor_error_t ret = IMG_SENSOR_ERROR_NONE;
    ll_img_sensor_selection_t selection;
    uint32_t binning_subsampling_factor = 0;
    uint32_t active_height = 0;
    uint32_t frame_length = 0;
    vd1943_stream_ctx_config_t stream_config;
    ll_img_sensor_vd1943_ctrl_interpacket_delay_t interpacket_delay;
    img_sensor_pixel_depth_t pixel_depth;
    bool gs = false;
    ll_img_sensor_vd1943_ctx_t *vd1943_ctx = NULL;
    uint32_t bpp = 0;
    uint32_t pixel_clk_hz = 0;
    uint32_t width = 0;
    uint64_t vt_pixel_rate = 0;
    uint64_t denom = 0;
    uint64_t adc_parallel_rows = 0;
    uint64_t mipi_bw_bps = 0;
    uint64_t mipi_pixel_rate = 0;
    uint32_t line_length_min_mipi = 0U;
    uint64_t lp_hs_lp_px = 0;
    uint32_t ipd_px = 0;
    uint64_t virtual_ll = 0;
    uint32_t ll_ds_min = 0;
    uint32_t ll_ds_max = 0;
    uint32_t ll_min = 0;

    if (!ctx || !stream_capabilities) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    if (!(ctx->state & LL_IMG_SENSOR_STATE_READY)) {
        return IMG_SENSOR_ERROR_INVALID_STATE;
    }
    ret = vd1943_is_valid_stream(ctx, stream_id);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }

    switch (stream_id.type) {
    case LL_IMG_SENSOR_STREAM_TYPE_IMG:
        // get current selection
        ret = ctx->get_selection(ctx, stream_id, &selection);
        if (ret != IMG_SENSOR_ERROR_NONE) {
            return ret;
        }
        // get current frame length
        ret = ctx->get_frame_length(ctx, stream_id, &frame_length);
        if (ret != IMG_SENSOR_ERROR_NONE) {
            return ret;
        }
        // get current shutter mode / dynamic range
        ret = vd1943_get_stream_config(ctx, stream_id, &stream_config);
        if (ret != IMG_SENSOR_ERROR_NONE) {
            return ret;
        }
        // get current interpacket delay
        ret = vd1943_ctrl_get_interpacket_delay(ctx, &interpacket_delay);
        if (ret != IMG_SENSOR_ERROR_NONE) {
            return ret;
        }
        ret = ctx->get_pixel_depth(ctx, stream_id, &pixel_depth);
        if (ret != IMG_SENSOR_ERROR_NONE) {
            return ret;
        }

        gs = (stream_config.shutter_type == VD1943_GLOBAL_SHUTTER);

        stream_capabilities->frame_width.min = 4;
        stream_capabilities->frame_width.max = VD1943_MAX_WIDTH;
        stream_capabilities->frame_height.min = 4;
        stream_capabilities->frame_height.max = VD1943_MAX_HEIGHT;

        binning_subsampling_factor =
            (uint32_t)BINNING_TO_COEFF(selection.binning) * (uint32_t)SUBSAMPLING_TO_COEFF(selection.subsampling);

        active_height = (selection.y_end - selection.y_start + 1U) / binning_subsampling_factor;

        // LINE_LENGTH min (raw register units = VT pixel-clock ticks).
        //
        // search the smallest LINE_LENGTH that satisfies both:
        //   - the sensor register limits (datasheet bounds, RS/GS);
        //   - the MIPI bandwidth: when the link cannot drain pixels as fast
        //     as the VT pipeline produces
        //
        //   ll_min = max(ll_ds_min, ll_min_mipi)

        vd1943_ctx = (ll_img_sensor_vd1943_ctx_t *)ctx->private_data;
        bpp = (uint32_t)PIXEL_DEPTH_TO_BPP(pixel_depth);
        pixel_clk_hz = vd1943_ctx->pixel_clock_hz;
        width = (uint32_t)(selection.x_end - selection.x_start + 1U);

        // (a) Effective VT pixel rate. The readout FIFO is active in every mode,
        //     so the H/(H + FIFO) factor always applies:
        //         vt_pixel_rate = PIXEL_CLK * 4 * N * H / (H + FIFO)
        //     N = number of ADC rows read in parallel (N = 2 in GS, N = 1 in RS).
        adc_parallel_rows = gs ? 2ULL : 1ULL;
        denom = (uint64_t)active_height + (uint64_t)VD1943_FIFO_LINE_NB_MAX;
        vt_pixel_rate = ((uint64_t)pixel_clk_hz * 4ULL * adc_parallel_rows * (uint64_t)active_height) / denom;

        // (b) MIPI pixel rate (total bandwidth across lanes, divided by bpp).
        mipi_bw_bps = (uint64_t)ctx->hw_config.mipi.bitrate;
        mipi_pixel_rate = (bpp != 0U) ? (mipi_bw_bps / bpp) : 0ULL;

        // (c) MIPI-bottleneck stretch: only applies when MIPI is slower than VT.
        line_length_min_mipi = 0U;
        if ((mipi_pixel_rate != 0ULL) && (mipi_pixel_rate < vt_pixel_rate)) {
            lp_hs_lp_px = (mipi_pixel_rate * (uint64_t)VD1943_MIPI_LP_HS_LP_NS) / 1000000000ULL;
            ipd_px =
                ((uint32_t)interpacket_delay * 8U * (uint32_t)ctx->hw_config.mipi.lane_count) / (bpp != 0U ? bpp : 1U);
            virtual_ll = lp_hs_lp_px + (uint64_t)width + (uint64_t)ipd_px;
            // ceil(virtual_ll * vt_pixel_rate / mipi_pixel_rate)
            line_length_min_mipi = (uint32_t)((virtual_ll * vt_pixel_rate + mipi_pixel_rate - 1ULL) / mipi_pixel_rate);
        }

        // (d) Datasheet register bounds, universal RS/GS.
        ll_ds_min = VD1943_LINE_LENGTH_MIN;
        ll_ds_max = VD1943_LINE_LENGTH_MAX;

        // (e) Combine the three floors and align up to LINE_LENGTH_STEP.
        ll_min = MAX(ll_ds_min, line_length_min_mipi);
        ll_min = ((ll_min + (VD1943_LINE_LENGTH_STEP - 1U)) / VD1943_LINE_LENGTH_STEP) * VD1943_LINE_LENGTH_STEP;

        stream_capabilities->line_length.min = ll_min;
        stream_capabilities->line_length.max = ll_ds_max;

        // Frame length min: must accommodate active height + per-mode vblank margin.
        if (gs) {
            stream_capabilities->frame_length.min = MAX(active_height + VD1943_GS_INT_MARGIN, VD1943_VBLANK_MIN);
        } else {
            stream_capabilities->frame_length.min = MAX(active_height + VD1943_RS_SDR_INT_MARGIN, VD1943_VBLANK_MIN);
        }
        stream_capabilities->frame_length.max = (uint32_t)UINT16_MAX;

        // Integration time bounds : GS [4 .. FL - 28] and RS SDR [1 .. FL - 10]
        if (gs) {
            stream_capabilities->exposure_time.min = VD1943_GS_INT_LINES_MIN;
            stream_capabilities->exposure_time.max =
                (frame_length > VD1943_GS_INT_MARGIN) ? (frame_length - VD1943_GS_INT_MARGIN) : VD1943_GS_INT_LINES_MIN;
        } else {
            stream_capabilities->exposure_time.min = VD1943_RS_INT_LINES_MIN;
            stream_capabilities->exposure_time.max = (frame_length > VD1943_RS_SDR_INT_MARGIN)
                                                         ? (frame_length - VD1943_RS_SDR_INT_MARGIN)
                                                         : VD1943_RS_INT_LINES_MIN;
        }

        stream_capabilities->gain_analog.min = VD1943_ANALOG_GAIN_MIN;
        stream_capabilities->gain_analog.max = VD1943_ANALOG_GAIN_MAX;
        stream_capabilities->gain_digital.min = VD1943_DIGITAL_GAIN_MIN;
        stream_capabilities->gain_digital.max = VD1943_DIGITAL_GAIN_MAX;

        stream_capabilities->supported_binning = IMG_SENSOR_BINNING_OFF;

        if (gs) {
            stream_capabilities->supported_subsampling = IMG_SENSOR_SUBSAMPLING_OFF | IMG_SENSOR_SUBSAMPLING_2x2 |
                                                         IMG_SENSOR_SUBSAMPLING_4x4 | IMG_SENSOR_SUBSAMPLING_32x32;
        } else {
            stream_capabilities->supported_subsampling = IMG_SENSOR_SUBSAMPLING_OFF;
        }

        if (gs) {
            stream_capabilities->supported_pixel_depth = IMG_SENSOR_PIXEL_DEPTH_8 | IMG_SENSOR_PIXEL_DEPTH_10;
        } else {
            stream_capabilities->supported_pixel_depth =
                IMG_SENSOR_PIXEL_DEPTH_8 | IMG_SENSOR_PIXEL_DEPTH_10 | IMG_SENSOR_PIXEL_DEPTH_12;
        }
        break;

    case LL_IMG_SENSOR_STREAM_TYPE_ISL:
        stream_capabilities->frame_width.min = 0;
        stream_capabilities->frame_width.max = 0;
        stream_capabilities->frame_height.min = 0;
        stream_capabilities->frame_height.max = 0;
        // same as image stream, but currently no need to manage line length for ISL-only streaming
        stream_capabilities->line_length.min = 0;
        stream_capabilities->line_length.max = 0;

        stream_capabilities->frame_length.min = 1;
        stream_capabilities->frame_length.max = 1;
        stream_capabilities->exposure_time.min = 0;
        stream_capabilities->exposure_time.max = 0;
        stream_capabilities->gain_analog.min = 0;
        stream_capabilities->gain_analog.max = 0;
        stream_capabilities->gain_digital.min = 0;
        stream_capabilities->gain_digital.max = 0;
        stream_capabilities->supported_binning = IMG_SENSOR_BINNING_OFF;
        stream_capabilities->supported_subsampling = IMG_SENSOR_SUBSAMPLING_OFF;
        stream_capabilities->supported_pixel_depth = IMG_SENSOR_PIXEL_DEPTH_8;
        break;
    case LL_IMG_SENSOR_STREAM_TYPE_HISTOGRAM:
        // roi of the histogram stream max img size and min roi
        stream_capabilities->frame_width.min = 4;
        stream_capabilities->frame_width.max = 0;
        stream_capabilities->frame_height.min = 4;
        stream_capabilities->frame_height.max = 0;
        // same as image stream, but currently no need to manage line length for ISL-only streaming
        stream_capabilities->line_length.min = 0;
        stream_capabilities->line_length.max = 0;

        // frame lane is adapte with the mode of histo to covert in line ( take into account the number of byte per
        // pixel and the number of channel for stat or histo stream)
        //  mode 0  byte = 256(offeset) + padding
        //  mode 1  byte = 256(offeset) + 3*16 *4 (channel stat) + padding
        //  mode 2  byte = 256(offeset) + 3*16 (channel stat)+ 2*2048*4 (histo)  + padding
        //  mode 3  byte = 256(offeset) + 3*16 (channel stat)+ 3*2048*4 (histo)  + padding
        stream_capabilities->frame_length.min = 1; // to compute in line
        stream_capabilities->frame_length.max = 1;

        stream_capabilities->exposure_time.min = 0;
        stream_capabilities->exposure_time.max = 0;
        stream_capabilities->gain_analog.min = 0;
        stream_capabilities->gain_analog.max = 0;
        stream_capabilities->gain_digital.min = 0;
        stream_capabilities->gain_digital.max = 0;
        stream_capabilities->supported_binning = IMG_SENSOR_BINNING_OFF;
        stream_capabilities->supported_subsampling = IMG_SENSOR_SUBSAMPLING_OFF;
        stream_capabilities->supported_pixel_depth = IMG_SENSOR_PIXEL_DEPTH_8;
        break;

    default:
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }

    return IMG_SENSOR_ERROR_NONE;
}

img_sensor_error_t vd1943_start(img_sensor_ctx_t *ctx) {
    img_sensor_error_t ret = IMG_SENSOR_ERROR_NONE;
    if (!ctx) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    if (!(ctx->state & LL_IMG_SENSOR_STATE_READY)) {
        return IMG_SENSOR_ERROR_INVALID_STATE;
    }
    if (ctx->state & LL_IMG_SENSOR_STATE_STREAM) {
        return IMG_SENSOR_ERROR_INVALID_STATE;
    }

    ret = vd1943_system_fsm_ctrl(ctx, VD1943_REG_CMD_SW_STBY, VD1943_CMD_START_STREAMING, true,
                                 VD1943_SYSTEM_FSM_STREAMING, 500);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }

    ctx->state |= LL_IMG_SENSOR_STATE_STREAM;
    return IMG_SENSOR_ERROR_NONE;
}

img_sensor_error_t vd1943_stop(img_sensor_ctx_t *ctx) {
    img_sensor_error_t ret = IMG_SENSOR_ERROR_NONE;
    if (!ctx) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    if (!(ctx->state & LL_IMG_SENSOR_STATE_STREAM)) {
        return IMG_SENSOR_ERROR_INVALID_STATE;
    }
    ret = vd1943_system_fsm_ctrl(ctx, VD1943_REG_CMD_STREAMING, VD1943_CMD_STOP_STREAMING, true,
                                 VD1943_SYSTEM_FSM_SW_STBY, 1000);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }

    ctx->state &= (uint8_t)~LL_IMG_SENSOR_STATE_STREAM;
    return IMG_SENSOR_ERROR_NONE;
}

img_sensor_error_t vd1943_set_stream_ctrl(img_sensor_ctx_t *ctx, ll_img_sensor_stream_id_t stream_id,
                                          ll_img_sensor_stream_ctrl_t config) {
    img_sensor_error_t ret = IMG_SENSOR_ERROR_NONE;
    vd1943_sequence_t sequence;
    bool ctx_enabled[VD1943_CTX_NB_MAX] = { false };
    uint16_t dt_reg_addr = 0;
    uint16_t vc_reg_addr = 0;
    uint8_t dt_reg_val = 0;
    uint8_t vc_reg_val = 0;

    if (!ctx) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    if (!(ctx->state & LL_IMG_SENSOR_STATE_READY) || (ctx->state & LL_IMG_SENSOR_STATE_STREAM)) {
        return IMG_SENSOR_ERROR_INVALID_STATE;
    }
    ret = vd1943_is_valid_stream(ctx, stream_id);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }

    // sequence management to enable mutli stream ( with default sequence ctx n, ctx n+1, ... )
    // load current sequence
    ret = vd1943_sequence_read(ctx, &sequence);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }

    // identify current ctx enable
    for (uint8_t i = 0; i < sequence.active_count; i++) {
        if (sequence.slot[i] < VD1943_CTX_NB_MAX) {
            ctx_enabled[sequence.slot[i]] = true;
        }
    }
    // update ctx enable according to config
    ctx_enabled[stream_id.id] = config.enable;

    // write new sequence with updated ctx enable
    sequence.active_count = 0;
    for (uint8_t ctx_id = 0; ctx_id < VD1943_CTX_NB_MAX; ctx_id++) {
        if (ctx_enabled[ctx_id]) {
            sequence.slot[sequence.active_count++] = ctx_id;
        }
    }

    // verify at least one ctx must stay active
    if (sequence.active_count == 0) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    ret = vd1943_sequence_write(ctx, &sequence);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }

    // the virtual channel are share on all stream type of one context
    vc_reg_addr = VD1943_REG_VIRTUAL_CHANNEL(stream_id.id);
    // the data type is shared between all context for : isl and histo
    switch (stream_id.type) {
    case LL_IMG_SENSOR_STREAM_TYPE_IMG:
        dt_reg_addr = VD1943_REG_ROI_x_DT(stream_id.id);
        break;
    case LL_IMG_SENSOR_STREAM_TYPE_ISL:
        dt_reg_addr = VD1943_REG_OIF_DT_ISL;
        break;
    case LL_IMG_SENSOR_STREAM_TYPE_HISTOGRAM:
        dt_reg_addr = VD1943_REG_OIF_DT_STAT;
        break;
    default:
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    // Set the data type for the stream in the corresponding register
    dt_reg_val = config.data_type;
    ret = ctx->io.write(ctx, dt_reg_addr, &dt_reg_val, sizeof(dt_reg_val));
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    // Set the virtual channel for the stream in the corresponding register
    vc_reg_val = config.virtual_channel;
    ret = ctx->io.write(ctx, vc_reg_addr, &vc_reg_val, sizeof(vc_reg_val));
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    return IMG_SENSOR_ERROR_NONE;
}

img_sensor_error_t vd1943_get_stream_ctrl(img_sensor_ctx_t *ctx, ll_img_sensor_stream_id_t stream_id,
                                          ll_img_sensor_stream_ctrl_t *config) {
    img_sensor_error_t ret = IMG_SENSOR_ERROR_NONE;
    vd1943_sequence_t sequence;
    uint16_t dt_reg_addr = 0;
    uint16_t vc_reg_addr = 0;
    uint8_t dt_reg_val = 0;
    uint8_t vc_reg_val = 0;

    if (!ctx || !config) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    if (!(ctx->state & LL_IMG_SENSOR_STATE_READY)) {
        return IMG_SENSOR_ERROR_INVALID_STATE; // Must be in ready state to get stream control
    }
    ret = vd1943_is_valid_stream(ctx, stream_id);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }

    ret = vd1943_sequence_read(ctx, &sequence);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }

    // A stream is "enabled" if its ctx_id appears in at least one active slot.
    config->enable = false;
    for (uint8_t i = 0; i < sequence.active_count; i++) {
        if (sequence.slot[i] == stream_id.id) {
            config->enable = true;
            break;
        }
    }

    // the virtual channel are share on all stream type of one context
    vc_reg_addr = VD1943_REG_VIRTUAL_CHANNEL(stream_id.id);
    // the data type is shared between all context for : isl and histo
    switch (stream_id.type) {
    case LL_IMG_SENSOR_STREAM_TYPE_IMG:
        dt_reg_addr = VD1943_REG_ROI_x_DT(stream_id.id);
        break;
    case LL_IMG_SENSOR_STREAM_TYPE_ISL:
        dt_reg_addr = VD1943_REG_OIF_DT_ISL;
        break;
    case LL_IMG_SENSOR_STREAM_TYPE_HISTOGRAM:
        dt_reg_addr = VD1943_REG_OIF_DT_STAT;
        break;
    default:
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }

    // Read the data type
    ret = ctx->io.read(ctx, dt_reg_addr, &dt_reg_val, sizeof(dt_reg_val));
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    config->data_type = dt_reg_val;

    // Read the virtual channel
    ret = ctx->io.read(ctx, vc_reg_addr, &vc_reg_val, sizeof(vc_reg_val));
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    config->virtual_channel = vc_reg_val;

    return IMG_SENSOR_ERROR_NONE;
}

img_sensor_error_t vd1943_get_pixel_pattern(img_sensor_ctx_t *ctx, ll_img_sensor_stream_id_t stream_id,
                                            img_sensor_pixel_pattern_t *pixel_pattern) {
    img_sensor_error_t ret = IMG_SENSOR_ERROR_NONE;
    vd1943_stream_ctx_config_t config;
    ll_img_sensor_flip_mode_t flip_mode;

    if (!ctx || !pixel_pattern) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    if (!(ctx->state & LL_IMG_SENSOR_STATE_READY)) {
        return IMG_SENSOR_ERROR_INVALID_STATE; // Must be in ready state to get pixel pattern
    }
    ret = vd1943_is_valid_stream(ctx, stream_id);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    switch (stream_id.type) {
    case LL_IMG_SENSOR_STREAM_TYPE_ISL:
    case LL_IMG_SENSOR_STREAM_TYPE_HISTOGRAM:
        *pixel_pattern = IMG_SENSOR_PIXEL_PATTERN_MONO; // ISL and OF stream are always mono
        return IMG_SENSOR_ERROR_NONE;
    case LL_IMG_SENSOR_STREAM_TYPE_IMG:
        ret = vd1943_get_stream_config(ctx, stream_id, &config);
        if (ret != IMG_SENSOR_ERROR_NONE) {
            return ret;
        }
        // if pixel pattern is MONO or RGB_NIR (ie not a Bayer pattern), return it directly
        if ((config.pixel_pattern & IMG_SENSOR_PIXEL_PATTERN_22) != IMG_SENSOR_PIXEL_PATTERN_22) {
            *pixel_pattern = config.pixel_pattern;
            return IMG_SENSOR_ERROR_NONE;
        }
        ret = ctx->get_ctrl(ctx, LL_IMG_SENSOR_CTRL_FLIP, &flip_mode);
        if (ret != IMG_SENSOR_ERROR_NONE) {
            return ret;
        }
        // verify default pixel pattern is GBRG, other pattern are not supported
        if (config.pixel_pattern != IMG_SENSOR_PIXEL_PATTERN_GBRG) {
            return IMG_SENSOR_ERROR_UNSUPPORTED_FORMAT;
        }
        // manage pixel pattern in case of flip
        switch (flip_mode) {
        case LL_IMG_SENSOR_FLIP_OFF:
            *pixel_pattern = IMG_SENSOR_PIXEL_PATTERN_GBRG;
            break;
        case LL_IMG_SENSOR_FLIP_X:
            *pixel_pattern = IMG_SENSOR_PIXEL_PATTERN_BGGR;
            break;
        case LL_IMG_SENSOR_FLIP_Y:
            *pixel_pattern = IMG_SENSOR_PIXEL_PATTERN_RGGB;
            break;
        case LL_IMG_SENSOR_FLIP_XY:
            *pixel_pattern = IMG_SENSOR_PIXEL_PATTERN_GBRG;
            break;
        default:
            return IMG_SENSOR_ERROR_INVALID_PARAMETER;
        }
        break;
    default:
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }

    return IMG_SENSOR_ERROR_NONE;
}

img_sensor_error_t vd1943_set_pixel_depth(img_sensor_ctx_t *ctx, ll_img_sensor_stream_id_t stream_id,
                                          img_sensor_pixel_depth_t pixel_depth) {
    img_sensor_error_t ret = IMG_SENSOR_ERROR_NONE;
    vd1943_stream_ctx_config_t config;
    ll_img_sensor_stream_capabilities_t stream_capabilities;

    if (!ctx) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    if (!(ctx->state & LL_IMG_SENSOR_STATE_READY) || (ctx->state & LL_IMG_SENSOR_STATE_STREAM)) {
        return IMG_SENSOR_ERROR_INVALID_STATE;
    }
    ret = vd1943_is_valid_stream(ctx, stream_id);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    if (stream_id.type != LL_IMG_SENSOR_STREAM_TYPE_IMG) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER; // skip pixel depth on other stream type than img
    }
    ret = vd1943_get_stream_capabilities(ctx, stream_id, &stream_capabilities);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    if (!(stream_capabilities.supported_pixel_depth & pixel_depth)) {
        return IMG_SENSOR_ERROR_UNSUPPORTED_FORMAT; // pixel depth not supported by the sensor
    }

    ret = vd1943_get_stream_config(ctx, stream_id, &config);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    config.pixel_depth = pixel_depth;
    ret = vd1943_set_stream_config(ctx, stream_id, config);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }

    return IMG_SENSOR_ERROR_NONE;
}

img_sensor_error_t vd1943_get_pixel_depth(img_sensor_ctx_t *ctx, ll_img_sensor_stream_id_t stream_id,
                                          img_sensor_pixel_depth_t *pixel_depth) {
    img_sensor_error_t ret = IMG_SENSOR_ERROR_NONE;
    vd1943_stream_ctx_config_t config;

    if (!ctx || !pixel_depth) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    if (!(ctx->state & LL_IMG_SENSOR_STATE_READY)) {
        return IMG_SENSOR_ERROR_INVALID_STATE; // Must be in ready state to get pixel depth
    }
    ret = vd1943_is_valid_stream(ctx, stream_id);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    if (stream_id.type != LL_IMG_SENSOR_STREAM_TYPE_IMG) {
        *pixel_depth = IMG_SENSOR_PIXEL_DEPTH_8; // default pixel depth for non-img stream type
        return IMG_SENSOR_ERROR_NONE;
    }

    ret = vd1943_get_stream_config(ctx, stream_id, &config);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }

    *pixel_depth = config.pixel_depth;

    return IMG_SENSOR_ERROR_NONE;
}

img_sensor_error_t vd1943_set_selection(img_sensor_ctx_t *ctx, ll_img_sensor_stream_id_t stream_id,
                                        ll_img_sensor_selection_t selection_config) {
    img_sensor_error_t ret = IMG_SENSOR_ERROR_NONE;

    ll_img_sensor_stream_capabilities_t stream_capabilities;
    vd1943_stream_ctx_config_t current_config;
    uint16_t roi_x_offset_reg = 0;
    uint16_t roi_y_offset_reg = 0;
    uint16_t roi_x_length_reg = 0;
    uint16_t roi_y_length_reg = 0;

    if (!ctx) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    if (!(ctx->state & LL_IMG_SENSOR_STATE_READY) || (ctx->state & LL_IMG_SENSOR_STATE_STREAM)) {
        return IMG_SENSOR_ERROR_INVALID_STATE;
    }
    ret = vd1943_is_valid_stream(ctx, stream_id);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    if (stream_id.type == LL_IMG_SENSOR_STREAM_TYPE_ISL) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }

    ret = vd1943_get_stream_capabilities(ctx, stream_id, &stream_capabilities);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    if (!(stream_capabilities.supported_binning & selection_config.binning)) {
        return IMG_SENSOR_ERROR_UNSUPPORTED_FORMAT; // Binning mode not supported by the sensor
    }
    if (!(stream_capabilities.supported_subsampling & selection_config.subsampling)) {
        return IMG_SENSOR_ERROR_UNSUPPORTED_FORMAT; // Subsampling mode not supported by the sensor
    }
    if (selection_config.x_start >= selection_config.x_end || selection_config.y_start >= selection_config.y_end) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER; // Invalid ROI coordinates
    }
    if (VD1943_IS_OUT_CAPABILITY_RANGE(selection_config.x_end - selection_config.x_start + 1u,
                                       stream_capabilities.frame_width) ||
        VD1943_IS_OUT_CAPABILITY_RANGE(selection_config.y_end - selection_config.y_start + 1u,
                                       stream_capabilities.frame_height)) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER; // ROI coordinates out of sensor capability range
    }
    if (selection_config.x_end >= stream_capabilities.frame_width.max ||
        selection_config.y_end >= stream_capabilities.frame_height.max) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER; // ROI exceeds the pixel array boundaries
    }

    roi_x_offset_reg = (uint16_t)selection_config.x_start;
    roi_y_offset_reg = (uint16_t)selection_config.y_start;
    roi_x_length_reg = (uint16_t)(selection_config.x_end - selection_config.x_start + 1U);
    roi_y_length_reg = (uint16_t)(selection_config.y_end - selection_config.y_start + 1U);
    switch (stream_id.type) {
    case LL_IMG_SENSOR_STREAM_TYPE_IMG:
        // set config for new subsampling
        ret = vd1943_get_stream_config(ctx, stream_id, &current_config);
        if (ret != IMG_SENSOR_ERROR_NONE) {
            return ret;
        }
        if (current_config.pixel_pattern & IMG_SENSOR_PIXEL_PATTERN_22) {
            // for 2x2 pixel pattern, ROI start coordinates must be a multiple of 4 to maintain the correct pattern
            // alignment after subsampling
            if (selection_config.x_start % 4 != 0 || selection_config.y_start % 4 != 0) {
                return IMG_SENSOR_ERROR_INVALID_PARAMETER;
            }
        }

        current_config.subsampling = selection_config.subsampling;
        // no binning
        ret = vd1943_set_stream_config(ctx, stream_id, current_config);
        if (ret != IMG_SENSOR_ERROR_NONE) {
            return ret;
        }

        ret = ctx->io.write(ctx, VD1943_REG_ROI_x_WIDTH_OFFSET(stream_id.id), (uint8_t *)&roi_x_offset_reg,
                            sizeof(roi_x_offset_reg));
        if (ret != IMG_SENSOR_ERROR_NONE) {
            return ret;
        }
        ret = ctx->io.write(ctx, VD1943_REG_ROI_x_HEIGHT_OFFSET(stream_id.id), (uint8_t *)&roi_y_offset_reg,
                            sizeof(roi_y_offset_reg));
        if (ret != IMG_SENSOR_ERROR_NONE) {
            return ret;
        }
        ret = ctx->io.write(ctx, VD1943_REG_ROI_x_WIDTH(stream_id.id), (uint8_t *)&roi_x_length_reg,
                            sizeof(roi_x_length_reg));
        if (ret != IMG_SENSOR_ERROR_NONE) {
            return ret;
        }
        ret = ctx->io.write(ctx, VD1943_REG_ROI_x_HEIGHT(stream_id.id), (uint8_t *)&roi_y_length_reg,
                            sizeof(roi_y_length_reg));
        if (ret != IMG_SENSOR_ERROR_NONE) {
            return ret;
        }
        break;
    case LL_IMG_SENSOR_STREAM_TYPE_HISTOGRAM:
        ret = ctx->io.write(ctx, VD1943_REG_STAT_ROI_WIDTH_OFFSET(stream_id.id), (uint8_t *)&roi_x_offset_reg,
                            sizeof(roi_x_offset_reg));
        if (ret != IMG_SENSOR_ERROR_NONE) {
            return ret;
        }
        ret = ctx->io.write(ctx, VD1943_REG_STAT_ROI_HEIGHT_OFFSET(stream_id.id), (uint8_t *)&roi_y_offset_reg,
                            sizeof(roi_y_offset_reg));
        if (ret != IMG_SENSOR_ERROR_NONE) {
            return ret;
        }
        ret = ctx->io.write(ctx, VD1943_REG_STAT_ROI_WIDTH(stream_id.id), (uint8_t *)&roi_x_length_reg,
                            sizeof(roi_x_length_reg));
        if (ret != IMG_SENSOR_ERROR_NONE) {
            return ret;
        }
        ret = ctx->io.write(ctx, VD1943_REG_STAT_ROI_HEIGHT(stream_id.id), (uint8_t *)&roi_y_length_reg,
                            sizeof(roi_y_length_reg));
        if (ret != IMG_SENSOR_ERROR_NONE) {
            return ret;
        }
        break;
    case LL_IMG_SENSOR_STREAM_TYPE_ISL:
        return IMG_SENSOR_ERROR_INVALID_PARAMETER; // ISL stream does not support selection configuration
    default:
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }

    return IMG_SENSOR_ERROR_NONE;
}

img_sensor_error_t vd1943_get_selection(img_sensor_ctx_t *ctx, ll_img_sensor_stream_id_t stream_id,
                                        ll_img_sensor_selection_t *selection_config) {
    img_sensor_error_t ret = IMG_SENSOR_ERROR_NONE;
    uint16_t roi_x_offset_reg = 0;
    uint16_t roi_y_offset_reg = 0;
    uint16_t roi_width_reg = 0;
    uint16_t roi_height_reg = 0;
    vd1943_stream_ctx_config_t current_config;

    if (!ctx || !selection_config) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    if (!(ctx->state & LL_IMG_SENSOR_STATE_READY)) {
        return IMG_SENSOR_ERROR_INVALID_STATE; // Must be in ready state to get selection
    }
    ret = vd1943_is_valid_stream(ctx, stream_id);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    if (stream_id.type == LL_IMG_SENSOR_STREAM_TYPE_ISL) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }

    switch (stream_id.type) {
    case LL_IMG_SENSOR_STREAM_TYPE_IMG: {
        ret = ctx->io.read(ctx, VD1943_REG_ROI_x_WIDTH_OFFSET(stream_id.id), (uint8_t *)&roi_x_offset_reg,
                           sizeof(roi_x_offset_reg));
        if (ret != IMG_SENSOR_ERROR_NONE) {
            return ret;
        }
        ret = ctx->io.read(ctx, VD1943_REG_ROI_x_HEIGHT_OFFSET(stream_id.id), (uint8_t *)&roi_y_offset_reg,
                           sizeof(roi_y_offset_reg));
        if (ret != IMG_SENSOR_ERROR_NONE) {
            return ret;
        }
        ret = ctx->io.read(ctx, VD1943_REG_ROI_x_WIDTH(stream_id.id), (uint8_t *)&roi_width_reg, sizeof(roi_width_reg));
        if (ret != IMG_SENSOR_ERROR_NONE) {
            return ret;
        }
        ret = ctx->io.read(ctx, VD1943_REG_ROI_x_HEIGHT(stream_id.id), (uint8_t *)&roi_height_reg,
                           sizeof(roi_height_reg));
        if (ret != IMG_SENSOR_ERROR_NONE) {
            return ret;
        }

        // read subsampling from stream config
        ret = vd1943_get_stream_config(ctx, stream_id, &current_config);
        if (ret != IMG_SENSOR_ERROR_NONE) {
            return ret;
        }
        selection_config->subsampling = current_config.subsampling;
        selection_config->binning = IMG_SENSOR_BINNING_OFF;
        break;
    }
    case LL_IMG_SENSOR_STREAM_TYPE_HISTOGRAM:
        ret = ctx->io.read(ctx, VD1943_REG_STAT_ROI_WIDTH_OFFSET(stream_id.id), (uint8_t *)&roi_x_offset_reg,
                           sizeof(roi_x_offset_reg));
        if (ret != IMG_SENSOR_ERROR_NONE) {
            return ret;
        }
        ret = ctx->io.read(ctx, VD1943_REG_STAT_ROI_HEIGHT_OFFSET(stream_id.id), (uint8_t *)&roi_y_offset_reg,
                           sizeof(roi_y_offset_reg));
        if (ret != IMG_SENSOR_ERROR_NONE) {
            return ret;
        }
        ret = ctx->io.read(ctx, VD1943_REG_STAT_ROI_WIDTH(stream_id.id), (uint8_t *)&roi_width_reg,
                           sizeof(roi_width_reg));
        if (ret != IMG_SENSOR_ERROR_NONE) {
            return ret;
        }
        ret = ctx->io.read(ctx, VD1943_REG_STAT_ROI_HEIGHT(stream_id.id), (uint8_t *)&roi_height_reg,
                           sizeof(roi_height_reg));
        if (ret != IMG_SENSOR_ERROR_NONE) {
            return ret;
        }
        selection_config->subsampling = IMG_SENSOR_SUBSAMPLING_OFF;
        selection_config->binning = IMG_SENSOR_BINNING_OFF;
        break;
    default:
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }

    selection_config->x_start = roi_x_offset_reg;
    selection_config->y_start = roi_y_offset_reg;

    selection_config->x_end = roi_x_offset_reg + roi_width_reg - 1u;
    selection_config->y_end = roi_y_offset_reg + roi_height_reg - 1u;

    return IMG_SENSOR_ERROR_NONE;
}

img_sensor_error_t vd1943_set_line_length(img_sensor_ctx_t *ctx, ll_img_sensor_stream_id_t stream_id,
                                          uint32_t line_length) {
    img_sensor_error_t ret = IMG_SENSOR_ERROR_NONE;
    ll_img_sensor_stream_capabilities_t stream_capabilities;
    uint32_t line_length_rounded;
    uint16_t line_length_reg = 0;

    if (!ctx) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    if (!(ctx->state & LL_IMG_SENSOR_STATE_READY) || (ctx->state & LL_IMG_SENSOR_STATE_STREAM)) {
        return IMG_SENSOR_ERROR_INVALID_STATE;
    }
    ret = vd1943_is_valid_stream(ctx, stream_id);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    if (stream_id.type != LL_IMG_SENSOR_STREAM_TYPE_IMG) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER; // skip line length on other stream type than img
    }
    ret = vd1943_get_stream_capabilities(ctx, stream_id, &stream_capabilities);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    if (VD1943_IS_OUT_CAPABILITY_RANGE(line_length, stream_capabilities.line_length)) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER; // Line length out of supported range
    }

    line_length_rounded =
        ((line_length + (VD1943_LINE_LENGTH_STEP - 1U)) / VD1943_LINE_LENGTH_STEP) * VD1943_LINE_LENGTH_STEP;
    if (line_length_rounded > stream_capabilities.line_length.max) {
        line_length_rounded = stream_capabilities.line_length.max;
    }

    line_length_reg = (uint16_t)line_length_rounded;
    ret = ctx->io.write(ctx, VD1943_REG_LINE_LENGTH, (uint8_t *)&line_length_reg, sizeof(line_length_reg));
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }

    return IMG_SENSOR_ERROR_NONE;
}

img_sensor_error_t vd1943_get_line_length(img_sensor_ctx_t *ctx, ll_img_sensor_stream_id_t stream_id,
                                          uint32_t *line_length) {
    img_sensor_error_t ret = IMG_SENSOR_ERROR_NONE;
    uint16_t line_length_reg = 0;

    if (!ctx || !line_length) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    if (!(ctx->state & LL_IMG_SENSOR_STATE_READY)) {
        return IMG_SENSOR_ERROR_INVALID_STATE; // Must be in ready state to get line length
    }
    ret = vd1943_is_valid_stream(ctx, stream_id);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    if (stream_id.type != LL_IMG_SENSOR_STREAM_TYPE_IMG) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }

    ret = ctx->io.read(ctx, VD1943_REG_LINE_LENGTH, (uint8_t *)&line_length_reg, sizeof(line_length_reg));
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    *line_length = (uint32_t)line_length_reg;
    return IMG_SENSOR_ERROR_NONE;
}

img_sensor_error_t vd1943_set_frame_length(img_sensor_ctx_t *ctx, ll_img_sensor_stream_id_t stream_id,
                                           uint32_t frame_length) {
    img_sensor_error_t ret = IMG_SENSOR_ERROR_NONE;
    ll_img_sensor_stream_capabilities_t stream_capabilities;
    uint16_t frame_length_reg = 0;

    if (!ctx) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    if (!(ctx->state & LL_IMG_SENSOR_STATE_READY) || (ctx->state & LL_IMG_SENSOR_STATE_STREAM)) {
        return IMG_SENSOR_ERROR_INVALID_STATE;
    }
    ret = vd1943_is_valid_stream(ctx, stream_id);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }

    if (stream_id.type != LL_IMG_SENSOR_STREAM_TYPE_IMG) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER; // skip frame length on other stream type than img
    }
    ret = vd1943_get_stream_capabilities(ctx, stream_id, &stream_capabilities);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    if (VD1943_IS_OUT_CAPABILITY_RANGE(frame_length, stream_capabilities.frame_length)) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER; // Frame length out of supported range
    }
    frame_length_reg = (uint16_t)frame_length;
    ret = ctx->io.write(ctx, VD1943_REG_FRAME_LENGTH(stream_id.id), (uint8_t *)&frame_length_reg,
                        sizeof(frame_length_reg));
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    return IMG_SENSOR_ERROR_NONE;
}

img_sensor_error_t vd1943_get_frame_length(img_sensor_ctx_t *ctx, ll_img_sensor_stream_id_t stream_id,
                                           uint32_t *frame_length) {
    img_sensor_error_t ret = IMG_SENSOR_ERROR_NONE;
    uint16_t frame_length_reg = 0;
    if (!ctx || !frame_length) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    if (!(ctx->state & LL_IMG_SENSOR_STATE_READY)) {
        return IMG_SENSOR_ERROR_INVALID_STATE; // Must be in ready state to get frame length
    }
    ret = vd1943_is_valid_stream(ctx, stream_id);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }

    switch (stream_id.type) {
    case LL_IMG_SENSOR_STREAM_TYPE_ISL:
    case LL_IMG_SENSOR_STREAM_TYPE_HISTOGRAM:
        return IMG_SENSOR_ERROR_NOT_IMPLEMENTED;
        break;
    case LL_IMG_SENSOR_STREAM_TYPE_IMG:
        ret = ctx->io.read(ctx, VD1943_REG_FRAME_LENGTH(stream_id.id), (uint8_t *)&frame_length_reg,
                           sizeof(frame_length_reg));
        if (ret != IMG_SENSOR_ERROR_NONE) {
            return ret;
        }
        *frame_length = frame_length_reg;
        break;
    default:
        return IMG_SENSOR_ERROR_INVALID_PARAMETER; // Unsupported stream type
    }
    return IMG_SENSOR_ERROR_NONE;
}

img_sensor_error_t vd1943_set_exposure(img_sensor_ctx_t *ctx, ll_img_sensor_stream_id_t stream_id,
                                       ll_img_sensor_expo_gain_t expo_config) {
    img_sensor_error_t ret = IMG_SENSOR_ERROR_NONE;
    ll_img_sensor_stream_capabilities_t stream_capabilities;
    uint8_t analog_gain_reg = 0;
    uint16_t digital_gain_reg = 0;
    uint16_t integration_time_reg = 0;
    uint8_t group_hold = VD1943_GROUP_PARAMETER_HOLD_ENABLE;
    img_sensor_error_t release_ret = IMG_SENSOR_ERROR_NONE;

    if (!ctx) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    if (!(ctx->state & LL_IMG_SENSOR_STATE_READY)) {
        return IMG_SENSOR_ERROR_INVALID_STATE;
    }
    ret = vd1943_is_valid_stream(ctx, stream_id);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    if (stream_id.type != LL_IMG_SENSOR_STREAM_TYPE_IMG) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }

    ret = vd1943_get_stream_capabilities(ctx, stream_id, &stream_capabilities);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }

    switch (expo_config.mode) {
    case IMG_SENSOR_EXPOSURE_MODE_MANUAL:
        if (VD1943_IS_OUT_CAPABILITY_RANGE(expo_config.config.manual.exposure_time,
                                           stream_capabilities.exposure_time) ||
            VD1943_IS_OUT_CAPABILITY_RANGE(expo_config.config.manual.gain_analog, stream_capabilities.gain_analog) ||
            VD1943_IS_OUT_CAPABILITY_RANGE(expo_config.config.manual.gain_digital, stream_capabilities.gain_digital)) {
            return IMG_SENSOR_ERROR_INVALID_PARAMETER;
        }

        analog_gain_reg = (uint8_t)expo_config.config.manual.gain_analog;
        digital_gain_reg = (uint16_t)expo_config.config.manual.gain_digital;
        integration_time_reg = (uint16_t)expo_config.config.manual.exposure_time;

        ret = ctx->io.write(ctx, VD1943_REG_GROUP_PARAMETER_HOLD(stream_id.id), &group_hold, sizeof(group_hold));
        if (ret != IMG_SENSOR_ERROR_NONE) {
            return ret;
        }

        ret = ctx->io.write(ctx, VD1943_REG_ANALOG_GAIN(stream_id.id), &analog_gain_reg, sizeof(analog_gain_reg));
        if (ret == IMG_SENSOR_ERROR_NONE) {
            ret = ctx->io.write(ctx, VD1943_REG_DIGITAL_GAIN_P1(stream_id.id), (uint8_t *)&digital_gain_reg,
                                sizeof(digital_gain_reg));
        }
        if (ret == IMG_SENSOR_ERROR_NONE) {
            ret = ctx->io.write(ctx, VD1943_REG_DIGITAL_GAIN_P2(stream_id.id), (uint8_t *)&digital_gain_reg,
                                sizeof(digital_gain_reg));
        }
        if (ret == IMG_SENSOR_ERROR_NONE) {
            ret = ctx->io.write(ctx, VD1943_REG_DIGITAL_GAIN_P3(stream_id.id), (uint8_t *)&digital_gain_reg,
                                sizeof(digital_gain_reg));
        }
        if (ret == IMG_SENSOR_ERROR_NONE) {
            ret = ctx->io.write(ctx, VD1943_REG_DIGITAL_GAIN_P4(stream_id.id), (uint8_t *)&digital_gain_reg,
                                sizeof(digital_gain_reg));
        }
        if (ret == IMG_SENSOR_ERROR_NONE) {
            ret = ctx->io.write(ctx, VD1943_REG_INTEGRATION_TIME_PRIMARY(stream_id.id),
                                (uint8_t *)&integration_time_reg, sizeof(integration_time_reg));
        }

        // Always release the hold, even on a write error, so the sensor does not stay frozen.
        group_hold = VD1943_GROUP_PARAMETER_HOLD_DISABLE;
        release_ret =
            ctx->io.write(ctx, VD1943_REG_GROUP_PARAMETER_HOLD(stream_id.id), &group_hold, sizeof(group_hold));
        if (ret == IMG_SENSOR_ERROR_NONE) {
            ret = release_ret;
        }
        if (ret != IMG_SENSOR_ERROR_NONE) {
            return ret;
        }

        break;
    case IMG_SENSOR_EXPOSURE_MODE_AUTO:
        return IMG_SENSOR_ERROR_UNSUPPORTED_MODE; // Auto exposure mode is not supported by the sensor
    default:
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }

    return IMG_SENSOR_ERROR_NONE;
}

img_sensor_error_t vd1943_get_exposure(img_sensor_ctx_t *ctx, ll_img_sensor_stream_id_t stream_id,
                                       ll_img_sensor_expo_gain_t *expo_config) {
    img_sensor_error_t ret = IMG_SENSOR_ERROR_NONE;
    uint8_t analog_gain_reg = 0;
    uint16_t digital_gain_reg = 0;
    uint16_t integration_time_reg = 0;

    if (!ctx || !expo_config) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    if (!(ctx->state & LL_IMG_SENSOR_STATE_READY)) {
        return IMG_SENSOR_ERROR_INVALID_STATE; // Must be in ready state to get exposure
    }
    ret = vd1943_is_valid_stream(ctx, stream_id);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    if (stream_id.type != LL_IMG_SENSOR_STREAM_TYPE_IMG) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }

    expo_config->mode = IMG_SENSOR_EXPOSURE_MODE_MANUAL;

    ret = ctx->io.read(ctx, VD1943_REG_ANALOG_GAIN(stream_id.id), &analog_gain_reg, sizeof(analog_gain_reg));
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    expo_config->config.manual.gain_analog = analog_gain_reg;

    ret = ctx->io.read(ctx, VD1943_REG_DIGITAL_GAIN_P1(stream_id.id), (uint8_t *)&digital_gain_reg,
                       sizeof(digital_gain_reg));
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    expo_config->config.manual.gain_digital = digital_gain_reg;

    ret = ctx->io.read(ctx, VD1943_REG_INTEGRATION_TIME_PRIMARY(stream_id.id), (uint8_t *)&integration_time_reg,
                       sizeof(integration_time_reg));
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    expo_config->config.manual.exposure_time = integration_time_reg;

    return IMG_SENSOR_ERROR_NONE;
}

img_sensor_error_t vd1943_analog_gain_to_reg(img_sensor_ctx_t *ctx, float gain, uint32_t *reg_val, bool *rounded) {
    const float gain_min = 16.0f / (16.0f - (float)VD1943_ANALOG_GAIN_MIN);
    const float gain_max = 16.0f / (16.0f - (float)VD1943_ANALOG_GAIN_MAX);
    float real_gain = 0.0f;

    if (!ctx || !reg_val || !rounded) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    *rounded = false;

    if (gain < gain_min) {
        gain = gain_min;
        *rounded = true;
    } else if (gain > gain_max) {
        gain = gain_max;
        *rounded = true;
    }

    // Analog gain = 16 / (16 - reg), reg in [MIN, MAX]
    *reg_val = (uint32_t)(16.0f - (16.0f / gain));
    if (*reg_val > VD1943_ANALOG_GAIN_MAX) {
        *reg_val = VD1943_ANALOG_GAIN_MAX;
        *rounded = true;
    }
    real_gain = 16.0f / (16.0f - (float)(*reg_val));
    if (real_gain != gain) {
        *rounded = true;
    }
    return IMG_SENSOR_ERROR_NONE;
}

img_sensor_error_t vd1943_analog_gain_from_reg(img_sensor_ctx_t *ctx, uint32_t reg_val, float *gain) {
    if (!ctx || !gain) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    if (reg_val > VD1943_ANALOG_GAIN_MAX) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    // Analog gain = 16 / (16 - reg)
    *gain = 16.0f / (16.0f - (float)reg_val);
    return IMG_SENSOR_ERROR_NONE;
}

img_sensor_error_t vd1943_digital_gain_to_reg(img_sensor_ctx_t *ctx, float gain, uint32_t *reg_val, bool *rounded) {
    //  gain = 0 is valid and corresponds to reg = 0, even if it does not make sense in a real use case
    const float gain_min = 0.0f;
    const float gain_max = (float)VD1943_DIGITAL_GAIN_MAX / 256.0f;
    float real_gain = 0.0f;

    if (!ctx || !reg_val || !rounded) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    *rounded = false;

    if (gain < gain_min) {
        gain = gain_min;
        *rounded = true;
    } else if (gain > gain_max) {
        gain = gain_max;
        *rounded = true;
    }

    // Digital gain is Fixed Point 5.8: reg = gain * 256
    *reg_val = (uint32_t)(gain * 256.0f);
    if (*reg_val > VD1943_DIGITAL_GAIN_MAX) {
        *reg_val = VD1943_DIGITAL_GAIN_MAX;
        *rounded = true;
    }
    real_gain = (float)(*reg_val) / 256.0f;
    if (real_gain != gain) {
        *rounded = true;
    }
    return IMG_SENSOR_ERROR_NONE;
}

img_sensor_error_t vd1943_digital_gain_from_reg(img_sensor_ctx_t *ctx, uint32_t reg_val, float *gain) {
    if (!ctx || !gain) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    if (reg_val > VD1943_DIGITAL_GAIN_MAX) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    // Digital gain is Fixed Point 5.8: gain = reg / 256
    *gain = (float)reg_val / 256.0f;
    return IMG_SENSOR_ERROR_NONE;
}

img_sensor_error_t vd1943_us_to_lines(img_sensor_ctx_t *ctx, ll_img_sensor_stream_id_t stream_id, uint32_t time_us,
                                      uint32_t *lines, bool *rounded) {
    img_sensor_error_t ret = IMG_SENSOR_ERROR_NONE;
    ll_img_sensor_vd1943_ctx_t *vd1943_ctx;
    uint32_t line_length;
    uint64_t tmp_lines;
    uint64_t real_time_us;
    vd1943_stream_ctx_config_t current_config;
    uint64_t pixel_rate = 0;

    if (!ctx || !lines || !rounded) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    *rounded = false;
    vd1943_ctx = (ll_img_sensor_vd1943_ctx_t *)ctx->private_data;
    if (!ctx->get_line_length) {
        return IMG_SENSOR_ERROR_NOT_IMPLEMENTED;
    }
    if (vd1943_ctx->pixel_clock_hz == 0) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }

    ret = ctx->get_line_length(ctx, stream_id, &line_length);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }

    ret = vd1943_get_stream_config(ctx, stream_id, &current_config);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }

    // VT pixel rate (ticks per second consumed by LINE_LENGTH):
    //   RS: vt_pixel_clock = pixel_clock_hz * 4
    //   GS: vt_pixel_clock = pixel_clock_hz * 8  (2 ADC rows read in parallel)
    pixel_rate = (uint64_t)vd1943_ctx->pixel_clock_hz * 4ULL;
    if (current_config.shutter_type == VD1943_GLOBAL_SHUTTER) {
        pixel_rate *= 2ULL;
    }

    // lines = time_us * vt_pixel_clock / (line_length * 1_000_000)
    tmp_lines = ((uint64_t)time_us * pixel_rate) / ((uint64_t)line_length * 1000000ULL);
    if (tmp_lines > (uint64_t)UINT32_MAX) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    *lines = (uint32_t)tmp_lines;

    real_time_us = ((uint64_t)(*lines) * (uint64_t)line_length * 1000000ULL) / (pixel_rate);
    if (real_time_us != (uint64_t)time_us) {
        *rounded = true;
    }
    return IMG_SENSOR_ERROR_NONE;
}

img_sensor_error_t vd1943_lines_to_us(img_sensor_ctx_t *ctx, ll_img_sensor_stream_id_t stream_id, uint32_t lines,
                                      uint32_t *time_us, bool *rounded) {
    img_sensor_error_t ret = IMG_SENSOR_ERROR_NONE;
    ll_img_sensor_vd1943_ctx_t *vd1943_ctx;
    uint32_t line_length;
    uint64_t tmp_time_us;
    uint64_t real_lines;
    vd1943_stream_ctx_config_t current_config;
    uint64_t pixel_rate = 0;

    if (!ctx || !time_us || !rounded) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    *rounded = false;
    vd1943_ctx = (ll_img_sensor_vd1943_ctx_t *)ctx->private_data;
    if (!ctx->get_line_length) {
        return IMG_SENSOR_ERROR_NOT_IMPLEMENTED;
    }
    if (vd1943_ctx->pixel_clock_hz == 0) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }

    ret = ctx->get_line_length(ctx, stream_id, &line_length);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }

    // VT pixel rate (ticks per second consumed by LINE_LENGTH):
    //   RS: vt_pixel_clock = pixel_clock_hz * 4
    //   GS: vt_pixel_clock = pixel_clock_hz * 8  (2 ADC rows read in parallel)
    ret = vd1943_get_stream_config(ctx, stream_id, &current_config);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }

    pixel_rate = (uint64_t)vd1943_ctx->pixel_clock_hz * 4ULL;
    if (current_config.shutter_type == VD1943_GLOBAL_SHUTTER) {
        pixel_rate *= 2ULL;
    }

    // time_us = lines * line_length * 1_000_000 / vt_pixel_clock
    tmp_time_us = ((uint64_t)lines * (uint64_t)line_length * 1000000ULL) / (pixel_rate);
    if (tmp_time_us > (uint64_t)UINT32_MAX) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    *time_us = (uint32_t)tmp_time_us;

    real_lines = ((uint64_t)(*time_us) * pixel_rate) / ((uint64_t)line_length * 1000000ULL);
    if (real_lines != (uint64_t)lines) {
        *rounded = true;
    }
    return IMG_SENSOR_ERROR_NONE;
}

img_sensor_error_t vd1943_get_ctrl(img_sensor_ctx_t *ctx, ll_img_sensor_ctrl_t ctrl, void *ctrl_data) {
    if (!ctx || !ctrl_data) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }

    switch (ctrl) {
    case LL_IMG_SENSOR_CTRL_FW_ERROR:
        return vd1943_ctrl_get_fw_error(ctx, (ll_img_sensor_vd1943_ctrl_fw_error_t *)ctrl_data);

    case LL_IMG_SENSOR_CTRL_FLIP:
        return vd1943_ctrl_get_flip(ctx, (ll_img_sensor_flip_mode_t *)ctrl_data);

    case LL_IMG_SENSOR_CTRL_SHUTTER_MODE:
        return vd1943_ctrl_get_shutter_mode(ctx, (ll_img_sensor_vd1943_ctrl_shutter_mode_t *)ctrl_data);

    case LL_IMG_SENSOR_CTRL_INTERPACKET_DELAY:
        return vd1943_ctrl_get_interpacket_delay(ctx, (ll_img_sensor_vd1943_ctrl_interpacket_delay_t *)ctrl_data);

    case LL_IMG_SENSOR_CTRL_CFA_BLENDER:
        return vd1943_ctrl_get_cfa_blender(ctx, (ll_img_sensor_vd1943_ctrl_cfa_blender_t *)ctrl_data);

    case LL_IMG_SENSOR_CTRL_GPIO:
        return vd1943_ctrl_get_gpio(ctx, (ll_img_sensor_ctrl_gpio_t *)ctrl_data);

    case LL_IMG_SENSOR_CTRL_GPIO_READ:
        return vd1943_ctrl_get_gpio_read(ctx, (ll_img_sensor_vd1943_ctrl_gpio_read_t *)ctrl_data);

    case LL_IMG_SENSOR_CTRL_GPIO_VSYNC:
        return vd1943_ctrl_get_gpio_vsync(ctx, (ll_img_sensor_vd1943_ctrl_gpio_vsync_t *)ctrl_data);

    case LL_IMG_SENSOR_CTRL_GPIO_PWM:
        return vd1943_ctrl_get_gpio_pwm(ctx, (ll_img_sensor_vd1943_ctrl_gpio_pwm_t *)ctrl_data);

    case LL_IMG_SENSOR_CTRL_GPIO_STROBE:
        return vd1943_ctrl_get_gpio_strobe(ctx, (ll_img_sensor_vd1943_ctrl_gpio_strobe_t *)ctrl_data);

    case LL_IMG_SENSOR_CTRL_SYNC_MODE:
        return vd1943_ctrl_get_sync_mode(ctx, (ll_img_sensor_sync_mode_t *)ctrl_data);

    default:
        return IMG_SENSOR_ERROR_UNSUPPORTED_CTRL;
    }
}

img_sensor_error_t vd1943_set_ctrl(img_sensor_ctx_t *ctx, ll_img_sensor_ctrl_t ctrl, void *ctrl_data) {
    if (!ctx || !ctrl_data) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }

    switch (ctrl) {
    case LL_IMG_SENSOR_CTRL_FLIP:
        return vd1943_ctrl_set_flip(ctx, (ll_img_sensor_flip_mode_t *)ctrl_data);

    case LL_IMG_SENSOR_CTRL_SHUTTER_MODE:
        return vd1943_ctrl_set_shutter_mode(ctx, (ll_img_sensor_vd1943_ctrl_shutter_mode_t *)ctrl_data);

    case LL_IMG_SENSOR_CTRL_INTERPACKET_DELAY:
        return vd1943_ctrl_set_interpacket_delay(ctx, (ll_img_sensor_vd1943_ctrl_interpacket_delay_t *)ctrl_data);

    case LL_IMG_SENSOR_CTRL_PIXEL_PATTERN:
        return vd1943_ctrl_set_pixel_pattern(ctx, (ll_img_sensor_vd1943_ctrl_pixel_pattern_t *)ctrl_data);

    case LL_IMG_SENSOR_CTRL_CFA_BLENDER:
        return vd1943_ctrl_set_cfa_blender(ctx, (ll_img_sensor_vd1943_ctrl_cfa_blender_t *)ctrl_data);

    case LL_IMG_SENSOR_CTRL_GPIO:
        return vd1943_ctrl_set_gpio(ctx, (ll_img_sensor_ctrl_gpio_t *)ctrl_data);

    case LL_IMG_SENSOR_CTRL_GPIO_VSYNC:
        return vd1943_ctrl_set_gpio_vsync(ctx, (ll_img_sensor_vd1943_ctrl_gpio_vsync_t *)ctrl_data);

    case LL_IMG_SENSOR_CTRL_GPIO_PWM:
        return vd1943_ctrl_set_gpio_pwm(ctx, (ll_img_sensor_vd1943_ctrl_gpio_pwm_t *)ctrl_data);

    case LL_IMG_SENSOR_CTRL_GPIO_STROBE:
        return vd1943_ctrl_set_gpio_strobe(ctx, (ll_img_sensor_vd1943_ctrl_gpio_strobe_t *)ctrl_data);

    case LL_IMG_SENSOR_CTRL_SYNC_MODE:
        return vd1943_ctrl_set_sync_mode(ctx, *(ll_img_sensor_sync_mode_t *)ctrl_data);

    default:
        return IMG_SENSOR_ERROR_UNSUPPORTED_CTRL;
    }
}

// Internal helper functions for FSM state management
static img_sensor_error_t vd1943_system_fsm_ctrl(img_sensor_ctx_t *ctx, uint16_t reg, uint8_t cmd, bool wait_ack,
                                                 uint8_t expected_state, uint32_t timeout_ms) {
    img_sensor_error_t ret = IMG_SENSOR_ERROR_NONE;
    uint8_t current_state;
    uint32_t elapsed_time = 0;
    uint32_t remaining_ms = 0;
    const uint32_t poll_interval_ms = 10; // Poll every 10 ms
    bool ack_recv = false;

    ret = ctx->io.write(ctx, reg, &cmd, sizeof(cmd));
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret; // write error
    }
    // poll for ack if needed
    if (wait_ack) {
        while (elapsed_time < timeout_ms) {
            ret = ctx->io.read(ctx, reg, &current_state, sizeof(current_state));
            if (ret != IMG_SENSOR_ERROR_NONE) {
                return ret; // read error
            }
            if (current_state == VD1943_CMD_ACK) {
                ack_recv = true;
                break; // Desired state reached
            }
            ret = ctx->io.delay(ctx, poll_interval_ms);
            if (ret != IMG_SENSOR_ERROR_NONE) {
                return ret; // Delay error
            }
            elapsed_time += poll_interval_ms;
        }
        if (!ack_recv) {
            return IMG_SENSOR_ERROR_TIMEOUT; // Timeout occurred
        }
    }

    // Compute the budget left for the FSM to reach the expected state. Guard
    // against unsigned underflow, and always grant at least one poll interval
    // so the FSM still gets time to settle even if the ack consumed the budget.
    remaining_ms = (elapsed_time < timeout_ms) ? (timeout_ms - elapsed_time) : 0u;
    if (remaining_ms < poll_interval_ms) {
        remaining_ms = poll_interval_ms;
    }

    // After receiving ack, wait for the FSM to reach the expected state
    ret = vd1943_system_fsm_wait_state(ctx, expected_state, remaining_ms);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret; // FSM did not reach expected state in time
    }
    return IMG_SENSOR_ERROR_NONE;
}

static img_sensor_error_t vd1943_system_fsm_wait_state(img_sensor_ctx_t *ctx, uint8_t state, uint32_t timeout_ms) {
    img_sensor_error_t ret = IMG_SENSOR_ERROR_NONE;
    uint8_t fsm_state = 0;

    for (uint32_t elapsed = 0; elapsed < timeout_ms; elapsed++) {
        ret = ctx->io.read(ctx, VD1943_REG_SYSTEM_FSM, &fsm_state, sizeof(fsm_state));
        if (ret != IMG_SENSOR_ERROR_NONE) {
            return ret;
        }
        if (fsm_state == state) {
            return IMG_SENSOR_ERROR_NONE;
        }
        ret = ctx->io.delay(ctx, 1);
        if (ret != IMG_SENSOR_ERROR_NONE) {
            return ret;
        }
    }

    return IMG_SENSOR_ERROR_TIMEOUT;
}

static img_sensor_error_t vd1943_is_valid_stream(img_sensor_ctx_t *ctx, ll_img_sensor_stream_id_t stream_id) {
    (void)ctx;

    if (stream_id.id >= VD1943_CTX_ACTIVE) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }

    switch (stream_id.type) {
    case LL_IMG_SENSOR_STREAM_TYPE_IMG:
    case LL_IMG_SENSOR_STREAM_TYPE_ISL:
        return IMG_SENSOR_ERROR_NONE;
    default:
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
}

static img_sensor_error_t vd1943_identify(img_sensor_ctx_t *ctx) {
    img_sensor_error_t ret = IMG_SENSOR_ERROR_NONE;
    uint32_t model_id = 0;
    uint16_t rom_revision = 0;
    uint16_t optical_version = 0;
    ll_img_sensor_vd1943_ctx_t *vd1943_ctx = (ll_img_sensor_vd1943_ctx_t *)ctx->private_data;

    ret = ctx->io.read(ctx, VD1943_REG_MODEL_ID, (uint8_t *)&model_id, sizeof(model_id));
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    if (model_id != VD1943_MODEL_ID_1_4) {
        return IMG_SENSOR_ERROR_INVALID_DEVICE;
    }
    ret = ctx->io.read(ctx, VD1943_REG_ROM_REVISION, (uint8_t *)&rom_revision, sizeof(rom_revision));
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    //  check rom id
    if (rom_revision != VD1943_ROM_REVISION_14) {
        return IMG_SENSOR_ERROR_INVALID_DEVICE;
    }

    ret = ctx->io.read(ctx, VD1943_REG_CFA_SELECTION, (uint8_t *)&optical_version, sizeof(optical_version));
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    switch (optical_version) {
    case VD1943_CFA_MONO:
        vd1943_ctx->optical_rev = VD1943_OPTICAL_REV_MONO;
        break;
    case VD1943_CFA_RGBNIR:
        vd1943_ctx->optical_rev = VD1943_OPTICAL_REV_RGBNIR;
        break;
    default:
        return IMG_SENSOR_ERROR_INVALID_DEVICE;
    }

    return IMG_SENSOR_ERROR_NONE;
}

static img_sensor_error_t vd1943_setup_mipi(img_sensor_ctx_t *ctx) {
    img_sensor_error_t ret = IMG_SENSOR_ERROR_NONE;
    uint8_t lane_nb_reg = 0;
    uint8_t phys_to_log[4] = { 0, 1, 2, 3 };
    bool phys_used[4] = { false, false, false, false };
    uint8_t next_log = 0;
    uint8_t lane_map_reg = 0;
    uint8_t lane_swap_reg = 0;
    uint32_t data_rate_per_lane = 0;

    if (!ctx) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }

    // lane count
    switch (ctx->hw_config.mipi.lane_count) {
    case 1:
        lane_nb_reg = VD1943_LANE_NB_SEL_1;
        break;
    case 2:
        lane_nb_reg = VD1943_LANE_NB_SEL_2;
        break;
    case 4:
        lane_nb_reg = VD1943_LANE_NB_SEL_4;
        break;
    default:
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }

    ret = ctx->io.write(ctx, VD1943_REG_LANE_NB_SEL, &lane_nb_reg, sizeof(lane_nb_reg));
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }

    // logical / physical mapping
    for (uint8_t log = 0; log < ctx->hw_config.mipi.lane_count; log++) {
        uint8_t phys = ctx->hw_config.mipi.data_lanes[log].phys_id - 1;
        if (phys >= 4) {
            return IMG_SENSOR_ERROR_INVALID_PARAMETER;
        }
        phys_to_log[phys] = log;
        phys_used[phys] = true;
    }

    // Fill unused physical lanes with remaining logical lanes
    next_log = ctx->hw_config.mipi.lane_count;
    for (uint8_t phys = 0; phys < 4 && next_log < 4; phys++) {
        if (!phys_used[phys]) {
            phys_to_log[phys] = next_log++;
        }
    }

    lane_map_reg = (uint8_t)((phys_to_log[3] << 6) | (phys_to_log[2] << 4) | (phys_to_log[1] << 2) | phys_to_log[0]);
    ret = ctx->io.write(ctx, VD1943_REG_OIF_LANE_PHY_MAP, &lane_map_reg, sizeof(lane_map_reg));
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }

    // lane polarity swap
    lane_swap_reg = 0;
    lane_swap_reg |= (uint8_t)(ctx->hw_config.mipi.clock_lane.swap_polarity << 4);
    for (uint8_t i = 0; i < ctx->hw_config.mipi.lane_count; i++) {
        lane_swap_reg |= (uint8_t)(ctx->hw_config.mipi.data_lanes[i].swap_polarity << i);
    }
    ret = ctx->io.write(ctx, VD1943_REG_OIF_LANE_PHY_SWAP, &lane_swap_reg, sizeof(lane_swap_reg));
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }

    // data rate per lane
    data_rate_per_lane = ctx->hw_config.mipi.bitrate / ctx->hw_config.mipi.lane_count;
    if (data_rate_per_lane < 300000000U || data_rate_per_lane > 1500000000U) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }

    ret = ctx->io.write(ctx, VD1943_REG_MIPI_DATA_RATE, (uint8_t *)&data_rate_per_lane, sizeof(data_rate_per_lane));
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }

    return IMG_SENSOR_ERROR_NONE;
}

static img_sensor_error_t vd1943_get_stream_lut(const ll_img_sensor_vd1943_ctx_t *vd1943_ctx,
                                                const vd1943_stream_lut_entry_t **lut, uint32_t *lut_size) {
    switch (vd1943_ctx->optical_rev) {
    case VD1943_OPTICAL_REV_MONO:
        *lut = g_stream_lut_mono;
        *lut_size = sizeof(g_stream_lut_mono) / sizeof(vd1943_stream_lut_entry_t);
        break;
    case VD1943_OPTICAL_REV_RGBNIR:
        *lut = g_stream_lut_rgbnir;
        *lut_size = sizeof(g_stream_lut_rgbnir) / sizeof(vd1943_stream_lut_entry_t);
        break;
    default:
        return IMG_SENSOR_ERROR_INVALID_DEVICE;
    }
    return IMG_SENSOR_ERROR_NONE;
}

static img_sensor_error_t vd1943_get_stream_config(img_sensor_ctx_t *ctx, ll_img_sensor_stream_id_t stream_id,
                                                   vd1943_stream_ctx_config_t *out_config) {
    img_sensor_error_t ret = IMG_SENSOR_ERROR_NONE;

    ll_img_sensor_vd1943_ctx_t *vd1943_ctx;
    const vd1943_stream_lut_entry_t *stream_lut_entry;
    uint32_t stream_lut_size = 0;
    uint32_t sensor_config_reg = 0;

    if (!ctx || !out_config) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    if (stream_id.type != LL_IMG_SENSOR_STREAM_TYPE_IMG) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }

    vd1943_ctx = (ll_img_sensor_vd1943_ctx_t *)ctx->private_data;

    ret = ctx->io.read(ctx, VD1943_REG_SENSOR_CONFIGURATION(stream_id.id), (uint8_t *)&sensor_config_reg,
                       sizeof(sensor_config_reg));
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }

    ret = vd1943_get_stream_lut(vd1943_ctx, &stream_lut_entry, &stream_lut_size);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    for (uint32_t i = 0; i < stream_lut_size; i++) {
        if (stream_lut_entry[i].reg_value == sensor_config_reg) {
            *out_config = stream_lut_entry[i].config;
            return IMG_SENSOR_ERROR_NONE;
        }
    }

    return IMG_SENSOR_ERROR_INVALID_PARAMETER;
}

static img_sensor_error_t vd1943_set_stream_config(img_sensor_ctx_t *ctx, ll_img_sensor_stream_id_t stream_id,
                                                   vd1943_stream_ctx_config_t config) {
    ll_img_sensor_vd1943_ctx_t *vd1943_ctx;
    const vd1943_stream_lut_entry_t *stream_lut_entry;
    uint32_t stream_lut_size = 0;
    img_sensor_error_t ret = IMG_SENSOR_ERROR_NONE;
    const vd1943_stream_ctx_config_t *lut_cfg = NULL;
    uint32_t sensor_config_reg = 0;

    if (!ctx) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    if (stream_id.type != LL_IMG_SENSOR_STREAM_TYPE_IMG) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }

    vd1943_ctx = (ll_img_sensor_vd1943_ctx_t *)ctx->private_data;

    ret = vd1943_get_stream_lut(vd1943_ctx, &stream_lut_entry, &stream_lut_size);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }

    for (uint32_t i = 0; i < stream_lut_size; i++) {
        lut_cfg = &stream_lut_entry[i].config;

        // dont test lut_cfg->upscaling == config.upscaling :
        if (lut_cfg->shutter_type == config.shutter_type && lut_cfg->pixel_depth == config.pixel_depth &&
            lut_cfg->pixel_pattern == config.pixel_pattern && lut_cfg->subsampling == config.subsampling &&
            lut_cfg->dynamic_range == config.dynamic_range && lut_cfg->split_exposure == config.split_exposure) {

            sensor_config_reg = stream_lut_entry[i].reg_value;
            ret = ctx->io.write(ctx, VD1943_REG_SENSOR_CONFIGURATION(stream_id.id), (uint8_t *)&sensor_config_reg,
                                sizeof(sensor_config_reg));
            return ret;
        }
    }

    return IMG_SENSOR_ERROR_INVALID_PARAMETER;
}

static img_sensor_error_t vd1943_sequence_read(img_sensor_ctx_t *ctx, vd1943_sequence_t *sequence) {
    img_sensor_error_t ret = IMG_SENSOR_ERROR_NONE;
    uint32_t vector_reg[VD1943_CTX_SEQUENCE_REG_NB] = { 0 };
    uint8_t loop_element_reg = 0;
    uint8_t reg_idx = 0;
    uint8_t shift = 0;

    if (!ctx || !sequence) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }

    for (uint8_t r = 0; r < VD1943_CTX_SEQUENCE_REG_NB; r++) {
        ret = ctx->io.read(ctx, VD1943_REG_CONTEXT_SWITCH_SEQUENCES_VECTOR(r), (uint8_t *)&vector_reg[r],
                           sizeof(vector_reg[r]));
        if (ret != IMG_SENSOR_ERROR_NONE) {
            return ret;
        }
    }
    ret = ctx->io.read(ctx, VD1943_REG_CONTEXT_SWITCH_LOOP_ELEMENT, &loop_element_reg, sizeof(loop_element_reg));
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    if ((uint32_t)loop_element_reg >= VD1943_CTX_SEQUENCE_SLOT_NB) {
        return IMG_SENSOR_ERROR_INVALID_STATE;
    }

    for (uint8_t i = 0; i < VD1943_CTX_SEQUENCE_SLOT_NB; i++) {
        sequence->slot[i] = 0;
    }
    sequence->active_count = (uint8_t)(loop_element_reg + 1u);
    for (uint8_t i = 0; i < sequence->active_count; i++) {
        reg_idx = i / VD1943_CTX_SLOTS_PER_REG;
        shift = (i % VD1943_CTX_SLOTS_PER_REG) * VD1943_CTX_SLOT_BITS;
        sequence->slot[i] = (uint8_t)((vector_reg[reg_idx] >> shift) & VD1943_CTX_SLOT_MASK);
    }
    return IMG_SENSOR_ERROR_NONE;
}

static img_sensor_error_t vd1943_sequence_write(img_sensor_ctx_t *ctx, const vd1943_sequence_t *sequence) {
    img_sensor_error_t ret = IMG_SENSOR_ERROR_NONE;
    uint32_t vector_reg[VD1943_CTX_SEQUENCE_REG_NB] = { 0 };
    uint8_t loop_element_reg;
    uint8_t reg_idx = 0;
    uint8_t shift = 0;

    if (!ctx || !sequence) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    if (sequence->active_count == 0 || sequence->active_count > VD1943_CTX_SEQUENCE_SLOT_NB) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    for (uint8_t i = 0; i < sequence->active_count; i++) {
        if (sequence->slot[i] >= VD1943_CTX_NB_MAX) {
            return IMG_SENSOR_ERROR_INVALID_PARAMETER;
        }
        reg_idx = i / VD1943_CTX_SLOTS_PER_REG;
        shift = (i % VD1943_CTX_SLOTS_PER_REG) * VD1943_CTX_SLOT_BITS;
        vector_reg[reg_idx] |= ((uint32_t)sequence->slot[i] & VD1943_CTX_SLOT_MASK) << shift;
    }
    loop_element_reg = (uint8_t)(sequence->active_count - 1u);

    for (uint8_t r = 0; r < VD1943_CTX_SEQUENCE_REG_NB; r++) {
        ret = ctx->io.write(ctx, VD1943_REG_CONTEXT_SWITCH_SEQUENCES_VECTOR(r), (uint8_t *)&vector_reg[r],
                            sizeof(vector_reg[r]));
        if (ret != IMG_SENSOR_ERROR_NONE) {
            return ret;
        }
    }
    ret = ctx->io.write(ctx, VD1943_REG_CONTEXT_SWITCH_LOOP_ELEMENT, &loop_element_reg, sizeof(loop_element_reg));
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    return IMG_SENSOR_ERROR_NONE;
}

static img_sensor_error_t vd1943_ctrl_get_fw_error(img_sensor_ctx_t *ctx,
                                                   ll_img_sensor_vd1943_ctrl_fw_error_t *error_fw) {
    img_sensor_error_t ret = IMG_SENSOR_ERROR_NONE;

    if (!ctx || !error_fw) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    ret = ctx->io.read(ctx, VD1943_REG_ERROR_CODE, (uint8_t *)error_fw, sizeof(ll_img_sensor_vd1943_ctrl_fw_error_t));
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    return ret;
}

static img_sensor_error_t vd1943_ctrl_get_shutter_mode(img_sensor_ctx_t *ctx,
                                                       ll_img_sensor_vd1943_ctrl_shutter_mode_t *shutter_mode) {
    img_sensor_error_t ret = IMG_SENSOR_ERROR_NONE;
    vd1943_stream_ctx_config_t stream_config;

    if (!ctx || !shutter_mode) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    ret = vd1943_get_stream_config(ctx, shutter_mode->stream_id, &stream_config);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }

    shutter_mode->type = stream_config.shutter_type;
    return IMG_SENSOR_ERROR_NONE;
}
static img_sensor_error_t vd1943_ctrl_set_shutter_mode(img_sensor_ctx_t *ctx,
                                                       ll_img_sensor_vd1943_ctrl_shutter_mode_t *shutter_mode) {
    img_sensor_error_t ret = IMG_SENSOR_ERROR_NONE;
    vd1943_stream_ctx_config_t stream_config;

    if (!ctx || !shutter_mode) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    if (!(ctx->state & LL_IMG_SENSOR_STATE_READY)) {
        return IMG_SENSOR_ERROR_INVALID_STATE; // Must be in ready state to set shutter mode
    }
    if (ctx->state & LL_IMG_SENSOR_STATE_STREAM) {
        return IMG_SENSOR_ERROR_INVALID_STATE; // Cannot change shutter mode while streaming
    }
    ret = vd1943_get_stream_config(ctx, shutter_mode->stream_id, &stream_config);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }

    stream_config.shutter_type = shutter_mode->type;
    ret = vd1943_set_stream_config(ctx, shutter_mode->stream_id, stream_config);
    return ret;
}
static img_sensor_error_t
vd1943_ctrl_get_interpacket_delay(img_sensor_ctx_t *ctx,
                                  ll_img_sensor_vd1943_ctrl_interpacket_delay_t *interpacket_delay) {
    img_sensor_error_t ret = IMG_SENSOR_ERROR_NONE;

    if (!ctx || !interpacket_delay) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    ret = ctx->io.read(ctx, VD1943_REG_OIF_INTERPACKET_DELAY, (uint8_t *)interpacket_delay, sizeof(uint16_t));
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    return ret;
}

static img_sensor_error_t
vd1943_ctrl_set_interpacket_delay(img_sensor_ctx_t *ctx,
                                  ll_img_sensor_vd1943_ctrl_interpacket_delay_t *interpacket_delay) {
    img_sensor_error_t ret = IMG_SENSOR_ERROR_NONE;

    if (!ctx || !interpacket_delay) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    if (!(ctx->state & LL_IMG_SENSOR_STATE_READY)) {
        return IMG_SENSOR_ERROR_INVALID_STATE; // Must be in ready state to set interpacket delay
    }
    if (ctx->state & LL_IMG_SENSOR_STATE_STREAM) {
        return IMG_SENSOR_ERROR_INVALID_STATE; // Cannot change interpacket delay while streaming
    }
    ret = ctx->io.write(ctx, VD1943_REG_OIF_INTERPACKET_DELAY, (uint8_t *)interpacket_delay, sizeof(uint16_t));
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    return ret;
}

static img_sensor_error_t vd1943_ctrl_get_flip(img_sensor_ctx_t *ctx, ll_img_sensor_flip_mode_t *mode) {
    img_sensor_error_t ret = IMG_SENSOR_ERROR_NONE;
    uint8_t flip_reg;

    if (!ctx || !mode) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    // Get the flip mode from the camera hardware
    ret = ctx->io.read(ctx, VD1943_REG_ORIENTATION, &flip_reg, sizeof(flip_reg));
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    switch (flip_reg) {
    case 0: // No flip
        *mode = LL_IMG_SENSOR_FLIP_OFF;
        break;
    case 1: // flip
        *mode = LL_IMG_SENSOR_FLIP_X;
        break;
    case 2:
        *mode = LL_IMG_SENSOR_FLIP_Y;
        break;
    case 3:
        *mode = LL_IMG_SENSOR_FLIP_XY;
        break;
    default:
        return IMG_SENSOR_ERROR_UNSUPPORTED_MODE; // Unsupported flip mode
    }
    return ret;
}

static img_sensor_error_t vd1943_ctrl_set_flip(img_sensor_ctx_t *ctx, ll_img_sensor_flip_mode_t *mode) {
    img_sensor_error_t ret = IMG_SENSOR_ERROR_NONE;
    uint8_t flip_reg;

    if (!ctx || !mode) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    if (!(ctx->state & LL_IMG_SENSOR_STATE_READY)) {
        return IMG_SENSOR_ERROR_INVALID_STATE; // Must be in ready state to set flip
    }
    if (ctx->state & LL_IMG_SENSOR_STATE_STREAM) {
        return IMG_SENSOR_ERROR_INVALID_STATE; // Already streaming
    }

    switch (*mode) {
    case LL_IMG_SENSOR_FLIP_OFF:
        flip_reg = 0; // No flip
        break;
    case LL_IMG_SENSOR_FLIP_X:
        flip_reg = 1; // flip
        break;
    case LL_IMG_SENSOR_FLIP_Y:
        flip_reg = 2;
        break;
    case LL_IMG_SENSOR_FLIP_XY:
        flip_reg = 3;
        break;
    default:
        return IMG_SENSOR_ERROR_UNSUPPORTED_MODE; // Unsupported flip mode
    }
    // Write the flip mode to the camera hardware
    ret = ctx->io.write(ctx, VD1943_REG_ORIENTATION, &flip_reg, sizeof(flip_reg));
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    return ret;
}

static img_sensor_error_t vd1943_ctrl_set_pixel_pattern(img_sensor_ctx_t *ctx,
                                                        ll_img_sensor_vd1943_ctrl_pixel_pattern_t *pixel_pattern) {

    img_sensor_error_t ret = IMG_SENSOR_ERROR_NONE;
    vd1943_stream_ctx_config_t stream_config;
    if (!ctx || !pixel_pattern) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    if (!(ctx->state & LL_IMG_SENSOR_STATE_READY)) {
        return IMG_SENSOR_ERROR_INVALID_STATE; // Must be in ready state to set pixel pattern
    }
    if (ctx->state & LL_IMG_SENSOR_STATE_STREAM) {
        return IMG_SENSOR_ERROR_INVALID_STATE; // Cannot change pixel pattern while streaming
    }
    ret = vd1943_get_stream_config(ctx, pixel_pattern->stream_id, &stream_config);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    // Set the pixel pattern in the stream configuration
    stream_config.pixel_pattern = pixel_pattern->pixel_pattern;
    ret = vd1943_set_stream_config(ctx, pixel_pattern->stream_id, stream_config);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    return ret;
}

static img_sensor_error_t vd1943_ctrl_get_cfa_blender(img_sensor_ctx_t *ctx,
                                                      ll_img_sensor_vd1943_ctrl_cfa_blender_t *cfa_blender) {
    img_sensor_error_t ret = IMG_SENSOR_ERROR_NONE;
    uint8_t reg8_val;
    uint16_t reg16_val;

    if (!ctx || !cfa_blender) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    if (!(ctx->state & LL_IMG_SENSOR_STATE_READY)) {
        return IMG_SENSOR_ERROR_INVALID_STATE; // Must be in ready state to get CFA blender settings
    }
    if (ctx->state & LL_IMG_SENSOR_STATE_STREAM) {
        return IMG_SENSOR_ERROR_INVALID_STATE; // Cannot get CFA blender settings while streaming
    }
    if (cfa_blender->mode & ~VD1943_CFA_BLENDER_ALPHA_CTRL_MODE_MASK) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER; // Invalid mode
    }

    // Read the CFA blender settings from the camera hardware
    ret = ctx->io.read(ctx, VD1943_REG_CFA_BLENDER_ALPHA_CTRL, &reg8_val, sizeof(reg8_val));
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    cfa_blender->mode = reg8_val;

    ret = ctx->io.read(ctx, VD1943_REG_CFA_BLENDER_ALPHA_R, (uint8_t *)&reg16_val, sizeof(reg16_val));
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    cfa_blender->alpha_r = reg16_val;

    ret = ctx->io.read(ctx, VD1943_REG_CFA_BLENDER_ALPHA_B, (uint8_t *)&reg16_val, sizeof(reg16_val));
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    cfa_blender->alpha_b = reg16_val;

    ret = ctx->io.read(ctx, VD1943_REG_CFA_BLENDER_ALPHA_GIB, (uint8_t *)&reg16_val, sizeof(reg16_val));
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    cfa_blender->alpha_gib = reg16_val;

    return ret;
}

static img_sensor_error_t vd1943_ctrl_set_cfa_blender(img_sensor_ctx_t *ctx,
                                                      ll_img_sensor_vd1943_ctrl_cfa_blender_t *cfa_blender) {
    img_sensor_error_t ret = IMG_SENSOR_ERROR_NONE;
    uint8_t reg8_val;
    uint16_t reg16_val;

    if (!ctx || !cfa_blender) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    if (!(ctx->state & LL_IMG_SENSOR_STATE_READY)) {
        return IMG_SENSOR_ERROR_INVALID_STATE; // Must be in ready state to set CFA blender settings
    }
    if (ctx->state & LL_IMG_SENSOR_STATE_STREAM) {
        return IMG_SENSOR_ERROR_INVALID_STATE; // Cannot set CFA blender settings while streaming
    }

    // Write the CFA blender settings to the camera hardware
    reg8_val = cfa_blender->mode & VD1943_CFA_BLENDER_ALPHA_CTRL_MODE_MASK;
    ret = ctx->io.write(ctx, VD1943_REG_CFA_BLENDER_ALPHA_CTRL, &reg8_val, sizeof(reg8_val));
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }

    reg16_val = cfa_blender->alpha_r;
    ret = ctx->io.write(ctx, VD1943_REG_CFA_BLENDER_ALPHA_R, (uint8_t *)&reg16_val, sizeof(reg16_val));
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }

    reg16_val = cfa_blender->alpha_b;
    ret = ctx->io.write(ctx, VD1943_REG_CFA_BLENDER_ALPHA_B, (uint8_t *)&reg16_val, sizeof(reg16_val));
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }

    reg16_val = cfa_blender->alpha_gib;
    ret = ctx->io.write(ctx, VD1943_REG_CFA_BLENDER_ALPHA_GIB, (uint8_t *)&reg16_val, sizeof(reg16_val));
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }

    return ret;
}

static img_sensor_error_t vd1943_ctrl_get_gpio(img_sensor_ctx_t *ctx, ll_img_sensor_ctrl_gpio_t *gpio) {
    img_sensor_error_t ret;
    uint8_t gpio_reg;

    if (!ctx || !gpio) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    if (!(ctx->state & LL_IMG_SENSOR_STATE_READY)) {
        return IMG_SENSOR_ERROR_INVALID_STATE;
    }
    ret = vd1943_is_valid_stream(ctx, gpio->stream);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    if (gpio->stream.type != LL_IMG_SENSOR_STREAM_TYPE_IMG || gpio->index >= VD1943_GPIO_MAX) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }

    ret = ctx->io.read(ctx, VD1943_REG_GPIO_x_CTRL(gpio->index), &gpio_reg, sizeof(gpio_reg));
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    switch ((gpio_reg & VD1943_GPIO_MODE_MASK) >> VD1943_GPIO_MODE_OFFSET) {
    case VD1943_GPIO_MODE_STROBE:
        gpio->mode = LL_IMG_SENSOR_GPIO_MODE_STROBE;
        break;
    case VD1943_GPIO_MODE_PWM_STROBE:
        gpio->mode = LL_IMG_SENSOR_GPIO_MODE_PWM_STROBE;
        break;
    case VD1943_GPIO_MODE_PWM:
        gpio->mode = LL_IMG_SENSOR_GPIO_MODE_PWM;
        break;
    case VD1943_GPIO_MODE_GP_IN:
        gpio->mode = LL_IMG_SENSOR_GPIO_MODE_INPUT;
        break;
    case VD1943_GPIO_MODE_GP_OUT:
        gpio->mode = LL_IMG_SENSOR_GPIO_MODE_OUTPUT;
        break;
    case VD1943_GPIO_MODE_FSYNC_IN:
        gpio->mode = LL_IMG_SENSOR_GPIO_MODE_FSYNC_IN;
        break;
    case VD1943_GPIO_MODE_FSYNC_OUT:
        gpio->mode = LL_IMG_SENSOR_GPIO_MODE_FSYNC_OUT;
        break;
    default:
        return IMG_SENSOR_ERROR_UNSUPPORTED_MODE;
    }
    switch ((gpio_reg & VD1943_GPIO_VALUE_MASK) >> VD1943_GPIO_VALUE_OFFSET) {
    case VD1943_GPIO_VALUE_LOW:
        gpio->value = LL_IMG_SENSOR_GPIO_VALUE_LOW;
        break;
    case VD1943_GPIO_VALUE_HIGH:
        gpio->value = LL_IMG_SENSOR_GPIO_VALUE_HIGH;
        break;
    default:
        return IMG_SENSOR_ERROR_UNSUPPORTED_MODE;
    }
    switch ((gpio_reg & VD1943_GPIO_POLARITY_MASK) >> VD1943_GPIO_POLARITY_OFFSET) {
    case VD1943_GPIO_POLARITY_NORMAL:
        gpio->polarity = LL_IMG_SENSOR_GPIO_POLARITY_NORMAL;
        break;
    case VD1943_GPIO_POLARITY_INVERTED:
        gpio->polarity = LL_IMG_SENSOR_GPIO_POLARITY_INVERTED;
        break;
    default:
        return IMG_SENSOR_ERROR_UNSUPPORTED_MODE;
    }

    ret = ctx->io.read(ctx, VD1943_REG_GPIO_CTRL_ENABLE(gpio->stream.id), &gpio_reg, sizeof(gpio_reg));
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    gpio->enable = (gpio_reg >> gpio->index) & VD1943_GPIO_ENABLE;

    return IMG_SENSOR_ERROR_NONE;
}

static img_sensor_error_t vd1943_ctrl_get_gpio_read(img_sensor_ctx_t *ctx,
                                                    ll_img_sensor_vd1943_ctrl_gpio_read_t *data) {
    img_sensor_error_t ret;
    uint8_t gpio_reg;

    if (!ctx || !data) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    if (!(ctx->state & LL_IMG_SENSOR_STATE_READY)) {
        return IMG_SENSOR_ERROR_INVALID_STATE;
    }
    if (!(ctx->state & LL_IMG_SENSOR_STATE_STREAM)) {
        return IMG_SENSOR_ERROR_INVALID_STATE;
    }
    if (data->index >= VD1943_GPIO_MAX) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }

    ret = ctx->io.read(ctx, VD1943_REG_GPIO_STATUS, &gpio_reg, sizeof(gpio_reg));
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    data->value = (uint8_t)VD1943_GPIO_STATUS_STATE(gpio_reg, data->index);
    return IMG_SENSOR_ERROR_NONE;
}

static img_sensor_error_t vd1943_ctrl_set_gpio(img_sensor_ctx_t *ctx, ll_img_sensor_ctrl_gpio_t *gpio) {
    img_sensor_error_t ret;
    uint8_t gpio_reg;
    uint8_t mode;
    uint8_t value;
    uint8_t polarity;

    if (!ctx || !gpio) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    if (!(ctx->state & LL_IMG_SENSOR_STATE_READY) || (ctx->state & LL_IMG_SENSOR_STATE_STREAM)) {
        return IMG_SENSOR_ERROR_INVALID_STATE;
    }
    ret = vd1943_is_valid_stream(ctx, gpio->stream);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    if (gpio->stream.type != LL_IMG_SENSOR_STREAM_TYPE_IMG || gpio->index >= VD1943_GPIO_MAX) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    switch (gpio->mode) {
    case LL_IMG_SENSOR_GPIO_MODE_STROBE:
        mode = VD1943_GPIO_MODE_STROBE;
        break;
    case LL_IMG_SENSOR_GPIO_MODE_PWM_STROBE:
        mode = VD1943_GPIO_MODE_PWM_STROBE;
        break;
    case LL_IMG_SENSOR_GPIO_MODE_PWM:
        mode = VD1943_GPIO_MODE_PWM;
        break;
    case LL_IMG_SENSOR_GPIO_MODE_INPUT:
        mode = VD1943_GPIO_MODE_GP_IN;
        break;
    case LL_IMG_SENSOR_GPIO_MODE_OUTPUT:
        mode = VD1943_GPIO_MODE_GP_OUT;
        break;
    case LL_IMG_SENSOR_GPIO_MODE_FSYNC_IN:
        mode = VD1943_GPIO_MODE_FSYNC_IN;
        break;
    case LL_IMG_SENSOR_GPIO_MODE_FSYNC_OUT:
        if (gpio->index != 0 && gpio->enable) {
            return IMG_SENSOR_ERROR_INVALID_PARAMETER;
        }
        mode = VD1943_GPIO_MODE_FSYNC_OUT;
        break;
    default:
        return IMG_SENSOR_ERROR_UNSUPPORTED_MODE;
    }
    switch (gpio->value) {
    case LL_IMG_SENSOR_GPIO_VALUE_LOW:
        value = VD1943_GPIO_VALUE_LOW;
        break;
    case LL_IMG_SENSOR_GPIO_VALUE_HIGH:
        value = VD1943_GPIO_VALUE_HIGH;
        break;
    default:
        return IMG_SENSOR_ERROR_UNSUPPORTED_MODE;
    }
    switch (gpio->polarity) {
    case LL_IMG_SENSOR_GPIO_POLARITY_NORMAL:
        polarity = VD1943_GPIO_POLARITY_NORMAL;
        break;
    case LL_IMG_SENSOR_GPIO_POLARITY_INVERTED:
        polarity = VD1943_GPIO_POLARITY_INVERTED;
        break;
    default:
        return IMG_SENSOR_ERROR_UNSUPPORTED_MODE;
    }

    ret = ctx->io.read(ctx, VD1943_REG_GPIO_x_CTRL(gpio->index), &gpio_reg, sizeof(gpio_reg));
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    gpio_reg &= (uint8_t)~(VD1943_GPIO_MODE_MASK | VD1943_GPIO_VALUE_MASK | VD1943_GPIO_POLARITY_MASK);
    gpio_reg |= (uint8_t)((mode << VD1943_GPIO_MODE_OFFSET) | (value << VD1943_GPIO_VALUE_OFFSET) |
                          (polarity << VD1943_GPIO_POLARITY_OFFSET));
    ret = ctx->io.write(ctx, VD1943_REG_GPIO_x_CTRL(gpio->index), &gpio_reg, sizeof(gpio_reg));
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }

    ret = ctx->io.read(ctx, VD1943_REG_GPIO_CTRL_ENABLE(gpio->stream.id), &gpio_reg, sizeof(gpio_reg));
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    if (gpio->enable) {
        gpio_reg |= (uint8_t)(VD1943_GPIO_ENABLE << gpio->index);
    } else {
        gpio_reg &= (uint8_t)~(VD1943_GPIO_ENABLE << gpio->index);
    }
    return ctx->io.write(ctx, VD1943_REG_GPIO_CTRL_ENABLE(gpio->stream.id), &gpio_reg, sizeof(gpio_reg));
}

static img_sensor_error_t vd1943_ctrl_get_sync_mode(img_sensor_ctx_t *ctx, ll_img_sensor_sync_mode_t *mode) {
    img_sensor_error_t ret;
    uint8_t sync_reg;

    if (!ctx || !mode) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    if (!(ctx->state & LL_IMG_SENSOR_STATE_READY) || (ctx->state & LL_IMG_SENSOR_STATE_STREAM)) {
        return IMG_SENSOR_ERROR_INVALID_STATE;
    }

    ret = ctx->io.read(ctx, VD1943_REG_VT_CTRL, &sync_reg, sizeof(sync_reg));
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    switch (sync_reg & VD1943_SYNC_MODE_MASK) {
    case VD1943_SYNC_MODE_MASTER:
        *mode = LL_IMG_SENSOR_SYNC_MODE_MASTER;
        break;
    case VD1943_SYNC_MODE_SLAVE:
        *mode = LL_IMG_SENSOR_SYNC_MODE_GPIO;
        break;
    default:
        return IMG_SENSOR_ERROR_UNSUPPORTED_MODE;
    }
    return IMG_SENSOR_ERROR_NONE;
}

static img_sensor_error_t vd1943_ctrl_set_sync_mode(img_sensor_ctx_t *ctx, ll_img_sensor_sync_mode_t mode) {
    img_sensor_error_t ret;
    uint8_t sync_reg;
    uint8_t sync_mode;
    uint8_t gpio_reg;
    uint8_t fsync_in_count;
    uint8_t i;

    if (!ctx) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    if (!(ctx->state & LL_IMG_SENSOR_STATE_READY) || (ctx->state & LL_IMG_SENSOR_STATE_STREAM)) {
        return IMG_SENSOR_ERROR_INVALID_STATE;
    }
    switch (mode) {
    case LL_IMG_SENSOR_SYNC_MODE_MASTER:
        sync_mode = VD1943_SYNC_MODE_MASTER;
        break;
    case LL_IMG_SENSOR_SYNC_MODE_GPIO:
        sync_mode = VD1943_SYNC_MODE_SLAVE;
        break;
    default:
        return IMG_SENSOR_ERROR_UNSUPPORTED_MODE;
    }

    // HW_FOLLOWER requires one and only one GPIO in FSYNC_IN mode
    if (sync_mode == VD1943_SYNC_MODE_SLAVE) {
        fsync_in_count = 0;
        for (i = 0; i < VD1943_GPIO_MAX; i++) {
            ret = ctx->io.read(ctx, VD1943_REG_GPIO_x_CTRL(i), &gpio_reg, sizeof(gpio_reg));
            if (ret != IMG_SENSOR_ERROR_NONE) {
                return ret;
            }
            if (((gpio_reg & VD1943_GPIO_MODE_MASK) >> VD1943_GPIO_MODE_OFFSET) == VD1943_GPIO_MODE_FSYNC_IN) {
                fsync_in_count++;
            }
        }
        if (fsync_in_count != 1) {
            return IMG_SENSOR_ERROR_INVALID_STATE;
        }
    }

    ret = ctx->io.read(ctx, VD1943_REG_VT_CTRL, &sync_reg, sizeof(sync_reg));
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    sync_reg &= (uint8_t)~VD1943_SYNC_MODE_MASK;
    sync_reg |= sync_mode;
    return ctx->io.write(ctx, VD1943_REG_VT_CTRL, &sync_reg, sizeof(sync_reg));
}

static img_sensor_error_t vd1943_ctrl_get_gpio_vsync(img_sensor_ctx_t *ctx,
                                                     ll_img_sensor_vd1943_ctrl_gpio_vsync_t *config) {
    img_sensor_error_t ret;
    int8_t delay_reg;

    if (!ctx || !config) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    if (!(ctx->state & LL_IMG_SENSOR_STATE_READY) || (ctx->state & LL_IMG_SENSOR_STATE_STREAM)) {
        return IMG_SENSOR_ERROR_INVALID_STATE;
    }
    ret = vd1943_is_valid_stream(ctx, config->stream_id);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }

    ret = ctx->io.read(ctx, VD1943_REG_VSYNC_START_DELAY, (uint8_t *)&delay_reg, sizeof(delay_reg));
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    config->start_delay = delay_reg;

    ret = ctx->io.read(ctx, VD1943_REG_VSYNC_END_DELAY, (uint8_t *)&delay_reg, sizeof(delay_reg));
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    config->end_delay = delay_reg;

    return IMG_SENSOR_ERROR_NONE;
}

static img_sensor_error_t vd1943_ctrl_set_gpio_vsync(img_sensor_ctx_t *ctx,
                                                     ll_img_sensor_vd1943_ctrl_gpio_vsync_t *config) {
    img_sensor_error_t ret;
    uint8_t delay_reg;

    if (!ctx || !config) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    if (!(ctx->state & LL_IMG_SENSOR_STATE_READY) || (ctx->state & LL_IMG_SENSOR_STATE_STREAM)) {
        return IMG_SENSOR_ERROR_INVALID_STATE;
    }
    ret = vd1943_is_valid_stream(ctx, config->stream_id);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }

    delay_reg = (uint8_t)config->start_delay;
    ret = ctx->io.write(ctx, VD1943_REG_VSYNC_START_DELAY, &delay_reg, sizeof(delay_reg));
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    delay_reg = (uint8_t)config->end_delay;
    return ctx->io.write(ctx, VD1943_REG_VSYNC_END_DELAY, &delay_reg, sizeof(delay_reg));
}

static img_sensor_error_t vd1943_ctrl_get_gpio_pwm(img_sensor_ctx_t *ctx,
                                                   ll_img_sensor_vd1943_ctrl_gpio_pwm_t *config) {
    img_sensor_error_t ret;
    uint32_t pwm_reg;

    if (!ctx || !config) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    if (!(ctx->state & LL_IMG_SENSOR_STATE_READY) || (ctx->state & LL_IMG_SENSOR_STATE_STREAM)) {
        return IMG_SENSOR_ERROR_INVALID_STATE;
    }
    ret = vd1943_is_valid_stream(ctx, config->stream_id);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }

    ret = ctx->io.read(ctx, VD1943_REG_PWM_CTRL, (uint8_t *)&pwm_reg, sizeof(pwm_reg));
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    config->duty_cycle = (uint8_t)((pwm_reg & VD1943_PWM_CTRL_DUTY_CYCLE_MASK) >> VD1943_PWM_CTRL_DUTY_CYCLE_OFFSET);
    config->clk_divisor = (pwm_reg & VD1943_PWM_CTRL_CLK_DIV_MASK) >> VD1943_PWM_CTRL_CLK_DIV_OFFSET;
    return IMG_SENSOR_ERROR_NONE;
}

static img_sensor_error_t vd1943_ctrl_set_gpio_pwm(img_sensor_ctx_t *ctx,
                                                   ll_img_sensor_vd1943_ctrl_gpio_pwm_t *config) {
    img_sensor_error_t ret;
    uint32_t pwm_reg;

    if (!ctx || !config) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    if (!(ctx->state & LL_IMG_SENSOR_STATE_READY) || (ctx->state & LL_IMG_SENSOR_STATE_STREAM)) {
        return IMG_SENSOR_ERROR_INVALID_STATE;
    }
    ret = vd1943_is_valid_stream(ctx, config->stream_id);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    if (config->duty_cycle > VD1943_PWM_CTRL_DUTY_CYCLE_MASK ||
        config->clk_divisor > (VD1943_PWM_CTRL_CLK_DIV_MASK >> VD1943_PWM_CTRL_CLK_DIV_OFFSET)) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }

    ret = ctx->io.read(ctx, VD1943_REG_PWM_CTRL, (uint8_t *)&pwm_reg, sizeof(pwm_reg));
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    pwm_reg &= ~(VD1943_PWM_CTRL_DUTY_CYCLE_MASK | VD1943_PWM_CTRL_CLK_DIV_MASK);
    pwm_reg |= ((uint32_t)config->duty_cycle << VD1943_PWM_CTRL_DUTY_CYCLE_OFFSET) |
               (config->clk_divisor << VD1943_PWM_CTRL_CLK_DIV_OFFSET);
    return ctx->io.write(ctx, VD1943_REG_PWM_CTRL, (uint8_t *)&pwm_reg, sizeof(pwm_reg));
}

static img_sensor_error_t vd1943_ctrl_get_gpio_strobe(img_sensor_ctx_t *ctx,
                                                      ll_img_sensor_vd1943_ctrl_gpio_strobe_t *config) {
    img_sensor_error_t ret;
    int8_t delay_reg;

    if (!ctx || !config) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    if (!(ctx->state & LL_IMG_SENSOR_STATE_READY) || (ctx->state & LL_IMG_SENSOR_STATE_STREAM)) {
        return IMG_SENSOR_ERROR_INVALID_STATE;
    }
    ret = vd1943_is_valid_stream(ctx, config->stream_id);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }

    ret = ctx->io.read(ctx, VD1943_REG_STROBE_START_DELAY, (uint8_t *)&delay_reg, sizeof(delay_reg));
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    config->start_delay = delay_reg;

    ret = ctx->io.read(ctx, VD1943_REG_STROBE_END_DELAY, (uint8_t *)&delay_reg, sizeof(delay_reg));
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    config->end_delay = delay_reg;

    return IMG_SENSOR_ERROR_NONE;
}

static img_sensor_error_t vd1943_ctrl_set_gpio_strobe(img_sensor_ctx_t *ctx,
                                                      ll_img_sensor_vd1943_ctrl_gpio_strobe_t *config) {
    img_sensor_error_t ret;
    uint8_t delay_reg;

    if (!ctx || !config) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }
    if (!(ctx->state & LL_IMG_SENSOR_STATE_READY) || (ctx->state & LL_IMG_SENSOR_STATE_STREAM)) {
        return IMG_SENSOR_ERROR_INVALID_STATE;
    }
    ret = vd1943_is_valid_stream(ctx, config->stream_id);
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    if (config->end_delay > 0) {
        return IMG_SENSOR_ERROR_INVALID_PARAMETER;
    }

    delay_reg = (uint8_t)config->start_delay;
    ret = ctx->io.write(ctx, VD1943_REG_STROBE_START_DELAY, &delay_reg, sizeof(delay_reg));
    if (ret != IMG_SENSOR_ERROR_NONE) {
        return ret;
    }
    delay_reg = (uint8_t)config->end_delay;
    return ctx->io.write(ctx, VD1943_REG_STROBE_END_DELAY, &delay_reg, sizeof(delay_reg));
}
