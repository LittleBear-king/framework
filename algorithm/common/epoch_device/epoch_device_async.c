// epoch_device_async.c

#include "epoch_device_async.h"
#include <stdlib.h>
#include <string.h>

/**
 * @brief 全局设备异步请求队列
 * 
 * 用于存放所有待处理的设备异步操作请求。
 */
EpochAsyncQueue g_device_async_queue;

/**
 * @brief 提交一个设备异步操作请求
 *
 * 该函数会将用户传入的异步请求结构体复制一份，并加入全局异步队列中，等待后续异步处理。
 *
 * @param req 指向待提交的异步请求结构体的指针
 */
void DeviceAsync_submit(const DeviceAsyncRequest* req) {
    DeviceAsyncRequest* new_req = (DeviceAsyncRequest*)malloc(sizeof(DeviceAsyncRequest));
    if (!new_req) return;
    memcpy(new_req, req, sizeof(DeviceAsyncRequest));
    EpochAsyncQueue_push(&g_device_async_queue, new_req);
}

/**
 * @brief 轮询处理设备异步操作队列
 *
 * 该函数会不断从全局异步队列中取出请求并执行相应的设备操作（读、写、ioctl），
 * 操作完成后通过回调函数通知用户，并释放请求结构体内存。
 * 
 * 通常应在主循环或专用线程中定期调用本函数，以实现设备操作的异步处理。
 */
void DeviceAsync_poll(void) {
    while (!EpochAsyncQueue_empty(&g_device_async_queue)) {
        DeviceAsyncRequest* req = (DeviceAsyncRequest*)EpochAsyncQueue_pop(&g_device_async_queue);
        int result = 0;
        // 检查请求和设备指针有效性
        if (!req || !req->dev || !req->dev->vtable) {
            if (req && req->cb) req->cb(req->dev, -1, req->user_data);
            free(req);
            continue;
        }
        // 根据操作类型执行相应的设备操作
        switch (req->op_type) {
            case DEVICE_ASYNC_OP_READ:
                result = req->dev->vtable->read(req->dev, req->buf, req->len);
                break;
            case DEVICE_ASYNC_OP_WRITE:
                result = req->dev->vtable->write(req->dev, req->buf, req->len);
                break;
            case DEVICE_ASYNC_OP_IOCTL:
                result = req->dev->vtable->ioctl(req->dev, req->cmd, req->arg);
                break;
            default:
                result = -1;
                break;
        }
        // 调用用户回调通知操作结果
        if (req->cb) req->cb(req->dev, result, req->user_data);
        free(req);
    }
}