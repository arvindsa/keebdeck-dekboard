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

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <string.h>
#include <stdio.h>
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
UART_HandleTypeDef huart2;
volatile uint8_t wakeup_edge = 0;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_USART2_UART_Init(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
static const uint16_t  row_pins[6]  = {R0_Pin, R1_Pin, R2_Pin, R3_Pin, R4_Pin, R5_Pin};
static GPIO_TypeDef   *row_ports[6] = {R0_GPIO_Port, R1_GPIO_Port, R2_GPIO_Port,
                                        R3_GPIO_Port, R4_GPIO_Port, R5_GPIO_Port};

/* NULL = no physical key at that matrix position */
static const char * const keymap[6][13] = {
  /* R0 */ {NULL,   "Esc", "Sq",   "Tri",  "Crs",  NULL,  NULL,  NULL,  "Circ","Spade","Diam","BS",  NULL  },
  /* R1 */ {"~",    "1",   "2",    "3",    "4",    "5",   "6",   "7",   "8",   "9",   "0",   "-",   "="   },
  /* R2 */ {"Tab",  "Q",   "W",    "E",    "R",    "T",   "Y",   "U",   "I",   "O",   "P",   "[",   "]"   },
  /* R3 */ {"Fn",   "A",   "S",    "D",    "F",    "G",   "H",   "J",   "K",   "L",   ";",   "'",   "Ent" },
  /* R4 */ {"LSft", "Z",   "X",    "C",    "V",    "B",   "N",   "M",   ",",   ".",   "/",   "Up",  "RSft"},
  /* R5 */ {"LCtl", "Styl","LAlt", "\\",   "Spc",  NULL,  "Spc", "Spc", NULL,  "RAlt","Left","Down","Rght"},
};

#define DEBOUNCE_COUNT   5u
#define REPEAT_DELAY_MS  500u
#define REPEAT_RATE_MS   50u
#define SLEEP_TIMEOUT_MS 5000u

static uint8_t  key_state[6][13];
static uint8_t  key_count[6][13];
static uint32_t key_press_tick[6][13];
static uint32_t key_rpt_tick[6][13];
static uint32_t last_activity_tick;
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
  /* DEBUG ONLY — remove both lines before final deployment to save power
     and prevent SWD access on shipped hardware */
  __HAL_RCC_DBGMCU_CLK_ENABLE();
  SET_BIT(DBGMCU->CR, DBGMCU_CR_DBG_STOP);
  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */
  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_USART2_UART_Init();
  /* USER CODE BEGIN 2 */
  HAL_UART_Transmit(&huart2, (uint8_t *)"B\r\n", 3, 50);
  int r = 0;
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    if (wakeup_edge)
    {
      wakeup_edge = 0;
      last_activity_tick = HAL_GetTick();
    }

    /* Drive only row r HIGH, all others LOW */
    for (int i = 0; i < 6; i++)
      HAL_GPIO_WritePin(row_ports[i], row_pins[i], (i == r) ? GPIO_PIN_SET : GPIO_PIN_RESET);

    HAL_Delay(1); /* settle */

    /* Read all 13 columns */
    uint8_t c[13];
    c[0]  = HAL_GPIO_ReadPin(C0_GPIO_Port,  C0_Pin)  ? 1 : 0;
    c[1]  = HAL_GPIO_ReadPin(C1_GPIO_Port,  C1_Pin)  ? 1 : 0;
    c[2]  = HAL_GPIO_ReadPin(C2_GPIO_Port,  C2_Pin)  ? 1 : 0;
    c[3]  = HAL_GPIO_ReadPin(C3_GPIO_Port,  C3_Pin)  ? 1 : 0;
    c[4]  = HAL_GPIO_ReadPin(C4_GPIO_Port,  C4_Pin)  ? 1 : 0;
    c[5]  = HAL_GPIO_ReadPin(C5_GPIO_Port,  C5_Pin)  ? 1 : 0;
    c[6]  = HAL_GPIO_ReadPin(C6_GPIO_Port,  C6_Pin)  ? 1 : 0;
    c[7]  = HAL_GPIO_ReadPin(C7_GPIO_Port,  C7_Pin)  ? 1 : 0;
    c[8]  = HAL_GPIO_ReadPin(C8_GPIO_Port,  C8_Pin)  ? 1 : 0;
    c[9]  = HAL_GPIO_ReadPin(C9_GPIO_Port,  C9_Pin)  ? 1 : 0;
    c[10] = HAL_GPIO_ReadPin(C10_GPIO_Port, C10_Pin) ? 1 : 0;
    c[11] = HAL_GPIO_ReadPin(C11_GPIO_Port, C11_Pin) ? 1 : 0;
    c[12] = HAL_GPIO_ReadPin(C12_GPIO_Port, C12_Pin) ? 1 : 0;

    for (int col = 0; col < 13; col++)
    {
      if (keymap[r][col] == NULL) continue;

      if (c[col] != key_state[r][col])
      {
        if (++key_count[r][col] >= DEBOUNCE_COUNT)
        {
          key_state[r][col] = c[col];
          key_count[r][col] = 0;
          if (c[col])
          {
            key_press_tick[r][col] = HAL_GetTick();
            key_rpt_tick[r][col]   = HAL_GetTick();
            last_activity_tick     = HAL_GetTick();
            char buf[16];
            int len = snprintf(buf, sizeof(buf), "%s\r\n", keymap[r][col]);
            HAL_UART_Transmit(&huart2, (uint8_t *)buf, len, 50);
          }
        }
      }
      else
      {
        key_count[r][col] = 0;
        if (key_state[r][col])
        {
          uint32_t now = HAL_GetTick();
          if ((now - key_press_tick[r][col] >= REPEAT_DELAY_MS) &&
              (now - key_rpt_tick[r][col]   >= REPEAT_RATE_MS))
          {
            key_rpt_tick[r][col] = now;
            char buf[16];
            int len = snprintf(buf, sizeof(buf), "%s\r\n", keymap[r][col]);
            HAL_UART_Transmit(&huart2, (uint8_t *)buf, len, 50);
          }
        }
      }
    }

    r = (r + 1) % 6;

    /* After a full 6-row cycle, check for idle timeout */
    if (r == 0 && (HAL_GetTick() - last_activity_tick >= SLEEP_TIMEOUT_MS))
    {
      /* All rows HIGH so any keypress reaches PA0 through BAT54C */
      for (int i = 0; i < 6; i++)
        HAL_GPIO_WritePin(row_ports[i], row_pins[i], GPIO_PIN_SET);

      const char *msleep = "Sleeping...\r\n";
      HAL_UART_Transmit(&huart2, (uint8_t *)msleep, 13, 50);

      /* Let row-HIGH transients settle, then flush both EXTI and NVIC pending
         bits so a glitch captured during the row transition can't wake WFI */
      HAL_Delay(10);
      wakeup_edge = 0;
      __HAL_GPIO_EXTI_CLEAR_IT(GPIO_PIN_0);
      NVIC_ClearPendingIRQ(EXTI0_1_IRQn);

      /* Suspend SysTick — a pending tick interrupt causes WFI to return
         immediately on Cortex-M0+ without entering Stop1 */
      HAL_SuspendTick();

      /* Enter Stop 1 — wakes on PA0 EXTI rising edge */
      HAL_PWREx_EnterSTOP1Mode(PWR_STOPENTRY_WFI);

      /* --- Execution resumes here after wakeup --- */
      SystemClock_Config();   /* restore HSI 16 MHz */
      HAL_ResumeTick();
      HAL_UART_Transmit(&huart2, (uint8_t *)"W\r\n", 3, 50);
      last_activity_tick = HAL_GetTick();
      /* Prime debounce so the held wakeup key fires on the very next scan */
      memset(key_count, DEBOUNCE_COUNT - 1, sizeof(key_count));
    }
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

  /** Configure the main internal regulator output voltage
  */
  HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE2);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_NONE;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_HSI;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_1) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOA_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_7|LED_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pins : PA2 PA3 */
  GPIO_InitStruct.Pin = GPIO_PIN_2|GPIO_PIN_3;
  GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  GPIO_InitStruct.Alternate = GPIO_AF7_USART2;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /*Configure GPIO pins : PA7 LED_Pin */
  GPIO_InitStruct.Pin = GPIO_PIN_7|LED_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /* USER CODE BEGIN MX_GPIO_Init_2 */
  __HAL_RCC_GPIOB_CLK_ENABLE();
  __HAL_RCC_GPIOC_CLK_ENABLE();

  /* Rows R1-R5 on GPIOB: Output PP, drive HIGH before configuring */
  HAL_GPIO_WritePin(GPIOB, R1_Pin|R2_Pin|R3_Pin|R4_Pin|R5_Pin, GPIO_PIN_SET);
  GPIO_InitStruct.Pin   = R1_Pin|R2_Pin|R3_Pin|R4_Pin|R5_Pin;
  GPIO_InitStruct.Mode  = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull  = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /* R0 (PA7) already configured as output by CubeMX; override to HIGH */
  HAL_GPIO_WritePin(R0_GPIO_Port, R0_Pin, GPIO_PIN_SET);

  /* PA0 — EXTI rising edge (wakeup from BAT54C OR of all columns) */
  GPIO_InitStruct.Pin  = GPIO_PIN_0;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_RISING;
  GPIO_InitStruct.Pull = GPIO_PULLDOWN;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);
  HAL_NVIC_SetPriority(EXTI0_1_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(EXTI0_1_IRQn);

  /* Columns on GPIOA: C3,C4,C5,C6,C11,C12 — Input, pull-down */
  GPIO_InitStruct.Pin  = C3_Pin|C4_Pin|C5_Pin|C6_Pin|C11_Pin|C12_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLDOWN;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /* Columns on GPIOB: C7,C8,C9,C10 — Input, pull-down */
  GPIO_InitStruct.Pin  = C7_Pin|C8_Pin|C9_Pin|C10_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLDOWN;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /* Columns on GPIOC: C0,C1,C2 — Input, pull-down */
  GPIO_InitStruct.Pin  = C0_Pin|C1_Pin|C2_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLDOWN;
  HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);
  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */
