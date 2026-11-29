#ifndef _BUZZER_H_
#define _BUZZER_H_

void hal_buzzer_on(void);
void hal_buzzer_off(void);
void hal_buzzer_toggle(void);
void hal_buzzer_state_set(uint8_t state);
#endif
