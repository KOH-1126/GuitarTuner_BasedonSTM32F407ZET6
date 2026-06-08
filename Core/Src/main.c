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
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "tuner_adc.h"
#include "tuner_fft.h"
#include "tuner_hps.h"
#include "tuner_window.h"
#include "music.h"

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */
#define THRESHOLD_CALIBRATION_MULTIPLIER (2.4f) //根据实际情况调整，过高可能漏掉弱音符，过低可能误报噪声
/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
ADC_HandleTypeDef hadc1;
DMA_HandleTypeDef hdma_adc1;

TIM_HandleTypeDef htim3;

UART_HandleTypeDef huart3;
UART_HandleTypeDef huart6;

/* USER CODE BEGIN PV */
#define TUNER_NOISE_CALIBRATION_COUNT (4U)

volatile uint16_t g_adc1_raw = 0U;
volatile float g_adc1_voltage = 0.0f;
uint16_t g_adc_buffer_a[TUNER_ADC_FRAME_SIZE];
uint16_t g_adc_buffer_b[TUNER_ADC_FRAME_SIZE];
int16_t fft_in[TUNER_ADC_FRAME_SIZE];
int16_t fft_spectrum[TUNER_RFFT_OUTPUT_SIZE];
int16_t fft_mag[TUNER_FFT_BIN_COUNT];
float hps_spectrum[TUNER_FFT_BIN_COUNT];
Tuner_HpsPeak hps_peak;
Note current_note;

float delta = 0.0f;
float alpha = 0.0f;
float beta = 0.0f;
float gamma_val = 0.0f;

volatile float g_hps_peak_threshold = 0.0f;

volatile uint16_t g_output_peak_bin = 0U;
volatile float g_output_hps_peak_value = 0.0f;
volatile float g_output_peak_frequency_hz = 0.0f;

