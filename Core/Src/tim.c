/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    tim.c
  * @brief   This file provides code for the configuration
  *          of the TIM instances.
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "tim.h"

/* USER CODE BEGIN 0 */
/* Private function prototypes -----------------------------------------------*/
static void tim1_config_1ms(void);

/**
 * @brief  把 TIM1 配置成 1 ms 更新中断（配置后不启动计数）
 * @note   F1 上 APB2 预分频不为 1 时，挂在 APB2 的定时器时钟 = PCLK2 × 2。
 *         本项目 APB2 = HCLK/1（PCLK2 = 72 MHz），故 TIM1 时钟 = 72 MHz。
 */
static void tim1_config_1ms(void)
{
    RCC_ClkInitTypeDef clkconfig;
    uint32_t           flatency;
    uint32_t           timclock;

    __HAL_RCC_TIM1_CLK_ENABLE();

    HAL_RCC_GetClockConfig(&clkconfig, &flatency);

    if (clkconfig.APB2CLKDivider == RCC_HCLK_DIV1)
    {
        timclock = HAL_RCC_GetPCLK2Freq();
    }
    else
    {
        timclock = 2UL * HAL_RCC_GetPCLK2Freq();
    }

    TIM1->CR1 &= ~TIM_CR1_CEN;                             /* 先停计数         */
    TIM1->PSC  = (uint16_t)((timclock / 1000000UL) - 1UL); /* → 1 MHz 计数时钟 */
    TIM1->ARR  = (uint16_t)(1000UL - 1UL);                 /* → 1 ms 更新周期  */
    TIM1->RCR  = 0U;                                       /* 重复计数器清零   */
    TIM1->CR1  = TIM_CR1_URS;                              /* 仅溢出才产生更新 */
    TIM1->EGR  = TIM_EGR_UG;                               /* 装载 PSC/ARR     */
    TIM1->SR   = 0UL;                                      /* 清更新标志       */
    TIM1->DIER = TIM_DIER_UIE;                             /* 开更新中断       */
}

/**
 * @brief  覆盖 stm32f1xx_hal.c 中的 __weak HAL_InitTick()
 * @note   由 HAL_Init() 内部调用。此处改由 TIM1 提供时基，
 *         SysTick 不再被 HAL 占用，完全留给 FreeRTOS。
 */
HAL_StatusTypeDef HAL_InitTick(uint32_t TickPriority)
{
    tim1_config_1ms();

    HAL_NVIC_SetPriority(TIM1_UP_IRQn, TickPriority, 0U);
    HAL_NVIC_EnableIRQ(TIM1_UP_IRQn);

    TIM1->CR1 |= TIM_CR1_CEN;                              /* 启动计数 */

    /* HAL 约定：记录时基优先级，供后续 HAL_RCC_ClockConfig() 复用。
     * 必须赋值：否则它传入的 uwTickPrio 保持初值 (1<<4)=16，
     * 经 4 位抢占优先级截断后变成 0，时基中断会被悄悄配成最高优先级。 */
    uwTickPrio = TickPriority;

    return HAL_OK;
}
/* USER CODE END 0 */

TIM_HandleTypeDef htim2;

/* TIM2 init function */
void MX_TIM2_Init(void)
{
    /* USER CODE BEGIN TIM2_Init 0 */

    /* USER CODE END TIM2_Init 0 */

    TIM_MasterConfigTypeDef sMasterConfig = {0};
    TIM_IC_InitTypeDef sConfigIC = {0};

    /* USER CODE BEGIN TIM2_Init 1 */

    /* USER CODE END TIM2_Init 1 */
    htim2.Instance = TIM2;
    htim2.Init.Prescaler = 71;
    htim2.Init.CounterMode = TIM_COUNTERMODE_UP;
    htim2.Init.Period = 65535;
    htim2.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
    htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
    if (HAL_TIM_IC_Init(&htim2) != HAL_OK)
    {
        Error_Handler();
    }
    sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
    sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
    if (HAL_TIMEx_MasterConfigSynchronization(&htim2, &sMasterConfig) != HAL_OK)
    {
        Error_Handler();
    }
    sConfigIC.ICPolarity = TIM_INPUTCHANNELPOLARITY_FALLING;
    sConfigIC.ICSelection = TIM_ICSELECTION_DIRECTTI;
    sConfigIC.ICPrescaler = TIM_ICPSC_DIV1;
    sConfigIC.ICFilter = 0;
    if (HAL_TIM_IC_ConfigChannel(&htim2, &sConfigIC, TIM_CHANNEL_1) != HAL_OK)
    {
        Error_Handler();
    }
    /* USER CODE BEGIN TIM2_Init 2 */

    /* USER CODE END TIM2_Init 2 */
}

void HAL_TIM_IC_MspInit(TIM_HandleTypeDef* tim_icHandle)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    if(tim_icHandle->Instance==TIM2)
    {
    /* USER CODE BEGIN TIM2_MspInit 0 */

    /* USER CODE END TIM2_MspInit 0 */
        /* TIM2 clock enable */
        __HAL_RCC_TIM2_CLK_ENABLE();

        __HAL_RCC_GPIOA_CLK_ENABLE();
        /**TIM2 GPIO Configuration
        PA0-WKUP     ------> TIM2_CH1
        */
        GPIO_InitStruct.Pin = GPIO_PIN_0;
        GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
        GPIO_InitStruct.Pull = GPIO_NOPULL;
        HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

        /* TIM2 interrupt Init */
        HAL_NVIC_SetPriority(TIM2_IRQn, 0, 0);
        HAL_NVIC_EnableIRQ(TIM2_IRQn);
    /* USER CODE BEGIN TIM2_MspInit 1 */

    /* USER CODE END TIM2_MspInit 1 */
    }
}

void HAL_TIM_IC_MspDeInit(TIM_HandleTypeDef* tim_icHandle)
{
    if(tim_icHandle->Instance==TIM2)
    {
    /* USER CODE BEGIN TIM2_MspDeInit 0 */

    /* USER CODE END TIM2_MspDeInit 0 */
        /* Peripheral clock disable */
        __HAL_RCC_TIM2_CLK_DISABLE();

        /**TIM2 GPIO Configuration
        PA0-WKUP     ------> TIM2_CH1
        */
        HAL_GPIO_DeInit(GPIOA, GPIO_PIN_0);

        /* TIM2 interrupt Deinit */
        HAL_NVIC_DisableIRQ(TIM2_IRQn);
    /* USER CODE BEGIN TIM2_MspDeInit 1 */

    /* USER CODE END TIM2_MspDeInit 1 */
    }
}

/* USER CODE BEGIN 1 */

/* USER CODE END 1 */

