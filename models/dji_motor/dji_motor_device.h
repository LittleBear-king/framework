#ifndef __DJI_MOTOR_DEVICE_H
#define __DJI_MOTOR_DEVICE_H

#include "epoch_device.h"
#include "can_device.h"

#ifdef __cplusplus
extern "C" {
#endif

// ===================== 配置参数 =====================
#define MAX_CAN_NUM  2    // 支持的最大CAN总线数量
#define MAX_ID_NUM   8    // 支持的最大电机ID（1~8）
#define PROTO_NUM    3    // 支持三种协议类型：0-3508, 1-2006, 2-6020


typedef enum {
    DJI_MOTOR_CTRL_CURRENT = 1,
    DJI_MOTOR_CTRL_SPEED,
    DJI_MOTOR_CTRL_POSITION,
    DJI_MOTOR_CTRL_SINGLE_TURN_POSITION
} DjiMotorCtrlCmd;


typedef struct {
    // 电机测量数据
    uint16_t ecd;
    uint16_t last_ecd;
    int16_t  speed_rpm;
    int16_t  given_current;
    uint8_t  temperature;
    int32_t  total_angle;
    float    abs_angle_deg;   // 新增：绝对角度值，单位为度
} DjiMotor_Measure;

typedef struct {
    // 电机配置参数
    uint32_t can_id;
    uint8_t  type;           // 3508/2006/6020等
    float    gear_ratio;     // 减速比
    uint16_t encoder_cpr;    // 新增：编码器每圈脉冲数（圈数/分辨率）
    // 其他配置参数可扩展
} DjiMotor_Config;

typedef float (*DjiMotorPidFunc)(float ref, float feedback, void* ctx);

typedef enum {
    DJI_MOTOR_PROTOCOL_3508,
    DJI_MOTOR_PROTOCOL_6020,
    // ...可扩展其它型号
} DjiMotorProtocolType;

typedef struct {
    DjiMotor_Measure measure;
    DjiMotor_Config  config;
    CanDevice* can_dev; // 新增：指向CAN设备
    // 复用同一个PID函数指针
    DjiMotorPidFunc pid_func;
    void*           position_pid_ctx;
    void*           speed_pid_ctx;
    void*           current_pid_ctx;
    int16_t target_current; // 目标电流
    uint8_t can_id;         // 电机CAN ID（1~4）
    DjiMotorProtocolType protocol_type;
} DjiMotor_Private;

typedef struct {
    Device base;                // 以Device为基类
    DjiMotor_Private priv;      // 电机私有数据
    // 可扩展更多电机专属成员
} DjiMotorDevice;

DjiMotorDevice* DjiMotorDevice_create(const char* name);


#ifdef __cplusplus
}
#endif

#endif