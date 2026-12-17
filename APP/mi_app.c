

//========//
// TAREAS //
//========//

//============================================================================================//
// T_Init								Inicializa todo
// T_IMU								Produce los datos de Actitud cada 50ms y lo manda por la temrinal 
// T_GPS								Producimos el fix de la trama del GPS y lo mandamos por la terminal
// T_Pantalla						Dibuja en la TFT
// T_Navegación					Procesa el rumbo y lo presenta en la terminal
// T_LCD								Escribe en el LCD
//==================================================================================================//


//========//
// COLAS //
//========//




#include "mi_app.h"

//************************************************************* */
#define PUTCHAR_PROTOTYPE int fputc(int ch, FILE *f)
#define RXBUFFERSIZE 96																		
#define GPS_N_LINEAS 4																			//Num max de lineas q puede esperar
#define GPS_TIMEOUT_MS 3000
#define PERIODO_IMU_MS 50
#define NMEA_A_GRADOS(v, h) (((int)((v) / 100) + ((v) - (int)((v) / 100) * 100) / 60.0f) \
                             * (((h) == 'S' || (h) == 'W') ? -1.0f : 1.0f)) // 								ddmm.mmmm -> grados con signo


typedef struct{	
	float hora, latitud, longitud, altitud;
} GpsFix_t;															//Se defina la estructura de la trama GPS válida

typedef struct{
	float pitch, roll;   
} Actitud_t;														//Se defina la estructura donde se guarda el pitch y el roll



static uint8_t gpsRxByte;															//Datos recibidos de la UART
static uint8_t rxLen = 0;															//N	UM DE CARACTERES DEL FIX
static uint8_t rxbuffer[RXBUFFERSIZE];								//
static char gpsLineas[GPS_N_LINEAS][RXBUFFERSIZE];
static uint8_t gpsIdEscritura = 0;
static uint8_t gpsIdLectura = 0;




//========================================================//
// Devuelve un 1 si la linea es una GGA ya con el fix //
//==============================================================/
static uint8_t IsGPS_GGA(const char *l, GpsFix_t *f){
	
	float lat, lon, hdop;                            // Valores en bruto de la trama
	char ns, ew;                                     // Hemisferios N/S y E/W
	unsigned int calidad, sats;                      // Calidad del fix y nº de satélites

	if (strncmp(l + 3, "GGA", 3) != 0) return 0;     // No es GGA ($GPGGA/$GNGGA): fuera
	if (sscanf(l + 7, "%f,%f,%c,%f,%c,%u,%u,%f,%f",  // Saltamos "$GPGGA," y leemos los campos
	           &f->hora, &lat, &ns, &lon, &ew, &calidad, &sats, &hdop, &f->altitud) != 9 || calidad == 0) return 0;  //Si faltan campos, fuera                // Faltan campos o no hay fix: no válida

	f->latitud   = NMEA_A_GRADOS(lat, ns);           
	f->longitud  = NMEA_A_GRADOS(lon, ew);           
	return 1;																				//trama valida
}

PUTCHAR_PROTOTYPE {
  HAL_UART_Transmit(&huart1, (uint8_t *)&ch, 1, 0xFFFF);
  return ch;
}

//************************************************************* */
//==================================================================



//================================================================//
// ISR de la UART (GPS). Se le llama cada vez que le llega un byte 
// Se produce el semaforo para T_GPS
//==================================================================/
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart){
	
	char c = (char)gpsRxByte;																												//carcater recibido
	if(c == '$'){																																		//Se comprueba que empieza por $
		rxLen = 0;
		memset(rxbuffer, 0, RXBUFFERSIZE);																						//Se borra el buffer
	}	
	if(c == '\n'){																																	//Marca el final de la trama 
		if(rxLen > 0 && osSemaphoreGetCount(semLineaGPSHandle) < GPS_N_LINEAS){			
			memcpy(gpsLineas[gpsIdEscritura], rxbuffer, rxLen);
			gpsLineas[gpsIdEscritura][rxLen] = '\0';
			gpsIdEscritura = (gpsIdEscritura +1) % GPS_N_LINEAS;
			osSemaphoreRelease(semLineaGPSHandle);
		}
		rxLen = 0;		
	}else if(c != '\r'){		
		if (rxLen < RXBUFFERSIZE - 1){		
			rxbuffer[rxLen++] = c;			
		} else{			
			rxLen = 0;			
		}		
	}	
	HAL_UART_Receive_IT(&huart5, &gpsRxByte, 1);	
}

