/*
 * main.c
 *
 *  Created on: Nov 20, 2025
 *      Author: expicmt
 */

/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include <stdio.h>
#include <string.h>

static const double f_vec[] = {
    10.0, 100.0, 200.0, 400.0, 500.0, 1000.0, 2000.0, 2500.0,
    5000.0, 10000.0, 12500.0, 25000.0, 50000.0
};

static const double abs_mag_vec[] = {
    0.888263, 0.833679, 0.556992, 0.315173, 0.259955, 0.110777, 0.0287573,
    0.0213771, 0.00540942, 0.00238617, 0.00192683, 0.00069725, 0.00046608
};

static const double rad_phase_vec[] = {
    -0.05920, -0.71474, -1.20580, -1.66458, -1.84463, -2.64912, -3.39788,
    -3.59867, -4.28830, -5.14066, -5.48857, -6.91158, -9.29464
};

/* Search space for model order (matching MATLAB's iterative_mZD_VF_v2.m) */
static const uint16_t no_search[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10};  /* FIR order: just 0 for now */
static const uint16_t nr_search[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10};  /* Real poles: 0:10 */
static const uint16_t nc_search[] = {0, 2, 4, 6, 8, 10};      /* Complex poles: 0:2:10 (even only) */

#define NO_SEARCH_LEN   (sizeof(no_search) / sizeof(no_search[0]))
#define NR_SEARCH_LEN   (sizeof(nr_search) / sizeof(nr_search[0]))
#define NC_SEARCH_LEN   (sizeof(nc_search) / sizeof(nc_search[0]))

/* Maximum order to consider */
#define MAX_ORDER       10

// Sampling Frequency, [Hz]
#define FS_HZ   (1e5)
#define TS_SEC  (1.0/FS_HZ)
static const double fs = FS_HZ;
static const double Ts = TS_SEC;

static vf_workspace_t vf_workspace;
static vf_config_t vf_config;
static vf_result_t vf_result;

volatile uint8_t counter = 0;
static volatile uint32_t vf_ticks_last = 0;
static volatile uint32_t vf_ticks_max = 0;
static volatile uint64_t vf_ticks_total = 0;

