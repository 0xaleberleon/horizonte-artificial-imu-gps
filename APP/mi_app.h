//==============================
#include "main.h"
#include "cmsis_os2.h"
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>
#include <stdbool.h>
#include "stm32f429i_discovery.h" 
#include "stm32f429i_discovery_lcd.h" 
#include "stm32f429i_discovery_ts.h" 
#include "stm32f429i_discovery_sdram.h"

#include "pcf8574.h"
#include "mpu9250.h"
#include "graph_imu.h"

#define FLAG_INIT_OK 0x01U


//==============================
extern CRC_HandleTypeDef hcrc; 
extern DMA2D_HandleTypeDef hdma2d; 
extern I2C_HandleTypeDef hi2c3; 
extern LTDC_HandleTypeDef hltdc; 
extern SPI_HandleTypeDef hspi5; 
extern TIM_HandleTypeDef htim1; 
extern UART_HandleTypeDef huart1; 
extern UART_HandleTypeDef huart5;
extern SDRAM_HandleTypeDef hsdram1;

//COLAS
extern osMessageQueueId_t qActitudHandle;
extern osMessageQueueId_t qFixHandle;
extern osMessageQueueId_t qRumboHandle;
extern osMessageQueueId_t qLCDHandle;
extern osMessageQueueId_t qLogHandle;

//TAREAS
extern osThreadId_t T_InitHandle;
extern osThreadId_t T_IMUHandle;
extern osThreadId_t T_GPSHandle;
extern osThreadId_t T_PantallaHandle;
extern osThreadId_t T_NavegacionHandle;
extern osThreadId_t T_LCDHandle;
extern osThreadId_t T_LogHandle;

//EVENTOS
extern osEventFlagsId_t evtFlagHandle;

//MUTEX
extern osMutexId_t mtxTFTHandle;
extern osMutexId_t mtxI2C3Handle;
extern osMutexId_t mtxUart1Handle;

//SEMÁFORO
extern osSemaphoreId_t semLineaGPSHandle;

//TIMER
extern osTimerId_t tmrVidaHandle;

//==============================
