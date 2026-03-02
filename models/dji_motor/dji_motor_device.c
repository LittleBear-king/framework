#include "epoch_device.h"
#include "dji_motor_device.h"
#include "epoch_list.h" // 确保包含链表头文件
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/**
 * @file dji_motor_device.c
 * @brief 大疆电机设备驱动实现，支持多路CAN和多协议高效管理
 *
 * 本文件实现了大疆电机的注册、组帧、解析、PID绑定等功能，兼容3508/2006/6020协议，
 * 支持多路CAN总线，采用三维映射表实现高效查找和组帧，适用于高性能嵌入式系统。
 */

// ===================== 全局电机映射表 =====================
/**
 * @brief 电机对象三维映射表
 *        dji_motor_map[can_idx][proto][id]
 *        can_idx: CAN总线索引（0~MAX_CAN_NUM-1）
 *        proto:   协议类型（0:3508/2006, 1:6020）
 *        id:      电机ID（1~8）
 */
static DjiMotorDevice* dji_motor_map[MAX_CAN_NUM][PROTO_NUM][MAX_ID_NUM + 1] = {0};

// ===================== 全局电机链表定义 =====================
/**
 * @brief 全局大疆电机链表，用于统一管理所有注册的电机对象
 */
EpochList dji_motor_list = {0}; // 或 EPOCH_LIST_INIT(dji_motor_list) 如果有宏定义


// ===================== 电机对象与PID绑定接口 =====================

/**
 * @brief 绑定CAN设备到电机对象
 * @param motor   电机对象指针
 * @param can_dev CAN设备指针
 */
void DjiMotor_bind_can(DjiMotorDevice* motor, CanDevice* can_dev) {
    if (motor)
        motor->priv.can_dev = can_dev;
}

/**
 * @brief 绑定PID控制函数和上下文到电机对象
 * @param motor 电机对象指针
 * @param func  PID函数指针
 * @param ctx   PID上下文指针
 */
void DjiMotor_bind_pid(DjiMotorDevice* motor, DjiMotorPidFunc func, void* ctx) {
    if (motor) {
        motor->priv.pid_func = func;
        motor->priv.position_pid_ctx = ctx; // 绑定位置环
        motor->priv.speed_pid_ctx    = ctx; // 绑定速度环
        motor->priv.current_pid_ctx  = ctx; // 绑定电流环
    }
}

// ===================== 设备操作表与实现 =====================

static int dji_motor_init(Device* dev);
static int dji_motor_read(Device* dev, void* buf, uint32_t len);
static int dji_motor_write(Device* dev, const void* buf, uint32_t len);
static int dji_motor_ioctl(Device* dev, int cmd, void* arg);
static void dji_motor_deinit(Device* dev);

/**
 * @brief 电机设备操作表
 */
static const DeviceVTable dji_motor_vtable = {
    .init   = dji_motor_init,
    .read   = dji_motor_read,
    .write  = dji_motor_write,
    .ioctl  = dji_motor_ioctl,
    .deinit = dji_motor_deinit,
};

/**
 * @brief 角度归一化到 [-180, 180)
 */
static float normalize_angle(float angle) {
    while (angle >= 180.0f) angle -= 360.0f;
    while (angle < -180.0f) angle += 360.0f;
    return angle;
}

/**
 * @brief 计算最小转动角度
 */
static float calc_min_delta(float target, float current) {
    float delta = normalize_angle(target) - normalize_angle(current);
    if (delta > 180.0f) delta -= 360.0f;
    if (delta < -180.0f) delta += 360.0f;
    return delta;
}

/**
 * @brief 电机初始化
 */
static int dji_motor_init(Device* dev) {
    DjiMotor_Private* priv = (DjiMotor_Private*)dev->data;
    memset(priv, 0, sizeof(DjiMotor_Private));
    dev->info.status = DEVICE_STATUS_READY;
    printf("[DJI Motor] Init OK\n");
    Device_trigger_event(dev, DEVICE_EVENT_ONLINE);
    return 0;
}

/**
 * @brief 电机读操作（读取测量数据）
 */
static int dji_motor_read(Device* dev, void* buf, uint32_t len) {
    DjiMotor_Private* priv = (DjiMotor_Private*)dev->data;
    if (priv->can_dev) {
        uint8_t rx_len = priv->can_dev->priv.rx_len;
        if (len < rx_len) return -1;
        memcpy(buf, priv->can_dev->priv.rx_buf, rx_len);
        return rx_len;
    }
    // 没有绑定CAN设备则返回本地measure
    if (len < sizeof(DjiMotor_Measure)) return -1;
    memcpy(buf, &priv->measure, sizeof(DjiMotor_Measure));
    return sizeof(DjiMotor_Measure);
}

