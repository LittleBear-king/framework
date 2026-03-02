/**
  ******************************************************************************
  * @file     文件名.c
  * @author   作者名
  * @version  版本号
  * @date     完成时间
  * @brief    简单介绍
  ******************************************************************************
  * @attention
  * 注意事项
  *
  *
  * 
  ******************************************************************************
  */ 
/* Includes -------------------------------------------------------------------*/
#include "epoch_device_manager.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/* Private  typedef -----------------------------------------------------------*/
/* Private  define ------------------------------------------------------------*/
/* Private  macro -------------------------------------------------------------*/
/* Private  variables ---------------------------------------------------------*/

/* Extern   variables ---------------------------------------------------------*/
/* Extern   function prototypes -----------------------------------------------*/
/* Private  function prototypes -----------------------------------------------*/
/* Private  functions ---------------------------------------------------------*/


#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief  初始化设备管理器
 * @param  mgr 设备管理器指针
 * @retval 无
 * @note   初始化设备链表，节点计数清零
 */
void DeviceManager_init(DeviceManager* mgr) {
    EpochList_init(&mgr->list);
}

/**
 * @brief  注册设备到管理器
 * @param  mgr 设备管理器指针
 * @param  dev 设备指针
 * @retval 0 注册成功
 * @retval -1 注册失败（如设备重名）
 * @note   注册成功后会触发 DEVICE_EVENT_REGISTERED 和 DEVICE_EVENT_ONLINE 事件
 */
int DeviceManager_register(DeviceManager* mgr, Device* dev) {
    // 检查重名
    if (DeviceManager_find(mgr, dev->name)) return -1;
    EpochList_push_back(&mgr->list, &dev->node);
    Device_trigger_event(dev, DEVICE_EVENT_REGISTERED);
    Device_trigger_event(dev, DEVICE_EVENT_ONLINE);
    return 0;
}

/**
 * @brief  从管理器注销设备
 * @param  mgr 设备管理器指针
 * @param  name 设备名称
 * @retval 0 注销成功
 * @retval -1 未找到该设备
 * @note   注销时会触发 DEVICE_EVENT_OFFLINE 和 DEVICE_EVENT_UNREGISTERED 事件
 */
int DeviceManager_unregister(DeviceManager* mgr, const char* name) {
    EPOCH_LIST_FOREACH(&mgr->list, node) {
        Device* dev = (Device*)((char*)node - offsetof(Device, node));
        if (strcmp(dev->name, name) == 0) {
            Device_trigger_event(dev, DEVICE_EVENT_OFFLINE);
            Device_trigger_event(dev, DEVICE_EVENT_UNREGISTERED);
            EpochList_remove(&mgr->list, &dev->node);
            return 0;
        }
    }
    return -1;
}

/**
 * @brief  热插拔检测（可定时调用或由硬件中断触发）
 * @param  mgr 设备管理器指针
 * @param  probe 检测设备在线状态的回调函数，返回1表示在线，0表示离线
 * @retval 无
 * @note   状态变化时会自动触发 DEVICE_EVENT_ONLINE 或 DEVICE_EVENT_OFFLINE 事件
 */
void DeviceManager_hotplug(DeviceManager* mgr, int (*probe)(Device* dev)) {
    EPOCH_LIST_FOREACH(&mgr->list, node) {
        Device* dev = (Device*)((char*)node - offsetof(Device, node));
        int online = probe(dev);
        if (online && dev->info.status == DEVICE_STATUS_OFFLINE) {
            dev->info.status = DEVICE_STATUS_READY;
            Device_trigger_event(dev, DEVICE_EVENT_ONLINE);
        } else if (!online && dev->info.status != DEVICE_STATUS_OFFLINE) {
            dev->info.status = DEVICE_STATUS_OFFLINE;
            Device_trigger_event(dev, DEVICE_EVENT_OFFLINE);
        }
    }
}

/**
 * @brief  查找设备
 * @param  mgr 设备管理器指针
 * @param  name 设备名称
 * @retval 设备指针，未找到返回NULL
 */
Device* DeviceManager_find(DeviceManager* mgr, const char* name) {
    EPOCH_LIST_FOREACH(&mgr->list, node) {
        Device* dev = (Device*)((char*)node - offsetof(Device, node));
        if (strcmp(dev->name, name) == 0)
            return dev;
    }
    return NULL;
}

#ifdef __cplusplus
}
#endif

                
/************************ (C) COPYRIGHT 2024 EPOCH *****END OF FILE****/
