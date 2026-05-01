/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2025 STMicroelectronics.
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
#include <stdio.h>
#include "lcd4.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

typedef enum {
  MODE_NORMAL = 0,
  MODE_SET_HOUR,
  MODE_SET_MINUTE,
  MODE_SET_AMPM   // Set mode only for clock now
} Mode_t;

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
ADC_HandleTypeDef hadc1;

UART_HandleTypeDef huart2;

/* USER CODE BEGIN PV */

// variables used for LCD display
char buffer[30]; // used to store formatted string for LCD display

/*************** code to be used for LCD test only. Do not use for project ***********/
int hh = 11, mm = 59, ss = 0, temp = 21;
char AM_PM[] = "AM";
char tSym = 'C';
/*************** code to be used for LCD test only. Do not use for project ***********/

// mode and set-input tracking
Mode_t mode = MODE_NORMAL;
int set_value = 0;    // numeric value being entered (hour or minute)
int set_digits = 0;   // how many digits have been entered (0–2)

// temperature unit flag: 0 = Celsius, 1 = Fahrenheit
int tempUnitIsF = 0;

// PC13 button previous state (for edge detection)
// On Nucleo: unpressed = HIGH, pressed = LOW
GPIO_PinState prevButtonState = GPIO_PIN_SET;

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_USART2_UART_Init(void);
static void MX_ADC1_Init(void);
/* USER CODE BEGIN PFP */

