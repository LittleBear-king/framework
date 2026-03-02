#ifndef __CAN_DEVICE_H
#define __CAN_DEVICE_H

#include "epoch_device.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    int (*init)(void);
    int (*send)(const uint8_t* data, uint8_t len);
    int (*recv)(uint8_t* data, uint8_t* len);
} CanDeviceOps;

/**
 * @brief CAN设备结构体，继承自Device，并包含底层操作集
 */
typedef struct {
    Device base;                // 继承自Device
    CanDeviceOps ops;           // 底层操作集
    // 可扩展私有数据
    int last_error;
} CanDevice;

#ifdef __cplusplus
}
#endif

#endif