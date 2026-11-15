/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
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
#include "main.h"
#include "can.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "hal_led.h"
#include "hal_buzzer.h"
#include "hal_key.h"
#include "hal_ir.h"
#include "hal_oled.h"
#include "hal_can.h"
#include "hal_uart.h"
#include "app/app_led.h"
#include "app/app_oled.h"
#include "app/app_key.h"
#include "app/app_uart.h"
#include "app/app_buzzer.h"
#include "app/app_alarm.h"
#include "app/app_fsm.h"
#include "app/app_net_comm.h"
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include "queue.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
SemaphoreHandle_t oled_mutex;
QueueHandle_t     xKeyEventQueue;
TaskHandle_t      LED_TaskHandler;
TaskHandle_t      KEY_TaskHandler;
typedef struct { uint8_t event_id; uint8_t count; } KEY_INFO_T;
#define QueueLength 10
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */
  /* TIM1 的 1ms 时基已由 HAL_RCC_ClockConfig() 自动重新校准，无需额外调用 */
  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_CAN_Init();
  MX_USART2_UART_Init();
  MX_TIM2_Init();
  MX_USART1_UART_Init();
  /* USER CODE BEGIN 2 */
  MyCAN_Init();          /* 滤波器配置，CubeMX 没生成 */
  hal_uart_init();           /* 打开接收中断 */
  OLED_Init();
  app_led_init();
  app_buzzer_init();
  app_alarm_init();
  app_net_comm_init();

  oled_mutex     = xSemaphoreCreateMutex();
  xKeyEventQueue = xQueueCreate(QueueLength, sizeof(KEY_INFO_T));

#define TASK_CREATE_OK(fn, name, stack, prio, handle) \
      if(xTaskCreate(fn, name, stack, NULL, prio, handle) != pdPASS) \
          hal_uart_printf("create %s FAILED\r\n", name)

  TASK_CREATE_OK(app_led_task,    "led",     256, 1, &LED_TaskHandler);
  TASK_CREATE_OK(app_oled_task,   "oled",    256, 1, NULL);
  TASK_CREATE_OK(app_key_task,    "key",     256, 1, &KEY_TaskHandler);
  TASK_CREATE_OK(app_uart_task,   "uart",    384, 1, NULL);
  TASK_CREATE_OK(app_alarm_task,  "alarm",   384, 3, NULL);
  TASK_CREATE_OK(app_buzzer_task, "buzzer",  256, 2, NULL);
  TASK_CREATE_OK(app_net_comm_task, "net_comm", 256, 2, NULL);

  // fsm_start_with_simulate(FSM_STATE_IDLE, 10);
  vTaskStartScheduler();

  hal_uart_printf("scheduler start FAILED (heap exhausted?)\r\n");
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL9;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */
/**
 * @brief 栈溢出钩子（configCHECK_FOR_STACK_OVERFLOW = 2 时必须实现）
 * @note  刻意只调用 hal_uart_send_string 而不用 uart_printf：
 *        此处栈已被破坏，不能再使用 vsnprintf 这类开销大的函数。
 */
void vApplicationStackOverflowHook(TaskHandle_t xTask, char *pcTaskName)
{
    (void)xTask;
    hal_uart_send_string("\r\n[!!] STACK OVERFLOW: ");
    hal_uart_send_string(pcTaskName);
    hal_uart_send_string("\r\n");
    for (;;)
    {
    }
}
/* USER CODE END 4 */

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
#ifdef USE_FULL_ASSERT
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
