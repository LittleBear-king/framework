#include "stm32_hal_can.h"
#include "can.h" // hcan1/hcan2定义
#include <string.h>

/**
 * @brief CAN端口初始化
 * @param can_idx  CAN通道号（1/2）
 * @return 0成功，-1失败
 */
int stm32_hal_can_init(int can_idx)
{
    CAN_HandleTypeDef* hcan = (can_idx == 2) ? &hcan2 : &hcan1;
    if (HAL_CAN_Init(hcan) != HAL_OK)
        return -1;
    if (HAL_CAN_Start(hcan) != HAL_OK)
        return -1;
    return 0;
}

/**
 * @brief 配置CAN过滤器
 * @param can_idx  CAN通道号（1/2）
 * @param filter   过滤器配置指针
 * @return 0成功，-1失败
 */
int stm32_hal_can_config_filter(int can_idx, CAN_FilterTypeDef* filter)
{
    CAN_HandleTypeDef* hcan = (can_idx == 2) ? &hcan2 : &hcan1;
    if (HAL_CAN_ConfigFilter(hcan, filter) != HAL_OK)
        return -1;
    return 0;
}

/**
 * @brief 发送CAN数据帧
 * @param can_idx  CAN通道号（1/2）
 * @param tx_header 发送帧头
 * @param data      数据指针
 * @return 0成功，-1失败
 */
int stm32_hal_can_send(int can_idx, CAN_TxHeaderTypeDef* tx_header, uint8_t* data)
{
    CAN_HandleTypeDef* hcan = (can_idx == 2) ? &hcan2 : &hcan1;
    uint32_t tx_mailbox;
    if (HAL_CAN_AddTxMessage(hcan, tx_header, data, &tx_mailbox) != HAL_OK)
        return -1;
    return 0;
}

/**
 * @brief 接收CAN数据帧（轮询方式）
 * @param can_idx  CAN通道号（1/2）
 * @param rx_header 接收帧头
 * @param data      数据指针
 * @param fifo      FIFO编号（0/1）
 * @return 0成功，-1失败
 */
int stm32_hal_can_receive(int can_idx, CAN_RxHeaderTypeDef* rx_header, uint8_t* data, uint32_t fifo)
{
    CAN_HandleTypeDef* hcan = (can_idx == 2) ? &hcan2 : &hcan1;
    if (HAL_CAN_GetRxFifoFillLevel(hcan, fifo) == 0)
        return -1;
    if (HAL_CAN_GetRxMessage(hcan, fifo, rx_header, data) != HAL_OK)
        return -1;
    return 0;
}