//==================================================================

//==================================================================
void CbVida(void *argument){
	
	return;	
}

//==================================================================
void StartInit(void *argument) { // configuración del sistema

  BSP_SDRAM_Init();
  BSP_LCD_Init();
  //-------------------------------------------------------------

  BSP_LCD_LayerDefaultInit(LCD_BACKGROUND_LAYER, LCD_FRAME_BUFFER);
  BSP_LCD_LayerDefaultInit(LCD_FOREGROUND_LAYER, LCD_FRAME_BUFFER);
  BSP_LCD_SelectLayer(LCD_FOREGROUND_LAYER);
  BSP_LCD_DisplayOn();
  BSP_LCD_Clear(LCD_COLOR_BLACK);

  //-------------------------------------------------------------
  pcf8574_init();
  MPU9250_Init();
  LCD_InitAttitude();

	osTimerStart(tmrVidaHandle, 500);
	osMessageQueueDelete(qLCDHandle);
	osMessageQueueDelete(qFixHandle);
	osMessageQueueDelete(qActitudHandle);
  qFixHandle = osMessageQueueNew (4, sizeof(GpsFix_t), NULL);
	qLCDHandle = osMessageQueueNew(2, sizeof(GpsFix_t), NULL);
	qActitudHandle = osMessageQueueNew(4, sizeof(Actitud_t), NULL);
	osEventFlagsSet(evtFlagHandle, FLAG_INIT_OK);
  osThreadExit();
	
}

//==================================================================
void StartPantalla(void *argument) {
	osEventFlagsWait(evtFlagHandle, FLAG_INIT_OK, osFlagsWaitAny|osFlagsNoClear, osWaitForever);
	
	float pitch = 0.0f, roll = 0.0f, heading = 0.0f;
	uint16_t rumboRx;
	Actitud_t actitud;
  //-------------------------------------------------------------
	
	
  //-------------------------------------------------------------
	osMutexAcquire(mtxTFTHandle, osWaitForever);
	
  BSP_LCD_SetBackColor(LCD_COLOR_BLACK);
  LCD_DrawAcctitude(pitch, roll);
  LCD_DrawHeading(heading);
	
	osMutexRelease(mtxTFTHandle);
  //-------------------------------------------------------------

  for (;;) {
		if (osMessageQueueGet(qActitudHandle, &actitud, NULL, 100) == osOK) { 
			while (osMessageQueueGet(qActitudHandle, &actitud, NULL, 0) == osOK); 
			pitch = actitud.pitch;                         
			roll  = actitud.roll;                          
		}
		if (osMessageQueueGet(qRumboHandle, &rumboRx, NULL, 0) == osOK) { // Rumbo de T_Navegacion
			heading = (float)rumboRx;
		}
		osMutexAcquire(mtxTFTHandle, osWaitForever);      
		LCD_DrawAcctitude(pitch, roll);                    
		LCD_DrawHeading(heading);                          
		osMutexRelease(mtxTFTHandle);                      
  }
}
//==================================================================

void StartGPS(void *argument) {
	
	osEventFlagsWait(evtFlagHandle, FLAG_INIT_OK, osFlagsWaitAny|osFlagsNoClear, osWaitForever);

  char linea[RXBUFFERSIZE] = {0};
  osStatus_t estado;
	GpsFix_t fix;
	
	HAL_UART_Receive_IT(&huart5, &gpsRxByte, 1);

  for (;;) {
		
		estado = osSemaphoreAcquire(semLineaGPSHandle, GPS_TIMEOUT_MS);
		
		if(estado != osOK){
			
			osMutexAcquire(mtxUart1Handle, osWaitForever);
			printf("[GPS] ha expirado el tiempo del GPS. No llegan las tramas\r\n");
			osMutexRelease(mtxUart1Handle);
			continue;
		}
		
		strcpy(linea, gpsLineas[gpsIdLectura]);
    gpsIdLectura = (gpsIdLectura + 1) % GPS_N_LINEAS;
		
		if (!IsGPS_GGA(linea, &fix)) continue;  //Si no es la trama que queremos, se ignora
		
		osMutexAcquire(mtxUart1Handle, osWaitForever);
		printf("[GPS] %06.0f lat=%.5f lon=%.5f sats=%u alt=%.1f\r\n", fix.hora, fix.latitud, fix.longitud, fix.satelites, fix.altitud);
		osMutexRelease(mtxUart1Handle);
		osMessageQueuePut(qFixHandle, &fix, 0, 0);
  }
}

