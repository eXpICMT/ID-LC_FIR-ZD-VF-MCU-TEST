/*
 * dssi_cfg.h
 *
 *  Created on: Nov 20, 2025
 *      Author: alexi
 */

#ifndef INC_DSSI_CFG_H_
#define INC_DSSI_CFG_H_

#include "main.h"

#define DSSI_USART                   USART3
#define DSSI_USART_IRQn              USART3_IRQn

#define DSSI_USART_CLK_ENABLE()      LL_APB1_GRP1_EnableClock(LL_APB1_GRP1_PERIPH_USART3)

#define DSSI_GPIO_PORT               GPIOB
#define DSSI_GPIO_CLK_ENABLE()       LL_AHB2_GRP1_EnableClock(LL_AHB2_GRP1_PERIPH_GPIOB)

#define DSSI_TX_PIN                  LL_GPIO_PIN_10     /* PB10 -> USART3_TX */
#define DSSI_RX_PIN                  LL_GPIO_PIN_11     /* PB11 -> USART3_RX */
#define DSSI_GPIO_AF                 LL_GPIO_AF_7

/* Q1 gate (strong pull-up enable for DSSI bus) – ADJUST TO YOUR REAL PIN */
#define DSSI_EN_GPIO_PORT            GPIOB
#define DSSI_EN_GPIO_PIN             LL_GPIO_PIN_9
#define DSSI_EN_GPIO_CLK_ENABLE()    LL_AHB2_GRP1_EnableClock(LL_AHB2_GRP1_PERIPH_GPIOB)

/* Default DSSI baud rate (Table 12-52) */
#define DSSI_DEFAULT_BAUDRATE        250000U

#endif /* INC_DSSI_CFG_H_ */
