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
#include "bench_timer.h"
#include "heap.h"
#include "serial_conn.h"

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
UART_HandleTypeDef huart2;

/* USER CODE BEGIN PV */
static Heap heap;

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_USART2_UART_Init(void);
static void pack_u16_le(uint8_t *dst, uint16_t value);
static void pack_u32_le(uint8_t *dst, uint32_t value);
static void pack_u64_le(uint8_t *dst, uint64_t value);
static uint32_t run_energy_burn(uint16_t iterations);

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
static void pack_u16_le(uint8_t *dst, uint16_t value)
{
  dst[0] = (uint8_t)(value & 0xFFu);
  dst[1] = (uint8_t)((value >> 8u) & 0xFFu);
}

static void pack_u32_le(uint8_t *dst, uint32_t value)
{
  dst[0] = (uint8_t)(value & 0xFFu);
  dst[1] = (uint8_t)((value >> 8u) & 0xFFu);
  dst[2] = (uint8_t)((value >> 16u) & 0xFFu);
  dst[3] = (uint8_t)((value >> 24u) & 0xFFu);
}

static void pack_u64_le(uint8_t *dst, uint64_t value)
{
  for (uint8_t i = 0u; i < 8u; ++i) {
    dst[i] = (uint8_t)((value >> (8u * i)) & 0xFFu);
  }
}

