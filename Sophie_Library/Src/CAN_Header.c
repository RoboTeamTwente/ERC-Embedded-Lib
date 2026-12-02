#include "result.h" 
#include "logging.h"


#include "CAN_Header.h"

static const char *TAG = "CAN_Header"; 

#define DLC_TABLE_LEN (sizeof(s_dlc_table) / sizeof(s_dlc_table[0]))

// Geldige FD-lengtes (alles boven 8 moet 12/16/20/24/32/48/64 zijn)
static const struct { uint8_t bytes; uint32_t dlc; } s_dlc_table[] = {
    {0,  FDCAN_DLC_BYTES_0},  {1,  FDCAN_DLC_BYTES_1},  {2,  FDCAN_DLC_BYTES_2},
    {3,  FDCAN_DLC_BYTES_3},  {4,  FDCAN_DLC_BYTES_4},  {5,  FDCAN_DLC_BYTES_5},
    {6,  FDCAN_DLC_BYTES_6},  {7,  FDCAN_DLC_BYTES_7},  {8,  FDCAN_DLC_BYTES_8},
    {12, FDCAN_DLC_BYTES_12}, {16, FDCAN_DLC_BYTES_16}, {20, FDCAN_DLC_BYTES_20},
    {24, FDCAN_DLC_BYTES_24}, {32, FDCAN_DLC_BYTES_32}, {48, FDCAN_DLC_BYTES_48},
    {64, FDCAN_DLC_BYTES_64}
};

/* bytes -> DLC: kleinste geldige FD-lengte waar len in past */
uint32_t CAN_len_to_dlc(uint8_t len)
{
    for (size_t i = 0; i < DLC_TABLE_LEN; i++)
        if (s_dlc_table[i].bytes >= len) return s_dlc_table[i].dlc;
    return FDCAN_DLC_BYTES_64;
}

/* DLC -> bytes */
uint8_t CAN_dlc_to_len(uint32_t dlc)
{
    for (size_t i = 0; i < DLC_TABLE_LEN; i++)
        if (s_dlc_table[i].dlc == dlc) return s_dlc_table[i].bytes;
    LOGW(TAG, "Invalid DLC");
    return 0xFF;  // should never happen
}



result_t FDCAN_Header(FDCAN_TxHeaderTypeDef *header,  uint8_t priority, uint8_t receiver, uint8_t sender, uint32_t message_type)
{
  // Eerst controleren, pas daarna de header vullen
    CanHeaderInfo_t info = {.priority     = priority,
                            .receiver     = receiver,
                            .sender       = sender,
                            .message_type = message_type};
    result_t r = CAN_Header_Validate(&info);
    if (r != RESULT_OK) {
      LOGW(TAG, "Invalid header fields");
      return r;
    }


    header->Identifier          =  CAN_FD_ID(priority, receiver, sender, message_type);
    header->IdType              = FDCAN_EXTENDED_ID;
    header->TxFrameType         = FDCAN_DATA_FRAME;
    header->DataLength          = FDCAN_DLC_BYTES_64;
    header->ErrorStateIndicator = FDCAN_ESI_ACTIVE;
    header->BitRateSwitch       = FDCAN_BRS_OFF;
    header->FDFormat            = FDCAN_FD_CAN;
    header->TxEventFifoControl  = FDCAN_NO_TX_EVENTS;
    header->MessageMarker       = 0;
    return RESULT_OK;
}


void CAN_Retrieve_Header_Info(FDCAN_RxHeaderTypeDef *pRxHeader, CanHeaderInfo_t *out)
{
    uint32_t id = pRxHeader->Identifier;
    out->priority     = id >> 25;                 // bit 28-25
    out->receiver     = (id & 0x1E00000) >> 21;   // bit 24-21
    out->sender       = (id & 0x1E0000)  >> 17;   // bit 20-17
    out->message_type = id & 0x1FFFF;             // bit 16-0
}


result_t CAN_Header_Validate(const CanHeaderInfo_t *header) {
  if (header == NULL) {
    return RESULT_ERR_INVALID_ARG; //extra result toevoegen met resultaat is leeg? 
  }
  if (header->priority > 0xF || header->receiver > 0xF || header->sender > 0xF || header->message_type > 0x1FFFF) {
    return RESULT_ERR_INVALID_ARG;
  }
  return RESULT_OK;
  
}
