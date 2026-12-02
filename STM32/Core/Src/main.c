/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Simple Math Game
  ******************************************************************************
  * @attention
  *
  * This game presents the user with a math question. It is played over the serial interface.
  * The user can reset the game with the on-board reset button of the NUCLEO board.
  * Baud Rate = 115200
  *
  * Copyright (c) 2023 STMicroelectronics.
  * Copyright (c) 2023 Dr. Billy Kihei, for CPE 2200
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
#include "roadToTheCage.h"
#include "gameIO.h"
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
DMA_HandleTypeDef hdma_usart2_rx;
DMA_HandleTypeDef hdma_usart2_tx;

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_USART2_UART_Init(void);
static void MX_DMA_Init(void);
/* USER CODE BEGIN PFP */
static void sendMsg(const char *msg);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
/* Shared between the UART interrupt (writer) and main loop (reader).
 * Both are volatile because the interrupt changes them "behind the compiler's back". */
volatile uint8_t dataAvail = 0; // 1 = a new key press is waiting in rxChar
volatile uint8_t rxChar = 0;    // last key the player pressed (copied out of rx_buff by the callback)
uint8_t rx_buff[1];             // the HAL receives into this buffer (HAL expects uint8_t*)

/* Game text. Use const char[] so strlen() works and the strings live in Flash. */
const char Welcome[]    = "Welcome to my game! Please enter play (p) or exit (x) \r\n";
const char Goodbye[]    = "See you later! You can restart the game by pressing the reset button. \r\n";
const char Win[]        = "You win! \r\n";
const char NotCorrect[] = "Sorry...try again! \r\n";
const char Game[]       = "What is 1+1? \r\n";

/* Send a text string to the terminal.
 * Blocking: returns only after every character has been sent, so messages
 * can never overlap and the next line of code can safely send again.
 * strlen() counts the characters but NOT the '\0' terminator, so no stray
 * null byte is sent (sizeof() would include it). */
static void sendMsg(const char *msg)
{
  HAL_UART_Transmit(&huart2, (uint8_t *)msg, (uint16_t)strlen(msg), HAL_MAX_DELAY);
}

/**
  * @brief  Echo (mirror) the player's key press back to the terminal.
  *
  * Purpose:
  *   Serial terminals usually do NOT show what you type. The key goes
  *   straight to the board and nothing appears on screen. MirrorKey()
  *   sends the character back so the player can see what they entered,
  *   then moves to a new line so the game's next message starts cleanly.
  *
  * Usage:
  *   Call it from the main loop right after you read a new key:
  *
  *       if(dataAvail){
  *           key = rxChar;
  *           dataAvail = 0;
  *           MirrorKey(key);   // show the player what they typed
  *       }
  *
  *   Do NOT call it from HAL_UART_RxCpltCallback(). It uses the blocking
  *   HAL_UART_Transmit(), and an interrupt callback must never wait.
  *
  * @param  ch  The character to echo (for example 'p', 'x', '2').
  * @retval None
  */
static void MirrorKey(const char ch)
{
    char key_buff[3] = {ch, '\r', '\n'};
    HAL_UART_Transmit(&huart2, (uint8_t *)key_buff,
        3, HAL_MAX_DELAY);
}
#define GAME_RX_CAPACITY 64U
#define GAME_TX_CAPACITY 128U

static volatile uint8_t gameRxBuffer[GAME_RX_CAPACITY];
static volatile uint32_t gameRxLength = 0U;
static volatile uint8_t gameRxActive = 0U;
static volatile uint8_t gameRxReady = 0U;
static volatile uint8_t gameRxOverflow = 0U;
static volatile uint8_t gameRxIgnoreLF = 0U;

// Receive keyboard input from USART
void gameIOReceiveByte(uint8_t byte)
{
    if (gameRxIgnoreLF != 0U) {
        gameRxIgnoreLF = 0U;
        if (byte == '\n') {
            return;
        }
    }

    if (gameRxActive == 0U) {
        return;
    }

    if (byte == '\r' || byte == '\n') {
        if (byte == '\r') {
            gameRxIgnoreLF = 1U;
        }
        gameRxActive = 0U;
        gameRxReady = 1U;
    } else if (gameRxLength < GAME_RX_CAPACITY) {
        gameRxBuffer[gameRxLength] = byte;
        gameRxLength++;
    } else {
        gameRxOverflow = 1U;
    }
}

// Display text and ASCII artwork through USART
void gameIOWrite(const char *text)
{
    char buffer[GAME_TX_CAPACITY];
    uint32_t used = 0U;

    while (*text != '\0') {
        char ch = *text++;

        if (ch == '\n') {
            if (used >= GAME_TX_CAPACITY - 1U) {
                buffer[used] = '\0';
                sendMsg(buffer);
                used = 0U;
            }
            buffer[used++] = '\r';
        }

        if (used >= GAME_TX_CAPACITY - 1U) {
            buffer[used] = '\0';
            sendMsg(buffer);
            used = 0U;
        }

        buffer[used++] = ch;
    }

    if (used != 0U) {
        buffer[used] = '\0';
        sendMsg(buffer);
    }
}

