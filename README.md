# Horizonte artificial con IMU + GPS

Firmware **FreeRTOS** para la **STM32F429I-Discovery** que muestra en tiempo real la actitud (cabeceo y alabeo) y el rumbo de una aeronave a partir de una unidad inercial y un receptor GPS.

Práctica 2 de **Sistemas Electrónicos** (4.º GITT, curso 2026-27) · Escuela de Ingeniería de Telecomunicación y Electrónica · ULPGC.

## Qué hace

- Lee la IMU **GY-91 (MPU-9250)** por SPI cada 50 ms, calcula **pitch y roll** a partir del acelerómetro y los dibuja en el **horizonte artificial** del TFT.
- Recibe por UART las tramas **NMEA GGA** de un GPS (simulado con *VirtualGPS* en el PC), valida el fix y extrae hora, latitud, longitud y altitud.
- Calcula el **rumbo** a partir de dos fixes consecutivos y lo muestra en la cinta de rumbo del TFT (0°–360°, sentido horario desde el norte).
- Muestra latitud y longitud, con su hemisferio, en un **LCD 16x2** por I2C.
- Vuelca por USART1 un **log** de los eventos: fixes GPS, rumbo, datos de la IMU y aviso si el GPS deja de enviar tramas (timeout de 3 s).

Todo bajo **FreeRTOS** (CMSIS-RTOS2), sin soluciones *bare-metal*.

## Hardware

| Elemento | Interfaz | Pines |
|---|---|---|
| IMU GY-91 (MPU-9250) | SPI5 | PF7 (SCK) · PF9 (MOSI) · PF8 (MISO) · PF6 (CS) |
| GPS (VirtualGPS vía adaptador USB-serie) | UART5 | — |
| LCD 16x2 con PCF8574 | I2C3 | PC9 (SDA) · PA8 (SCL) |
| Consola de logs | USART1 | USB del ST-LINK |
| Pantalla TFT táctil | LTDC + SDRAM | integrada en la placa |

Kit: STM32F429I-Discovery (ARM Cortex-M4).

## Arquitectura

```
 GPS ─UART5─► ISR (RxCplt) ─► semLineaGPS ─► T_GPS ─► qFix ─► T_Navegacion ─► qRumbo ─┐
                                                                    │                    │
                                                                    └──► qLCD ─► T_LCD   │
                                                                                         ▼
 IMU ─SPI5─► T_IMU (50 ms) ──────────────────────────► qActitud ──────────────► T_Pantalla (TFT)

 T_IMU, T_GPS y T_Navegacion ─► printf (protegido con mtxUart1) ─USART1─► PC
```

| Recurso | Función |
|---|---|
| `T_Init` | Inicializa SDRAM, LCD, PCF8574, MPU-9250 y gráficos; crea las colas, activa `evtFlag` y termina |
| `T_IMU` | Lee la IMU cada 50 ms (`osDelayUntil`), calcula pitch y roll y los envía por `qActitud` |
| `T_GPS` | Recibe las líneas de la ISR, filtra las GGA válidas y envía el fix por `qFix` |
| `T_Navegacion` | Calcula el rumbo entre fixes consecutivos y lo envía por `qRumbo`; reenvía el fix a `qLCD` |
| `T_Pantalla` | Dibuja horizonte artificial y rumbo en el TFT |
| `T_LCD` | Escribe latitud y longitud en el LCD 16x2 |
| `mtxTFT`, `mtxI2C3`, `mtxUart1` | Exclusión mutua de pantalla, bus I2C3 y puerto de logs |
| `semLineaGPS` | Aviso desde la ISR de que hay una línea NMEA completa (buffer circular de 4 líneas) |
| `evtFlag` | Sincroniza el arranque de las tareas con `T_Init` |
| `qActitud`, `qFix`, `qRumbo`, `qLCD` | Colas entre tareas |
| `tmrVida` | Temporizador periódico de 500 ms |


## Estructura

```
.
├── APP/                 Aplicación: tareas (mi_app.c) y librería gráfica (graph_imu.c)
├── BSP/                 Drivers de placa: MPU-9250, PCF8574, LCD/TFT, SDRAM, táctil
├── Core/                Código generado por CubeMX (main, FreeRTOS, interrupciones)
├── Drivers/             HAL de STM32 y CMSIS
├── Middlewares/         FreeRTOS
├── MDK-ARM/             Proyecto de Keil µVision
└── IMUGPS demo5 (graphlib imu).ioc   Configuración de CubeMX
```

## Compilar y cargar

1. Abre `MDK-ARM/IMUGPS demo5 (graphlib imu).uvprojx` en **Keil µVision 5**.
2. Compila (*Build*) y carga en la placa por ST-LINK (*Download*).
3. Conecta la IMU y el LCD según la tabla de pines.
4. Para el GPS, ejecuta **VirtualGPS** en el PC (`content/VirtualGPS/VirtualGPS.exe`, no incluido en el repositorio: se obtiene del campus virtual de la asignatura) y apunta su salida al puerto del adaptador conectado a UART5.
5. Abre un terminal serie en el COM de USART1 para ver los logs.

Si cambias la configuración de periféricos, regenera con el archivo `.ioc` en **STM32CubeMX** y mantén tu código dentro de las secciones `USER CODE`.

## Créditos

- HAL, CMSIS y BSP de **STMicroelectronics**.
- **FreeRTOS** (kernel y puerto CMSIS-RTOS2).
- Biblioteca gráfica de instrumentos de vuelo y plantillas aportadas por la asignatura.

## Autor

Alejandro Bermúdez de León · [@0xaleberleon](https://github.com/0xaleberleon)
