/*
 * dssi_vars.h
 *
 *  Created on: Nov 18, 2025
 *      Author: alexi
 */

#ifndef INC_DSSI_VARS_H_
#define INC_DSSI_VARS_H_

#include <stdint.h>

#define DSSI_RX_BUF_SIZE 256

static volatile uint8_t  rxBuf[DSSI_RX_BUF_SIZE];
static volatile uint16_t rxHead = 0;
static volatile uint16_t rxTail = 0;

#endif /* INC_DSSI_VARS_H_ */
