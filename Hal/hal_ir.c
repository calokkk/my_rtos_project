#include "main.h"                  // Device header
#include "hal_ir.h"


uint8_t hal_ir_state_get(void)
{
    return HAL_GPIO_ReadPin(IR_GPIO_Port, IR_Pin);
}
