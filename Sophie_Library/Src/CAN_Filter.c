
#include <string.h>
#include "logging.h"
#include "result.h"

#include "CAN_Filter.h"


static const char *TAG = "CAN_Filter";
static can_filter_t *s_filter = NULL;

_Static_assert(CAN_FILTER_NUM_BUCKETS <= 32U, "bucketed_pqueue supports max 32 buckets");


/*queue is switch what we have so this switches the priority to a bucket number. The buckets are used in the bucketed_pqueue implementation. The mapping is as follows:
 *   0      -> 4 (Shutdown)
 *   1..3   -> 3 (Error)
 *   4..6   -> 2 (Warning)
 *   7..9   -> 1 (Info)
 *   10..15 -> 0 (Diagnostic)                                               */
uint8_t CAN_Priority_To_Bucket(uint8_t priority)
{
  if (priority <= CAN_PRIO_SHUTDOWN)   return 4U;
  if (priority <= CAN_PRIO_ERROR)      return 3U;
  if (priority <= CAN_PRIO_WARNING)    return 2U;
  if (priority <= CAN_PRIO_INFO)       return 1U;
  return 0U;
}




/* Filter + start. Returns RESULT_OK on success, otherwise a result_t error. */
static result_t FDCAN_Config(FDCAN_HandleTypeDef *hfdcan, int  boardID)
{
  if (hfdcan == NULL) {
    return RESULT_ERR_INVALID_ARG;
  }

  FDCAN_FilterTypeDef filter = {0};

  /* Mask filter with mask 0 => accept every standard ID into RX FIFO0 */
  /* Filter 0: receiver field == boardID. (ID & mask) == (FilterID1 & mask) */
  filter.IdType       = FDCAN_EXTENDED_ID;
  filter.FilterIndex  = 0;
  filter.FilterType   = FDCAN_FILTER_MASK;
  filter.FilterConfig = FDCAN_FILTER_TO_RXFIFO0;
  filter.FilterID1    = CAN_FD_ID(0, boardID, 0, 0);   /* receiver bits only   */
  filter.FilterID2    = CAN_FD_ID(0, 0xF, 0, 0);        /* mask: receiver field */

  if (HAL_FDCAN_ConfigFilter(hfdcan, &filter) != HAL_OK) {
    LOGE(TAG, "ConfigFilter 0 failed, ErrorCode=0x%lX", (unsigned long)hfdcan->ErrorCode);
    return RESULT_ERR_COMMS;
  }

  /* Filter 1: priority field == 0 (Shutdown), for every board */
  filter.FilterIndex  = 1;
  filter.FilterID1    = CAN_FD_ID(CAN_PRIO_SHUTDOWN, 0, 0, 0);
  filter.FilterID2    = CAN_FD_ID(0xF, 0, 0, 0);        /* mask: priority field */

  if (HAL_FDCAN_ConfigFilter(hfdcan, &filter) != HAL_OK) {
    LOGE(TAG, "ConfigFilter 1 failed, ErrorCode=0x%lX", (unsigned long)hfdcan->ErrorCode);
    return RESULT_ERR_COMMS;
  }
  

  /* Reject everything that does not match a filter, and remote frames */
  if (HAL_FDCAN_ConfigGlobalFilter(hfdcan, FDCAN_REJECT, FDCAN_REJECT,
                                   FDCAN_REJECT_REMOTE, FDCAN_REJECT_REMOTE) != HAL_OK) {
    LOGE(TAG, "ConfigGlobalFilter failed, ErrorCode=0x%lX", (unsigned long)hfdcan->ErrorCode);
    return RESULT_ERR_COMMS;
  }

  if (HAL_FDCAN_ActivateNotification(hfdcan, FDCAN_IT_RX_FIFO0_NEW_MESSAGE, 0) != HAL_OK) {
    LOGE(TAG, "ActivateNotification failed, ErrorCode=0x%lX", (unsigned long)hfdcan->ErrorCode);
    return RESULT_ERR_COMMS;
  }

  if (HAL_FDCAN_Start(hfdcan) != HAL_OK) {
    LOGE(TAG, "Start failed, ErrorCode=0x%lX", (unsigned long)hfdcan->ErrorCode);
    return RESULT_ERR_COMMS;
  }

  return RESULT_OK;
}

//notifier can be set to null by initializing the filter  
result_t CAN_Filter_Init(can_filter_t *filter, FDCAN_HandleTypeDef *hfdcan, uint8_t boardID, TaskHandle_t notifier)
{
  if (filter == NULL || hfdcan == NULL || boardID > 0xFU)
    {return RESULT_ERR_INVALID_ARG;}

  memset(filter, 0, sizeof(*filter)); //set all the values in the filter to 0, so that we can use it later on.
  filter->hfdcan  = hfdcan;
  filter->boardID = boardID;

  // One FreeRTOS queue per bucket, each as deep as the total capacity 


  for (uint32_t i = 0; i < CAN_FILTER_NUM_BUCKETS; i++) {
    filter->buckets[i] = xQueueCreate(CAN_FILTER_CAPACITY, sizeof(can_rx_msg_t));
    if (filter->buckets[i] == NULL) {
      LOGE(TAG, "Not enough heap for bucket %lu", (unsigned long)i);
      for (uint32_t j = 0; j < i; j++) {
        vQueueDelete(filter->buckets[j]);
        filter->buckets[j] = NULL;
      }
      return RESULT_ERR_NO_MEM;
    }
  }

// first making the buckets and the initializing the bucketed_pqueue is nececary because the
// bucketed_pqueue_init function needs the buckets to be created before it can initialize the pqueue. The pqueue is used to manage 
// the messages in the buckets and ensure that they are processed in the correct order based on their priority. If the buckets 
// were not created first, the pqueue would not have any valid queues to work with, leading to potential errors or undefined behavior.
// because the library does not set the lenth of the message or how many items there are in any information about the queues 


  result_t r = bucketed_pqueue_init(&filter->pqueue, filter->buckets,
                                    CAN_FILTER_NUM_BUCKETS, notifier);
  if (r != RESULT_OK)
    return r;

  /* The callback must know the filter before the peripheral starts */
  s_filter = filter;

  r = FDCAN_Config(hfdcan, boardID);
  if (r != RESULT_OK) {
    LOGE(TAG, "FDCAN_Config failed: %d", r);
    s_filter = NULL;
    return r;
  }

  return RESULT_OK;
}

