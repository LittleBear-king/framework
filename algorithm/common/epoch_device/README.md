## 设备实现
```
#include "epoch_device.h"
#include <stdio.h>

typedef struct {
    int state;
} ExampleDeviceData;

int example_init(Device* dev) {
    ExampleDeviceData* data = (ExampleDeviceData*)dev->data;
    data->state = 1;
    printf("%s initialized\n", dev->name);
    return 0;
}
int example_read(Device* dev, void* buf, uint32_t len) {
    printf("%s read\n", dev->name);
    return 0;
}
int example_write(Device* dev, const void* buf, uint32_t len) {
    printf("%s write\n", dev->name);
    return 0;
}
int example_ioctl(Device* dev, int cmd, void* arg) {
    printf("%s ioctl\n", dev->name);
    return 0;
}
void example_deinit(Device* dev) {
    printf("%s deinit\n", dev->name);
}

static const DeviceVTable example_vtable = {
    example_init, example_read, example_write, example_ioctl, example_deinit
};

ExampleDeviceData example_data;
Device example_device = {
    .node = {NULL, NULL},
    .vtable = &example_vtable,
    .data = &example_data,
    .name = "example",
    .id = 1
};
```

## 使用示例
```
#include "epoch_device_manager.h"
#include "epoch_device.h"

// 外部声明
extern Device example_device;

int main(void) {
    DeviceManager mgr;
    DeviceManager_init(&mgr);

    DeviceManager_register(&mgr, &example_device);

    Device* dev = DeviceManager_find(&mgr, "example");
    if (dev) {
        dev->vtable->init(dev);
        dev->vtable->read(dev, NULL, 0);
        dev->vtable->write(dev, NULL, 0);
        dev->vtable->deinit(dev);
    }

    DeviceManager_list(&mgr);
    DeviceManager_unregister(&mgr, "example");
    DeviceManager_list(&mgr);

    return 0;
}

#include "epoch_device_manager.h"
#include <stdio.h>

void on_device_event(Device* dev, DeviceEventType event, void* user) {
    switch(event) {
        case DEVICE_EVENT_REGISTERED:   printf("%s registered\n", dev->name); break;
        case DEVICE_EVENT_UNREGISTERED: printf("%s unregistered\n", dev->name); break;
        case DEVICE_EVENT_ONLINE:       printf("%s online\n", dev->name); break;
        case DEVICE_EVENT_OFFLINE:      printf("%s offline\n", dev->name); break;
        case DEVICE_EVENT_ERROR:        printf("%s error\n", dev->name); break;
        default: break;
    }
}

int main(void) {
    DeviceManager mgr;
    DeviceManager_init(&mgr);

    extern Device example_device;
    Device_register_event(&example_device, on_device_event, NULL);

    DeviceManager_register(&mgr, &example_device);
    DeviceManager_unregister(&mgr, "example");

    // 热插拔检测示例
    // int probe(Device* dev) { ... return 1(在线)/0(离线); }
    // DeviceManager_hotplug(&mgr, probe);

    return 0;
}

```

## 异步处理
```
#include "epoch_device_async.h"
#include <stdio.h>

void my_async_cb(Device* dev, int result, void* user) {
    printf("Async op on %s result: %d\n", dev->name, result);
}

void example_async_usage(Device* dev) {
    char buf[16];
    DeviceAsyncRequest req = {
        .dev = dev,
        .op_type = DEVICE_ASYNC_OP_READ,
        .buf = buf,
        .len = sizeof(buf),
        .cb = my_async_cb,
        .user_data = NULL
    };
    DeviceAsync_submit(&req);
}

int main(void) {
    EpochAsyncQueue_init(&g_device_async_queue);

    // 假设 example_device 已注册
    extern Device example_device;
    example_async_usage(&example_device);

    // 在主循环或专用线程中轮询
    DeviceAsync_poll();

    return 0;
}
```
