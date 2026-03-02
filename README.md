# Epoch 嵌入式机器人控制框架

基于 STM32F407 的模块化嵌入式机器人控制系统，采用面向对象思想（C语言 VTable 模式）构建统一设备抽象层，支持大疆电机多协议驱动、CAN 总线管理、AGV 底盘行为控制等功能。

---

## 目录结构

```
├── algorithm/
│   ├── chassis/
│   │   └── agc_chassis/         # AGV 底盘行为控制
│   └── common/
│       ├── data_structure/      # 通用数据结构
│       └── epoch_device/        # 核心设备抽象框架
├── BSP/
│   └── Bsp_can/                 # CAN 总线 BSP 适配层
├── Core/                        # STM32 HAL 初始化代码（CubeMX 生成）
├── models/
│   ├── can_device/              # CAN 设备驱动模型
│   └── dji_motor/               # 大疆电机设备驱动模型
├── platform/
│   └── auto_init_port.c/.h      # 平台自动初始化接口
└── test/                        # 功能测试模块
```

---

## 核心设计机制

### 1. 统一设备抽象层（Epoch Device）

所有设备均以 `Device` 结构体为基类，通过 **VTable（虚表）** 实现 C 语言面向对象多态：

```c
struct Device {
    EpochListNode node;            // 侵入式链表节点（用于设备管理）
    const DeviceVTable* vtable;    // 指向操作函数表，实现多态
    void* data;                    // 指向具体实现的私有数据
    char  name[32];
    DeviceInfo info;               // 设备类型、状态等元信息
    DeviceEventHandler* event_handlers; // 事件回调链表
};
```

**VTable 操作接口**统一定义 `init / read / write / ioctl / deinit` 五种操作，上层代码无需感知底层实现细节：

```c
typedef struct {
    int  (*init)(Device* dev);
    int  (*read)(Device* dev, void* buf, uint32_t len);
    int  (*write)(Device* dev, const void* buf, uint32_t len);
    int  (*ioctl)(Device* dev, int cmd, void* arg);
    void (*deinit)(Device* dev);
} DeviceVTable;
```

**设备状态机**：设备在 `UNINIT → READY → BUSY / ERROR / OFFLINE` 之间流转，状态变化会触发事件系统。

---

### 2. 侵入式链表管理（EpochList）

设备管理和电机管理均采用**侵入式链表**（`EpochListNode` 内嵌于对象结构体中），避免额外的指针包装，节省内存并提升缓存效率：

```
dji_motor_list
  ┌─────────────────┐     ┌─────────────────┐
  │ DjiMotorDevice  │---->│ DjiMotorDevice  │----> NULL
  │  base.node(*)   │     │  base.node(*)   │
  └─────────────────┘     └─────────────────┘
```

使用 `EPOCH_LIST_FOREACH` 宏遍历链表，统一执行同步、解析等操作。

---

### 3. 设备事件系统（Device Event）

采用**观察者模式**，设备状态变化时通过 `Device_trigger_event()` 向所有注册的回调函数广播事件：

| 事件类型 | 触发时机 |
|---|---|
| `DEVICE_EVENT_ONLINE` | 设备初始化成功 |
| `DEVICE_EVENT_OFFLINE` | 设备去初始化 |
| `DEVICE_EVENT_ERROR` | 设备发生错误 |
| `DEVICE_EVENT_CUSTOM` | 用户自定义事件（≥100） |

支持**设备级**和**全局级**两层事件分发（`DeviceEventDispatcher`），回调以链表方式挂载，可动态注册/注销。

---

### 4. CAN 设备驱动（CanDevice）

`CanDevice` 继承自 `Device`，通过 `CanDeviceOps` 操作集适配不同硬件实现（HAL / 自定义 BSP）：

```c
typedef struct {
    int (*init)(void* user);
    int (*send)(void* user, const uint8_t* data, uint8_t len);
    int (*recv)(void* user, uint8_t* data, uint8_t* len);
} CanDeviceOps;
```

**多接收回调机制**：`CanDevice` 内部维护一个 `rx_callback_list`，允许多个模块同时监听同一路 CAN 总线的接收数据，实现松耦合的数据分发。

支持三种接收模式：`POLL`（轮询）、`IT`（中断）、`DMA`。

---

### 5. 大疆电机驱动（DjiMotorDevice）

#### 5.1 三维映射表 — 高效 O(1) 查找

电机注册时写入全局三维数组，接收中断中可直接通过 `[can_idx][proto][id]` 定位电机对象，无需遍历链表：

```c
// dji_motor_map[CAN总线索引][协议类型][电机ID]
static DjiMotorDevice* dji_motor_map[MAX_CAN_NUM][PROTO_NUM][MAX_ID_NUM + 1];
```

| 维度 | 说明 | 范围 |
|---|---|---|
| `can_idx` | CAN 总线编号 | 0 ~ MAX_CAN_NUM-1 (默认2路) |
| `proto` | 协议类型 | 0:3508, 1:2006, 2:6020 |
| `id` | 电机 CAN ID | 1 ~ 8 |

#### 5.2 多协议支持

