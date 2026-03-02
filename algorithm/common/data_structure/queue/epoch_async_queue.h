// epoch_async_queue.h
#ifndef __EPOCH_ASYNC_QUEUE_H
#define __EPOCH_ASYNC_QUEUE_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct EpochAsyncQueueNode {
    void* data;
    struct EpochAsyncQueueNode* next;
} EpochAsyncQueueNode;

typedef struct {
    EpochAsyncQueueNode* head;
    EpochAsyncQueueNode* tail;
    uint32_t count;
} EpochAsyncQueue;

void EpochAsyncQueue_init(EpochAsyncQueue* q);
int  EpochAsyncQueue_push(EpochAsyncQueue* q, void* data);
void* EpochAsyncQueue_pop(EpochAsyncQueue* q);
int  EpochAsyncQueue_empty(EpochAsyncQueue* q);
uint32_t EpochAsyncQueue_size(EpochAsyncQueue* q);
void EpochAsyncQueue_clear(EpochAsyncQueue* q);

#ifdef __cplusplus
}
#endif

#endif