// Display integers without printf()
void gameIOWriteNumber(int value)
{
    char buffer[sizeof(int) * 3U + 3U];
    uint32_t index = (uint32_t)sizeof(buffer) - 1U;
    unsigned int magnitude = (unsigned int)value;

    buffer[index] = '\0';

    if (value < 0) {
        magnitude = 0U - magnitude;
    }

    do {
        buffer[--index] = (char)('0' + magnitude % 10U);
        magnitude /= 10U;
    } while (magnitude != 0U);

    if (value < 0) {
        buffer[--index] = '-';
    }

    gameIOWrite(&buffer[index]);
}

// Read and validate the player's menu selection
int gameIOReadChoice(int maxChoice)
{
    for (;;) {
        uint8_t line[GAME_RX_CAPACITY];
        uint32_t length;
        uint8_t overflow;
        uint32_t mask = __get_PRIMASK();

        __disable_irq();

        gameRxLength = 0U;
        gameRxOverflow = 0U;
        gameRxReady = 0U;
        gameRxActive = 1U;

        __set_PRIMASK(mask);

        gameIOWrite("Enter your choice: ");

        uint32_t echoed = 0U;

        while (1)
        {
            while (echoed < gameRxLength)
            {
                uint8_t ch = gameRxBuffer[echoed++];

                if (ch >= 32U && ch <= 126U)
                {
                    HAL_UART_Transmit(&huart2, &ch, 1, HAL_MAX_DELAY);
                }
            }

            if (gameRxReady != 0U && echoed == gameRxLength)
            {
                break;
            }
        }

        mask = __get_PRIMASK();

        __disable_irq();

        length = gameRxLength;
        overflow = gameRxOverflow;

        for (uint32_t i = 0U; i < length; ++i) {
            line[i] = gameRxBuffer[i];
        }

        gameRxReady = 0U;

        __set_PRIMASK(mask);

        int choice = 0;
        int valid = (overflow == 0U);

        for (uint32_t i = 0U; i < length; ++i) {
            uint8_t ch = line[i];

            if (ch == ' ' || ch == '\t' ||
                ch == '\v' || ch == '\f') {
                continue;
            }

            if (choice == 0 && ch >= '1' &&
                ch <= (uint8_t)('0' + maxChoice)) {
                choice = (int)(ch - '0');
            } else {
                valid = 0;
            }
        }

        if (valid && choice != 0) {
        	gameIOWrite("\n");
            return choice;
        }

        gameIOWrite("\nInvalid choice, retry again\n");
    }
}

// Provide a seed for random number generation
unsigned int gameIOSeed(void)
{
    return (unsigned int)HAL_GetTick();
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
  MX_DMA_Init();
  /* USER CODE BEGIN 2 */
  // Arm the UART to receive ONE byte in the background. This is the only call
  // needed before the loop: after each byte arrives, HAL_UART_RxCpltCallback()
  // re-arms reception for the next byte.
  HAL_UART_Receive_IT(&huart2, rx_buff, 1);
  /* USER CODE END 2 */

  /* Game engine runs in infinite loop until finished. */
  (void)runGame();

  while (1)
  {
      // Game ended. Press the board reset button to restart.
  }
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
  if (HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1) != HAL_OK)
  {
    Error_Handler();
  }
  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLM = 1;
  RCC_OscInitStruct.PLL.PLLN = 10;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV7;
  RCC_OscInitStruct.PLL.PLLQ = RCC_PLLQ_DIV2;
  RCC_OscInitStruct.PLL.PLLR = RCC_PLLR_DIV2;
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
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_4) != HAL_OK)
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
  huart2.Init.BaudRate = 115200;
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
  * Enable DMA controller clock
  */
static void MX_DMA_Init(void)
{

  /* DMA controller clock enable */
  __HAL_RCC_DMA1_CLK_ENABLE();

  /* DMA interrupt init */
  /* DMA1_Channel6_IRQn interrupt configuration */
  HAL_NVIC_SetPriority(DMA1_Channel6_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(DMA1_Channel6_IRQn);
  /* DMA1_Channel7_IRQn interrupt configuration */
  HAL_NVIC_SetPriority(DMA1_Channel7_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(DMA1_Channel7_IRQn);

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOH_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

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

}

/* USER CODE BEGIN 4 */
/* If UART2 has received a byte from the user terminal this function
 * will be called.
 * dataAvail is used to indicate that the rx_buff has received new data and can be checked.
 */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART2)
    {
        gameIOReceiveByte(rx_buff[0]);
        HAL_UART_Receive_IT(&huart2, rx_buff, 1);
    }
}

/* If the UART reports an error (for example an overrun because a key arrived
 * while the CPU was halted at a breakpoint), the HAL stops receiving.
 * Re-arm here so the game keeps listening instead of going silent. */
void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
  if(huart->Instance == USART2){
    HAL_UART_Receive_IT(&huart2, rx_buff, 1);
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

