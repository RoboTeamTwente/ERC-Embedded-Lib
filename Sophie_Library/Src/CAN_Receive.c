#include <string.h>
#include "logging.h"
#include "result.h"

#include "CAN_Receive.h"

#include <stdint.h>
#include <stddef.h>


static const char *TAG = "CAN_Receive";

#define CAN_MESSAGE_TYPE_MAX 0x1FFFFUL //we hebben de messege type 17 bits, dus de max is 0x1FFFF //UL samen is dus unsigned long

typedef struct {
  can_handler_t fn;          /* NULL = free slot */ //handler is the function that will be called when a message of the corresponding type is received, so the function
  void         *ctx;        /* pointer that is passed to the handler (may be NULL), the data of sorts */
  uint32_t      message_type;
} handler_entry_t; 

//we use handlers because we do not know what type of message we will receive, so we need to register handlers for each type of 
// message we want to handle. Each handler is associated with a message type and a context pointer that can be used to pass data
// to the handler. The handler_entry_t struct is used to store the handler function, context pointer, and message type for each 
// registered handler.

static handler_entry_t s_can_handlers[CAN_RECEIVE_MAX_HANDLERS];  /* all fn == NULL at start */
static TaskHandle_t    s_task = NULL;

static uint32_t s_unknown = 0;
static uint32_t s_unknown_last = 0;
static uint32_t s_unknown_reported = 0;
static uint32_t s_failed = 0;
static uint32_t s_failed_last = 0;
static uint32_t s_failed_reported = 0;


// it registers a handler for a specific message type. If a handler is already registered for that type, it returns an error. 
// If there are no free slots, it returns an error. It returns RESULT_OK on success.
result_t CAN_Receive_Register(uint32_t message_type, can_handler_t handler, void *ctx)  {
  if (handler == NULL || message_type > CAN_MESSAGE_TYPE_MAX)
    return RESULT_ERR_INVALID_ARG;

  result_t r = RESULT_ERR_NO_MEM;

  taskENTER_CRITICAL(); //so freertos is not interrupted while we are searching for a free slot
  int free_slot = -1; //no free slot found yet
  for (size_t i = 0; i < CAN_RECEIVE_MAX_HANDLERS; i++) {
    if (s_can_handlers[i].fn == NULL) {
      if (free_slot < 0)
        free_slot = (int)i; //first free slot found
    } else if (s_can_handlers[i].message_type == message_type) {
      r = RESULT_ERR_ALREADY_EXISTS;
      free_slot = -2; //mark that we found a duplicate, so we don't register the new handler
      break;
    }
  }
  if (free_slot >= 0) {
    s_can_handlers[free_slot].message_type = message_type;
    s_can_handlers[free_slot].ctx          = ctx;
    s_can_handlers[free_slot].fn           = handler;   /* last: marks the slot as used */
    r = RESULT_OK;
  }
  taskEXIT_CRITICAL();

  return r;
}

//matches the message type of the received message with the registered handlers and calls the corresponding handler function.
void CAN_Receive_Dispatch(const can_rx_msg_t *msg){ // looks up the handler by message_type
  if (msg == NULL)
    return;

  uint32_t      type = msg->header.message_type;
  can_handler_t fn   = NULL;
  void         *ctx  = NULL;

  taskENTER_CRITICAL();
  for (size_t i = 0; i < CAN_RECEIVE_MAX_HANDLERS; i++) {
    if (s_can_handlers[i].fn != NULL && s_can_handlers[i].message_type == type) {
      fn  = s_can_handlers[i].fn;
      ctx = s_can_handlers[i].ctx;
      break;
    }
  }
  taskEXIT_CRITICAL();

  if (fn == NULL) {                  /* unknown type: never execute, only count */
    s_unknown_last = type;
    s_unknown++;
    return;
  }

  if (fn(msg, ctx) != RESULT_OK) {
    s_failed_last = type;
    s_failed++;
  }
}

