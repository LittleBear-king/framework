/**
  ******************************************************************************
  * @file     agv_chassis_behavior.c
  * @author   Bear_King
  * @version  V1.0
  * @date     
  * @brief    舵轮底盘的算法实现文件
  ******************************************************************************
  * @attention
  * 本文件实现了舵轮底盘的核心算法，包括舵轮模块的目标设定、状态获取、
  * 运动学计算以及底盘整体驱动等功能。采用面向对象的设计思想，便于模块化和扩展。
  ******************************************************************************
  */ 

/* Includes -------------------------------------------------------------------*/
#include "agv_chassis_behavior.h"
#include <math.h>

/* Private typedef ------------------------------------------------------------*/
/* Private define -------------------------------------------------------------*/
#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif
/* Private macro --------------------------------------------------------------*/
/* Private variables ----------------------------------------------------------*/

/* Extern variables -----------------------------------------------------------*/
/* Extern function prototypes -------------------------------------------------*/
/* Private function prototypes ------------------------------------------------*/
/* Private functions ----------------------------------------------------------*/

/**
 * @brief 舵轮模块虚表常量，绑定set_target和get_state接口实现
 */
static const SwerveModuleVTable swerve_module_vtable = {
    SwerveModule_set_target,
    SwerveModule_get_state
};

/**
 * @brief 设置舵轮模块的目标速度、角度和角速度
 * 
 * 应用纠偏量，自动实现最小转角旋转逻辑，保证舵轮旋转路径最短。
 * 
 * @param module        舵轮模块实例指针
 * @param speed         目标线速度
 * @param angle         目标角度（度）
 */

void SwerveModule_set_target(SwerveModule* module, float speed, float angle) {
    // 计算最小转角，避免大角度旋转
    float delta_angle = fmodf(angle - module->current_angle + 180.0f, 360.0f) - 180.0f;
    if (fabsf(delta_angle) > 90.0f) {
        angle = fmodf(angle + 180.0f, 360.0f);
        speed = -speed;
    }
    module->current_speed = speed;
    module->current_angle = angle;
    // 角速度参数未用，可根据需求扩展
    // printf("%s: 速度=%.2f, 角度=%.2f\n", module->name, speed, angle);
}

/**
 * @brief 获取舵轮模块的当前速度和角度
 * 
 * @param module    舵轮模块实例指针
 * @param speed     当前线速度输出指针（可为NULL）
 * @param angle     当前角度输出指针（可为NULL）
 */
void SwerveModule_get_state(SwerveModule* module, float* speed, float* angle) {
    if (speed) *speed = module->current_speed;
    if (angle) *angle = module->current_angle;
}

/**
 * @brief 运动学计算，将底盘速度分解为各舵轮的速度和角度
 * 
 * 根据底盘中心速度（vx, vy）和角速度（omega），结合舵轮在底盘上的位置，
 * 计算每个舵轮的目标速度和目标角度。
 * 
 * @param kin      运动学结构体指针
 * @param vx       底盘中心x方向速度
 * @param vy       底盘中心y方向速度
 * @param omega    底盘角速度
 * @param speeds   输出，各舵轮目标速度数组
 * @param angles   输出，各舵轮目标角度数组
 */
void SwerveKinematics_calculate(SwerveKinematics* kin, float vx, float vy, float omega, float* speeds, float* angles) {
    for (uint8_t i = 0; i < kin->count; ++i) {
        float x = kin->positions[i].x;
        float y = kin->positions[i].y;
        float wheel_vx = vx - omega * y;
        float wheel_vy = vy + omega * x;
        speeds[i] = sqrtf(wheel_vx * wheel_vx + wheel_vy * wheel_vy);
        angles[i] = fmodf(atan2f(wheel_vy, wheel_vx) * 180.0f / (float)M_PI + 360.0f, 360.0f);
    }
}

/**
 * @brief 由各舵轮速度和角度反解底盘速度和角速度
 * @param kin      运动学结构体指针
 * @param speeds   各舵轮实际速度数组
 * @param angles   各舵轮实际角度数组
 * @param vx       输出：底盘中心x方向速度
 * @param vy       输出：底盘中心y方向速度
 * @param omega    输出：底盘角速度
 */
