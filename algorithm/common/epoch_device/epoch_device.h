/**
  ******************************************************************************
  * @file    
  * @author  
  * @version 
  * @date    
  * @brief   This file contains the headers of 
  ******************************************************************************
  * @attention
  *
  ******************************************************************************
  */ 

/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __EPOCH_DEVICE_H
#define __EPOCH_DEVICE_H

/* Includes ------------------------------------------------------------------*/
#include "epoch_list.h"
#include "stdint.h"

#ifdef __cplusplus
extern "C" {
#endif

// 事件类型
typedef enum {
    DEVICE_EVENT_NONE = 0,
    DEVICE_EVENT_REGISTERED,
    DEVICE_EVENT_UNREGISTERED,
    DEVICE_EVENT_ONLINE,
    DEVICE_EVENT_OFFLINE,
    DEVICE_EVENT_ERROR,
    DEVICE_EVENT_CUSTOM = 100,
} DeviceEventType;

// 事件回调类型
typedef struct Device Device;
typedef void (*DeviceEventCallback)(Device* dev, DeviceEventType event, void* user);

// 事件回调链表节点
typedef struct DeviceEventHandler {
    DeviceEventCallback callback;
    void* user_data;
    struct DeviceEventHandler* next;
} DeviceEventHandler;



typedef enum {
    DEVICE_TYPE_UNKNOWN = 0,
    DEVICE_TYPE_SENSOR,
    DEVICE_TYPE_ACTUATOR,
    DEVICE_TYPE_COMM,
    DEVICE_TYPE_STORAGE,
    DEVICE_TYPE_DISPLAY,
    DEVICE_TYPE_CUSTOM = 100,
} DeviceType;

typedef enum {
    DEVICE_STATUS_UNINIT = 0,
    DEVICE_STATUS_READY,
    DEVICE_STATUS_BUSY,
    DEVICE_STATUS_ERROR,
    DEVICE_STATUS_OFFLINE,
} DeviceStatus;

typedef struct {
    DeviceType type;
    DeviceStatus status;
    uint32_t vendor_id;
    uint32_t product_id;
    uint32_t version;
    // 可扩展更多属性
} DeviceInfo;

// 设备操作接口虚表
typedef struct {
    int  (*init)(Device* dev);
    int  (*read)(Device* dev, void* buf, uint32_t len);
    int  (*write)(Device* dev, const void* buf, uint32_t len);
    int  (*ioctl)(Device* dev, int cmd, void* arg);
    void (*deinit)(Device* dev);
} DeviceVTable;

// 设备对象
struct Device {
    EpochListNode node;           // 用于链表管理
    const DeviceVTable* vtable;
    void* data;                   // 指向具体实现的数据结构
    char  name[32];
    uint32_t id;
    DeviceInfo info;  // 新增：设备信息
    DeviceEventHandler* event_handlers; // 新增：事件处理链表头指针
};


#ifdef __cplusplus
}
#endif

#endif

/****************** (C) COPYRIGHT 2024 EPOCH *****END OF FILE*************/

