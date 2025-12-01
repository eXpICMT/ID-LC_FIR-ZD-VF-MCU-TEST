/*
 * dssi_init.h
 *
 *  Created on: Nov 18, 2025
 *      Author: alexi
 */

#ifndef INC_DSSI_INIT_H_
#define INC_DSSI_INIT_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif
void DSSI_GPIO_Init(void);
/**
 * @fn void DSSI_UART_Init(void)
 * @brief
 *
 */
void DSSI_Init(void);
void DSSI_Init1(void);

#ifdef __cplusplus
}
#endif

#endif /* INC_DSSI_INIT_H_ */
