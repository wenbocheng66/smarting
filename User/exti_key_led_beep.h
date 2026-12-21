#ifndef __EXTI_KEY_LED_BEEP_H
#define __EXTI_KEY_LED_BEEP_H

/*
 * EXTI keys -> RGB cycle + buzzer, FreeRTOS version.
 *
 * Hardware:
 *   KEY1 -> PA0 (active high, EXTI0)
 *   KEY2 -> PC13 (active high, EXTI13)
 *   RGB  -> PB5(R) / PB0(G) / PB1(B), common anode, low = on
 *   BEEP -> PA8, high = on
 *
 * SysTick is owned by FreeRTOS. The old SysTick_Handler was removed;
 * timing is handled by ExtiKeyLedBeep_Task(), which must be created
 * after ExtiKeyLedBeep_Init() and before/after scheduler start.
 */

void ExtiKeyLedBeep_Init( void );
void ExtiKeyLedBeep_Task( void *pvParameters );
/* Trigger the same action as pressing K1 (toggle colour cycle + LCD page).
 * Safe to call from another task; the action runs in ExtiKeyLedBeep_Task. */
void ExtiKeyLedBeep_TriggerK1( void );

#endif /* __EXTI_KEY_LED_BEEP_H */
