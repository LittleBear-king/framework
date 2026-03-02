// epoch_device_event.c

#include "epoch_device_event.h"
#include <stdlib.h>

/**
 * @brief 初始化事件分发中心
 *
 * 将事件分发中心的全局回调链表置为空。
 *
 * @param dispatcher 事件分发中心指针
 */
void DeviceEventDispatcher_init(DeviceEventDispatcher* dispatcher) {
    dispatcher->handlers = NULL;
}

/**
 * @brief 注册全局事件回调
 *
 * 向事件分发中心注册一个全局事件回调函数。回调会在所有设备事件分发时被调用。
 *
 * @param dispatcher 事件分发中心指针
 * @param cb         回调函数指针
 * @param user_data  用户自定义数据指针，将在回调时传回
 */
void DeviceEventDispatcher_register(DeviceEventDispatcher* dispatcher, DeviceEventCallback cb, void* user_data) {
    DeviceEventHandler* handler = (DeviceEventHandler*)malloc(sizeof(DeviceEventHandler));
    if (!handler) return;
    handler->callback = cb;
    handler->user_data = user_data;
    handler->next = dispatcher->handlers;
    dispatcher->handlers = handler;
}

/**
 * @brief 注销全局事件回调
 *
 * 从事件分发中心注销指定的全局事件回调函数。
 *
 * @param dispatcher 事件分发中心指针
 * @param cb         回调函数指针
 * @param user_data  用户自定义数据指针
 */
void DeviceEventDispatcher_unregister(DeviceEventDispatcher* dispatcher, DeviceEventCallback cb, void* user_data) {
    DeviceEventHandler **pp = &dispatcher->handlers, *cur;
    while ((cur = *pp)) {
        if (cur->callback == cb && cur->user_data == user_data) {
            *pp = cur->next;
            free(cur);
            return;
        }
        pp = &cur->next;
    }
}

/**
 * @brief 分发设备事件到全局和本地回调
 *
 * 依次调用全局事件回调链表和设备本地事件回调链表中的所有回调函数。
 *
 * @param dispatcher 事件分发中心指针
 * @param dev        触发事件的设备指针
 * @param event      事件类型
 */
void DeviceEventDispatcher_dispatch(DeviceEventDispatcher* dispatcher, Device* dev, DeviceEventType event) {
    // 先分发到全局
    DeviceEventHandler* handler = dispatcher->handlers;
    while (handler) {
        handler->callback(dev, event, handler->user_data);
        handler = handler->next;
    }
    // 再分发到设备本地
    handler = dev->event_handlers;
    while (handler) {
        handler->callback(dev, event, handler->user_data);
        handler = handler->next;
    }
}

/**
 * @brief 仅分发设备本地事件回调
 *
 * 依次调用设备本地事件回调链表中的所有回调函数。
 *
 * @param dev   触发事件的设备指针
 * @param event 事件类型
 */
void Device_trigger_event(Device* dev, DeviceEventType event) {
    DeviceEventHandler* handler = dev->event_handlers;
    while (handler) {
        handler->callback(dev, event, handler->user_data);
        handler = handler->next;
    }
}