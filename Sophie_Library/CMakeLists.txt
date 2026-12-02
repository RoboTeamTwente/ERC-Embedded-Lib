set(COMMON_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../common)

add_library(common_lib STATIC
    ${COMMON_DIR}/result/result.c
    ${COMMON_DIR}/logging/test/logging.c
    # ${COMMON_DIR}/kv_pool/kv_pool.c                =
    ${COMMON_DIR}/bucketed_pqueue/bucketed_pqueue.c  
)

target_include_directories(common_lib PUBLIC
    ${COMMON_DIR}/result
    ${COMMON_DIR}/logging/inc
    ${COMMON_DIR}/kv_pool
    ${COMMON_DIR}/bucketed_pqueue
    ${COMMON_DIR}/firmware_definitions
)

# bucketed_pqueue.h gebruikt FreeRTOS.h/queue.h: die include-paden en de HAL
# komen uit de CubeMX interface library.
target_link_libraries(common_lib PUBLIC stm32cubemx)

# De Sophie_library zelf
add_library(sophie_lib STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/Src/CAN_Header.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Src/CAN_Send.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Src/CAN_Filter.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Src/CAN_Receive.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Src/CAN_Safety.c
)

target_include_directories(sophie_lib PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/Inc
)

target_link_libraries(sophie_lib PUBLIC
    common_lib
    stm32cubemx
)