void SwerveKinematics_inverse(SwerveKinematics* kin, const float* speeds, const float* angles, float* vx, float* vy, float* omega)
{
    float sum_vx = 0.0f, sum_vy = 0.0f, sum_omega = 0.0f;
    for (uint8_t i = 0; i < kin->count; ++i) {
        float rad = angles[i] * (float)M_PI / 180.0f;
        float wheel_vx = speeds[i] * cosf(rad);
        float wheel_vy = speeds[i] * sinf(rad);
        sum_vx += wheel_vx;
        sum_vy += wheel_vy;
        // 逆解角速度分量
        sum_omega += (-wheel_vx * kin->positions[i].y + wheel_vy * kin->positions[i].x) /
                     (kin->positions[i].x * kin->positions[i].x + kin->positions[i].y * kin->positions[i].y + 1e-6f);
    }
    *vx = sum_vx / kin->count;
    *vy = sum_vy / kin->count;
    *omega = sum_omega / kin->count;
}

/**
 * @brief 底盘驱动函数，统一下发各舵轮目标
 * 
 * 根据期望底盘速度和角速度，计算并设置每个舵轮的目标速度和角度。
 * 
 * @param chassis  底盘主控结构体指针
 * @param vx       底盘中心x方向速度
 * @param vy       底盘中心y方向速度
 * @param omega    底盘角速度
 */
void SwerveChassis_drive(SwerveChassis* chassis, float vx, float vy, float omega) {
    float speeds[8] = {0}; // 假设最多8个舵轮
    float angles[8] = {0};
    SwerveKinematics_calculate(chassis->kinematics, vx, vy, omega, speeds, angles);
    for (uint8_t i = 0; i < chassis->module_count; ++i) {
        chassis->modules[i]->vtable->set_target(chassis->modules[i], speeds[i], angles[i]);
    }
}

/**
 * @brief 舵轮模块初始化函数
 * 
 * 初始化舵轮模块结构体，绑定虚表，设置初始速度和角度。
 * 
 * @param module   舵轮模块实例指针
 * @param name     舵轮模块名称（字符串指针）
 */
void SwerveModule_init(SwerveModule* module, const char* name) {
    module->vtable = &swerve_module_vtable;
    module->current_speed = 0.0f;
    module->current_angle = 0.0f;
    module->name = name;
}
                
/**
 * @brief 通过陀螺仪和PID修正底盘航向
 * 
 * 读取陀螺仪当前角度，计算期望航向与当前航向的误差，通过PID计算修正值，
 * 最后驱动底盘。
 * 
 * @param chassis  底盘主控结构体指针
 * @param vx       底盘中心x方向速度
 * @param vy       底盘中心y方向速度
 * @param target_yaw 期望航向角度
 * @param pid      PID控制器结构体指针
 * @param gyro     陀螺仪结构体指针
 */
void SwerveChassis_drive_with_yaw(SwerveChassis* chassis, float vx, float vy,  float omega, float target_yaw) {
    
    if(!chassis || !chassis->gyro || !chassis->yaw_pid) {
        // 错误处理：底盘或陀螺仪未初始化
        return;
    }

    if(omega != 0.0f) {
        // 如果有角速度，直接驱动底盘，不进行航向修正
        SwerveChassis_drive(chassis, vx, vy, omega);
        return;
    }
    else
    {
        // 如果没有角速度，进行航向修正
        float current_yaw = chassis->gyro->get_angle();
        float yaw_error = target_yaw - current_yaw;
        // 角度环绕处理
        if (yaw_error > 180.0f) yaw_error -= 360.0f;
        if (yaw_error < -180.0f) yaw_error += 360.0f;

        float omega_correction = chassis->yaw_pid->vtable->calculate(chassis->yaw_pid, 0.0f, yaw_error);

        // 将修正后的角速度应用到底盘驱动中
        if (omega_correction > 1.0f) omega_correction = 1.0f; // 限制最大角速度
        if (omega_correction < -1.0f) omega_correction = -1.0f; // 限制最小角速度
        omega = omega_correction;
        SwerveChassis_drive(chassis, vx, vy, omega); 
   }

}

/**
 * @brief 指令逆归一化，将归一化指令还原为实际物理量
 * @param norm_vx      归一化x方向速度（-1~1）
 * @param norm_vy      归一化y方向速度（-1~1）
 * @param norm_omega   归一化角速度（-1~1）
 * @param max_vx       最大x方向速度
 * @param max_vy       最大y方向速度
 * @param max_omega    最大角速度
 * @param vx           输出：实际x方向速度
 * @param vy           输出：实际y方向速度
 * @param omega        输出：实际角速度
 */
void Command_denormalize(float norm_vx, float norm_vy, float norm_omega,
                         float max_vx, float max_vy, float max_omega,
                         float* vx, float* vy, float* omega)
{
    *vx = norm_vx * max_vx;
    *vy = norm_vy * max_vy;
    *omega = norm_omega * max_omega;
}

/************************ (C) COPYRIGHT 2024 EPOCH *****END OF FILE****/
