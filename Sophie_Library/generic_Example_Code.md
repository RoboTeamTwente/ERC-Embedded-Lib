#include "main.h"
#include "cmsis_os.h"

#include "logging.h"        /* common: LOG_init, LOGI/LOGW/LOGE */
#include "result.h"         /* common: result_t, TRY, TRY_LOG */

#include "CAN_Safety.h"     /* FDCAN_Bandwidth */
#include "CAN_Filter.h"     /* CAN_Filter_Init */
#include "CAN_Receive.h"    /* CAN_receive_register / CAN_receive_start */
#include "CAN_Send.h"       /* CAN_send */

static const char *TAG = "app_can";

#define MY_BOARD_ID      <0..15>
#define MSG_<NAAM>       0x<TYPE>U        /* max 0x1FFFF */

static can_filter_t g_can_filter;         /* globaal of static, niet lokaal */

/* ---------- Handlers (één per berichttype dat je wilt ontvangen) ---------- */
static result_t on_<naam>(const can_rx_msg_t *msg, void *ctx)
{
  (void)ctx;
  if (msg->len < <MIN_LEN>)
    return RESULT_ERR_INVALID_ARG;
  /* msg->data / msg->header.sender / msg->header.priority gebruiken */
  return RESULT_OK;
}

/* ---------- CAN opstarten ---------- */
static result_t app_can_init(void)
{
  /* 1. Bitsnelheid instellen: moet vóór het starten van de peripheral */
  FDCAN_Bandwidth(&hfdcan1, <BITRATE>, <SAMPLE_POINT>);

  /* 2. Filter, queues en FDCAN starten. notifier = NULL, want
        CAN_receive_start zet die zelf. */
  TRY_LOG(CAN_Filter_Init(&g_can_filter, &hfdcan1, MY_BOARD_ID, NULL));

  /* 3. Handlers koppelen */
  TRY_LOG(CAN_receive_register(MSG_<NAAM>, on_<naam>, NULL)); 
            //Read as a single sentence: “When a message of type MSG_<naam> is received, call on_<naam> //de functie// and pass &motor1 as an argument.”
  /* ... meer handlers ... */

  /* 4. Receive-task maken en aan de queue koppelen */
  TRY_LOG(CAN_receive_start(&g_can_filter));

  return RESULT_OK;
}

/* ---------- Versturen (vanuit een task) ---------- */
static void send_example(void)
{
  uint8_t data[4] = { /* payload */ };

  result_t r = CAN_send(&hfdcan1,
                        CAN_PRIO_INFO,            /* priority */
                        <RECEIVER_ID>,            /* ontvangende board 0..15 */
                        MY_BOARD_ID,              /* jij als zender */
                        MSG_<NAAM>,               /* message type */
                        data, sizeof(data));
  if (r != RESULT_OK) {
    LOGW(TAG, "send failed: %s", result_to_short_str(r));
  }
}

int main(void)
{
  HAL_Init();
  SystemClock_Config();
  MX_GPIO_Init();
  MX_FDCAN1_Init();                 /* CubeMX */
  LOG_init(<ARG>);                  /* alleen eenmaal; arg hangt af van jouw logging */

  osKernelInitialize();
  /* eigen tasks aanmaken (die bijvoorbeeld send_example aanroepen) */

  if (app_can_init() != RESULT_OK) {
    Error_Handler();
  }

  osKernelStart();
  while (1) {}
}