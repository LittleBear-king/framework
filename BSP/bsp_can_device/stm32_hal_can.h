#ifndef __STM32_HAL_CAN_PORT_H
#define __STM32_HAL_CAN_PORT_H

#include "can.h" // HAL库CAN类型
#include "can_device.h" // 加上这句，确保CanDevice类型可见

#ifdef __cplusplus
extern "C" {
#endif

int stm32_hal_can_init(int can_idx, int rx_mode);
int stm32_hal_can_config_filter(int can_idx, CAN_FilterTypeDef* filter);
int stm32_hal_can_send(int can_idx, CAN_TxHeaderTypeDef* tx_header, uint8_t* data);
int stm32_hal_can_receive(int can_idx, CAN_RxHeaderTypeDef* rx_header, uint8_t* data, uint32_t fifo);

void stm32_hal_can_device_register_ops(CanDevice* dev);

#ifdef __cplusplus
}
#endif

#endif