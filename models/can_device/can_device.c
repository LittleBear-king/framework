#include "can_device.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

// 声明全局 can_dev_list
EpochList can_dev_list = {0}; // 或 EPOCH_LIST_INIT(can_dev_list)

/* 通用vtable，只需一份 */

static int can_device_init(Device* dev)
{
    CanDevice* can = (CanDevice*)dev;
    if (!can->ops.init) return -1;
    if (can->ops.init(can) != 0) {
        dev->info.status = DEVICE_STATUS_ERROR;
        return -1;
    }
    dev->info.status = DEVICE_STATUS_READY;
    Device_trigger_event(dev, DEVICE_EVENT_ONLINE);
    return 0;
}

static int can_device_read(Device* dev, void* buf, uint32_t len)
{
    CanDevice* can = (CanDevice*)dev;
    if (!can->ops.recv) return -1;
    uint8_t rx_len = 0;
    if (can->ops.recv(can, can->priv.rx_buf, &rx_len) != 0) return -1;
    can->priv.rx_len = rx_len;
    if (len < rx_len) return -1;
    memcpy(buf, can->priv.rx_buf, rx_len);
    return rx_len;
}
static int can_device_write(Device* dev, const void* buf, uint32_t len)
{
    CanDevice* can = (CanDevice*)dev;
    if (!can->ops.send) return -1;
    if (len > 8) len = 8;
    memcpy(can->priv.tx_buf, buf, len);
    can->priv.tx_len = len;
    if (can->ops.send(can, can->priv.tx_buf, can->priv.tx_len) != 0) return -1;
    return len;
}
static int can_device_ioctl(Device* dev, int cmd, void* arg) { return 0; }
static void can_device_deinit(Device* dev)
{
    dev->info.status = DEVICE_STATUS_UNINIT;
    Device_trigger_event(dev, DEVICE_EVENT_OFFLINE);
}
static const DeviceVTable can_vtable = {
    .init   = can_device_init,
    .read   = can_device_read,
    .write  = can_device_write,
    .ioctl  = can_device_ioctl,
    .deinit = can_device_deinit,
};

/* 通用初始化函数 */
void CanDevice_init(CanDevice* dev, const char* name, uint8_t id, uint16_t std_id)
{
    memset(dev, 0, sizeof(CanDevice));

    strncpy(dev->base.name, name, sizeof(dev->base.name) - 1);
    dev->base.name[sizeof(dev->base.name) - 1] = '\0';    
    dev->base.vtable = &can_vtable;
    dev->base.id = id;

    dev->base.info.type = DEVICE_TYPE_COMM;
    dev->base.info.status = DEVICE_STATUS_UNINIT;
    dev->base.info.vendor_id = 0x00;
    dev->base.info.product_id = 0x0001;
    dev->base.info.version = 0x0100;

    dev->ops.init = NULL;
    dev->ops.send = NULL;
    dev->ops.recv = NULL;
    dev->rx_mode = CAN_RX_MODE_IT; // 默认轮询模式

    dev->std_id = std_id; // 每个设备可配置自己的CAN ID
    // priv 已清零
    EpochList_init(&dev->rx_callback_list); // 新增
}

void CanDevice_register_rx_callback(CanDevice* dev, CanRxCallback cb, void* user_data)
{
    CanRxCallbackNode* node = (CanRxCallbackNode*)malloc(sizeof(CanRxCallbackNode));
    node->callback = cb;
    node->user_data = user_data;
    EpochList_push_back(&dev->rx_callback_list, &node->node);
}

void CanDevice_unregister_rx_callback(CanDevice* dev, CanRxCallback cb, void* user_data)
{
    EPOCH_LIST_FOREACH(&dev->rx_callback_list, n) {
        CanRxCallbackNode* node = (CanRxCallbackNode*)n;
        if (node->callback == cb && node->user_data == user_data) {
            EpochList_remove(&dev->rx_callback_list, &node->node);
            free(node);
            break;
        }
    }
}

/**
 * @brief 通过索引获取全局 CAN 设备指针
 * @param idx CAN设备索引（0~N-1）
 * @return 对应的 CanDevice*，找不到返回 NULL
 */
CanDevice* get_can_dev_by_index(int idx)
{
    int i = 0;
    EPOCH_LIST_FOREACH(&can_dev_list, node) {
        if (i == idx) {
            return (CanDevice*)node;
        }
        i++;
    }
    return NULL;
}



