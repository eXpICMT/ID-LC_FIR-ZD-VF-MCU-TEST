/*
 * dssi_init.c
 *
 *  Created on: Nov 18, 2025
 *      Author: alexi
 */

#ifndef INC_DSSI_INIT_C_
#define INC_DSSI_INIT_C_

#include "dssi_init.h"
#include "dssi_vars.h"
#include "dssi_func.h"

/* USART3 clock is on APB1 */
void DSSI_Init(void)
{
    /* 1. Enable clocks */
    LL_APB1_GRP1_EnableClock(LL_APB1_GRP1_PERIPH_USART3);
    LL_AHB2_GRP1_EnableClock(LL_AHB2_GRP1_PERIPH_GPIOB);

    /* 2. GPIO config: PB10 = TX (AF7), PB11 = RX (AF7) */

    /* PB10 – TX */
    LL_GPIO_SetPinMode(GPIOB, LL_GPIO_PIN_10, LL_GPIO_MODE_ALTERNATE);
    LL_GPIO_SetPinPull(GPIOB, LL_GPIO_PIN_10, LL_GPIO_PULL_UP);
    LL_GPIO_SetPinOutputType(GPIOB, LL_GPIO_PIN_10, LL_GPIO_OUTPUT_OPENDRAIN);
    LL_GPIO_SetPinSpeed(GPIOB, LL_GPIO_PIN_10, LL_GPIO_SPEED_FREQ_HIGH);
    LL_GPIO_SetAFPin_8_15(GPIOB, LL_GPIO_PIN_10, LL_GPIO_AF_7);

    /* 3) Write logic 1 to UART TX pin (IDLE state on bus) */
    LL_GPIO_SetOutputPin(GPIOB, LL_GPIO_PIN_10);

    /* PB11 – RX */
    LL_GPIO_SetPinMode(GPIOB, LL_GPIO_PIN_11, LL_GPIO_MODE_ALTERNATE);
    LL_GPIO_SetPinPull(GPIOB, LL_GPIO_PIN_11, LL_GPIO_PULL_NO);
    LL_GPIO_SetPinSpeed(GPIOB, LL_GPIO_PIN_11, LL_GPIO_SPEED_FREQ_HIGH);
    LL_GPIO_SetAFPin_8_15(GPIOB, LL_GPIO_PIN_11, LL_GPIO_AF_7);

    /* PB9 – DSSI_EN (Q1 enable) */
    LL_GPIO_SetPinMode(GPIOB, LL_GPIO_PIN_9, LL_GPIO_MODE_OUTPUT);
    LL_GPIO_SetPinPull(GPIOB, LL_GPIO_PIN_9, LL_GPIO_PULL_NO);
    LL_GPIO_SetPinOutputType(GPIOB, LL_GPIO_PIN_9, LL_GPIO_OUTPUT_PUSHPULL);
    LL_GPIO_SetPinSpeed(GPIOB, LL_GPIO_PIN_9, LL_GPIO_SPEED_FREQ_HIGH);

    DSSI_Q1_OFF();

    /* 3. USART3 configuration */
    LL_USART_Disable(USART3);

    /* Direction, frame format */
    LL_USART_SetTransferDirection(USART3, LL_USART_DIRECTION_TX_RX);
    LL_USART_ConfigCharacter(USART3,
                             LL_USART_DATAWIDTH_8B,
                             LL_USART_PARITY_ODD,
                             LL_USART_STOPBITS_1);

    /* Prescaler = DIV1 */
    LL_USART_SetPrescaler(USART3, LL_USART_PRESCALER_DIV1);

    /* Get peripheral clock for USART3 (APB1) */
    uint32_t periphclk = LL_RCC_GetUSARTClockFreq(LL_RCC_USART3_CLKSOURCE);

    /* Set baudrate: 250000, oversampling 16 */
    LL_USART_SetBaudRate(USART3,
                         periphclk,
                         LL_USART_PRESCALER_DIV1,
                         LL_USART_OVERSAMPLING_16,
                         250000U);

    /* Enable USART */
    LL_USART_Enable(USART3);

    /* 4. Enable RX interrupt */
    LL_USART_EnableIT_RXNE_RXFNE(USART3);

    NVIC_SetPriority(USART3_IRQn, 1);   // align with PMBus priority as needed
    NVIC_EnableIRQ(USART3_IRQn);
}




#endif /* INC_DSSI_INIT_C_ */