// returns '0'–'9', '*', '#', 'A'–'D', or 0 if no key pressed
char keypadGetKey(void);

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
  MX_USART2_UART_Init();
  MX_ADC1_Init();
  /* USER CODE BEGIN 2 */

  // LCD to uC connections: RS - PA0, E - PA1, DB4 - PA4, DB5 - PB0, DB6 - PC1, DB7 - PC0
  lcdSetup(GPIOA, GPIO_PIN_0,   // RS
           GPIOA, GPIO_PIN_1,   // E
           GPIOA, GPIO_PIN_4,   // DB4
           GPIOB, GPIO_PIN_0,   // DB5
           GPIOC, GPIO_PIN_1,   // DB6
           GPIOC, GPIO_PIN_0);  // DB7

  lcdInit();

  // initial display in normal mode (temp will update on first loop)
  lcdCommand(lcdClear);
  sprintf(buffer, "%02d:%02d:%02d %s %d%c", hh, mm, ss, AM_PM, temp, tSym);
  lcdString(buffer);

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */

    char key = keypadGetKey();

    switch (mode)
    {
      case MODE_NORMAL:
      {
        // --- Toggle C/F with user button on PC13 ---
        GPIO_PinState buttonState = HAL_GPIO_ReadPin(GPIOC, GPIO_PIN_13);

        // Detect falling edge: HIGH -> LOW (button press)
        if (prevButtonState == GPIO_PIN_SET && buttonState == GPIO_PIN_RESET)
        {
          // toggle between Celsius and Fahrenheit
          tempUnitIsF = !tempUnitIsF;
        }
        prevButtonState = buttonState;
        // -------------------------------------------

        // if '*' is pressed, enter set-hour mode
        if (key == '*')
        {
          mode = MODE_SET_HOUR;
          set_value = 0;
          set_digits = 0;
          lcdCommand(lcdClear);
          lcdString("HOUR");
          break; // exit switch; do not update time this loop
        }

        // normal timekeeping: 1-second delay + time update
        HAL_Delay(934);

        // increment seconds
        ss++;

        // roll over seconds and minutes/hours
        if (ss >= 60)
        {
          ss = 0;
          mm++;

          if (mm >= 60)
          {
            mm = 0;
            hh++;

            // 12-hour format with AM/PM toggle:
            // 11:59:59 -> 12:00:00 and flip AM/PM
            // 12:59:59 -> 1:00:00 (no flip)
            if (hh == 12)
            {
              // toggle AM/PM when hitting 12
              if (AM_PM[0] == 'A')
              {
                AM_PM[0] = 'P';
              }
              else
              {
                AM_PM[0] = 'A';
              }
            }
            else if (hh == 13)
            {
              // wrap 13 -> 1
              hh = 1;
            }
          }
        }

        // --- Read temperature from LM35 on ADC1 channel 5 (PA5) ---
        uint32_t rawAdc = 0;
        float voltage = 0.0f;
        float tempC = 0.0f;

        HAL_ADC_Start(&hadc1);
        HAL_ADC_PollForConversion(&hadc1, HAL_MAX_DELAY);
        rawAdc = HAL_ADC_GetValue(&hadc1);
        HAL_ADC_Stop(&hadc1);

        // Convert raw ADC (0–4095) to voltage (0–3.3V)
        voltage = (float)rawAdc * 3.3f / 4095.0f;

        // LM35: 10 mV/°C → 0.01 V/°C
        tempC = voltage * 10.0f;  // °C

        // Apply unit selection: C or F (from button toggle)
        if (tempUnitIsF)
        {
          temp = (int)(tempC * 9.0f / 5.0f + 32.0f);
          tSym = 'F';
        }
        else
        {
          temp = (int)tempC;
          tSym = 'C';
        }

        // update LCD with current time & temp
        lcdCommand(lcdClear);
        sprintf(buffer, "%02d:%02d:%02d %s %d%c", hh, mm, ss, AM_PM, temp, tSym);
        lcdString(buffer);
      }
      break;

      case MODE_SET_HOUR:
      {
        if (key != 0)
        {
          if (key >= '0' && key <= '9')
          {
            if (set_digits < 2)
            {
              set_value = set_value * 10 + (key - '0');
              set_digits++;

              lcdCommand(lcdClear);
              sprintf(buffer, "HOUR %d", set_value);
              lcdString(buffer);
            }
            // if more than 2 digits, ignore extra
          }
          else if (key == '#')
          {
            // confirm hour: must be 1–12
            if (set_value >= 1 && set_value <= 12)
            {
              hh = set_value;

              // move to minute setting
              mode = MODE_SET_MINUTE;
              set_value = 0;
              set_digits = 0;
              lcdCommand(lcdClear);
              lcdString("MIN");
            }
            else
            {
              // invalid hour -> ERROR and retry
              lcdCommand(lcdClear);
              lcdString("ERROR");
              HAL_Delay(1000);

              set_value = 0;
              set_digits = 0;
              lcdCommand(lcdClear);
              lcdString("HOUR");
            }
          }
          // you could also add '*' here to cancel back to normal if you want
        }
      }
      break;

      case MODE_SET_MINUTE:
      {
        if (key != 0)
        {
          if (key >= '0' && key <= '9')
          {
            if (set_digits < 2)
            {
              set_value = set_value * 10 + (key - '0');
              set_digits++;

              lcdCommand(lcdClear);
              sprintf(buffer, "MIN %d", set_value);
              lcdString(buffer);
            }
          }
          else if (key == '#')
          {
            // confirm minute: must be 0–59
            if (set_value >= 0 && set_value <= 59)
            {
              mm = set_value;

              // move to AM/PM setting
              mode = MODE_SET_AMPM;
              set_value = 0;
              set_digits = 0;
              lcdCommand(lcdClear);
              lcdString("AM or PM");
            }
            else
            {
              // invalid minute -> ERROR and retry
              lcdCommand(lcdClear);
              lcdString("ERROR");
              HAL_Delay(1000);

              set_value = 0;
              set_digits = 0;
              lcdCommand(lcdClear);
              lcdString("MIN");
            }
          }
        }
      }
      break;

      case MODE_SET_AMPM:
      {
        if (key != 0)
        {
          // simple mapping: '1' = AM, '2' = PM
          if (key == '1' || key == '2')
          {
            if (key == '1')
            {
              AM_PM[0] = 'A';
              AM_PM[1] = 'M';
            }
            else
            {
              AM_PM[0] = 'P';
              AM_PM[1] = 'M';
            }

            // DONE with clock set. Reset seconds and go back to normal mode.
            ss = 0;
            mode = MODE_NORMAL;

            lcdCommand(lcdClear);
            sprintf(buffer, "%02d:%02d:%02d %s %d%c", hh, mm, ss, AM_PM, temp, tSym);
            lcdString(buffer);
          }
          else
          {
            // invalid AM/PM choice -> ERROR and retry
            lcdCommand(lcdClear);
            lcdString("ERROR");
            HAL_Delay(1000);

            lcdCommand(lcdClear);
            lcdString("AM or PM");
          }
        }
      }
      break;

      default:
        mode = MODE_NORMAL;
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

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE2);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLM = 16;
  RCC_OscInitStruct.PLL.PLLN = 336;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV4;
  RCC_OscInitStruct.PLL.PLLQ = 7;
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
  hadc1.Init.ClockPrescaler = ADC_CLOCK_SYNC_PCLK_DIV4;
  hadc1.Init.Resolution = ADC_RESOLUTION_12B;
  hadc1.Init.ScanConvMode = DISABLE;
  hadc1.Init.ContinuousConvMode = DISABLE;
  hadc1.Init.DiscontinuousConvMode = DISABLE;
  hadc1.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_NONE;
  hadc1.Init.ExternalTrigConv = ADC_SOFTWARE_START;
  hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
  hadc1.Init.NbrOfConversion = 1;
  hadc1.Init.DMAContinuousRequests = DISABLE;
  hadc1.Init.EOCSelection = ADC_EOC_SINGLE_CONV;
  if (HAL_ADC_Init(&hadc1) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure for the selected ADC regular channel its corresponding rank in the sequencer and its sample time.
  */
  sConfig.Channel = ADC_CHANNEL_5;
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
  huart2.Init.BaudRate = 115200;
  huart2.Init.WordLength = UART_WORDLENGTH_8B;
  huart2.Init.StopBits = UART_STOPBITS_1;
  huart2.Init.Parity = UART_PARITY_NONE;
  huart2.Init.Mode = UART_MODE_TX_RX;
  huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart2.Init.OverSampling = UART_OVERSAMPLING_16;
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
  __HAL_RCC_GPIOH_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOC, GPIO_PIN_0|GPIO_PIN_1|GPIO_PIN_7, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_0|GPIO_PIN_1|GPIO_PIN_4|GPIO_PIN_6
                          |GPIO_PIN_7, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0|GPIO_PIN_6, GPIO_PIN_RESET);

  /*Configure GPIO pin : PC13 */
  GPIO_InitStruct.Pin = GPIO_PIN_13;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

  /*Configure GPIO pins : PC0 PC1 PC7 */
  GPIO_InitStruct.Pin = GPIO_PIN_0|GPIO_PIN_1|GPIO_PIN_7;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

  /*Configure GPIO pins : PA0 PA1 PA4 PA6
                           PA7 */
  GPIO_InitStruct.Pin = GPIO_PIN_0|GPIO_PIN_1|GPIO_PIN_4|GPIO_PIN_6
                          |GPIO_PIN_7;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /*Configure GPIO pins : PB0 PB6 */
  GPIO_InitStruct.Pin = GPIO_PIN_0|GPIO_PIN_6;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /*Configure GPIO pins : PB10 PB4 */
  GPIO_InitStruct.Pin = GPIO_PIN_10|GPIO_PIN_4;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /*Configure GPIO pins : PA8 PA9 */
  GPIO_InitStruct.Pin = GPIO_PIN_8|GPIO_PIN_9;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */

