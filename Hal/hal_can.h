#ifndef __MYCAN_H
#define __MYCAN_H

void MyCAN_Init(void);
void hal_can_transmit(uint32_t ID, uint8_t Length, uint8_t *Data);
uint8_t hal_can_receive_flag(void);
void hal_can_receive(uint32_t *ID, uint8_t *Length, uint8_t *Data);

#endif
