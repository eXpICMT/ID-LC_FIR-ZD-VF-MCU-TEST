

/* Includes ------------------------------------------------------------------*/
#include "main.h"


/* Exported functions prototypes ---------------------------------------------*/
void Error_Handler(void);
void SystemClock_Config(void);
static volatile  uint8_t tx_counter = 0;
static volatile uint8_t rx = 0;
volatile uint8_t counter = 0;
volatile bool flag = false;

#define A1_AD     LL_GPIO_PIN_12   // PB12

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{
	HAL_Init();
    SystemClock_Config();

    LL_AHB2_GRP1_EnableClock(LL_AHB2_GRP1_PERIPH_GPIOB);

    LL_GPIO_SetPinMode(GPIOB, A1_AD, LL_GPIO_MODE_OUTPUT);
    LL_GPIO_SetPinPull(GPIOB, A1_AD, LL_GPIO_PULL_DOWN);
    LL_GPIO_SetPinOutputType(GPIOB, A1_AD, LL_GPIO_OUTPUT_PUSHPULL);
    LL_GPIO_SetPinSpeed(GPIOB, A1_AD, LL_GPIO_SPEED_FREQ_HIGH);
    LL_GPIO_ResetOutputPin(GPIOB, A1_AD);   // EN = 0 at startup

    /* --------------------------------------------
           Initialize ring-buffer variables
        -------------------------------------------- */
    rxHead = 0;
    rxTail = 0;

    /* --------------------------------------------
           Initialize DSSI (your corrected driver)
        -------------------------------------------- */
    DSSI_Init1();

    /* --------------------------------------------
           Main loop: Read one byte and echo it back
        -------------------------------------------- */
    uint8_t rx;
    uint8_t tx_counter = 0;
    DSSI_Q1_ON();
    DSSI_SetRxMode();
//    LL_GPIO_ResetOutputPin(DSSI_EN_GPIO_PORT, DSSI_EN_GPIO_PIN);
//    DSSI_SetRxMode();
    while (1)
    {
        /* ===== 1) Try read a byte ===== */
        if (DSSI_GetByte(&rx))
        {
            /* Optional: Toggle LED or debug */
            // Debug_Print("RX = 0x%02X\n", rx);

            /* ===== 2) Send back one byte ===== */
            DSSI_SetTxMode();      // switch PB10 → AF open-drain, enable Q1
            DSSI_SendByte(rx + 1); // just send "received byte + 1"
            DSSI_SetRxMode();      // return to RX listening mode
        }

        /* ===== 3) Periodically send a test byte ===== */
        LL_mDelay(100);
//
//        DSSI_SetTxMode();
//        DSSI_SendByte(tx_counter++);
//        DSSI_SetRxMode();
    }
}

static volatile uint32_t sysTickCount = 0;



/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
	  LL_FLASH_SetLatency(LL_FLASH_LATENCY_4);
	  while(LL_FLASH_GetLatency() != LL_FLASH_LATENCY_4)
	  {
	  }
	  LL_PWR_EnableRange1BoostMode();
	  LL_RCC_HSE_Enable();
	   /* Wait till HSE is ready */
	  while(LL_RCC_HSE_IsReady() != 1)
	  {
	  }

	#ifdef DEBUG_BOARD
	  LL_RCC_PLL_ConfigDomain_SYS(LL_RCC_PLLSOURCE_HSI, LL_RCC_PLLM_DIV_4, 84, LL_RCC_PLLR_DIV_2);
	  LL_RCC_PLL_EnableDomain_SYS();
	  LL_RCC_PLL_Enable();
	   /* Wait till PLL is ready */
	  while(LL_RCC_PLL_IsReady() != 1)
	  {
	  }

	  LL_RCC_SetSysClkSource(LL_RCC_SYS_CLKSOURCE_PLL);
	#else
	  LL_RCC_PLL_ConfigDomain_SYS(LL_RCC_PLLSOURCE_HSE, LL_RCC_PLLM_DIV_1, 28, LL_RCC_PLLR_DIV_2);
	  LL_RCC_PLL_EnableDomain_SYS();
	  LL_RCC_PLL_Enable();
	   /* Wait till PLL is ready */
	  while(LL_RCC_PLL_IsReady() != 1)
	  {
	  }

	  LL_RCC_SetSysClkSource(LL_RCC_SYS_CLKSOURCE_PLL);
	#endif
	  LL_RCC_SetAHBPrescaler(LL_RCC_SYSCLK_DIV_2);
	   /* Wait till System clock is ready */
	  while(LL_RCC_GetSysClkSource() != LL_RCC_SYS_CLKSOURCE_STATUS_PLL)
	  {
	  }

	  /* Insure 1us transition state at intermediate medium speed clock*/
	  for (__IO uint32_t i = (170 >> 1); i !=0; i--);

	  /* Set AHB prescaler*/
	  LL_RCC_SetAHBPrescaler(LL_RCC_SYSCLK_DIV_1);
	  LL_RCC_SetAPB1Prescaler(LL_RCC_APB1_DIV_2);
	  LL_RCC_SetAPB2Prescaler(LL_RCC_APB2_DIV_2);
	  LL_SetSystemCoreClock(168000000);

	   /* Update the time base */
	  if (HAL_InitTick (TICK_INT_PRIORITY) != HAL_OK)
	  {
	    Error_Handler();
	  }
}

void SysTick_Handler(void)
{
    sysTickCount++;
    if(sysTickCount >= 1000)
    {
    	counter++;
    	sysTickCount = 0;
    }

}

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}

#ifdef  USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
