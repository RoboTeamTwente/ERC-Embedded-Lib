// CAN_Send.h
#pragma once
#include "main.h"          // of waar FDCAN_HandleTypeDef vandaan komt
#include "result.h"

/** Sends a CAN message with the specified header and data.
* get the header from FDCAN_Header, then send it with HAL_FDCAN_AddMessageToTxFifoQ
* @param hfdcan  Pointer to the FDCAN handle.
* @param priority  0..15, lower = higher priority
* @param receiver  0..15, ID of the receiver (boardID)
* @param sender    0..15, ID of the sender (boardID)
* @param message_type  0..0x1FFFF, the message type (17 bits)
* @param data  Pointer to the data to be sent.
* @param len  The length of the data to be sent (in bytes).
* @return RESULT_OK on success, otherwise an error code.
*/
result_t CAN_Send(FDCAN_HandleTypeDef *hfdcan,
                  uint8_t priority, uint8_t receiver, uint8_t sender, uint32_t message_type,
                  const uint8_t *data, uint8_t len);