//==================================================================

void StartNavegador(void *argument) {
		osEventFlagsWait(evtFlagHandle, FLAG_INIT_OK, osFlagsWaitAny|osFlagsNoClear, osWaitForever);

  GpsFix_t actual, anterior;
	uint8_t hayAnterior = 0;
	float dLat, dLon, rumbo = 0.0f;
	uint16_t rumboEntero;
	
  for (;;) {
		
		osMessageQueueGet(qFixHandle, &actual, NULL, osWaitForever);
		osMessageQueuePut(qLCDHandle, &actual, 0, 0);
		
		if(hayAnterior){
			
			dLat = actual.latitud - anterior.latitud;
			dLon = (actual.longitud - anterior.longitud) * cosf(anterior.latitud * 3.14159f / 180.0f);
			
			if(dLat != 0.0f || dLon != 0.0f){
				
				rumbo = atan2f(dLon, dLat) * 180.0f / 3.1415f;
				
				if(rumbo < 0.0f) rumbo +=360.0f;
				
			}
			rumboEntero = (uint16_t)rumbo;                   
			osMessageQueuePut(qRumboHandle, &rumboEntero, 0, 0); 

			osMutexAcquire(mtxUart1Handle, osWaitForever);   
			printf("[NAV] rumbo = %u grados\r\n", rumboEntero); 
			osMutexRelease(mtxUart1Handle); 
			
		}
		
		
		anterior = actual;
		hayAnterior = 1;
    
  }
}

//==================================================================

int16_t AccData[3], GyroData[3], MagData[3];

void StartTIMU(void *argument) { // de momento no usamos Tarea5
		
		osEventFlagsWait(evtFlagHandle, FLAG_INIT_OK, osFlagsWaitAny|osFlagsNoClear, osWaitForever);
		Actitud_t actitud;
		uint8_t contador = 0;
		uint32_t tick = osKernelGetTickCount();
	
  for (;;) {
		MPU9250_GetData(AccData, MagData, GyroData);    
		actitud.pitch = Acc2pitch(AccData);             
		actitud.roll  = Acc2roll(AccData);             

		osMessageQueuePut(qActitudHandle, &actitud, 0, 0); 

		if (++contador >= 1000 / PERIODO_IMU_MS) {      
			contador = 0;                               
			osMutexAcquire(mtxUart1Handle, osWaitForever); 
			printf("[IMU] acc=%d %d %d pitch=%.1f roll=%.1f\r\n",
			       AccData[0], AccData[1], AccData[2], actitud.pitch, actitud.roll); // Log
			osMutexRelease(mtxUart1Handle);             // Liberar USART1
		}

		tick += PERIODO_IMU_MS;                         // Instante de la siguiente muestra
		osDelayUntil(tick);                             
	}
}

//==================================================================
// de momento no usamos Tarea6
//==================================================================

void StartLCD(void *argument) {
	osEventFlagsWait(evtFlagHandle, FLAG_INIT_OK, osFlagsWaitAny|osFlagsNoClear, osWaitForever);

	GpsFix_t fix;                                              
	char texto[17];                                            

	for (;;) {
		osMessageQueueGet(qLCDHandle, &fix, NULL, osWaitForever); 

		osMutexAcquire(mtxI2C3Handle, osWaitForever);         
		sprintf(texto, "Lat:%10.5f %c", fix.latitud,  fix.latitud  >= 0 ? 'N' : 'S'); 
		pcf8574_cursor(0, 0);                                  
		pcf8574_send_string(texto);                           
		sprintf(texto, "Lon:%10.5f %c", fix.longitud, fix.longitud >= 0 ? 'E' : 'W'); 
		pcf8574_cursor(1, 0);                                  
		pcf8574_send_string(texto);                            
		osMutexRelease(mtxI2C3Handle);                         
	}
}

//==================================================================
