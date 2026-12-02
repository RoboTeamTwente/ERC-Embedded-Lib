// CAN_Send.c
#include <string.h>
#include "result.h"
#include "logging.h"
#include "CAN_Header.h"
#include "CAN_Send.h"

static const char *TAG = "CAN_Send"; 


result_t CAN_Send(FDCAN_HandleTypeDef *hfdcan,
                  uint8_t priority, uint8_t receiver, uint8_t sender, uint32_t message_type,
                  const uint8_t *data, uint8_t len) // Sends a CAN message with the specified header and data.
{
    if (hfdcan == NULL || len > 64 || (data == NULL && len > 0)) {
        return RESULT_ERR_INVALID_ARG;
    }

    FDCAN_TxHeaderTypeDef header;
    result_t r = FDCAN_Header(&header, priority, receiver, sender, message_type); // Fills the header with the specified values and validates them.
    if (r != RESULT_OK) {
        return r;
    }
    header.DataLength = CAN_len_to_dlc(len);   // Sets the DataLength field of the header based on the length of the data to be sent.

    //fill the buffer with the data to be sent, up to 64 bytes. If len is 0, the buffer will be filled with zeros.
    uint8_t buf[64] = {0};
    if (len > 0) {
        memcpy(buf, data, len);
    }

    // Check if the TX queue is full. If it is, log a warning and return an error code.
    if (HAL_FDCAN_GetTxFifoFreeLevel(hfdcan) == 0) {
        LOGW(TAG, "TX queue vol, bericht 0x%lX niet verstuurd", (unsigned long)header.Identifier);
        return RESULT_ERR_BUSY;  
    }

    if (HAL_FDCAN_AddMessageToTxFifoQ(hfdcan, &header, buf) != HAL_OK) {
        LOGE(TAG, "AddMessageToTxFifoQ mislukt");
        return RESULT_ERR_IO;    
    }
    return RESULT_OK;
}