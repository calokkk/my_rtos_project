#include "main.h"                  // Device header
#include "hal_buzzer.h"

void hal_buzzer_on(void)
{
    HAL_GPIO_WritePin(BUZZER_GPIO_Port, BUZZER_Pin, GPIO_PIN_RESET);
}

void hal_buzzer_off(void)
{
    HAL_GPIO_WritePin(BUZZER_GPIO_Port, BUZZER_Pin, GPIO_PIN_SET);
}

void hal_buzzer_toggle(void)
{
    HAL_GPIO_TogglePin(BUZZER_GPIO_Port, BUZZER_Pin);
}

void hal_buzzer_state_set(uint8_t state)
{
    HAL_GPIO_WritePin(BUZZER_GPIO_Port, BUZZER_Pin, !state);
}