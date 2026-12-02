#ifndef CAN_Filter_H
#define CAN_Filter_H

#include <stdint.h>

#include "main.h"        /* HAL + FDCAN_HandleTypeDef */
#include "FreeRTOS.h"
#include "queue.h"
#include "task.h"
#include "result.h"
#include "bucketed_pqueue.h"
#include "CAN_Header.h"

/** Number of priority levels: Shutdown, Error, Warning, Info, Diagnostic. */
#define CAN_FILTER_NUM_BUCKETS 5U

/** Max number of waiting messages over ALL buckets together. When it is
 *  reached, the least important message is dropped (see CAN_Filter.c).
 *  Every bucket queue gets this depth, so a bucket itself never overflows.
 *  RAM use is about NUM_BUCKETS * CAPACITY * sizeof(can_rx_msg_t). */
#ifndef CAN_FILTER_CAPACITY
#define CAN_FILTER_CAPACITY 16U
#endif

#define CAN_MAX_PAYLOAD 64U

/** One received message as it is stored in the priority queue. */
typedef struct {
  CanHeaderInfo_t header;           /* priority, receiver, sender, message_type */
  uint8_t         len;              /* real number of data bytes (0..64)        */
  uint8_t         data[CAN_MAX_PAYLOAD];
} can_rx_msg_t;

/** State of the filter + priority queue of one FDCAN peripheral. */
typedef struct {
  FDCAN_HandleTypeDef *hfdcan;
  uint8_t              boardID;                        /* 0..15 */
  bucketed_pqueue_t    pqueue;
  QueueHandle_t        buckets[CAN_FILTER_NUM_BUCKETS];

  /* Statistics. Written in the ISR, read from tasks. */
  volatile uint32_t dropped[CAN_FILTER_NUM_BUCKETS];    /* per bucket           */
  volatile uint32_t dropped_reported[CAN_FILTER_NUM_BUCKETS];
  volatile uint32_t hw_lost;                            /* RX FIFO0 overrun     */
  volatile uint32_t hw_lost_reported;
} can_filter_t;

/**
 * Sets the hardware filter for this board, creates the 5 priority buckets and
 * starts the FDCAN peripheral.
 *
 * Hardware filter (2 extended filters, everything else is rejected):
 *   1. receiver field == board_id
 *   2. priority field == 0 (Shutdown), for every board
 *
 * Call this once per FDCAN, after MX_FDCANx_Init(). It may be called before
 * osKernelStart(). The callback HAL_FDCAN_RxFifo0Callback is provided by this
 * file; received messages end up in filter->pqueue.
 *
 * @param filter    The filter state to initialize. It is used in the callback.
 * @param hfdcan    The FDCAN peripheral to use.
 * @param boardID   The receiver ID of this board (0..15).
 * @param notifier  Task that gets a notification (bit = 1 << bucket) for each
 *                  message, or NULL.
 * @return RESULT_OK on success, otherwise an error code. The peripheral is not
 *         started if an error occurs.
 */


result_t CAN_Filter_Init(can_filter_t *filter, FDCAN_HandleTypeDef *hfdcan, uint8_t boardID, TaskHandle_t notifier);


/** Converts the 4 bit priority from the identifier to a bucket index.
 *  0 = Shutdown -> 4 (most important) ... Diagnostic -> 0 (least important). 
 *@param priority The 4-bit priority value.
 *@return The bucket index.
 */

uint8_t CAN_Priority_To_Bucket(uint8_t priority);

/** Logs (LOGW) any message drops since the last call. Call this from a task,
 *  never from an interrupt.
 * @param filter The filter state.
 * @return RESULT_OK on success, otherwise an error code.
 */
void CAN_Filter_Log_Warnings(can_filter_t *filter);

void CAN_Filter_Enqueue_From_ISR( can_filter_t *f, const can_rx_msg_t *msg, BaseType_t *woken);

#endif