static uint32_t run_energy_burn(uint16_t iterations)
{
  volatile int16_t sink = 0;
  heap_inicializar(&heap);
  LD2_GPIO_Port->BSRR = LD2_Pin;
  uint32_t t0 = HAL_GetTick();

  for (uint16_t it = 0u; it < iterations; ++it) {
    uint32_t state = (uint32_t)it + 1u;
    for (uint16_t i = 0u; i < 1000u; ++i) {
      state = state * 1664525u + 1013904223u;
      (void)heap_inserir(&heap, (int16_t)(state >> 16u));
    }
    for (uint16_t i = 0u; i < 1000u; ++i) {
      int16_t maior = 0;
      (void)heap_remover_maximo(&heap, &maior);
      sink = maior;
    }
  }

  (void)sink;
  uint32_t elapsed_ms = HAL_GetTick() - t0;
  LD2_GPIO_Port->BSRR = ((uint32_t)LD2_Pin << 16u);
  heap_inicializar(&heap);
  return elapsed_ms;
}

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

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_USART2_UART_Init();
  /* USER CODE BEGIN 2 */
  heap_inicializar(&heap);
  bench_timer_init();

  uint8_t rx_buf[MAX_PACKET_SIZE];
  uint8_t tx_buf[MAX_PACKET_SIZE];
  SerialCommand cmd;
  size_t size = 0u;
  ReceiveStatus r_status;

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    if (HAL_GPIO_ReadPin(B1_GPIO_Port, B1_Pin) == GPIO_PIN_RESET) {
      (void)run_energy_burn(500u);
    }

    r_status = receive_packet(&huart2, &cmd, &size, rx_buf);
    if (r_status != RECEIVE_OK) {
      if (r_status == RECEIVE_FAIL_END) {
        tx_buf[0] = (uint8_t)ERR_CHECKSUM;
        send_packet(&huart2, cmd, 1u, tx_buf);
      }
      continue;
    }

    switch (cmd) {
      case CMD_PUSH: {
        if (size != 2u) {
          tx_buf[0] = (uint8_t)ERR_INVALID_SIZE;
          send_packet(&huart2, cmd, 1u, tx_buf);
          break;
        }
        int16_t valor = (int16_t)((uint16_t)rx_buf[0] | ((uint16_t)rx_buf[1] << 8u));
        bench_timer_start();
        bool ok = heap_inserir(&heap, valor);
        bench_timer_stop_and_accumulate();
        tx_buf[0] = ok ? (uint8_t)STATUS_OK : (uint8_t)ERR_OVERFLOW;
        send_packet(&huart2, cmd, 1u, tx_buf);
        break;
      }

      case CMD_POP: {
        if (size != 0u) {
          tx_buf[0] = (uint8_t)ERR_INVALID_SIZE;
          send_packet(&huart2, cmd, 1u, tx_buf);
          break;
        }
        int16_t maior = 0;
        bench_timer_start();
        bool ok = heap_remover_maximo(&heap, &maior);
        bench_timer_stop_and_accumulate();
        if (!ok) {
          tx_buf[0] = (uint8_t)ERR_UNDERFLOW;
          send_packet(&huart2, cmd, 1u, tx_buf);
          break;
        }
        tx_buf[0] = (uint8_t)STATUS_OK;
        pack_u16_le(&tx_buf[1], (uint16_t)maior);
        send_packet(&huart2, cmd, 3u, tx_buf);
        break;
      }

      case CMD_GET_SIZE: {
        if (size != 0u) {
          tx_buf[0] = (uint8_t)ERR_INVALID_SIZE;
          send_packet(&huart2, cmd, 1u, tx_buf);
          break;
        }
        tx_buf[0] = (uint8_t)STATUS_OK;
        pack_u16_le(&tx_buf[1], (uint16_t)heap.tamanho);
        send_packet(&huart2, cmd, 3u, tx_buf);
        break;
      }

      case CMD_GET_MAX_SIZE: {
        if (size != 0u) {
          tx_buf[0] = (uint8_t)ERR_INVALID_SIZE;
          send_packet(&huart2, cmd, 1u, tx_buf);
          break;
        }
        tx_buf[0] = (uint8_t)STATUS_OK;
        pack_u16_le(&tx_buf[1], (uint16_t)HEAP_CAPACIDADE);
        send_packet(&huart2, cmd, 3u, tx_buf);
        break;
      }

      case CMD_CLEAR: {
        if (size != 0u) {
          tx_buf[0] = (uint8_t)ERR_INVALID_SIZE;
          send_packet(&huart2, cmd, 1u, tx_buf);
          break;
        }
        heap_inicializar(&heap);
        bench_timer_reset_stats();
        tx_buf[0] = (uint8_t)STATUS_OK;
        send_packet(&huart2, cmd, 1u, tx_buf);
        break;
      }

      case CMD_GET_STATS: {
        if (size != 0u) {
          tx_buf[0] = (uint8_t)ERR_INVALID_SIZE;
          send_packet(&huart2, cmd, 1u, tx_buf);
          break;
        }
        uint64_t total_cycles = 0u;
        uint32_t op_count = 0u;
        uint32_t sysclk_hz = 0u;
        bench_timer_get_stats(&total_cycles, &op_count, &sysclk_hz);
        tx_buf[0] = (uint8_t)STATUS_OK;
        pack_u64_le(&tx_buf[1], total_cycles);
        pack_u32_le(&tx_buf[9], op_count);
        pack_u32_le(&tx_buf[13], sysclk_hz);
        send_packet(&huart2, cmd, 17u, tx_buf);
        break;
      }

      case CMD_ENERGY_BURN: {
        if (size != 2u) {
          tx_buf[0] = (uint8_t)ERR_INVALID_SIZE;
          send_packet(&huart2, cmd, 1u, tx_buf);
          break;
        }
        uint16_t iterations = (uint16_t)rx_buf[0] | ((uint16_t)rx_buf[1] << 8u);
        uint32_t elapsed_ms = run_energy_burn(iterations);
        tx_buf[0] = (uint8_t)STATUS_OK;
        pack_u32_le(&tx_buf[1], elapsed_ms);
        send_packet(&huart2, cmd, 5u, tx_buf);
        break;
      }

      default:
        tx_buf[0] = (uint8_t)ERR_INVALID_CMD;
        send_packet(&huart2, cmd, 1u, tx_buf);
        break;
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

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL12;
  RCC_OscInitStruct.PLL.PREDIV = RCC_PREDIV_DIV1;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_1) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief USART2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART2_UART_Init(void)
{

  /* USER CODE BEGIN USART2_Init 0 */

  /* USER CODE END USART2_Init 0 */

  /* USER CODE BEGIN USART2_Init 1 */

  /* USER CODE END USART2_Init 1 */
  huart2.Instance = USART2;
  huart2.Init.BaudRate = 38400;
  huart2.Init.WordLength = UART_WORDLENGTH_8B;
  huart2.Init.StopBits = UART_STOPBITS_1;
  huart2.Init.Parity = UART_PARITY_NONE;
  huart2.Init.Mode = UART_MODE_TX_RX;
  huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart2.Init.OverSampling = UART_OVERSAMPLING_16;
  huart2.Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
  huart2.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;
  if (HAL_UART_Init(&huart2) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART2_Init 2 */

  /* USER CODE END USART2_Init 2 */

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
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOF_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin : B1_Pin */
  GPIO_InitStruct.Pin = B1_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_FALLING;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(B1_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : LD2_Pin */
  GPIO_InitStruct.Pin = LD2_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(LD2_GPIO_Port, &GPIO_InitStruct);

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */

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