/**
 * @brief 电机写操作（设置目标电流/角度等）
 */
static int dji_motor_write(Device* dev, const void* buf, uint32_t len) {
    DjiMotor_Private* priv = (DjiMotor_Private*)dev->data;
    if (len != sizeof(int16_t)) return -1;

    int16_t current = *(const int16_t*)buf;
    priv->target_current = current;

    // 不直接写 tx_buf，由统一调度函数组帧
    return 0;
}

/**
 * @brief 电机控制命令（ioctl）
 */
static int dji_motor_ioctl(Device* dev, int cmd, void* arg) {
    DjiMotor_Private* priv = (DjiMotor_Private*)dev->data;
    float ref = arg ? *(float*)arg : 0.0f;
    float target_speed = 0.0f;
    float target_current = 0.0f;
    float output = 0.0f;

    switch ((DjiMotorCtrlCmd)cmd) {
    case DJI_MOTOR_CTRL_POSITION:
        // 串级：位置→速度→电流
        target_speed   = priv->pid_func(ref, priv->measure.total_angle, priv->position_pid_ctx);
        target_current = priv->pid_func(target_speed, priv->measure.speed_rpm, priv->speed_pid_ctx);
        output         = priv->pid_func(target_current, priv->measure.given_current, priv->current_pid_ctx);
        dji_motor_write(dev, &output, sizeof(output));
        break;
    case DJI_MOTOR_CTRL_SPEED:
        // 速度→电流
        target_current = priv->pid_func(ref, priv->measure.speed_rpm, priv->speed_pid_ctx);
        output         = priv->pid_func(target_current, priv->measure.given_current, priv->current_pid_ctx);
        dji_motor_write(dev, &output, sizeof(output));
        break;
    case DJI_MOTOR_CTRL_CURRENT:
        // 电流环
        output = priv->pid_func(ref, priv->measure.given_current, priv->current_pid_ctx);
        dji_motor_write(dev, &output, sizeof(output));
        break;
    case DJI_MOTOR_CTRL_SINGLE_TURN_POSITION: {
        // 单圈位置模式
        float current_angle = normalize_angle(priv->measure.total_angle);
        float target_angle  = normalize_angle(ref);
        float delta         = calc_min_delta(target_angle, current_angle); // 最小转动
        // 用delta作为位置环输入
        target_speed   = priv->pid_func(delta, 0.0f, priv->position_pid_ctx);
        target_current = priv->pid_func(target_speed, priv->measure.speed_rpm, priv->speed_pid_ctx);
        output         = priv->pid_func(target_current, priv->measure.given_current, priv->current_pid_ctx);
        dji_motor_write(dev, &output, sizeof(output));
        break;
    }
    default:
        printf("[DJI Motor] Ioctl cmd=%d not supported\n", cmd);
        return -1;
    }
    return 0;
}

/**
 * @brief 电机去初始化
 */
static void dji_motor_deinit(Device* dev) {
    dev->info.status = DEVICE_STATUS_UNINIT;
    printf("[DJI Motor] Deinit\n");
    Device_trigger_event(dev, DEVICE_EVENT_OFFLINE);
}

// ===================== 电机对象创建与注册 =====================

/**
 * @brief 创建一个大疆电机对象
 * @param name 电机名称
 * @return 电机对象指针
 */
DjiMotorDevice* DjiMotorDevice_create(const char* name) {
    DjiMotorDevice* motor = (DjiMotorDevice*)malloc(sizeof(DjiMotorDevice));
    if (!motor) return NULL;
    memset(motor, 0, sizeof(DjiMotorDevice));
    strncpy(motor->base.name, name, sizeof(motor->base.name) - 1);
    motor->base.data = &motor->priv;
    motor->base.vtable = &dji_motor_vtable;
    // 自动注册到全局设备链表
    EpochList_push_back(&dji_motor_list, &motor->base.node);
    return motor;
}

/**
 * @brief 注册电机到映射表和链表
 * @param motor   电机对象指针
 * @param can_idx CAN总线索引（0~MAX_CAN_NUM-1）
 */
