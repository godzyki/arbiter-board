#include "stm32g4xx_hal.h"
#include "port_pwm.h"

void NMI_Handler(void)        { for (;;) { } }
void HardFault_Handler(void)  { for (;;) { } }   /* IWDG сбросит МК, выходы уйдут в Hi-Z */
void MemManage_Handler(void)  { for (;;) { } }
void BusFault_Handler(void)   { for (;;) { } }
void UsageFault_Handler(void) { for (;;) { } }
void SVC_Handler(void)        { }
void DebugMon_Handler(void)   { }
void PendSV_Handler(void)     { }

void SysTick_Handler(void)
{
    HAL_IncTick();
    port_pwm_guard_poll(HAL_GetTick());
}
