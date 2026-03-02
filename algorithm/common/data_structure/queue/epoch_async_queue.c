// epoch_async_queue.c
#include "epoch_async_queue.h"
#include <stdlib.h>

/**
 * @brief 初始化异步队列
 * @param q 队列指针
 */
void EpochAsyncQueue_init(EpochAsyncQueue* q) {
    q->head = q->tail = NULL;
    q->count = 0;
}

/**
 * @brief 向异步队列尾部插入一个节点
 * @param q 队列指针
 * @param data 数据指针
 * @return 0 成功，-1 失败（内存不足）
 */
int EpochAsyncQueue_push(EpochAsyncQueue* q, void* data) {
    EpochAsyncQueueNode* node = (EpochAsyncQueueNode*)malloc(sizeof(EpochAsyncQueueNode));
    if (!node) return -1;
    node->data = data;
    node->next = NULL;
    if (q->tail) q->tail->next = node;
    else q->head = node;
    q->tail = node;
    q->count++;
    return 0;
}

/**
 * @brief 从异步队列头部弹出一个节点
 * @param q 队列指针
 * @return 数据指针，若队列为空返回NULL
 */
void* EpochAsyncQueue_pop(EpochAsyncQueue* q) {
    if (!q->head) return NULL;
    EpochAsyncQueueNode* node = q->head;
    void* data = node->data;
    q->head = node->next;
    if (!q->head) q->tail = NULL;
    free(node);
    q->count--;
    return data;
}

/**
 * @brief 判断异步队列是否为空
 * @param q 队列指针
 * @return 1 为空，0 不为空
 */
int EpochAsyncQueue_empty(EpochAsyncQueue* q) {
    return q->head == NULL;
}

/**
 * @brief 获取异步队列中的节点数量
 * @param q 队列指针
 * @return 节点数量
 */
uint32_t EpochAsyncQueue_size(EpochAsyncQueue* q) {
    return q->count;
}

/**
 * @brief 清空异步队列（不释放节点内数据，仅释放节点本身）
 * @param q 队列指针
 */
void EpochAsyncQueue_clear(EpochAsyncQueue* q) {
    while (!EpochAsyncQueue_empty(q)) {
        EpochAsyncQueue_pop(q);
    }
}