void DjiMotorDevice_register(DjiMotorDevice* motor, int can_idx) {
    // 根据电机类型自动分配减速比和编码器分辨率
    switch (motor->priv.config.type) {
        case 0: // 3508
            motor->priv.config.gear_ratio = 19.0f;
            motor->priv.config.encoder_cpr = 8192;
            break;
        case 1: // 2006
            motor->priv.config.gear_ratio = 36.0f;
            motor->priv.config.encoder_cpr = 8192;
            break;
        case 2: // 6020
            motor->priv.config.gear_ratio = 1.0f;
            motor->priv.config.encoder_cpr = 8192;
            break;
        default:
            motor->priv.config.gear_ratio = 1.0f;
            motor->priv.config.encoder_cpr = 8192;
            break;
    }

    int proto = 0;
    switch (motor->priv.config.type) {
        case 0: proto = 0; break; // 3508
        case 1: proto = 1; break; // 2006
        case 2: proto = 2; break; // 6020
        default: proto = 0; break;
    }
    int id = motor->priv.can_id;
    if (can_idx < MAX_CAN_NUM && id >= 1 && id <= MAX_ID_NUM)
        dji_motor_map[can_idx][proto][id] = motor;
    EpochList_push_back(&dji_motor_list, &motor->base.node);
}



// ===================== 电机组帧与同步 =====================

/**
 * @brief 高效多路CAN+多协议组帧并发送
 *        直接遍历映射表，无需链表遍历，效率高
 */
void DjiMotor_sync_all_multi_can_fast(void)
{
    for (int can_idx = 0; can_idx < MAX_CAN_NUM; ++can_idx) {
        CanDevice* can_dev = get_can_dev_by_index(can_idx); // 需用户实现
        if (!can_dev) continue;
        for (int proto = 0; proto < PROTO_NUM; ++proto) {
            uint8_t tx_buf1[8] = {0}, tx_buf2[8] = {0};
            uint32_t std_id1 = (proto == 1) ? 0x1FE : 0x1FF;
            uint32_t std_id2 = (proto == 1) ? 0x2FE : 0x2FF;
            for (int id = 1; id <= MAX_ID_NUM; ++id) {
                DjiMotorDevice* m = dji_motor_map[can_idx][proto][id];
                if (!m) continue;
                int16_t cur = m->priv.target_current;
                if (id >= 1 && id <= 4) {
                    int idx = (id - 1) * 2;
                    tx_buf1[idx]   = (cur >> 8) & 0xFF;
                    tx_buf1[idx+1] = cur & 0xFF;
                } else if (id >= 5 && id <= 8) {
                    int idx = (id - 5) * 2;
                    tx_buf2[idx]   = (cur >> 8) & 0xFF;
                    tx_buf2[idx+1] = cur & 0xFF;
                }
            }
            if (can_dev->ops.send) {
                can_dev->std_id = std_id1;
                can_dev->ops.send(can_dev, tx_buf1, 8);
                can_dev->std_id = std_id2;
                can_dev->ops.send(can_dev, tx_buf2, 8);
            }
        }
    }
}

// ===================== 电机反馈数据高效解析 =====================

/**
 * @brief 高效多路CAN+多协议反馈数据解析
 * @param can_dev   当前CAN设备指针
 * @param can_idx   CAN总线索引
 * @param std_id    CAN标准帧ID
 * @param data      数据区
 * @param len       数据长度
 */