static void DWT_Init(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

/* Exported functions prototypes ---------------------------------------------*/
void Error_Handler(void);
void SystemClock_Config(void);
void initialise_monitor_handles(void);

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{
	HAL_Init();
    SystemClock_Config();
    initialise_monitor_handles();
    DWT_Init();

    printf("Semihosting printf is enabled.\r\n");

    static double w_vec[VF_MAX_FREQ_POINTS] = {0.0};
    uint32_t N = (uint32_t)(sizeof(f_vec) / sizeof(f_vec[0]));
    if (N > VF_MAX_FREQ_POINTS)
    {
        N = VF_MAX_FREQ_POINTS;
    }

    // Hz to rad: w = 2*pi*f
    for (uint32_t i = 0; i < N; i++)
    {
    	w_vec[i] = 2.0 * M_PI * f_vec[i];
    }

    /* Arrays sized for maximum possible values */
    static double residues[1 + VF_MAX_FIR_ORDER + VF_MAX_POLES] = {0.0};
    static double poles_r[VF_MAX_POLES] = {0.0};
    static vf_complex_t poles_c[VF_MAX_POLES];

    /* Best result storage */
    static double best_residues[1 + VF_MAX_FIR_ORDER + VF_MAX_POLES] = {0.0};
    static double best_poles_r[VF_MAX_POLES] = {0.0};
    static vf_complex_t best_poles_c[VF_MAX_POLES];
    uint16_t best_no = 0, best_nr = 0, best_nc = 0;
    uint16_t best_init_no = 0, best_init_nr = 0, best_init_nc = 0;  /* Initial values that gave best result */
    double best_mse_err = 1e30;  /* Track best MSE (lower is better) */
    double best_w_err = 1e30;    /* Track best w_err */
    uint16_t best_iterations = 0;
    bool found = false;

    printf("\n[DBG] Before vf_init_workspace()\n");
    vf_init_workspace(&vf_workspace);
//    memset(&vf_workspace, 0, sizeof(vf_workspace));
    printf("[DBG] After vf_init_workspace()\n");

    printf("\n=== Starting model order search ===\n");

    for (uint32_t idx_nc = 0; idx_nc < NC_SEARCH_LEN && !found; idx_nc++)
    {
        uint16_t nc = nc_search[idx_nc];
        if (nc > MAX_ORDER) break;

        for (uint32_t idx_nr = 0; idx_nr < NR_SEARCH_LEN && !found; idx_nr++)
        {
            uint16_t nr = nr_search[idx_nr];
            if (nr > MAX_ORDER) break;

            for (uint32_t idx_no = 0; idx_no < NO_SEARCH_LEN && !found; idx_no++)
            {
                uint16_t no = no_search[idx_no];
                if (no > MAX_ORDER) break;

//                printf("\n--- Trying no=%u, nr=%u, nc=%u ---\n", no, nr, nc);

                /* Reset arrays */
                for (uint32_t i = 0; i < sizeof(residues)/sizeof(residues[0]); i++) residues[i] = 0.0;
                for (uint32_t i = 0; i < sizeof(poles_r)/sizeof(poles_r[0]); i++) poles_r[i] = 0.0;

                /* Configure and run VF */
                vf_init_config(&vf_config, Ts, no, nr, nc);
                uint32_t dwt_start = DWT->CYCCNT;
                vf_status status = vf_fir_zd_vf(w_vec,
                                                abs_mag_vec,
                                                rad_phase_vec,
                                                (uint16_t)N,
                                                &vf_config,
                                                residues,
                                                poles_r,
                                                poles_c,
                                                &vf_workspace,
                                                &vf_result);
                uint32_t dwt_end = DWT->CYCCNT;
                vf_ticks_last = dwt_end - dwt_start;
                vf_ticks_total += vf_ticks_last;
                if (vf_ticks_last > vf_ticks_max)
                {
                    vf_ticks_max = vf_ticks_last;
                }

//                printf("vf_fir_zd_vf ticks: last=%lu max=%lu\r\n",
//                       (unsigned long)vf_ticks_last,
//                       (unsigned long)vf_ticks_max);

//                printf("  Status: %d, Success: %s, Iterations: %u\n",
//                       status, vf_result.success ? "YES" : "NO", vf_result.iterations);
//                printf("  Calc: no=%u, nr=%u, nc=%u\n",
//                       vf_result.calc_no, vf_result.calc_nr, vf_result.calc_nc);
//                printf("  MSE: %e, w_err: %e\n", vf_result.mse_err, vf_result.w_err);

                /* Track best result (lowest mse_err), regardless of success flag */
                /* Only update if mse_err is valid (not NaN/Inf) and better than current best */
                /* Also require at least 1 iteration and mse_err > 0 (0.0 means not computed) */
                bool mse_valid = (status == VF_MATH_SUCCESS) &&
                                 (vf_result.iterations > 0) &&
                                 isfinite(vf_result.mse_err) &&
                                 (vf_result.mse_err > 0.0);  /* > 0, not >= 0 */
                bool w_err_valid = isfinite(vf_result.w_err) && (vf_result.w_err > 0.0);

                if (mse_valid && (vf_result.mse_err < best_mse_err))
                {
                    best_mse_err = vf_result.mse_err;
                    best_w_err = w_err_valid ? vf_result.w_err : 1e30;
                    best_iterations = vf_result.iterations;
                    best_no = vf_result.calc_no;
                    best_nr = vf_result.calc_nr;
                    best_nc = vf_result.calc_nc;
                    best_init_no = no;
                    best_init_nr = nr;
                    best_init_nc = nc;

                    /* Save best results */
                    uint32_t n_residues = 1 + best_no + best_nr + best_nc;
                    for (uint32_t i = 0; i < n_residues; i++) best_residues[i] = residues[i];
                    for (uint32_t i = 0; i < best_nr; i++) best_poles_r[i] = poles_r[i];
                    for (uint32_t i = 0; i < best_nc; i++) best_poles_c[i] = poles_c[i];

//                    printf("  >>> New best MSE: %e (init: no=%u, nr=%u, nc=%u)\n",
//                           best_mse_err, best_init_no, best_init_nr, best_init_nc);
                }
                else if (!mse_valid)
                {
//                    printf("  [SKIPPED: invalid MSE]\n");
                }

                /* Check if we found a valid model (converged) */
                if (vf_result.success)
                {
                    found = true;
  //                  printf("\n*** Found valid model (converged)! ***\n");
                    break;
                }
            }
            if (vf_result.success)
            {
                found = true;
  //              printf("\n*** Found valid model (converged)! ***\n");
                break;
            }
        }
        if (vf_result.success)
        {
            found = true;
            printf("\n*** Found valid model (converged)! ***\n");
            break;
        }
    }

    /* Report results */
    printf("\n");
    printf("========================================\n");
    if (found)
    {
        printf("=== CONVERGED MODEL FOUND ===\n");
    }
    else
    {
        printf("=== BEST MODEL (NOT CONVERGED) ===\n");
        printf("Note: No model met convergence threshold.\n");
        printf("      Showing best result by MSE.\n");
    }
    printf("========================================\n");

    printf("\nInitial order tried: no=%u, nr=%u, nc=%u\n", best_init_no, best_init_nr, best_init_nc);
    printf("Final order:         no=%u, nr=%u, nc=%u\n", best_no, best_nr, best_nc);
    printf("Iterations: %u\n", best_iterations);
    printf("MSE:   %e\n", best_mse_err);
    printf("w_err: %e\n", best_w_err);
    printf("Total ticks: %llu\n", (unsigned long long)vf_ticks_total);

    printf("\nResidues (%u total):\n", 1 + best_no + best_nr + best_nc);
    uint32_t n_residues = 1 + best_no + best_nr + best_nc;
    for (uint32_t i = 0; i < n_residues; i++)
    {
        printf("  R[%u] = %e\n", i, best_residues[i]);
    }

    if (best_nr > 0)
    {
        printf("\nReal poles (%u):\n", best_nr);
        for (uint32_t i = 0; i < best_nr; i++)
        {
            printf("  p_r[%u] = %e\n", i, best_poles_r[i]);
        }
    }

    if (best_nc > 0)
    {
        printf("\nComplex poles (%u):\n", best_nc);
        for (uint32_t i = 0; i < best_nc; i++)
        {
            printf("  p_c[%u] = %e + %ei\n", i, best_poles_c[i].re, best_poles_c[i].im);
        }
    }

    printf("\n========================================\n");

    /* ================================================================
     * MATLAB-compatible output - copy everything below this line
     * ================================================================ */
    printf("\n%% ========== MATLAB CODE - COPY FROM HERE ==========\n");
    printf("%% Model order\n");
    printf("no = %u;\n", best_no);
    printf("nr = %u;\n", best_nr);
    printf("nc = %u;\n", best_nc);

    printf("\n%% Residues [1 + no + nr + nc elements]\n");
    printf("residues = [\n");
    for (uint32_t i = 0; i < n_residues; i++)
    {
        printf("    %.15e;  %% R[%u]", best_residues[i], i);
        if (i == 0) printf(" - constant term");
        else if (i <= best_no) printf(" - FIR z^-%u", i);
        else if (i <= best_no + best_nr) printf(" - real pole %u", i - best_no);
        else printf(" - complex pole %u", i - best_no - best_nr);
        printf("\n");
    }
    printf("];\n");

    if (best_nr > 0)
    {
        printf("\n%% Real poles [nr elements]\n");
        printf("poles_r = [\n");
        for (uint32_t i = 0; i < best_nr; i++)
        {
            printf("    %.15e;  %% p_r[%u]\n", best_poles_r[i], i);
        }
        printf("];\n");
    }
    else
    {
        printf("\n%% Real poles (none)\n");
        printf("poles_r = [];\n");
    }

    if (best_nc > 0)
    {
        printf("\n%% Complex poles [nc elements]\n");
        printf("poles_c = [\n");
        for (uint32_t i = 0; i < best_nc; i++)
        {
            if (best_poles_c[i].im >= 0)
                printf("    %.15e + %.15ei;  %% p_c[%u]\n",
                       best_poles_c[i].re, best_poles_c[i].im, i);
            else
                printf("    %.15e - %.15ei;  %% p_c[%u]\n",
                       best_poles_c[i].re, -best_poles_c[i].im, i);
        }
        printf("];\n");
    }
    else
    {
        printf("\n%% Complex poles (none)\n");
        printf("poles_c = [];\n");
    }

    printf("%% ========== END MATLAB CODE ==========\n");
    LL_mDelay(100);

    while (1)
    {

    	LL_mDelay(100);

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
