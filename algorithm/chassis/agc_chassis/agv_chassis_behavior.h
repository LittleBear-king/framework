/**
  ******************************************************************************
  * @file    agv_chassis_behavior.h
  * @author  
  * @version 
  * @date    
  * @brief   AGV底盘行为相关接口定义
  ******************************************************************************
  * @attention
  * 本文件定义了AGV底盘控制中常用的PID控制器接口、陀螺仪接口、舵轮模块接口等结构体和函数指针，
  * 采用面向对象的设计思想，便于模块化和扩展。
  ******************************************************************************
  */ 

#ifndef __AGV_CHASSIS_BEHAVIOR_H
#define __AGV_CHASSIS_BEHAVIOR_H

#include "stdint.h"

#ifdef __cplusplus
extern "C" {
#endif


/*------------------------- PID控制器接口前置声明 -------------------------------*/
typedef struct PIDController PIDController;

typedef struct SwerveModule SwerveModule;   // 前置声明


/*------------------------- PID控制器接口定义 -------------------------------*/

/**
 * @brief PID控制器虚表结构体，定义PID控制器的标准接口
 * 
 * 通过函数指针实现多态，支持不同PID算法的灵活扩展。
 */
typedef struct {
    /**
     * @brief 初始化PID控制器参数
     * @param pid       PID控制器实例指针
     * @param kp        比例系数
     * @param ki        积分系数
     * @param kd        微分系数
     */
    void (*init)(struct PIDController* pid, float kp, float ki, float kd);

    /**
     * @brief 计算PID输出
     * @param pid           PID控制器实例指针
     * @param setpoint      目标值
     * @param measurement   当前测量值
     * @return              PID输出结果
     */
    float (*calculate)(struct PIDController* pid, float setpoint, float measurement);

    /**
     * @brief 重置PID控制器内部状态（如积分项等）
     * @param pid   PID控制器实例指针
     */
    void (*reset)(struct PIDController* pid);
} PIDControllerVTable;

/**
 * @brief PID控制器主结构体
 * 
 * 通过vtable实现接口多态，data指针指向具体实现的数据结构。
 */
typedef struct PIDController {
    const PIDControllerVTable* vtable; /**< 指向PID控制器虚表，实现多态 */
    void* data;                       /**< 指向具体实现的数据结构（如PID参数和状态） */
} PIDController;

/*------------------------- 陀螺仪接口定义 -------------------------------*/

/**
 * @brief 陀螺仪接口结构体
 * 
 * 提供获取当前角度和角速度的标准接口，便于底盘姿态控制与纠偏。
 */
typedef struct {
    /**
     * @brief 获取当前角度（单位：度或弧度，取决于实现）
     * @return 当前角度
     */
    float (*get_angle)(void);

    /**
     * @brief 获取当前角速度（单位：度/秒或弧度/秒，取决于实现）
     * @return 当前角速度
     */
    float (*get_angular_rate)(void);
} GyroInterface;

/*------------------------- 车轮位置结构体定义 -------------------------------*/

/**
 * @brief 车轮（舵轮）在底盘坐标系下的位置
 */
typedef struct {
    float x; /**< 相对于底盘中心的X坐标，单位：米或毫米 */
    float y; /**< 相对于底盘中心的Y坐标，单位：米或毫米 */
} WheelPosition;

/*------------------------- 舵轮模块接口前置声明 -------------------------------*/

typedef struct SwerveModule SwerveModule;

/*------------------------- 舵轮模块接口定义 -------------------------------*/

/**
 * @brief 舵轮模块接口结构体，定义舵轮模块的标准操作
 * 
 * 通过函数指针实现对舵轮模块的控制和状态查询。
 */
typedef struct {
    /**
     * @brief 设置舵轮模块的目标速度和目标角度
     * @param module         舵轮模块实例指针
     * @param speed          目标线速度
     * @param angle          目标角度
     * @param angular_speed   目标角速度
     */
    void (*set_target)(SwerveModule* module, float speed, float angle);

    /**
     * @brief 获取舵轮模块的当前状态
     * @param module         舵轮模块实例指针
     * @param speed          指向存储当前线速度的变量的指针
     * @param angle          指向存储当前角度的变量的指针
     */
    void (*get_state)(SwerveModule* module, float* speed, float* angle);
} SwerveModuleVTable;

/**
 * @brief 舵轮模块主结构体
 * 
 * 包含舵轮模块的当前状态、目标状态及其名称等信息。
 */
struct SwerveModule {
    const SwerveModuleVTable* vtable; /**< 指向舵轮模块接口的指针，实现对舵轮模块的操作 */
    float current_speed;              /**< 当前线速度 */
    float current_angle;              /**< 当前角度 */
    float current_angular_speed;      /**< 当前角速度 */
    float target_angular_speed;       /**< 目标角速度 */
    float target_speed;               /**< 目标线速度 */
    float target_angle;               /**< 目标角度 */
    float correction;                 /**< 纠偏量 */
    const char* name;                 /**< 舵轮模块名称 */
};

/*------------------------- 运动学计算结构体定义 -------------------------------*/

/**
 * @brief 描述舵轮底盘的运动学信息
 */
typedef struct {
    WheelPosition* positions; /**< 舵轮在底盘坐标系下的位置数组 */
    uint8_t count;           /**< 舵轮数量 */
} SwerveKinematics;

/*------------------------- 底盘主控结构体定义 -------------------------------*/

/**
 * @brief 底盘主控结构体，包含对舵轮模块的管理及底盘运动控制所需的接口
 * 
 * 提供对底盘的驱动控制、舵轮模块状态获取等功能。
 */
typedef struct {
    SwerveModule** modules;    /**< 指向舵轮模块指针数组的指针 */
    uint8_t module_count;      /**< 舵轮模块数量 */
    SwerveKinematics* kinematics; /**< 舵轮底盘运动学信息 */
    PIDController* yaw_pid;     /**< 用于控制底盘偏航的PID控制器 */
    GyroInterface* gyro;       /**< 陀螺仪接口，用于获取底盘姿态信息 */
} SwerveChassis;

/*------------------------- 接口函数声明 -------------------------------*/

/**
 * @brief 设置舵轮模块的目标速度和目标角度
 * 
 * @param module         舵轮模块实例指针
 * @param speed          目标线速度
 * @param angle          目标角度
 */
void SwerveModule_set_target(SwerveModule* module, float speed, float angle);

/**
 * @brief 获取舵轮模块的当前状态
 * 
 * @param module         舵轮模块实例指针
 * @param speed          指向存储当前线速度的变量的指针
 * @param angle          指向存储当前角度的变量的指针
 */
void SwerveModule_get_state(SwerveModule* module, float* speed, float* angle);

/**
 * @brief 计算舵轮底盘的运动学参数
 * 
 * @param kin            舵轮底盘运动学信息结构体指针
 * @param vx             期望的底盘X轴速度
 * @param vy             期望的底盘Y轴速度
 * @param omega          期望的底盘角速度
 * @param speeds         指向存储各个舵轮目标速度的数组的指针
 * @param angles         指向存储各个舵轮目标角度的数组的指针
 * @param angular_speeds 指向存储各个舵轮目标角速度的数组的指针
 */
void SwerveKinematics_calculate(SwerveKinematics* kin, float vx, float vy, float omega, float* speeds, float* angles);

/**
 * @brief 驱动底盘，控制底盘按照期望的速度和角速度运动
 * 
 * @param chassis        底盘主控实例指针
 * @param vx             期望的底盘X轴速度
 * @param vy             期望的底盘Y轴速度
 * @param omega          期望的底盘角速度
 */
void SwerveChassis_drive(SwerveChassis* chassis, float vx, float vy, float omega);

/**
 * @brief 初始化舵轮模块
 * 
 * @param module         舵轮模块实例指针
 * @param name           舵轮模块名称
 */
void SwerveModule_init(SwerveModule* module, const char* name);

/**
 * @brief 设置舵轮模块的纠偏量
 * 
 * @param module         舵轮模块实例指针
 * @param correction     纠偏量
 */
void SwerveModule_set_correction(SwerveModule* module, float correction);

/**
 * @brief 获取舵轮模块的纠偏量
 * 
 * @param module         舵轮模块实例指针
 * @return               纠偏量
 */
float SwerveModule_get_correction(SwerveModule* module);


#ifdef __cplusplus
}
#endif



#endif

/****************** (C) COPYRIGHT 2024 EPOCH *****END OF FILE*************/

