#include "stm32_hal_can.h"
#include "can_device.h"
#include "can.h"
#include <string.h>

// stm32_hal_can.c
// 在头文件或编译选项中定义是否启用CAN1/CAN2设备
 #define USE_CAN1_DEVICE
 #define USE_CAN2_DEVICE

/**
 * @brief CAN端口初始化（带过滤器和接收模式）
 * @param can_idx  CAN通道号（1/2）
 * @param rx_mode  接收模式（0：轮询，1：中断，2：DMA）
 * @return 0成功，-1失败
 */
int stm32_hal_can_init(int can_idx, int rx_mode)
{
    CAN_HandleTypeDef* hcan = (can_idx == 2) ? &hcan2 : &hcan1;

//#ifndef MX_CAN1_Init
//    if (HAL_CAN_Init(hcan) != HAL_OK)
//        return -1;
//#endif

    // 默认过滤器配置，可根据需要修改参数
    CAN_FilterTypeDef filter;
    memset(&filter, 0, sizeof(filter));
    filter.FilterActivation = ENABLE;
    filter.FilterMode = CAN_FILTERMODE_IDMASK;
    filter.FilterScale = CAN_FILTERSCALE_32BIT;
    filter.FilterIdHigh = 0x0000;
    filter.FilterIdLow = 0x0000;
    filter.FilterMaskIdHigh = 0x0000;
    filter.FilterMaskIdLow = 0x0000;
    filter.FilterFIFOAssignment = CAN_RX_FIFO0;
    filter.FilterBank = (can_idx == 2) ? 14 : 0;
    if (can_idx == 2) filter.SlaveStartFilterBank = 14;

    if (HAL_CAN_ConfigFilter(hcan, &filter) != HAL_OK)
        return -1;

    if (HAL_CAN_Start(hcan) != HAL_OK)
        return -1;

    // 根据模式配置接收方式
    switch (rx_mode)
    {
    case 0: // 轮询
        HAL_CAN_DeactivateNotification(hcan, CAN_IT_RX_FIFO0_MSG_PENDING);
        break;
    case 1: // 中断
        HAL_CAN_ActivateNotification(hcan, CAN_IT_RX_FIFO0_MSG_PENDING);
        break;
    case 2: // DMA（如有支持，可扩展）
        // HAL_CAN_ActivateDMA...（伪代码）
        break;
    default:
        return -1;
    }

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

/**
 * @brief 设置CAN接收模式
 * @param can_idx  CAN通道号（1/2）
 * @param mode     接收模式（0：轮询，1：中断，2：DMA）
 * @return 0成功，-1失败
 */
int stm32_hal_can_set_rx_mode(int can_idx, int mode)
{
    CAN_HandleTypeDef* hcan = (can_idx == 2) ? &hcan2 : &hcan1;
    switch (mode)
    {
    case 0: // 轮询
        // 不使能中断
        HAL_CAN_DeactivateNotification(hcan, CAN_IT_RX_FIFO0_MSG_PENDING);
        break;
    case 1: // 中断
        HAL_CAN_ActivateNotification(hcan, CAN_IT_RX_FIFO0_MSG_PENDING);
        break;
    case 2: // DMA（如有支持，可扩展）
        // HAL_CAN_ActivateDMA...（伪代码）
        break;
    default:
        return -1;
    }
    return 0;
}

#ifdef USE_CAN1_DEVICE
extern CanDevice can1_device;
#endif
#ifdef USE_CAN2_DEVICE
extern CanDevice can2_device;
#endif

void HAL_CAN_RxFifo0MsgPendingCallback(CAN_HandleTypeDef *hcan)
{
    CAN_RxHeaderTypeDef rx_header;
    uint8_t rx_data[8];

    if (HAL_CAN_GetRxMessage(hcan, CAN_RX_FIFO0, &rx_header, rx_data) == HAL_OK)
    {
        CanDevice* dev = NULL;
#ifdef USE_CAN1_DEVICE
        if (hcan->Instance == CAN1)
            dev = &can1_device;
#endif
#ifdef USE_CAN2_DEVICE
        if (hcan->Instance == CAN2)
            dev = &can2_device;
#endif
        if (dev) {
            EPOCH_LIST_FOREACH(&dev->rx_callback_list, n) {
                CanRxCallbackNode* node = (CanRxCallbackNode*)n;
                node->callback(&rx_header, rx_data, node->user_data);
            }
        }
    }
}

/* 通用CAN底层操作函数 */
static int stm32_generic_can_init(void* user)
{
    CanDevice* dev = (CanDevice*)user;
    return stm32_hal_can_init(dev->base.id, dev->rx_mode);
}

static int stm32_generic_can_send(void* user, const uint8_t* data, uint8_t len)
{
    CanDevice* dev = (CanDevice*)user;
    CAN_TxHeaderTypeDef tx_header = {0};
    tx_header.DLC = len;
    tx_header.StdId = dev->std_id;
    tx_header.IDE = CAN_ID_STD;
    tx_header.RTR = CAN_RTR_DATA;
    return stm32_hal_can_send(dev->base.id, &tx_header, (uint8_t*)data);
}

static int stm32_generic_can_recv(void* user, uint8_t* data, uint8_t* len)
{
    CanDevice* dev = (CanDevice*)user;
    CAN_RxHeaderTypeDef rx_header;
    int ret = stm32_hal_can_receive(dev->base.id, &rx_header, data, CAN_RX_FIFO0);
    if (ret == 0 && len) *len = rx_header.DLC;
    dev->rx_header = NULL; // 如需保存rx_header可自行实现
    return ret;
}



/* 只注册ops，不做其它初始化 */
void stm32_hal_can_device_register_ops(CanDevice* dev)
{
    dev->ops.init = stm32_generic_can_init;
    dev->ops.send = stm32_generic_can_send;
    dev->ops.recv = stm32_generic_can_recv;
}