| 型号 | 减速比 | 编码器 CPR | 反馈 ID 范围 | 控制帧 ID |
|---|---|---|---|---|
| M3508 | 19.0 | 8192 | 0x205~0x20B | 0x200 / 0x1FF |
| M2006 | 36.0 | 8192 | 0x205~0x20B | 0x200 / 0x1FF |
| GM6020 | 1.0 | 8192 | 0x205~0x20C | 0x1FE / 0x2FE |

注册时根据 `type` 字段自动分配减速比和编码器分辨率，无需手动配置。

#### 5.3 串级 PID 控制

通过 `ioctl` 命令统一驱动三种控制模式，PID 函数以函数指针形式注入，实现算法与驱动解耦：

```
位置模式（POSITION）:
  ref → [位置PID] → 目标速度 → [速度PID] → 目标电流 → [电流PID] → 输出

速度模式（SPEED）:
  ref → [速度PID] → 目标电流 → [电流PID] → 输出

电流模式（CURRENT）:
  ref → [电流PID] → 输出

单圈位置模式（SINGLE_TURN）:
  ref → 最小旋转角计算 → [位置PID] → ... → 输出
```

单圈位置模式中通过 `normalize_angle()` + `calc_min_delta()` 计算最短路径旋转角度，避免跨圈抖动。

#### 5.4 组帧与同步（批量发送）

采用**批量组帧**机制，同一 CAN 总线同一协议下的 1~4 号和 5~8 号电机分别复用一帧 8 字节 CAN 报文，最大化总线利用效率：

```
tx_buf1 [cur1_H][cur1_L][cur2_H][cur2_L][cur3_H][cur3_L][cur4_H][cur4_L]
  → std_id = 0x1FF (3508/2006, ID 1~4) 或 0x1FE (6020, ID 1~4)

tx_buf2 [cur5_H][cur5_L][cur6_H][cur6_L][cur7_H][cur7_L][cur8_H][cur8_L]
  → std_id = 0x2FF (3508/2006, ID 5~8) 或 0x2FE (6020, ID 5~8)
```

`DjiMotor_sync_all_multi_can_fast()` 直接遍历三维映射表完成组帧，时间复杂度 O(MAX_CAN_NUM × PROTO_NUM × MAX_ID_NUM)，效率远优于链表遍历。

---

### 6. AGV 底盘行为控制

底盘模块采用接口驱动设计，通过 VTable 注入以下组件：

- **PIDController**：通用 PID 接口（`init / calculate / reset`），支持不同 PID 算法无缝替换
- **GyroInterface**：陀螺仪接口，提供角度/角速度获取，用于底盘姿态纠偏
- **SwerveModule**：舵轮模块接口，支持全向移动底盘的转向与驱动解耦控制

---

### 7. 设备异步队列（Epoch Device Async）

`epoch_device_async` 模块提供异步操作队列，允许将设备读写操作延迟到特定调度时机执行，适用于对实时性要求较低的任务（如日志、状态上报等），避免阻塞控制主循环。

---

### 8. 平台自动初始化（auto_init_port）

`platform/auto_init_port.c` 提供统一的平台级初始化入口，负责：
- CAN 总线硬件初始化（调用 HAL / BSP 层）
- 设备管理器初始化
- 各模型（电机、CAN 设备等）的初始化与注册

---

## 数据流示意

```
[CAN 中断 / 轮询接收]
        │
        ▼
DjiMotor_rx_parse_multi_can_fast(can_idx, std_id, data)
        │  通过 dji_motor_map[can_idx][proto][id] O(1) 定位电机
        ▼
DjiMotor_Measure 更新 (ecd / speed_rpm / given_current / abs_angle_deg)
        │
        ▼
[控制周期]
        │
        ├── Device_ioctl(motor, DJI_MOTOR_CTRL_SPEED, &ref)
        │         └── 串级 PID 计算 → target_current 写入 priv
        │
        ▼
DjiMotor_sync_all_multi_can_fast()
        │  遍历映射表组帧
        ▼
CanDevice.ops.send() → CAN 总线发送
```

---

## 快速上手

### 创建并注册一个 M3508 电机

```c
// 1. 创建电机对象
DjiMotorDevice* motor = DjiMotorDevice_create("motor_1");

// 2. 配置电机参数
motor->priv.config.type   = 0;    // M3508
motor->priv.config.can_id = 1;    // CAN ID = 1
motor->priv.can_id        = 1;

// 3. 绑定 CAN 设备
DjiMotor_bind_can(motor, &hcan1_device);

// 4. 绑定 PID 函数
DjiMotor_bind_pid(motor, my_pid_calculate, &my_pid_ctx);

// 5. 注册到映射表（can_idx = 0）
DjiMotorDevice_register(motor, 0);

// 6. 初始化
Device_init(&motor->base);
```

### 控制电机转速

```c
float target_rpm = 500.0f;
Device_ioctl(&motor->base, DJI_MOTOR_CTRL_SPEED, &target_rpm);
```

### 在控制周期中同步发送

```c
// 在定时器回调或主循环中调用
DjiMotor_sync_all_multi_can_fast();
```

---

## 硬件平台

| 项目 | 规格 |
|---|---|
| MCU | STM32F407ZGTx |
| 主频 | 168 MHz |
| CAN | 双路 CAN 2.0B |
| 开发工具 | Keil MDK-ARM |
| HAL 库 | STM32F4xx HAL |
