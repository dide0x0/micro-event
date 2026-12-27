#include "subscriber.h"
#include "config.h"
#include <stddef.h>
#include <stdint.h>

#ifndef USE_CONST_SUB_POOL
static uint8_t subscriber_pool_idx=0;
static subscriber_t subscriber_pool[MAX_SUBSCRIBERS];

/*
 * One byte of dispatch state instead of two flags or a bitmap.
 * COMPACT means "removal happened during dispatch, compress on the way out".
 */
#define SUB_STATE_IDLE 0u
#define SUB_STATE_DISPATCHING 1u
#define SUB_STATE_COMPACT 2u

static uint8_t dispatch_state = SUB_STATE_IDLE;
static uint8_t pending_removal = 0;

void subseriber_pool_init(void){
    subscriber_t initial = {
        .handler = NULL,
        .priv = NULL,
        .subscribe_evt = (eventType_t)NULL
    };
    for(uint8_t i=0;i<MAX_SUBSCRIBERS;i++) subscriber_pool[i]=initial;
    subscriber_pool_idx=0;
    dispatch_state = SUB_STATE_IDLE;
    pending_removal = 0;
}
#endif

subscriber_t subscriber_make(eventType_t subscribe_evt,
                            Subscriber_Handler_fn handler,
                            void* context,uint8_t id)
{
    subscriber_t sub = {
        .handler = handler,
        .priv = context,
        .subscribe_evt = subscribe_evt,
        .id = id
    };
    return sub;
}

#ifndef USE_CONST_SUB_POOL
static uint8_t slot_is_pending(const subscriber_t *slot){
    return slot->subscribe_evt == (eventType_t)EVENT_RESERVED_ID;
}

/* Stable in-place compression that drops every pending-removal slot. */
static void subscriber_drop_pending(void){
    uint8_t write = 0;

    for(uint8_t read = 0;read < subscriber_pool_idx;read++){
        if(slot_is_pending(&subscriber_pool[read])){
            continue;
        }
        if(write != read){
            subscriber_pool[write] = subscriber_pool[read];
        }
        write++;
    }
    // 清理尾部失效元素
    #ifdef DEBUG
    for(uint8_t i = write; i < subscriber_pool_idx; i++) {
        subscriber_pool[i].handler = NULL;
        subscriber_pool[i].priv = NULL;
    }
    #endif
    subscriber_pool_idx = write;
    pending_removal = 0;
}

/* Mark matching slots now, compress once after the current dispatch. */
static uint8_t subscriber_mark(uint8_t id){
    uint8_t marked = 0;

    for(uint8_t i = 0;i < subscriber_pool_idx;i++){
        subscriber_t *slot = &subscriber_pool[i];
        if(slot_is_pending(slot)){
            continue;
        }
        if(slot->id == id){
            slot->subscribe_evt = (eventType_t)EVENT_RESERVED_ID;
            marked++;
        }
    }
    if(marked != 0){
        pending_removal = 1;
        dispatch_state = SUB_STATE_COMPACT;
    }
    return marked;
}

/* Remove matching slots immediately. Returns the number of removed slots. */
static uint8_t subscriber_remove(uint8_t id){
    uint8_t write = 0;
    uint8_t removed = 0;

    for(uint8_t read = 0;read < subscriber_pool_idx;read++){
        if(subscriber_pool[read].id == id){
            removed++;
            continue;
        }
        if(write != read){
            subscriber_pool[write] = subscriber_pool[read];
        }

        write++;
    }
    // 清理尾部失效元素
    #ifdef DEBUG
    for(uint8_t i = write; i < subscriber_pool_idx; i++) {
        subscriber_pool[i].handler = NULL;
        subscriber_pool[i].priv = NULL;
    }
    #endif
    subscriber_pool_idx = write;
    return removed;
}

/**
 * @brief 如成功，返回的event.priv是subscriber的句柄指针
 */
event_t Subscriber_add(subscriber_t* subscriber){
    event_t err = {0};
    if(subscriber == NULL){
        err.event_type = NULL_PTR_ERR;
        err.priv = NULL;
        return err;
    }
    if(subscriber_pool_idx>=MAX_SUBSCRIBERS) {
        err.event_type = SUBSCRIBER_POOL_FULL;
        err.priv = NULL;
        return err;
    }
    subscriber_t *slot = &subscriber_pool[subscriber_pool_idx++];
    *slot = *subscriber;
    err.priv = slot;
    return err;
}

/**
 *  @brief sub删除，返回已删除个数
 *
 *  Outside dispatch the slots are removed at once. Inside dispatch they are
 *  marked with EVENT_RESERVED_ID and compressed when the dispatcher returns,
 *  so a slot that has not run yet is skipped and its context can be freed
 *  from the callback that removed it.
 */
uint8_t Subscriber_del(uint8_t id){
    if(dispatch_state == SUB_STATE_IDLE){
        return subscriber_remove(id);
    }
    return subscriber_mark(id);
}

void Subscriber_dispatch_begin(void){
    if(dispatch_state == SUB_STATE_IDLE){
        dispatch_state = SUB_STATE_DISPATCHING;
    }
}

void Subscriber_dispatch_end(void){
    if(pending_removal != 0){
        subscriber_drop_pending();
    }
    dispatch_state = SUB_STATE_IDLE;
    pending_removal = 0;
}
#endif

uint8_t Subscriber_get_count(void){
#ifndef USE_CONST_SUB_POOL
    return subscriber_pool_idx;
#endif

#ifdef USE_CONST_SUB_POOL
    return MAX_SUBSCRIBERS;
#endif
}
PLATFORM_CONST_SUB subscriber_t *Subscriber_get_from_start(uint8_t index){
#ifndef USE_CONST_SUB_POOL
    if(index >= subscriber_pool_idx){
        return NULL;
    }
    return &subscriber_pool[index];
#endif

#ifdef USE_CONST_SUB_POOL
    if(index >= MAX_SUBSCRIBERS){
        return NULL;
    }
    return &subscriber_pool_const[index];
#endif
}
