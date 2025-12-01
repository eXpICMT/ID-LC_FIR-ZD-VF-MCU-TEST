/*
 * dssi_init.c
 *
 *  Created on: Nov 18, 2025
 *      Author: alexi
 */

#include "dssi_init.h"
#include "dssi_vars.h"
#include "dssi_func.h"

void DSSI_Init1(void)
{
    /* ----------------------------- */
    /*      Enable peripheral clocks */
    /* ----------------------------- */
    LL_APB1_GRP1_EnableClock(LL_APB1_GRP1_PERIPH_USART3);
    LL_AHB2_GRP1_EnableClock(LL_AHB2_GRP1_PERIPH_GPIOB);

    /* ----------------------------- */
    /*       Configure PB10 (TX)     */
    /*       Configure PB11 (RX)     */
    /* ----------------------------- */

    /* TX = PB10 AF7 */
    LL_GPIO_SetPinMode(GPIOB, LL_GPIO_PIN_10, LL_GPIO_MODE_ALTERNATE);
    LL_GPIO_SetPinPull(GPIOB, LL_GPIO_PIN_10, LL_GPIO_PULL_UP);
    LL_GPIO_SetPinOutputType(GPIOB, LL_GPIO_PIN_10, LL_GPIO_OUTPUT_OPENDRAIN);
    LL_GPIO_SetPinSpeed(GPIOB, LL_GPIO_PIN_10, LL_GPIO_SPEED_FREQ_HIGH);
    LL_GPIO_SetAFPin_8_15(GPIOB, LL_GPIO_PIN_10, LL_GPIO_AF_7);

    /* RX = PB11 AF7 */
    LL_GPIO_SetPinMode(GPIOB, LL_GPIO_PIN_11, LL_GPIO_MODE_ALTERNATE);
    LL_GPIO_SetPinPull(GPIOB, LL_GPIO_PIN_11, LL_GPIO_PULL_NO);
    LL_GPIO_SetPinOutputType(GPIOB, LL_GPIO_PIN_10, LL_GPIO_OUTPUT_OPENDRAIN);
    LL_GPIO_SetPinSpeed(GPIOB, LL_GPIO_PIN_11, LL_GPIO_SPEED_FREQ_HIGH);
    LL_GPIO_SetAFPin_8_15(GPIOB, LL_GPIO_PIN_11, LL_GPIO_AF_7);

    /* ----------------------------- */
    /*       Configure PB9 = EN/Q1   */
    /* ----------------------------- */

    LL_GPIO_SetPinMode(GPIOB, LL_GPIO_PIN_9, LL_GPIO_MODE_OUTPUT);
    LL_GPIO_SetPinPull(GPIOB, LL_GPIO_PIN_9, LL_GPIO_PULL_NO);
    LL_GPIO_SetPinSpeed(GPIOB, LL_GPIO_PIN_9, LL_GPIO_SPEED_FREQ_LOW);

    /* Default: EN = 0 */
//    LL_GPIO_ResetOutputPin(GPIOB, LL_GPIO_PIN_9);
    DSSI_Q1_OFF();

    /* ----------------------------- */
    /*      Configure USART3 LL      */
    /* ----------------------------- */

    LL_USART_Disable(USART3);

    LL_USART_SetTransferDirection(USART3, LL_USART_DIRECTION_TX_RX);
    LL_USART_ConfigCharacter(USART3,
                             LL_USART_DATAWIDTH_8B,
                             LL_USART_PARITY_ODD,
                             LL_USART_STOPBITS_1);

    LL_USART_SetTransferBitOrder(USART3, LL_USART_BITORDER_LSBFIRST);
    LL_USART_SetHWFlowCtrl(USART3, LL_USART_HWCONTROL_NONE);

    /* Get peripheral clock for USART3 (APB1) */
    uint32_t periphclk = LL_RCC_GetUSARTClockFreq(LL_RCC_USART3_CLKSOURCE);

    LL_USART_SetBaudRate(USART3,
    					 periphclk,
						 LL_USART_PRESCALER_DIV1,
                         LL_USART_OVERSAMPLING_16,
                         250000);

    LL_USART_Enable(USART3);

    /* ----------------------------- */
    /*   Enable RX interrupt in NVIC */
    /* ----------------------------- */

    NVIC_SetPriority(USART3_IRQn, 1);
    NVIC_EnableIRQ(USART3_IRQn);

    LL_USART_EnableIT_RXNE_RXFNE(USART3);
}