volatile uint8_t g_adc_buffer_a_full = 0U;
volatile uint8_t g_adc_buffer_b_state = 0U;
volatile uint32_t g_adc_frame_count = 0U;
volatile uint32_t g_adc_overrun_count = 0U;

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_DMA_Init(void);
static void MX_ADC1_Init(void);
static void MX_TIM3_Init(void);
static void MX_USART3_UART_Init(void);
static void MX_USART6_UART_Init(void);
/* USER CODE BEGIN PFP */
void removeDC(const uint16_t *buffer, int16_t *removed, uint16_t size);
// void Tuner_UartPrintFftMagnitude(const int16_t *magnitude, uint16_t length);
// void Tuner_UartPrintHpsSpectrum(const float *spectrum, uint16_t length);
static void Tuner_CalibratePeakThreshold(void);
static void Tuner_ProcessCurrentFrame(Tuner_HpsPeak *peak);
static void Tuner_WaitForFreshFrameAt(uint32_t target_tick_ms, Tuner_HpsPeak *peak);
static void Tuner_MarkBufferReading(void);
static void Tuner_MarkBufferEmpty(void);
// static void Tuner_UartWriteText(const char *text);
static void Send2Screen(const char *format, ...);
static void Note2Screen(const Note *note);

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

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_ADC1_Init();
  MX_TIM3_Init();
  MX_USART3_UART_Init();
  MX_USART6_UART_Init();
  /* USER CODE BEGIN 2 */
  Send2Screen("page 0");
  Tuner_HammingInit(TUNER_ADC_FRAME_SIZE);
  Tuner_FftInit();

  if (HAL_ADC_Start_DMA(&hadc1, (uint32_t *)g_adc_buffer_a, TUNER_ADC_FRAME_SIZE) != HAL_OK)
  {
    Error_Handler();
  }

  if (HAL_TIM_Base_Start(&htim3) != HAL_OK)
  {
    Error_Handler();
  }

  Tuner_CalibratePeakThreshold();
  Send2Screen("page 1");
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    if (g_adc_buffer_b_state == 1U)
    {
      Tuner_MarkBufferReading();

      // 串口输出测试1
      // for(size_t i = 0U; i < TUNER_ADC_FRAME_SIZE; ++i)
      // {
      //   printf("%.2f\r\n", Tuner_AdcCountToVoltage(g_adc_buffer_b[i]));
      // }

      // Process one complete frame: DC removal, window, FFT, and HPS.
      Tuner_ProcessCurrentFrame(&hps_peak);

      if (hps_peak.value > g_hps_peak_threshold)
      {
        g_output_peak_bin = hps_peak.bin;
        g_output_hps_peak_value = hps_peak.value;
        g_output_peak_frequency_hz = hps_peak.frequency_hz;
        alpha = hps_spectrum[g_output_peak_bin-1];
        beta = hps_spectrum[g_output_peak_bin];
        gamma_val = hps_spectrum[g_output_peak_bin+1];
        delta = 0.5f * (alpha - gamma_val) / (alpha - 2.0f * beta + gamma_val);
        g_output_peak_frequency_hz += (delta * TUNER_ADC_SAMPLE_RATE_HZ) / (float)TUNER_ADC_FRAME_SIZE;
        
      }
      else
      {
        g_output_peak_bin = 0U;
        g_output_hps_peak_value = 0.0f;
        g_output_peak_frequency_hz = 0.0f;
      }

      // 串口输出测试2
      // Tuner_UartPrintHpsSpectrum(hps_spectrum, TUNER_FFT_BIN_COUNT);

      // 串口输出测试3
      // printf("%.2f\r\n", g_output_peak_frequency_hz);

      Frequency2Note(g_output_peak_frequency_hz, &current_note);

      Note2Screen(&current_note);

      Tuner_MarkBufferEmpty();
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
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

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
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_HSI;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_0) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief ADC1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_ADC1_Init(void)
{

  /* USER CODE BEGIN ADC1_Init 0 */

  /* USER CODE END ADC1_Init 0 */

  ADC_ChannelConfTypeDef sConfig = {0};

  /* USER CODE BEGIN ADC1_Init 1 */

  /* USER CODE END ADC1_Init 1 */

  /** Configure the global features of the ADC (Clock, Resolution, Data Alignment and number of conversion)
  */
  hadc1.Instance = ADC1;
  hadc1.Init.ClockPrescaler = ADC_CLOCK_SYNC_PCLK_DIV2;
  hadc1.Init.Resolution = ADC_RESOLUTION_12B;
  hadc1.Init.ScanConvMode = DISABLE;
  hadc1.Init.ContinuousConvMode = DISABLE;
  hadc1.Init.DiscontinuousConvMode = DISABLE;
  hadc1.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_RISING;
  hadc1.Init.ExternalTrigConv = ADC_EXTERNALTRIGCONV_T3_TRGO;
  hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
  hadc1.Init.NbrOfConversion = 1;
  hadc1.Init.DMAContinuousRequests = ENABLE;
  hadc1.Init.EOCSelection = ADC_EOC_SINGLE_CONV;
  if (HAL_ADC_Init(&hadc1) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure for the selected ADC regular channel its corresponding rank in the sequencer and its sample time.
  */
  sConfig.Channel = ADC_CHANNEL_4;
  sConfig.Rank = 1;
  sConfig.SamplingTime = ADC_SAMPLETIME_84CYCLES;
  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN ADC1_Init 2 */

  /* USER CODE END ADC1_Init 2 */

}

/**
  * @brief TIM3 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM3_Init(void)
{

  /* USER CODE BEGIN TIM3_Init 0 */

  /* USER CODE END TIM3_Init 0 */

  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};

  /* USER CODE BEGIN TIM3_Init 1 */

  /* USER CODE END TIM3_Init 1 */
  htim3.Instance = TIM3;
  htim3.Init.Prescaler = 79;
  htim3.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim3.Init.Period = 49;
  htim3.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim3.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim3) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim3, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_UPDATE;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim3, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM3_Init 2 */

  /* USER CODE END TIM3_Init 2 */

}

/**
  * @brief USART3 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART3_UART_Init(void)
{

  /* USER CODE BEGIN USART3_Init 0 */

  /* USER CODE END USART3_Init 0 */

  /* USER CODE BEGIN USART3_Init 1 */

  /* USER CODE END USART3_Init 1 */
  huart3.Instance = USART3;
  huart3.Init.BaudRate = 256000;
  huart3.Init.WordLength = UART_WORDLENGTH_8B;
  huart3.Init.StopBits = UART_STOPBITS_1;
  huart3.Init.Parity = UART_PARITY_NONE;
  huart3.Init.Mode = UART_MODE_TX_RX;
  huart3.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart3.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart3) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART3_Init 2 */

  /* USER CODE END USART3_Init 2 */

}

