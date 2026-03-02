#ifndef __STM32_HAL_CAN_PORT_H
#define __STM32_HAL_CAN_PORT_H

#include "can.h" // HAL库CAN类型

#ifdef __cplusplus
extern "C" {
#endif

int stm32_hal_can_init(int can_idx);
int stm32_hal_can_config_filter(int can_idx, CAN_FilterTypeDef* filter);
int stm32_hal_can_send(int can_idx, CAN_TxHeaderTypeDef* tx_header, uint8_t* data);
int stm32_hal_can_receive(int can_idx, CAN_RxHeaderTypeDef* rx_header, uint8_t* data, uint32_t fifo);

#ifdef __cplusplus
}
#endif

#endif