static void DSSI_GPIO_Init_Idle(void)
{
    LL_GPIO_InitTypeDef GPIO_InitStruct = {0};

    /* Enable GPIO clocks */
    DSSI_GPIO_CLK_ENABLE();
    DSSI_EN_GPIO_CLK_ENABLE();

    /* 1) Configure UART RX pin as INPUT (floating) */
    GPIO_InitStruct.Pin = DSSI_RX_PIN;
    GPIO_InitStruct.Mode = LL_GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull = LL_GPIO_PULL_NO;
    LL_GPIO_Init(DSSI_GPIO_PORT, &GPIO_InitStruct);

    /* 2) Configure UART TX pin as OPEN-DRAIN GPIO OUTPUT */
    GPIO_InitStruct.Pin        = DSSI_TX_PIN;
    GPIO_InitStruct.Mode       = LL_GPIO_MODE_OUTPUT;
    GPIO_InitStruct.OutputType = LL_GPIO_OUTPUT_OPENDRAIN;
    GPIO_InitStruct.Pull       = LL_GPIO_PULL_UP;          /* weak pull-up ok */
    GPIO_InitStruct.Speed      = LL_GPIO_SPEED_FREQ_HIGH;
    LL_GPIO_Init(DSSI_GPIO_PORT, &GPIO_InitStruct);

    /* 3) Write logic 1 to UART TX pin (IDLE state on bus) */
    LL_GPIO_SetOutputPin(DSSI_GPIO_PORT, DSSI_TX_PIN);

    /* Q1 gate pin (strong pull-up enable) as push-pull output, initially OFF */
    GPIO_InitStruct.Pin        = DSSI_EN_GPIO_PIN;
    GPIO_InitStruct.Mode       = LL_GPIO_MODE_OUTPUT;
    GPIO_InitStruct.OutputType = LL_GPIO_OUTPUT_PUSHPULL;
    GPIO_InitStruct.Pull       = LL_GPIO_PULL_NO;
    GPIO_InitStruct.Speed      = LL_GPIO_SPEED_FREQ_LOW;
    LL_GPIO_Init(DSSI_EN_GPIO_PORT, &GPIO_InitStruct);

    /* Keep bus weak-pull only until we explicitly enable Q1 */
    DSSI_Q1_OFF();
}

static void DSSI_GPIO_SwitchToAlternate(void)
{
    LL_GPIO_InitTypeDef GPIO_InitStruct = {0};

    /* RX as USART3_RX (alternate function) */
    GPIO_InitStruct.Pin        = DSSI_RX_PIN;
    GPIO_InitStruct.Mode       = LL_GPIO_MODE_ALTERNATE;
    GPIO_InitStruct.Alternate  = DSSI_GPIO_AF;
    GPIO_InitStruct.Pull       = LL_GPIO_PULL_NO;
    GPIO_InitStruct.Speed      = LL_GPIO_SPEED_FREQ_HIGH;
    GPIO_InitStruct.OutputType = LL_GPIO_OUTPUT_PUSHPULL;
    LL_GPIO_Init(DSSI_GPIO_PORT, &GPIO_InitStruct);

    /* TX as USART3_TX (alternate function, open-drain as required by spec) */
    GPIO_InitStruct.Pin        = DSSI_TX_PIN;
    GPIO_InitStruct.Mode       = LL_GPIO_MODE_ALTERNATE;
    GPIO_InitStruct.Alternate  = DSSI_GPIO_AF;
    GPIO_InitStruct.Pull       = LL_GPIO_PULL_UP;
    GPIO_InitStruct.Speed      = LL_GPIO_SPEED_FREQ_HIGH;
    GPIO_InitStruct.OutputType = LL_GPIO_OUTPUT_OPENDRAIN;
    LL_GPIO_Init(DSSI_GPIO_PORT, &GPIO_InitStruct);
}

void DSSI_Init(void)
{
    uint32_t periphclk;

    /* 1-4) GPIO idle configuration */
//    DSSI_GPIO_Init_Idle();

    /* 5) Configure UART peripheral for DSSI */
    DSSI_USART_CLK_ENABLE();

    LL_USART_Disable(DSSI_USART);

    /* Asynchronous mode, full-duplex (host-initiated, logically half-duplex) */
    LL_USART_SetTransferDirection(DSSI_USART,
                                  LL_USART_DIRECTION_TX_RX);

    /* DSSI: 8 data bits + ODD parity => select 9-bit data width in HW */
    LL_USART_SetParity(DSSI_USART, LL_USART_PARITY_ODD);
    LL_USART_SetDataWidth(DSSI_USART, LL_USART_DATAWIDTH_9B);

    LL_USART_SetStopBitsLength(DSSI_USART, LL_USART_STOPBITS_1);
    LL_USART_SetHWFlowCtrl(DSSI_USART, LL_USART_HWCONTROL_NONE);
    LL_USART_SetTransferBitOrder(DSSI_USART, LL_USART_BITORDER_MSBFIRST);

    periphclk = LL_RCC_GetUSARTClockFreq(LL_RCC_USART3_CLKSOURCE);

    /* === Baudrate: 250000 baud, oversampling 16 === */
    LL_USART_SetBaudRate(USART3,
                         periphclk,
                         LL_USART_PRESCALER_DIV1,
                         LL_USART_OVERSAMPLING_16,
						 DSSI_DEFAULT_BAUDRATE);

    /* Enable RXNE interrupt (packets, discovery command etc.) */
    LL_USART_EnableIT_RXNE_RXFNE(DSSI_USART);
    LL_USART_EnableIT_ERROR(DSSI_USART);

    /* NVIC config */
    NVIC_SetPriority(DSSI_USART_IRQn, 1);
    NVIC_EnableIRQ(DSSI_USART_IRQn);

    /* Switch pins to AF mode for active communication */
    DSSI_GPIO_SwitchToAlternate();

    /* 8) Turn ON Q1 (strong pull-up) */
//    LL_GPIO_SetOutputPin(DSSI_EN_GPIO_PORT, DSSI_EN_GPIO_PIN);
    DSSI_Q1_OFF();

    /* 9) Check DSSI bus logic level (on PB10 / TX). If low – disable DSSI. */
    if (LL_GPIO_IsInputPinSet(DSSI_GPIO_PORT, DSSI_TX_PIN) == 0U)
    {
        /* Bus stuck low – do not enable UART, leave interface disabled */
        return;
    }

    /* 10) Activate UART (Rx interrupts are already enabled) */
    LL_USART_Enable(DSSI_USART);

}
