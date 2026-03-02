#ifndef __EPOCH_LIST_H
#define __EPOCH_LIST_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define EPOCH_LIST_INIT(name) { &(name), &(name) }

typedef struct EpochListNode {
    struct EpochListNode* next;
    struct EpochListNode* prev;
} EpochListNode;

typedef struct {
    EpochListNode* head;
    EpochListNode* tail;
    uint32_t count;
} EpochList;

// 初始化链表
static inline void EpochList_init(EpochList* list) {
    list->head = NULL;
    list->tail = NULL;
    list->count = 0;
}

// 在链表头部插入节点
static inline void EpochList_push_front(EpochList* list, EpochListNode* node) {
    node->prev = NULL;
    node->next = list->head;
    if (list->head) list->head->prev = node;
    else list->tail = node;
    list->head = node;
    list->count++;
}

// 在链表尾部插入节点
static inline void EpochList_push_back(EpochList* list, EpochListNode* node) {
    node->next = NULL;
    node->prev = list->tail;
    if (list->tail) list->tail->next = node;
    else list->head = node;
    list->tail = node;
    list->count++;
}

// 从链表中移除节点
static inline void EpochList_remove(EpochList* list, EpochListNode* node) {
    if (node->prev) node->prev->next = node->next;
    else list->head = node->next;
    if (node->next) node->next->prev = node->prev;
    else list->tail = node->prev;
    node->next = node->prev = NULL;
    if (list->count) list->count--;
}

// 获取链表头节点
static inline EpochListNode* EpochList_front(EpochList* list) {
    return list->head;
}

// 获取链表尾节点
static inline EpochListNode* EpochList_back(EpochList* list) {
    return list->tail;
}

// 判断链表是否为空
static inline int EpochList_empty(EpochList* list) {
    return list->count == 0;
}

// 获取链表节点数量
static inline uint32_t EpochList_size(EpochList* list) {
    return list->count;
}

// 清空链表（不释放节点内存）
static inline void EpochList_clear(EpochList* list) {
    list->head = NULL;
    list->tail = NULL;
    list->count = 0;
}

// 遍历链表
#define EPOCH_LIST_FOREACH(list, node) \
    for (EpochListNode* node = (list)->head; node != NULL; node = node->next)

// 反向遍历链表
#define EPOCH_LIST_FOREACH_REVERSE(list, node) \
    for (EpochListNode* node = (list)->tail; node != NULL; node = node->prev)

#ifdef __cplusplus
}
#endif

#endif