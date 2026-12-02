#ifndef CAN_Header_H
#define CAN_Header_H

#include "main.h"   // brengt de HAL en FDCAN_HandleTypeDef mee
#include "result.h" 

#define CAN_FD_ID(prio, rx, tx, type)                                  \
  ((((uint32_t)(prio) & 0xFu) << 25) | (((uint32_t)(rx) & 0xFu) << 21) | \
   (((uint32_t)(tx) & 0xFu) << 17) | ((uint32_t)(type) & 0x1FFFFu))


typedef struct {
    uint8_t  priority;
    uint8_t  receiver;
    uint8_t  sender;
    uint32_t message_type;
} CanHeaderInfo_t;

/** Priority values (lower = higher priority). Values in between are free. */
typedef enum {
  CAN_PRIO_SHUTDOWN = 0,
  CAN_PRIO_ERROR = 3,
  CAN_PRIO_WARNING = 6,
  CAN_PRIO_INFO = 9,
  CAN_PRIO_DIAGNOSTIC = 12,
} can_priority_t;

/** Converts a length in bytes to the corresponding FDCAN DLC value.
* @param len  The length in bytes.
* @return The corresponding FDCAN DLC value.
*/
uint32_t CAN_len_to_dlc(uint8_t len);

/** Converts an FDCAN DLC value to a length in bytes.
* @param dlc  The FDCAN DLC value.
* @return The corresponding length in bytes.
*/
uint8_t CAN_dlc_to_len(uint32_t dlc);


/**Aankondiging (prototype): zo weten andere files dat de functie bestaat
* @param header  Pointer naar de FDCAN_TxHeaderTypeDef die gevuld wordt
* @param priority  0..15, lower = higher priority  
* @param receiver  0..15, ID van de ontvanger (boardID)
* @param sender    0..15, ID van de zender (boardID)
* @param message_type  0..0x1FFFF, de message type (17 bits)
* @return RESULT_OK on success, otherwise an error code.
*/
result_t FDCAN_Header(FDCAN_TxHeaderTypeDef *header, uint8_t priority, uint8_t receiver, uint8_t sender, uint32_t message_type);



/** Retrieves the header information from the received FDCAN header.
* @param pRxHeader  Pointer to the received FDCAN_RxHeaderTypeDef.
* @param out        Pointer to the CanHeaderInfo_t structure to be filled with the extracted information.
*/
void CAN_Retrieve_Header_Info(FDCAN_RxHeaderTypeDef *pRxHeader, CanHeaderInfo_t *out);


/** Validates the header information in a CanHeaderInfo_t structure.
* @param header  Pointer to the CanHeaderInfo_t structure to be validated.
* @return RESULT_OK if the header is valid, otherwise an error code.
*/
result_t CAN_Header_Validate(const CanHeaderInfo_t *header);

#endif
