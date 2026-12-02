#ifndef CAN_Safety_H
#define CAN_Safety_H

#include <stdint.h>

#include "main.h"   // brings the HAL, FDCAN_HandleTypeDef and Error_Handler
#include "result.h"

/**
 * Sets the nominal bit timing (the bit rate used for arbitration) of an FDCAN.
 *
 * @param hfdcan        FDCAN peripheral, e.g. &hfdcan1.
 * @param bitrate       Wanted nominal bit rate.
 * @param sample_point  Wanted sample point.
 *
 * Calls Error_Handler() when the HAL refuses the settings.
 */
void FDCAN_Bandwidth(FDCAN_HandleTypeDef *hfdcan, uint32_t bitrate, uint32_t sample_point);

#endif