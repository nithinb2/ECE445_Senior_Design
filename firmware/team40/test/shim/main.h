/* Host stand-in for the CubeMX main.h: just enough HAL for player.c and music.c. */
#ifndef MAIN_H
#define MAIN_H

#include <stdint.h>

typedef enum { HAL_OK, HAL_ERROR } HAL_StatusTypeDef;
typedef enum { GPIO_PIN_RESET, GPIO_PIN_SET } GPIO_PinState;
typedef struct { uint32_t odr; } GPIO_TypeDef;
typedef struct { int dummy; } I2S_HandleTypeDef;

extern GPIO_TypeDef sim_gpioa, sim_gpiob, sim_gpioc;
#define DAC_XSMT_GPIO_Port  (&sim_gpiob)
#define DAC_XSMT_Pin        (1u << 14)
#define AMP_EN_GPIO_Port    (&sim_gpioc)
#define AMP_EN_Pin          (1u << 6)
#define SD_DETECT_GPIO_Port (&sim_gpioa)
#define SD_DETECT_Pin       (1u << 8)
#define IMU_CS_GPIO_Port    (&sim_gpioa)
#define IMU_CS_Pin          (1u << 4)

typedef struct { struct { uint32_t BaudRatePrescaler; } Init; } SPI_HandleTypeDef;
#define SPI_BAUDRATEPRESCALER_8 0x10u

HAL_StatusTypeDef HAL_SPI_Init(SPI_HandleTypeDef *h);
HAL_StatusTypeDef HAL_SPI_Transmit(SPI_HandleTypeDef *h, uint8_t *data, uint16_t n, uint32_t timeout);
HAL_StatusTypeDef HAL_SPI_Receive(SPI_HandleTypeDef *h, uint8_t *data, uint16_t n, uint32_t timeout);
uint32_t HAL_GetTick(void);
void HAL_Delay(uint32_t ms);

void HAL_GPIO_WritePin(GPIO_TypeDef *port, uint32_t pin, GPIO_PinState s);
GPIO_PinState HAL_GPIO_ReadPin(GPIO_TypeDef *port, uint32_t pin);
HAL_StatusTypeDef HAL_I2S_Transmit_DMA(I2S_HandleTypeDef *h, uint16_t *buf, uint16_t n);
void HAL_I2S_TxHalfCpltCallback(I2S_HandleTypeDef *h);
void HAL_I2S_TxCpltCallback(I2S_HandleTypeDef *h);

#define __disable_irq() ((void)0)
#define __enable_irq()  ((void)0)

#endif
