#ifndef FRAMEWORK_PORT_H
#define FRAMEWORK_PORT_H
#include <stdint.h>
uint32_t spin_lock = 0;
static inline uint8_t  Port_enter_critical(void){
    
}

static inline void Port_exit_critical(uint8_t saved){

}
static inline void Port_Sleep(void){

}

#ifdef SYS_1MS_WAKEUP
void Port_1ms_wakeup_config(void){
    void(0);
}
#endif

#endif