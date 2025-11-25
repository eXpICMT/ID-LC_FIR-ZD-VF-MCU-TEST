/*
 * dssi_func.h
 *
 *  Created on: Nov 18, 2025
 *      Author: alexi
 */

#ifndef INC_DSSI_FUNC_H_
#define INC_DSSI_FUNC_H_

#include "dssi_cfg.h"

//#define DSSI_Q1_ON()     LL_GPIO_SetOutputPin(DSSI_EN_PORT, DSSI_EN_PIN)
//#define DSSI_Q1_OFF()    LL_GPIO_ResetOutputPin(DSSI_EN_PORT, DSSI_EN_PIN)

#define DSSI_Q1_ON()    LL_GPIO_ResetOutputPin(DSSI_EN_GPIO_PORT, DSSI_EN_GPIO_PIN)  // base = LOW → transistor ON
#define DSSI_Q1_OFF()   LL_GPIO_SetOutputPin(DSSI_EN_GPIO_PORT, DSSI_EN_GPIO_PIN)    // base = HIGH → transistor OFF

/* ---------------------------
   DSSI RX Mode
   PB10 as OPEN-DRAIN GPIO
   --------------------------- */
void DSSI_SetRxMode(void);
/* ---------------------------
   DSSI TX Mode
   PB10 as AF7 push-pull
   --------------------------- */
void DSSI_SetTxMode(void);
/* -------------------------------------- */
/*               TX byte                  */
/* -------------------------------------- */
void    DSSI_SendByte(uint8_t byte);
/* -------------------------------------- */
/*               RX byte                  */
/* -------------------------------------- */
uint8_t DSSI_GetByte(uint8_t *byte);

void DSSI_OnRxByte(uint8_t byte);   // stub for now

#endif /* INC_DSSI_FUNC_H_ */