void HAL_GPIO_EXTI_Rising_Callback(uint16_t GPIO_Pin)
{
  if (GPIO_Pin == GPIO_PIN_0)
  {
    static uint32_t last_tick = 0;
    uint32_t now = HAL_GetTick();
    if (now - last_tick >= 100)
    {
      wakeup_edge = 1;
      last_tick = now;
    }
  }
}
/* USER CODE END 4 */

static void MX_USART2_UART_Init(void)
{
  huart2.Instance                    = USART2;
  huart2.Init.BaudRate               = 115200;
  huart2.Init.WordLength             = UART_WORDLENGTH_8B;
  huart2.Init.StopBits               = UART_STOPBITS_1;
  huart2.Init.Parity                 = UART_PARITY_NONE;
  huart2.Init.Mode                   = UART_MODE_TX_RX;
  huart2.Init.HwFlowCtl              = UART_HWCONTROL_NONE;
  huart2.Init.OverSampling           = UART_OVERSAMPLING_16;
  huart2.Init.OneBitSampling         = UART_ONE_BIT_SAMPLE_DISABLE;
  huart2.Init.ClockPrescaler         = UART_PRESCALER_DIV1;
  huart2.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;
  if (HAL_UART_Init(&huart2) != HAL_OK)
  {
    Error_Handler();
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
