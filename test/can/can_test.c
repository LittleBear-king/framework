#include "can_device.h"
#include "stm32_hal_can.h"
#include <stdio.h>
#include "auto_init_port.h"
CanDevice  can2_device;
#if 0

CanDevice can1_device, can2_device;

void can_rx_callback(const void* rx_header, const uint8_t* data)
{
    printf("CAN RX callback, data[0]=%02X\r\n", data[0]);
}

void test_can_device(void)
{
    // 初始化设备
    CanDevice_init(&can1_device, "can1", 1, 0x123);
    CanDevice_init(&can2_device, "can2", 2, 0x124);

    // 注册底层ops
    stm32_hal_can_device_register_ops(&can1_device);
    stm32_hal_can_device_register_ops(&can2_device);

    // 注册回调
    CanDevice_register_rx_callback(&can1_device, can_rx_callback, NULL);
    // can1_device.rx_callback = can_rx_callback;
    // can2_device.rx_callback = can_rx_callback;

    // 初始化硬件
    if (can1_device.ops.init) can1_device.ops.init(&can1_device);
    if (can2_device.ops.init) can2_device.ops.init(&can2_device);

    // 发送数据
    uint8_t tx_data[8] = {1,2,3,4,5,6,7,8};
    if (can1_device.ops.send) {
        int ret = can1_device.ops.send(&can1_device, tx_data, 8);
        if (ret == 0) {
            printf("CAN1 send success\n");
        } else {
            printf("CAN1 send failed, ret=%d\n", ret);
        }
    }

//    // 读取数据
//    uint8_t rx_data[8];
//    uint8_t rx_len = 0;
//    if (can1_device.ops.recv) {
//        if (can1_device.ops.recv(&can1_device, rx_data, &rx_len) == 0) {
//            printf("CAN1 received %d bytes, first=%02X\n", rx_len, rx_data[0]);
//        }
//    }
}
// INIT_APP_EXPORT(test_can_device);

#endif