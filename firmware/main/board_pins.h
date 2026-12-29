#pragma once

#include "driver/gpio.h"

/**
 * GPIO pinout for BIQU / BIGTREETECH Panda Branch Plus (ESP32-S3)
 *
 * Polarity:
 *   - Control pins: ACTIVE-HIGH (1 = ON, 0 = OFF), default ON at boot
 *   - Fault pins:   ACTIVE-LOW  (0 = OVERCURRENT/SHORT FAULT, 1 = OK)
 *
 * Note: GPIO 19 is used by 5V-OUT 3 control, so native USB D-/D+ (GPIO19/20)
 *       is unavailable during normal operation. Use UART0 for console/flashing.
 */

#define PBP_USB_PORT_COUNT   5
#define PBP_MX24V_PORT_COUNT 5

/* 5V Type-C Outputs (Ports 1..4: 5V/1.5A, Port 5: 5V/5A) */
#define PBP_USB1_EN_GPIO     GPIO_NUM_16
#define PBP_USB2_EN_GPIO     GPIO_NUM_18
#define PBP_USB3_EN_GPIO     GPIO_NUM_19
#define PBP_USB4_EN_GPIO     GPIO_NUM_4
#define PBP_USB5_EN_GPIO     GPIO_NUM_7

#define PBP_USB1_FAULT_GPIO  GPIO_NUM_15
#define PBP_USB2_FAULT_GPIO  GPIO_NUM_17
#define PBP_USB3_FAULT_GPIO  GPIO_NUM_8
#define PBP_USB4_FAULT_GPIO  GPIO_NUM_5
#define PBP_USB5_FAULT_GPIO  GPIO_NUM_6

/* 24V MX3.0 Outputs (Ports 1..5: 24V/2A each) */
#define PBP_24V1_EN_GPIO     GPIO_NUM_13
#define PBP_24V2_EN_GPIO     GPIO_NUM_21
#define PBP_24V3_EN_GPIO     GPIO_NUM_48
#define PBP_24V4_EN_GPIO     GPIO_NUM_47
#define PBP_24V5_EN_GPIO     GPIO_NUM_42

#define PBP_24V1_FAULT_GPIO  GPIO_NUM_14
#define PBP_24V2_FAULT_GPIO  GPIO_NUM_41
#define PBP_24V3_FAULT_GPIO  GPIO_NUM_39
#define PBP_24V4_FAULT_GPIO  GPIO_NUM_38
#define PBP_24V5_FAULT_GPIO  GPIO_NUM_40

/* Default Network Settings (matching stock firmware) */
#define PBP_DEFAULT_AP_PREFIX "Panda_Branch_Plus_"
#define PBP_DEFAULT_AP_PASS   "987654321"
#define PBP_DEFAULT_HOSTNAME  "PandaBranchPlus"
#define PBP_BAMBU_MQTT_PORT   8883
#define PBP_BAMBU_MQTT_USER   "bblp"
