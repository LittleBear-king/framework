// epoch_device_async.h

#ifndef __EPOCH_DEVICE_ASYNC_H
#define __EPOCH_DEVICE_ASYNC_H

#include "epoch_device.h"
#include "epoch_async_queue.h"

typedef enum {
    DEVICE_ASYNC_OP_READ = 0,
    DEVICE_ASYNC_OP_WRITE,
    DEVICE_ASYNC_OP_IOCTL
} DeviceAsyncOpType;

typedef void (*DeviceAsyncCallback)(Device* dev, int result, void* user);

typedef struct {
    Device* dev;
    DeviceAsyncOpType op_type;
    void* buf;
    uint32_t len;
    int cmd;
    void* arg;
    DeviceAsyncCallback cb;
    void* user_data;
} DeviceAsyncRequest;

// 全局异步队列
extern EpochAsyncQueue g_device_async_queue;

// 提交异步请求
void DeviceAsync_submit(const DeviceAsyncRequest* req);

// 轮询处理异步请求（在主循环或专用线程中调用）
void DeviceAsync_poll(void);

#endif