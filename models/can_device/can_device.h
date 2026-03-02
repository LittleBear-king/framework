#ifndef __CAN_DEVICE_H
#define __CAN_DEVICE_H

#include "epoch_device.h"
#include "epoch_list.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*CanRxCallback)(const void* rx_header, const uint8_t* data, void* user_data);



typedef enum {
    CAN_RX_MODE_POLL = 0,
    CAN_RX_MODE_IT,
    CAN_RX_MODE_DMA
} CanRxMode;

/* 底层操作集，便于适配不同硬件实现 */
typedef struct {
    int (*init)(void* user);
    int (*send)(void* user, const uint8_t* data, uint8_t len);
    int (*recv)(void* user, uint8_t* data, uint8_t* len);
} CanDeviceOps;


typedef struct {
    EpochListNode node;
    CanRxCallback callback;
    void* user_data;
} CanRxCallbackNode;


typedef struct {
    uint8_t tx_buf[8];
    uint8_t rx_buf[8];
    uint8_t rx_len;
    uint8_t tx_len;
    int     last_error;
} CanDevice_Private;

/**
 * @brief CAN设备结构体，继承自Device，并包含底层操作集
 */
typedef struct {
    Device base;
    CanDeviceOps ops;
    CanRxMode rx_mode;
    CanDevice_Private priv;
    EpochList rx_callback_list; // 多回调链表
    uint16_t std_id;            // CAN标准ID
    void* rx_header;            // 可选：保存最近一次接收头
    // ...其他需要的字段...
} CanDevice;



void CanDevice_init(CanDevice* dev, const char* name, uint8_t id, uint16_t std_id);
void CanDevice_register_rx_callback(CanDevice* dev, CanRxCallback cb, void* user_data);
void CanDevice_unregister_rx_callback(CanDevice* dev, CanRxCallback cb, void* user_data);

#ifdef __cplusplus
}
#endif

#endif