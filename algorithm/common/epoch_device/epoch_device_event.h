#ifndef __EPOCH_DEVICE_EVENT_H
#define __EPOCH_DEVICE_EVENT_H

#include "epoch_device.h"

typedef struct DeviceEventDispatcher {
    DeviceEventHandler* handlers; // 全局事件回调链表
} DeviceEventDispatcher;

// 初始化事件分发中心
void DeviceEventDispatcher_init(DeviceEventDispatcher* dispatcher);

// 注册全局事件回调
void DeviceEventDispatcher_register(DeviceEventDispatcher* dispatcher, DeviceEventCallback cb, void* user_data);

// 注销全局事件回调
void DeviceEventDispatcher_unregister(DeviceEventDispatcher* dispatcher, DeviceEventCallback cb, void* user_data);

// 分发事件到全局和设备本地
void DeviceEventDispatcher_dispatch(DeviceEventDispatcher* dispatcher, Device* dev, DeviceEventType event);

void Device_trigger_event(Device* dev, DeviceEventType event);

#endif