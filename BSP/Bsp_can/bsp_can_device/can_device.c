#include "can_device.h"
#include <string.h>
#include <stdio.h>

/**
 * @brief CAN设备私有数据结构
 */
typedef struct {
    uint8_t tx_buf[8];
    uint8_t rx_buf[8];
    uint8_t rx_len;
    uint8_t tx_len;
    int     last_error;
} CanDevice_Private;

static CanDevice_Private can1_priv;

/**
 * @brief CAN设备操作函数声明
 */
static int can_device_init(Device* dev);
static int can_device_read(Device* dev, void* buf, uint32_t len);
static int can_device_write(Device* dev, const void* buf, uint32_t len);
static int can_device_ioctl(Device* dev, int cmd, void* arg);
static void can_device_deinit(Device* dev);

/**
 * @brief 默认CAN底层操作集（弱符号，可被外部覆盖）
 */
__attribute__((weak)) int default_can_init(void) { return -1; }
__attribute__((weak)) int default_can_send(const uint8_t* data, uint8_t len) { return -1; }
__attribute__((weak)) int default_can_recv(uint8_t* data, uint8_t* len) { return -1; }

/**
 * @brief CAN设备对象，继承Device并包含底层操作集
 */
CanDevice can1_device = {
    .base = {
        .node = {0},
        .vtable = NULL, // 稍后赋值
        .data = &can1_priv,
        .name = "can1",
        .id = 1,
        .info = {
            .type = DEVICE_TYPE_COMM,
            .status = DEVICE_STATUS_UNINIT,
            .vendor_id = 0x00,
            .product_id = 0x0001,
            .version = 0x0100,
        },
        .event_handlers = NULL,
    },
    .ops = {
        .init = default_can_init,
        .send = default_can_send,
        .recv = default_can_recv,
    },
    .last_error = 0,
};

/**
 * @brief 注册底层CAN操作集
 * @param candev 指向CanDevice结构体的指针
 * @param ops 指向CanDeviceOps结构体的指针
 */
void CanDevice_register_ops(CanDevice* candev, const CanDeviceOps* ops) {
    if (ops) {
        candev->ops = *ops;
    }
}

/**
 * @brief CAN设备初始化
 */
static int can_device_init(Device* dev) {
    CanDevice* can = (CanDevice*)dev;
    if (!can->ops.init) return -1;
    if (can->ops.init() != 0) {
        dev->info.status = DEVICE_STATUS_ERROR;
        return -1;
    }
    dev->info.status = DEVICE_STATUS_READY;
    Device_trigger_event(dev, DEVICE_EVENT_ONLINE);
    return 0;
}

/**
 * @brief CAN设备读操作
 */
static int can_device_read(Device* dev, void* buf, uint32_t len) {
    CanDevice* can = (CanDevice*)dev;
    CanDevice_Private* priv = (CanDevice_Private*)dev->data;
    if (!can->ops.recv) return -1;
    uint8_t rx_len = 0;
    if (can->ops.recv(priv->rx_buf, &rx_len) != 0) return -1;
    priv->rx_len = rx_len;
    if (len < rx_len) return -1;
    memcpy(buf, priv->rx_buf, rx_len);
    return rx_len;
}

/**
 * @brief CAN设备写操作
 */
static int can_device_write(Device* dev, const void* buf, uint32_t len) {
    CanDevice* can = (CanDevice*)dev;
    CanDevice_Private* priv = (CanDevice_Private*)dev->data;
    if (!can->ops.send) return -1;
    if (len > 8) len = 8;
    memcpy(priv->tx_buf, buf, len);
    priv->tx_len = len;
    if (can->ops.send(priv->tx_buf, priv->tx_len) != 0) return -1;
    return len;
}

/**
 * @brief CAN设备控制命令
 */
static int can_device_ioctl(Device* dev, int cmd, void* arg) {
    // 可扩展
    return 0;
}

/**
 * @brief CAN设备去初始化
 */
static void can_device_deinit(Device* dev) {
    dev->info.status = DEVICE_STATUS_UNINIT;
    Device_trigger_event(dev, DEVICE_EVENT_OFFLINE);
}

/**
 * @brief CAN设备操作表
 */
static const DeviceVTable can_vtable = {
    .init   = can_device_init,
    .read   = can_device_read,
    .write  = can_device_write,
    .ioctl  = can_device_ioctl,
    .deinit = can_device_deinit,
};

/**
 * @brief 初始化can1_device的vtable
 */
__attribute__((constructor))
static void can_device_vtable_init(void) {
    can1_device.base.vtable = &can_vtable;
}
