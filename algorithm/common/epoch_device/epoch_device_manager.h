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
#ifndef __EPOCH_DEVICE_MANAGER_H
#define __EPOCH_DEVICE_MANAGER_H

/* Includes ------------------------------------------------------------------*/
#include "stdint.h"
#include "epoch_device.h"

#ifndef DEVICE_DEBUG
#define DEVICE_DEBUG 0  // 默认关闭打印，1为开启
#endif

#if DEVICE_DEBUG
#include <stdio.h>
#define DEVICE_PRINTF(...) printf(__VA_ARGS__)
#else
#define DEVICE_PRINTF(...)
#endif



#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    EpochList list;
} DeviceManager;

void DeviceManager_init(DeviceManager* mgr);
int  DeviceManager_register(DeviceManager* mgr, Device* dev);
int  DeviceManager_unregister(DeviceManager* mgr, const char* name);
Device* DeviceManager_find(DeviceManager* mgr, const char* name);
void DeviceManager_list(DeviceManager* mgr);

/**
 * @brief 获取设备类型
 * 
 * @param dev 设备指针
 * @return DeviceType 设备类型
 */
static inline DeviceType Device_get_type(Device* dev) {
    return dev->info.type;
}

/**
 * @brief 获取设备状态
 * 
 * @param dev 设备指针
 * @return DeviceStatus 设备状态
 */
static inline DeviceStatus Device_get_status(Device* dev) {
    return dev->info.status;
}

/**
 * @brief 设置设备状态
 * 
 * @param dev 设备指针
 * @param status 设备状态
 */
static inline void Device_set_status(Device* dev, DeviceStatus status) {
    dev->info.status = status;
}

/**
 * @brief 获取设备信息
 * 
 * @param dev 设备指针
 * @return const DeviceInfo* 设备信息指针
 */
static inline const DeviceInfo* Device_get_info(Device* dev) {
    return &dev->info;
}

/**
 * @brief 设置设备信息
 * 
 * @param dev 设备指针
 * @param info 设备信息指针
 */
static inline void Device_set_info(Device* dev, const DeviceInfo* info) {
    dev->info = *info;
}

/**
 * @brief 遍历所有设备并执行回调
 * 
 * @param mgr 设备管理器指针
 * @param visitor 设备访问者回调函数
 * @param user 用户自定义参数
 */
typedef void (*DeviceVisitor)(Device* dev, void* user);

static inline void DeviceManager_foreach(DeviceManager* mgr, DeviceVisitor visitor, void* user) {
    EPOCH_LIST_FOREACH(&mgr->list, node) {
        Device* dev = (Device*)((char*)node - offsetof(Device, node));
        visitor(dev, user);
    }
}


#ifdef __cplusplus
}
#endif

#endif

/****************** (C) COPYRIGHT 2024 EPOCH *****END OF FILE*************/