static uint32_t CAN_Filter_Waiting_From_ISR(const can_filter_t *f)  // Returns the total number of messages waiting in all buckets. Called from ISR. 
//f is given is somewhere else in the code, it is a pointer to a can_filter_t struct that contains information about the CAN filter and its associated priority queue. The function uses this pointer to access the buckets and count the number of messages waiting in each bucket, returning the total count.
{
  uint32_t total = 0;
  for (uint32_t i = 0; i < CAN_FILTER_NUM_BUCKETS; i++)
    total += uxQueueMessagesWaitingFromISR(f->buckets[i]);
  return total;
}

// Puts a message in its bucket. When CAN_FILTER_CAPACITY is reached, the least important message is dropped first
//woken is a pointer to a variable of type BaseType_t that is used to indicate whether a higher-priority task was woken as a 
//result of the enqueue operation. If a higher-priority task was woken, the value pointed to by woken will be set to pdTRUE;
//otherwise, it will remain pdFALSE. This allows the calling code to determine if a context switch is needed after the ISR completes.
void CAN_Filter_Enqueue_From_ISR(can_filter_t *f, const can_rx_msg_t *msg, BaseType_t *woken)
{
  uint8_t bucket = CAN_Priority_To_Bucket(msg->header.priority); // Determine the appropriate bucket based on the message's priority

  if (CAN_Filter_Waiting_From_ISR(f) >= CAN_FILTER_CAPACITY) {
    can_rx_msg_t scratch;
    uint8_t dropped_bucket = 0;

    if (bucketed_pqueue_drop_lowest_from_isr(&f->pqueue, bucket, &scratch, &dropped_bucket) != RESULT_OK) {
      f->dropped[bucket]++;          /* the new message is the least important */
      return;
    }
    f->dropped[dropped_bucket]++; 
  }

  if (bucketed_pqueue_push_from_isr(&f->pqueue, bucket, msg, woken) != RESULT_OK)
    f->dropped[bucket]++;            /* should not happen, but never lose silently */

  //looks like the function counts 2 times the dropped messages, this is not true, there are 3 option, 1 least important message is dropped, 2 the new message is dropped, 3 oldest is dropped and for the new message the push fails thus also dropped the new message

}


void CAN_Filter_Log_Warnings(can_filter_t *filter)
{
  if (filter == NULL)
    return;

  for (uint32_t i = 0; i < CAN_FILTER_NUM_BUCKETS; i++) {
    uint32_t now = filter->dropped[i];
    if (now != filter->dropped_reported[i]) {
      LOGW(TAG, "Dropped %lu message(s) of priority bucket %lu (queue full)",
           (unsigned long)(now - filter->dropped_reported[i]), (unsigned long)i);
      filter->dropped_reported[i] = now;
    }
  }

  uint32_t lost = filter->hw_lost;
  if (lost != filter->hw_lost_reported) {
    LOGW(TAG, "RX FIFO0 overrun: %lu event(s), messages lost in hardware",
         (unsigned long)(lost - filter->hw_lost_reported));
    filter->hw_lost_reported = lost;
  }
}

/* Called by the HAL from the FDCANx_IT0 interrupt (overrides a weak function) */
void HAL_FDCAN_RxFifo0Callback(FDCAN_HandleTypeDef *hfdcan, uint32_t RxFifo0ITs)
{
  can_filter_t *f = s_filter;
  if (f == NULL || hfdcan != f->hfdcan)
    return;

  if ((RxFifo0ITs & FDCAN_IT_RX_FIFO0_MESSAGE_LOST) != 0U)
    f->hw_lost++;

  if ((RxFifo0ITs & FDCAN_IT_RX_FIFO0_NEW_MESSAGE) == 0U)
    return;

  BaseType_t woken = pdFALSE;

  while (HAL_FDCAN_GetRxFifoFillLevel(hfdcan, FDCAN_RX_FIFO0) > 0U) {
    FDCAN_RxHeaderTypeDef rx_header;
    can_rx_msg_t msg;

    if (HAL_FDCAN_GetRxMessage(hfdcan, FDCAN_RX_FIFO0, &rx_header, msg.data) != HAL_OK)
      break;

    CAN_Retrieve_Header_Info(&rx_header, &msg.header);
    msg.len = CAN_dlc_to_len(rx_header.DataLength);

    CAN_Filter_Enqueue_From_ISR(f, &msg, &woken);
  }

  portYIELD_FROM_ISR(woken);
}





 

