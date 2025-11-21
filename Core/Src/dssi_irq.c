/*
 * dssi_irq.c
 *
 *  Created on: Nov 18, 2025
 *      Author: alexi
 */

#include "dssi_vars.h"

#include "stm32g4xx_ll_usart.h"

/* USART3 IRQ handler – push received bytes into ring buffer */
void USART3_IRQHandler(void)
{
    if (LL_USART_IsActiveFlag_RXNE_RXFNE(USART3))
    {
        uint8_t data = LL_USART_ReceiveData8(USART3);

        uint16_t next = (uint16_t)((rxHead + 1U) % DSSI_RX_BUF_SIZE);
        if (next != rxTail) {
            rxBuf[rxHead] = data;
            rxHead = next;
        } else {
            // Overflow – you can set an error flag here if needed
        }
    }
}