/**
  * @brief USART6 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART6_UART_Init(void)
{

  /* USER CODE BEGIN USART6_Init 0 */

  /* USER CODE END USART6_Init 0 */

  /* USER CODE BEGIN USART6_Init 1 */

  /* USER CODE END USART6_Init 1 */
  huart6.Instance = USART6;
  huart6.Init.BaudRate = 115200;
  huart6.Init.WordLength = UART_WORDLENGTH_8B;
  huart6.Init.StopBits = UART_STOPBITS_1;
  huart6.Init.Parity = UART_PARITY_NONE;
  huart6.Init.Mode = UART_MODE_TX_RX;
  huart6.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart6.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart6) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART6_Init 2 */

  /* USER CODE END USART6_Init 2 */

}

/**
  * Enable DMA controller clock
  */
static void MX_DMA_Init(void)
{

  /* DMA controller clock enable */
  __HAL_RCC_DMA2_CLK_ENABLE();

  /* DMA interrupt init */
  /* DMA2_Stream0_IRQn interrupt configuration */
  HAL_NVIC_SetPriority(DMA2_Stream0_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(DMA2_Stream0_IRQn);

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOC_CLK_ENABLE();

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */
void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *hadc)
{
  if (hadc->Instance != ADC1)
  {
    return;
  }

  g_adc_buffer_a_full = 1U;
  ++g_adc_frame_count;

  if (g_adc_buffer_b_state == 0U)
  {
    memcpy(g_adc_buffer_b, g_adc_buffer_a, sizeof(g_adc_buffer_a));
    g_adc_buffer_b_state = 1U;
    g_adc_buffer_a_full = 0U;
  }
  else
  {
    ++g_adc_overrun_count;
  }
}

static void Tuner_CalibratePeakThreshold(void)
{
  static const uint32_t calibration_offsets_ms[TUNER_NOISE_CALIBRATION_COUNT] = {
    500U,
    1000U,
    1500U,
    2000U,
  };
  const uint32_t start_tick = HAL_GetTick();
  float threshold_sum = 0.0f;
  Tuner_HpsPeak calibration_peak;

  for (uint16_t i = 0U; i < TUNER_NOISE_CALIBRATION_COUNT; ++i)
  {
    Tuner_WaitForFreshFrameAt(start_tick + calibration_offsets_ms[i], &calibration_peak);
    threshold_sum += calibration_peak.value;
  }

  g_hps_peak_threshold = THRESHOLD_CALIBRATION_MULTIPLIER * threshold_sum / (float)TUNER_NOISE_CALIBRATION_COUNT;
}

static void Tuner_WaitForFreshFrameAt(uint32_t target_tick_ms, Tuner_HpsPeak *peak)
{
  while ((int32_t)(HAL_GetTick() - target_tick_ms) < 0)
  {
  }

  Tuner_MarkBufferEmpty();

  while (g_adc_buffer_b_state != 1U)
  {
  }

  Tuner_MarkBufferReading();
  Tuner_ProcessCurrentFrame(peak);
  Tuner_MarkBufferEmpty();
}

static void Tuner_ProcessCurrentFrame(Tuner_HpsPeak *peak)
{
  removeDC(g_adc_buffer_b, fft_in, TUNER_ADC_FRAME_SIZE);
  Tuner_ApplyHammingQ15(fft_in, fft_in, TUNER_ADC_FRAME_SIZE);
  Tuner_FftMagnitudeQ15(fft_in, fft_spectrum, fft_mag);
  Tuner_HpsWeightedSpectrum(fft_mag,
                            hps_spectrum,
                            TUNER_FFT_BIN_COUNT,
                            TUNER_ADC_SAMPLE_RATE_HZ,
                            TUNER_ADC_FRAME_SIZE,
                            70.0f,
                            450.0f,
                            peak);
}

static void Tuner_MarkBufferReading(void)
{
  __disable_irq();
  g_adc_buffer_b_state = 2U;
  __enable_irq();
}

static void Tuner_MarkBufferEmpty(void)
{
  __disable_irq();
  g_adc_buffer_b_state = 0U;
  __enable_irq();
}

void removeDC(const uint16_t *buffer, int16_t *removed, uint16_t size)
{
  uint32_t sum = 0U;

  for (uint16_t i = 0U; i < size; ++i)
  {
    sum += buffer[i];
  }

  const int16_t mean = (int16_t)((sum + (size / 2U)) / size);

  for (uint16_t i = 0U; i < size; ++i)
  {
    removed[i] = (int16_t)buffer[i] - mean;
  }
}

// void Tuner_UartPrintFftMagnitude(const int16_t *magnitude, uint16_t length)
// {
//   char tx_buffer[16];

//   Tuner_UartWriteText("FFT:");

//   for (uint16_t i = 0U; i < length; ++i)
//   {
//     const int len = snprintf(tx_buffer,
//                              sizeof(tx_buffer),
//                              "%s%d",
//                              (i == 0U) ? "" : ",",
//                              (int)magnitude[i]);

//     if (len > 0)
//     {
//       const uint16_t tx_len = (len < (int)sizeof(tx_buffer))
//                                   ? (uint16_t)len
//                                   : (uint16_t)(sizeof(tx_buffer) - 1U);

//       HAL_UART_Transmit(&huart3,
//                         (uint8_t *)tx_buffer,
//                         tx_len,
//                         HAL_MAX_DELAY);
//     }
//   }

//   Tuner_UartWriteText("\r\n");
// }

// void Tuner_UartPrintHpsSpectrum(const float *spectrum, uint16_t length)
// {
//   char tx_buffer[20];

//   Tuner_UartWriteText("HPS:");

//   for (uint16_t i = 0U; i < length; ++i)
//   {
//     const int len = snprintf(tx_buffer,
//                              sizeof(tx_buffer),
//                              "%s%.6g",
//                              (i == 0U) ? "" : ",",
//                              (double)spectrum[i]);

//     if (len > 0)
//     {
//       const uint16_t tx_len = (len < (int)sizeof(tx_buffer))
//                                   ? (uint16_t)len
//                                   : (uint16_t)(sizeof(tx_buffer) - 1U);

//       HAL_UART_Transmit(&huart3,
//                         (uint8_t *)tx_buffer,
//                         tx_len,
//                         HAL_MAX_DELAY);
//     }
//   }

//   Tuner_UartWriteText("\r\n");
// }

// static void Tuner_UartWriteText(const char *text)
// {
//   HAL_UART_Transmit(&huart3,
//                     (uint8_t *)text,
//                     (uint16_t)strlen(text),
//                     HAL_MAX_DELAY);
// }

int _write(int file, char *ptr, int len)
{
    HAL_UART_Transmit(
        &huart3,
        (uint8_t *)ptr,
        len,
        HAL_MAX_DELAY);

    return len;
}

static void Send2Screen(const char *format, ...)
{
  static const uint8_t command_end[3] = {0xFFU, 0xFFU, 0xFFU};
  char command[64];
  va_list args;

  va_start(args, format);
  const int len = vsnprintf(command, sizeof(command), format, args);
  va_end(args);

  if (len <= 0)
  {
    return;
  }

  const uint16_t tx_len = (len < (int)sizeof(command))
                              ? (uint16_t)len
                              : (uint16_t)(sizeof(command) - 1U);

  HAL_UART_Transmit(&huart6,
                    (uint8_t *)command,
                    tx_len,
                    HAL_MAX_DELAY);
  HAL_UART_Transmit(&huart6,
                    (uint8_t *)command_end,
                    sizeof(command_end),
                    HAL_MAX_DELAY);
}

static void Note2Screen(const Note *note)
{
  Send2Screen("t0.txt=\"%c\"", note->name);
  Send2Screen("n0.val=%d", note->octave);
  if (note->sharp)
  {
    Send2Screen("t1.txt=\"#\"");
  }
  else
  {
    Send2Screen("t1.txt=\"\"");
  }

  if(note->error >=10)
  {
    Send2Screen("r4.val=0");
    Send2Screen("r3.val=0");
    Send2Screen("r2.val=0");
    Send2Screen("r1.val=1");
    if(note->error>30) Send2Screen("r0.val=1");
    else Send2Screen("r0.val=0");
  }
  else if(note->error <= -10)
  {
    Send2Screen("r3.val=1");
    Send2Screen("r2.val=0");
    Send2Screen("r1.val=0");
    Send2Screen("r0.val=0");
    if(note->error<-30) Send2Screen("r4.val=1");
    else Send2Screen("r4.val=0");
  }
  else
  {
    Send2Screen("r4.val=0");
    Send2Screen("r3.val=0");
    Send2Screen("r2.val=1");
    Send2Screen("r1.val=0");
     Send2Screen("r0.val=0");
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
