#ifndef CAN_Receive_H
#define CAN_Receive_H

#include <stdint.h>

#include "FreeRTOS.h"
#include "task.h"
#include "result.h"
#include "CAN_Filter.h"

/** Max number of message types that can be registered at the same time. */
#ifndef CAN_RECEIVE_MAX_HANDLERS
#define CAN_RECEIVE_MAX_HANDLERS 16U //amount of function you need voor your subsystem 
#endif

/** Stack of the receive task, in words (4 bytes). Handlers run on this stack. */
#ifndef CAN_RECEIVE_TASK_STACK_WORDS
#define CAN_RECEIVE_TASK_STACK_WORDS 512U
#endif

/** FreeRTOS priority of the receive task. Keep it above your normal tasks*/
#ifndef CAN_RECEIVE_TASK_PRIORITY
#define CAN_RECEIVE_TASK_PRIORITY ((configMAX_PRIORITIES) / 2U + 2U)
#endif

/** The task wakes up at least this often, even without a notification. */
#ifndef CAN_RECEIVE_WAIT_MS
#define CAN_RECEIVE_WAIT_MS 100U
#endif

/**
 * A handler is the function of your board that belongs to a message type.
 * It runs in the receive task. Keep it short: messages behind it have to wait.
 * Always check msg->len and the values in msg->data before you use them.
 * @param msg  The received message (header with sender/priority, len, data).
 * @param ctx  The pointer you gave at CAN_receive_register (may be NULL).
 */
typedef result_t (*can_handler_t)(const can_rx_msg_t *msg, void *ctx);

/**
 * Links a message type (0..0x1FFFF, the message_type field of the identifier)
 * to a handler. Can be called before or after CAN_receive_start.
    * @param message_type  The message type to register.
    * @param handler       The function to call when a message of this type is received.
    * @param ctx           A pointer that is passed to the handler (may be NULL).
    * @return RESULT_OK on success, otherwise an error code.
 */


result_t CAN_Receive_Register(uint32_t message_type, can_handler_t handler, void *ctx);

/**
 * Creates the receive task and links it to the filter's priority queue. 
 * Call once, after CAN_Filter_Init succeeded. 
 * The task takes the messages out of the queue (most important first), 
 * gives them to CAN_receive_dispatch, and logs dropped messages (CAN_filter_log_warnings).
 * It needs heap: about CAN_RECEIVE_TASK_STACK_WORDS * 4 bytes.
    * @param filter  The filter state that has the priority queue.
    * @return RESULT_OK on success, otherwise an error code.
 */

 // you can make a handler function through a function pointer, the function pointer is a variable that points to a function, 
 // and you can use it to call the function. The handler function should have the same signature as the can_handler_t type, which 
 // takes a const can_rx_msg_t *msg and a void *ctx as parameters and returns a result_t. You can also pass a context pointer to 
 // the handler function, which can be used to store any additional data that the handler needs. The context pointer is passed to 
 // the handler function when it is called, so you can use it to access any data that you need.
 // an example of a handler function that prints the message data to the console is shown below. It takes a const can_rx_msg_t *msg 
 // and a void *ctx as parameters, and returns a result_t. The function prints the message type, sender, priority, length, and 
 // data to the console using printf. It also returns RESULT_OK to indicate that the handler executed successfully.

 /**  static result_t on_<naam>(const can_rx_msg_t *msg, void *ctx)
      {
  * a) Check the message length 
  * b) Retrieve the data from msg->data and use it
  * c) chck the values
  * d) your code here, e.g. set a variable, call a function, etc. keep it short, the receive task has to wait for this function to finish before it can process the next message 
  *  return RESULT_OK;
   } */

result_t CAN_Receive_Start(can_filter_t *filter);

/**
 * Dispatches a received message to the registered handler. Called by the receive task.
 * If no handler is registered for the message type, it is counted as unknown.   
    * @param msg  The received message (header with sender/priority, len, data).
    * @return RESULT_OK if the handler was called, otherwise an error code.
 */
void CAN_Receive_Dispatch(const can_rx_msg_t *msg);

#endif
