/*
 * dssi_func.c
 *
 *  Created on: Nov 20, 2025
 *      Author: alexi
 */

#include "dssi_func.h"
#include "dssi_cfg.h"
#include "dssi_vars.h"

/* ---------------------------
   DSSI RX Mode
   PB10 as OPEN-DRAIN GPIO
   --------------------------- */
void DSSI_SetRxMode(void)
{
    /* Disable strong pull-up */
    DSSI_Q1_OFF();

    /* Disable USART before switching pin mode */
    LL_USART_Disable(USART3);

    /* PB10 -> GPIO, open-drain HIGH */
//    LL_GPIO_SetPinMode(GPIOB, DSSI_TX_PIN, LL_GPIO_MODE_OUTPUT);
    LL_GPIO_SetPinMode(GPIOB, DSSI_TX_PIN, LL_GPIO_MODE_INPUT);
    LL_GPIO_SetPinOutputType(GPIOB, DSSI_TX_PIN, LL_GPIO_OUTPUT_OPENDRAIN);
    LL_GPIO_SetPinPull(GPIOB, DSSI_TX_PIN, LL_GPIO_PULL_UP);
//    LL_GPIO_SetPinPull(GPIOB, DSSI_TX_PIN, LL_GPIO_PULL_NO);

    LL_GPIO_SetOutputPin(GPIOB, DSSI_TX_PIN);

    /* Re-enable USART (for RX) */
    LL_USART_Enable(USART3);
}

/* ---------------------------
   DSSI TX Mode
   PB10 as AF7 push-pull (?) TODO
   --------------------------- */
void DSSI_SetTxMode(void)
{
    /* Enable strong pull-up */
    DSSI_Q1_ON();

    /* Disable USART before reconfiguring PB10 */
    LL_USART_Disable(USART3);

    /* PB10 -> AF7 (USART TX), open-drain */
    LL_GPIO_SetPinMode(GPIOB, DSSI_TX_PIN, LL_GPIO_MODE_ALTERNATE);
    LL_GPIO_SetPinOutputType(GPIOB, DSSI_TX_PIN, LL_GPIO_OUTPUT_OPENDRAIN);
    LL_GPIO_SetPinSpeed(GPIOB, DSSI_TX_PIN, LL_GPIO_SPEED_FREQ_HIGH);
    LL_GPIO_SetAFPin_8_15(GPIOB, DSSI_TX_PIN, LL_GPIO_AF_7);

    /* Re-enable USART */
    LL_USART_Enable(USART3);
}

/* Non-blocking: returns 1 if byte available, 0 if not */
uint8_t DSSI_GetByte(uint8_t *byte)
{
    if (rxHead == rxTail)
        return 0;   // no data

    *byte = rxBuf[rxTail];
    rxTail = (uint16_t)((rxTail + 1U) % DSSI_RX_BUF_SIZE);
    return 1;
}

/* Simple blocking TX for now (short frames, ok for DSSI) */
void DSSI_SendByte(uint8_t byte)
{
    while (!LL_USART_IsActiveFlag_TXE(USART3)) { }
    LL_USART_TransmitData8(USART3, byte);
    while (!LL_USART_IsActiveFlag_TC(USART3)) { }
}
