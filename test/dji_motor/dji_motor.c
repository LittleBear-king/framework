#include "can_device.h"
#include "dji_motor_device.h"
#include "stm32_hal_can.h"
#include <stdio.h>

// 全局CAN设备和电机对象
CanDevice can1_device;
DjiMotorDevice* motor1;

// CAN接收回调
void can_rx_callback(const void* rx_header, const uint8_t* data, void* user_data)
{
    printf("CAN RX callback, data[0]=%02X\r\n", data[0]);
}

void test_dji_motor_can(void)
{
    // 1. 初始化CAN设备
    CanDevice_init(&can1_device, "can1", 1, 0x201);
    stm32_hal_can_device_register_ops(&can1_device);
    if (can1_device.ops.init) can1_device.ops.init(&can1_device);

    // 2. 注册CAN接收回调
    CanDevice_register_rx_callback(&can1_device, can_rx_callback, NULL);

    // 3. 创建并初始化电机对象
    motor1 = DjiMotorDevice_create("motor1");
    DjiMotor_bind_can(motor1, &can1_device);
    if (motor1->base.vtable->init) motor1->base.vtable->init((Device*)motor1);

    // 4. 发送数据测试（模拟给电机发控制指令）
    uint8_t tx_data[8] = {0x01,0x02,0x03,0x04,0x05,0x06,0x07,0x08};
    int ret = motor1->priv.can_dev->ops.send(motor1->priv.can_dev, tx_data, 8);
    if (ret == 0) {
        printf("[TEST] Motor CAN send success\n");
    } else {
        printf("[TEST] Motor CAN send failed, ret=%d\n", ret);
    }

    // 5. 读取数据测试（可选，实际项目中通常由回调处理）
    uint8_t rx_buf[8];
    int rx_len = motor1->base.vtable->read((Device*)motor1, rx_buf, sizeof(rx_buf));
    if (rx_len > 0) {
        printf("[TEST] Motor CAN read %d bytes, first=%02X\n", rx_len, rx_buf[0]);
    } else {
        printf("[TEST] Motor CAN read failed\n");
    }
}

// // 可用自动初始化宏注册到系统启动
// INIT_APP_EXPORT(test_dji_motor_can);