void DjiMotor_rx_parse_multi_can_fast(CanDevice* can_dev, int can_idx, uint32_t std_id, const uint8_t* data, uint8_t len)
{
    if (len < 8 || !can_dev) return;
    int proto = 0, id = 0;
    if (std_id >= 0x205 && std_id <= 0x20B) { proto = 0; id = std_id - 0x204; }
    if (std_id >= 0x205 && std_id <= 0x20C) { proto = 1; id = std_id - 0x204; }
    if (id < 1 || id > MAX_ID_NUM) return;
    DjiMotorDevice* m = dji_motor_map[can_idx][proto][id];
    if (!m || m->priv.can_dev != can_dev) return;
    DjiMotor_Measure* meas = &m->priv.measure;
    meas->ecd           = (uint16_t)(data[0] << 8 | data[1]);
    meas->speed_rpm     = (int16_t) (data[2] << 8 | data[3]);
    meas->given_current = (int16_t) (data[4] << 8 | data[5]);
    meas->temperature   = data[6];

    // 计算绝对角度值，单位为度
    float encoder_cpr = (float)m->priv.config.encoder_cpr;
    float gear_ratio  = m->priv.config.gear_ratio;
    if (encoder_cpr > 0.0f && gear_ratio > 0.0f) {
        meas->abs_angle_deg = (meas->ecd / encoder_cpr * 360.0f;
        // 可选：归一化到[0,360)
        if (meas->abs_angle_deg >= 360.0f) meas->abs_angle_deg -= 360.0f;
        if (meas->abs_angle_deg < 0.0f)    meas->abs_angle_deg += 360.0f;
    } else {
        meas->abs_angle_deg = 0.0f;
    }
}

// ===================== 其它辅助函数实现（如to_rpm等） =====================

/**
 * @brief 编码器增量转为转速(rpm)
 */
static float to_rpm(float raw_speed, float encoder_resolution, float gear_ratio, float sample_period) {
    float rev_per_sample = raw_speed / encoder_resolution / gear_ratio;
    float rpm = rev_per_sample * (60.0f / sample_period);
    return rpm;
}

/**
 * @brief 编码器位置转为角度并归一化
 */
static float to_angle_deg(float raw_pos, float encoder_resolution, float gear_ratio) {
    float angle = (raw_pos / encoder_resolution / gear_ratio) * 360.0f;
    return normalize_angle(angle);
}

void DjiMotor_can_sync(CanDevice* can_dev)
{
    if (can_dev && can_dev->ops.send)
        can_dev->ops.send(can_dev, can_dev->priv.tx_buf, 8);
}

void DjiMotorDevice_register(DjiMotorDevice* motor, int can_idx) {
    // 根据电机类型自动分配减速比和编码器分辨率
    switch (motor->priv.config.type) {
        case 0: // 3508
            motor->priv.config.gear_ratio = 19.0f;
            motor->priv.config.encoder_cpr = 8192;
            break;
        case 1: // 2006
            motor->priv.config.gear_ratio = 36.0f;
            motor->priv.config.encoder_cpr = 8192;
            break;
        case 2: // 6020
            motor->priv.config.gear_ratio = 1.0f;
            motor->priv.config.encoder_cpr = 8192;
            break;
        default:
            motor->priv.config.gear_ratio = 1.0f;
            motor->priv.config.encoder_cpr = 8192;
            break;
    }

    int proto = 0;
    switch (motor->priv.config.type) {
        case 0: proto = 0; break; // 3508
        case 1: proto = 1; break; // 2006
        case 2: proto = 2; break; // 6020
        default: proto = 0; break;
    }
    int id = motor->priv.can_id;
    if (can_idx < MAX_CAN_NUM && id >= 1 && id <= MAX_ID_NUM)
        dji_motor_map[can_idx][proto][id] = motor;
    EpochList_push_back(&dji_motor_list, &motor->base.node);
}


void DjiMotor_can_sync_all(CanDevice* can_dev)
{
    uint8_t tx_buf1[8] = {0}; // 3508/2006: ID 1~4, 6020: ID 1~4
    uint8_t tx_buf2[8] = {0}; // 3508/2006: ID 5~8, 6020: ID 5~8
    uint32_t std_id1 = 0, std_id2 = 0;

    // 默认按3508协议
    std_id1 = 0x1FF;
    std_id2 = 0x2FF;

    // 遍历所有电机，按协议类型组帧
    EPOCH_LIST_FOREACH(&dji_motor_list, node) {
        Device* dev = (Device*)node;
        if (dev->vtable == &dji_motor_vtable) {
            DjiMotorDevice* m = (DjiMotorDevice*)dev;
            uint8_t id = m->priv.can_id;
            int16_t cur = m->priv.target_current;

            if (m->priv.protocol_type == DJI_MOTOR_PROTOCOL_6020) {
                std_id1 = 0x1FE;
                std_id2 = 0x2FE;
            } else {
                std_id1 = 0x1FF;
                std_id2 = 0x2FF;
            }

            if (id >= 1 && id <= 4) {
                int idx = (id - 1) * 2;
                tx_buf1[idx]   = (cur >> 8) & 0xFF;
                tx_buf1[idx+1] = cur & 0xFF;
            } else if (id >= 5 && id <= 8) {
                int idx = (id - 5) * 2;
                tx_buf2[idx]   = (cur >> 8) & 0xFF;
                tx_buf2[idx+1] = cur & 0xFF;
            }
        }
    }
    if (can_dev && can_dev->ops.send) {
        can_dev->std_id = std_id1;
        can_dev->ops.send(can_dev, tx_buf1, 8);
        can_dev->std_id = std_id2;
        can_dev->ops.send(can_dev, tx_buf2, 8);
    }
}

// 解析CAN接收数据并更新对应电机对象的测量值
void DjiMotor_can_rx_parse(uint32_t std_id, const uint8_t* data, uint8_t len)
{
    if (len < 8) return;

    EPOCH_LIST_FOREACH(&dji_motor_list, node) {
        Device* dev = (Device*)node;
        if (dev->vtable == &dji_motor_vtable) {
            DjiMotorDevice* m = (DjiMotorDevice*)dev;
            uint8_t can_id = 0;
            if (m->priv.protocol_type == DJI_MOTOR_PROTOCOL_6020) {
                if (std_id < 0x205 || std_id > 0x20C) continue;
                can_id = std_id - 0x204;
            } else {
                if (std_id < 0x205 || std_id > 0x20B) continue;
                can_id = std_id - 0x204;
            }
            if (m->priv.can_id == can_id) {
                DjiMotor_Measure* meas = &m->priv.measure;
                meas->ecd           = (uint16_t)(data[0] << 8 | data[1]);
                meas->speed_rpm     = (int16_t) (data[2] << 8 | data[3]);
                meas->given_current = (int16_t) (data[4] << 8 | data[5]);
                meas->temperature   = data[6];
                break;
            }
        }
    }
}

/**
 * @brief 多路CAN+多协议兼容的大疆电机反馈数据解析
 * @param can_dev   当前接收帧所属的CAN设备指针
 * @param std_id    CAN标准帧ID
 * @param data      数据区
 * @param len       数据长度
 */
void DjiMotor_rx_parse_multi_can(CanDevice* can_dev, uint32_t std_id, const uint8_t* data, uint8_t len)
{
    if (len < 8 || !can_dev) return;

    // 3508/2006反馈ID: 0x205~0x20B，6020反馈ID: 0x205~0x20C
    uint8_t can_id_3508 = 0, can_id_6020 = 0;
    if (std_id >= 0x205 && std_id <= 0x20B)
        can_id_3508 = std_id - 0x204; // 1~7
    if (std_id >= 0x205 && std_id <= 0x20C)
        can_id_6020 = std_id - 0x204; // 1~8

    EPOCH_LIST_FOREACH(&dji_motor_list, node) {
        DjiMotorDevice* m = (DjiMotorDevice*)node;
        // 只处理属于当前can_dev的电机
        if (m->priv.can_dev != can_dev) continue;

        // 匹配协议和ID
        if (m->priv.protocol_type == DJI_MOTOR_PROTOCOL_6020) {
            if (can_id_6020 == 0 || m->priv.can_id != can_id_6020) continue;
        } else {
            if (can_id_3508 == 0 || m->priv.can_id != can_id_3508) continue;
        }

        // 解析数据
        DjiMotor_Measure* meas = &m->priv.measure;
        meas->ecd           = (uint16_t)(data[0] << 8 | data[1]);
        meas->speed_rpm     = (int16_t) (data[2] << 8 | data[3]);
        meas->given_current = (int16_t) (data[4] << 8 | data[5]);
        meas->temperature   = data[6];
        // data[7] 预留
        break; // 一个报文只会命中一个电机
    }
}

void DjiMotor_sync_all_multi_can(void)
{
    // 假设有全局 can_dev_list，遍历所有 can_dev
    EPOCH_LIST_FOREACH(&can_dev_list, can_node) {
        CanDevice* can_dev = (CanDevice*)can_node;

        // 对每种协议分别组帧
        for (int proto = 0; proto < 2; ++proto) { // 0:3508, 1:6020
            uint8_t tx_buf1[8] = {0};
            uint8_t tx_buf2[8] = {0};
            uint32_t std_id1 = (proto == 1) ? 0x1FE : 0x1FF;
            uint32_t std_id2 = (proto == 1) ? 0x2FE : 0x2FF;

            // 遍历所有电机，筛选属于当前 can_dev 且协议匹配的
            EPOCH_LIST_FOREACH(&dji_motor_list, node) {
                DjiMotorDevice* m = (DjiMotorDevice*)node;
                if (m->priv.can_dev != can_dev) continue;
                if ((proto == 1 && m->priv.protocol_type != DJI_MOTOR_PROTOCOL_6020) ||
                    (proto == 0 && m->priv.protocol_type == DJI_MOTOR_PROTOCOL_6020)) continue;

                uint8_t id = m->priv.can_id;
                int16_t cur = m->priv.target_current;
                if (id >= 1 && id <= 4) {
                    int idx = (id - 1) * 2;
                    tx_buf1[idx]   = (cur >> 8) & 0xFF;
                    tx_buf1[idx+1] = cur & 0xFF;
                } else if (id >= 5 && id <= 8) {
                    int idx = (id - 5) * 2;
                    tx_buf2[idx]   = (cur >> 8) & 0xFF;
                    tx_buf2[idx+1] = cur & 0xFF;
                }
            }
            // 只要有电机填充了数据就发送
            if (can_dev->ops.send) {
                can_dev->std_id = std_id1;
                can_dev->ops.send(can_dev, tx_buf1, 8);
                can_dev->std_id = std_id2;
                can_dev->ops.send(can_dev, tx_buf2, 8);
            }
        }
    }
}



