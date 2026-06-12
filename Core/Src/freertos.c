/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * File Name          : freertos.c
  * Description        : Code for freertos applications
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
#include "FreeRTOS.h"
#include "task.h"
#include "main.h"
#include "cmsis_os.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "stdio.h"
#include "dma2d.h"
#include "stm32h7xx_it.h"
#include "sdmmc.h"
#include "fatfs.h"
#include "dwt.h"
#include "spi.h"
#include "touch_800x480.h"


osThreadId_t InputTaskHandle;
const osThreadAttr_t InputTask_attributes = {
  .name = "InputTask",
  .stack_size = 1024 * 4,
  .priority = (osPriority_t) osPriorityHigh,
};

/* USER CODE BEGIN RTOS_THREAD_DEF */
/* GBA Emulator task */
osThreadId_t GbaEmulatorHandle;
const osThreadAttr_t GbaEmulator_attributes = {
  .name = "GbaEmulator",
  .stack_size = 8192 * 4,
  .priority = (osPriority_t) osPriorityHigh1,
};
/* USER CODE END RTOS_THREAD_DEF */

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN FunctionPrototypes */

/* USER CODE END FunctionPrototypes */

void StartInputTask(void *argument);
void StartGbaEmulator(void *argument);

void MX_FREERTOS_Init(void);

/* Hook prototypes */
void vApplicationTickHook(void);

/* USER CODE BEGIN 3 */
void vApplicationTickHook( void )
{
}
/* USER CODE END 3 */

/**
  * @brief  FreeRTOS initialization
  */
void MX_FREERTOS_Init(void) {
  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* creation of UsartDebug */
  InputTaskHandle = osThreadNew(StartInputTask, NULL, &InputTask_attributes);

  /* USER CODE BEGIN RTOS_THREADS */
  /* GBA Emulator - runs at below-normal priority so touch/other tasks stay responsive */
  GbaEmulatorHandle = osThreadNew(StartGbaEmulator, NULL, &GbaEmulator_attributes);
  /* USER CODE END RTOS_THREADS */

}

/* USER CODE BEGIN Header_StartUsartDebug */
void StartInputTask(void *argument)
{
	Touch_Init();
	GT9XX_Reset();

	for(;;)
	{
		Touch_Scan();
		osDelay(20);  /* poll touch at ~66 Hz */
	}
}

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */

/* USER CODE END Application */
