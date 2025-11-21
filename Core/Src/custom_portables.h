#ifndef _CUSTOM_PORTABLES_H_
#define _CUSTOM_PORTABLES_H_

#ifdef __cplusplus
extern "C"  {
#endif

/*
��������� ���������:
AT32F435
AT32F421
AT32F407
STM32G474
*/

#define STRINGIFY(x) #x
#define TOSTRING(x) STRINGIFY(x)

#define STM32G474


//#ifdef  USE_FULL_ASSERT
//#define assert_param(expr) ((expr) ? (void)0U : assert_failed((uint8_t *)__FILE__, __LINE__))
//void assert_failed(uint8_t *file, uint32_t line);
//#else
//#define assert_param(expr) ((void)0U)
//#endif /* USE_FULL_ASSERT */


#ifndef POWER_ON
#define POWER_ON	1UL
#endif

#ifndef POWER_OFF
#define POWER_OFF	0UL
#endif


#if defined( AT32F435 )

#include "at32f435_437.h"

/* General purpose input-output */
typedef gpio_type*                    port_gpio_type;
typedef uint16_t                      port_gpio_pinnum;
typedef gpio_pins_source_type         port_gpio_pinsource_type;
typedef gpio_mux_sel_type             port_gpio_muxseltype;
/*  */
typedef crm_periph_clock_type         port_periph_clock_type;


/* Serial peripheral interface */
typedef spi_type*   port_spi_type;
typedef uint16_t    port_spi_regval;

#elif defined( AT32F421 )

#elif defined( AT32F407 )

#elif defined( STM32G474 )

#include "stm32g474xx.h"
#include "stm32g4xx_ll_gpio.h"
#include "stm32g4xx_ll_spi.h"
#include "stm32g4xx_ll_bus.h"
#include "stm32g4xx_ll_rcc.h"
#include "stm32g4xx_ll_tim.h"
#include "stm32g4xx_ll_dma.h"
/* General purpose input-output */
typedef GPIO_TypeDef*                 	port_gpio_type;
typedef uint32_t                      	port_gpio_pinnum;

typedef uint32_t         				port_periph_clock_type;
typedef uint32_t 						port_gpio_altfunc_type;

/* Serial peripheral interface */
typedef SPI_TypeDef*   	port_spi_type;
typedef uint16_t    	port_spi_regval;

typedef DMA_TypeDef*   	port_dma_type;
typedef uint32_t 		port_dma_channel_type;
typedef uint32_t 		port_dma_req_type;

/**
 * @brief Указание bsp-функции для СБРОСА пина порта
 * @param port_gpio_port  Необходимый порт
 * @param port_gpio_pin	  Необходимый пин
 */
static inline void Custom_Portable_ResetPin(port_gpio_type port_gpio_port, port_gpio_pinnum port_gpio_pin )
{
	LL_GPIO_ResetOutputPin( port_gpio_port, port_gpio_pin );
}

/**
 * @brief Указание bsp-функции для УСТАНОВКИ пина порта
 * @param port_gpio_port  Необходимый порт
 * @param port_gpio_pin	  Необходимый пин
 */
static inline void Custom_Portable_SetPin(port_gpio_type port_gpio_port, port_gpio_pinnum port_gpio_pin )
{
	LL_GPIO_SetOutputPin( port_gpio_port, port_gpio_pin );
}

typedef enum
{
	STATUS_OFF = 0UL,
	STATUS_ON = 1UL,
} Status_Enum;

static inline uint32_t Custom_GetSysTickCount(void)
{
	return SysTick->VAL;
}


#endif
/* --- --- */
  
#ifdef __cplusplus
}
#endif

#endif