// 4x4 keypad scan: rows = PA6, PA7, PB6, PC7; cols = PA9, PA8, PB10, PB4
char keypadGetKey(void)
{
  // row pins
  GPIO_TypeDef *rowPorts[4] = {GPIOA, GPIOA, GPIOB, GPIOC};
  uint16_t      rowPins[4]  = {GPIO_PIN_6, GPIO_PIN_7, GPIO_PIN_6, GPIO_PIN_7};

  // column pins
  GPIO_TypeDef *colPorts[4] = {GPIOA, GPIOA, GPIOB, GPIOB};
  uint16_t      colPins[4]  = {GPIO_PIN_9, GPIO_PIN_8, GPIO_PIN_10, GPIO_PIN_4};

  // typical 4x4 keypad layout:
  // R1: 1 2 3 A
  // R2: 4 5 6 B
  // R3: 7 8 9 C
  // R4: * 0 # D
  char keyMap[4][4] = {
      {'1','2','3','A'},
      {'4','5','6','B'},
      {'7','8','9','C'},
      {'*','0','#','D'}
  };

  // make sure all rows are high before scanning
  for (int r = 0; r < 4; r++)
  {
    HAL_GPIO_WritePin(rowPorts[r], rowPins[r], GPIO_PIN_SET);
  }

  // scan each row
  for (int r = 0; r < 4; r++)
  {
    // drive this row low
    HAL_GPIO_WritePin(rowPorts[r], rowPins[r], GPIO_PIN_RESET);
    HAL_Delay(1); // small settle time

    // read all columns
    for (int c = 0; c < 4; c++)
    {
      if (HAL_GPIO_ReadPin(colPorts[c], colPins[c]) == GPIO_PIN_RESET)
      {
        char key = keyMap[r][c];

        // wait for key release (simple debounce)
        while (HAL_GPIO_ReadPin(colPorts[c], colPins[c]) == GPIO_PIN_RESET)
        {
          // just spin
        }
        HAL_Delay(20); // debounce delay

        // set row back high before returning
        HAL_GPIO_WritePin(rowPorts[r], rowPins[r], GPIO_PIN_SET);
        return key;
      }
    }

    // set this row back high
    HAL_GPIO_WritePin(rowPorts[r], rowPins[r], GPIO_PIN_SET);
  }

  // no key pressed
  return 0;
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