static void CAN_Receive_Log_Warnings(void)
{
  uint32_t unknown = s_unknown;
  if (unknown != s_unknown_reported) {
    LOGW(TAG, "%lu message(s) without handler, last type 0x%lX",
         (unsigned long)(unknown - s_unknown_reported), (unsigned long)s_unknown_last);
    s_unknown_reported = unknown;
  }

  uint32_t failed = s_failed;
  if (failed != s_failed_reported) {
    LOGW(TAG, "%lu handler(s) returned an error, last type 0x%lX",
         (unsigned long)(failed - s_failed_reported), (unsigned long)s_failed_last);
    s_failed_reported = failed;
  }
}

static void CAN_Receive_Task(void *arg)
{
  can_filter_t *filter = (can_filter_t *)arg;
  can_rx_msg_t  msg;
  uint32_t      bits;

  for (;;) {
    // Sleep until the ISR notifies us, or until the timeout. Timeout also catches messages that came in before the notifier was set. 
    (void)xTaskNotifyWait(0, 0xFFFFFFFFUL, &bits, pdMS_TO_TICKS(CAN_RECEIVE_WAIT_MS));
    // Empty the queue. pop gives the most important bucket first
    while (bucketed_pqueue_pop(&filter->pqueue, &msg) == RESULT_OK) //pop the message with the highest priority from the queue and store it in msg
      CAN_Receive_Dispatch(&msg);

    CAN_Filter_Log_Warnings(filter);
    CAN_Receive_Log_Warnings();
  }
}


//creates the receive task and links it to the filter's priority queue. It needs heap: about CAN_RECEIVE_TASK_STACK_WORDS * 4 bytes.
result_t CAN_Receive_Start(can_filter_t *filter) 
{
  if (filter == NULL) //checks for errors
    return RESULT_ERR_INVALID_ARG;
  if (filter->pqueue.num_buckets == 0U)
    return RESULT_ERR_NOT_INITIALIZED;
  if (s_task != NULL)
    return RESULT_ERR_ALREADY_EXISTS;

  UBaseType_t prio = CAN_RECEIVE_TASK_PRIORITY; //checks priority 
  if (prio >= configMAX_PRIORITIES)
    prio = configMAX_PRIORITIES - 1U;

  TaskHandle_t handle = NULL; //creates the task and links it to the filter's priority queue
  if (xTaskCreate(CAN_Receive_Task, "CAN_RX", CAN_RECEIVE_TASK_STACK_WORDS,
                  filter, prio, &handle) != pdPASS) {
    LOGE(TAG, "Not enough heap for the receive task");
    return RESULT_ERR_NO_MEM;
  }

  s_task = handle;

  /* From now on the ISR wakes the task for every pushed message */
  taskENTER_CRITICAL();
  filter->pqueue.notifier = handle;
  taskEXIT_CRITICAL();

  return RESULT_OK;
}

// /* Called by the HAL from the FDCANx_IT0 interrupt (overrides a weak function) */
// void HAL_FDCAN_RxFifo0Callback(FDCAN_HandleTypeDef *hfdcan, uint32_t RxFifo0ITs)
// {
//   can_filter_t *f = s_filter;
//   if (f == NULL || hfdcan != f->hfdcan)
//     return;

//   if ((RxFifo0ITs & FDCAN_IT_RX_FIFO0_MESSAGE_LOST) != 0U)
//     f->hw_lost++;

//   if ((RxFifo0ITs & FDCAN_IT_RX_FIFO0_NEW_MESSAGE) == 0U)
//     return;

//   BaseType_t woken = pdFALSE;

//   while (HAL_FDCAN_GetRxFifoFillLevel(hfdcan, FDCAN_RX_FIFO0) > 0U) {
//     FDCAN_RxHeaderTypeDef rx_header;
//     can_rx_msg_t msg;

//     if (HAL_FDCAN_GetRxMessage(hfdcan, FDCAN_RX_FIFO0, &rx_header, msg.data) != HAL_OK)
//       break;

//     CAN_Retrieve_Header_Info(&rx_header, &msg.header);
//     msg.len = CAN_dlc_to_len(rx_header.DataLength);

//     CAN_Filter_Enqueue_From_ISR(f, &msg, &woken);
//   }

//   portYIELD_FROM_ISR(woken);
// }