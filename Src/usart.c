/**
  ******************************************************************************
  * File Name          : USART.c
  * Description        : This file provides code for the configuration
  *                      of the USART instances.
  ******************************************************************************
  * This notice applies to any and all portions of this file
  * that are not between comment pairs USER CODE BEGIN and
  * USER CODE END. Other portions of this file, whether 
  * inserted by the user or by software development tools
  * are owned by their respective copyright owners.
  *
  * Copyright (c) 2018 STMicroelectronics International N.V. 
  * All rights reserved.
  *
  * Redistribution and use in source and binary forms, with or without 
  * modification, are permitted, provided that the following conditions are met:
  *
  * 1. Redistribution of source code must retain the above copyright notice, 
  *    this list of conditions and the following disclaimer.
  * 2. Redistributions in binary form must reproduce the above copyright notice,
  *    this list of conditions and the following disclaimer in the documentation
  *    and/or other materials provided with the distribution.
  * 3. Neither the name of STMicroelectronics nor the names of other 
  *    contributors to this software may be used to endorse or promote products 
  *    derived from this software without specific written permission.
  * 4. This software, including modifications and/or derivative works of this 
  *    software, must execute solely and exclusively on microcontroller or
  *    microprocessor devices manufactured by or for STMicroelectronics.
  * 5. Redistribution and use of this software other than as permitted under 
  *    this license is void and will automatically terminate your rights under 
  *    this license. 
  *
  * THIS SOFTWARE IS PROVIDED BY STMICROELECTRONICS AND CONTRIBUTORS "AS IS" 
  * AND ANY EXPRESS, IMPLIED OR STATUTORY WARRANTIES, INCLUDING, BUT NOT 
  * LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY, FITNESS FOR A 
  * PARTICULAR PURPOSE AND NON-INFRINGEMENT OF THIRD PARTY INTELLECTUAL PROPERTY
  * RIGHTS ARE DISCLAIMED TO THE FULLEST EXTENT PERMITTED BY LAW. IN NO EVENT 
  * SHALL STMICROELECTRONICS OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT,
  * INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
  * LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, 
  * OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF 
  * LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING 
  * NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE,
  * EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
  *
  ******************************************************************************
  */

/* Includes ------------------------------------------------------------------*/
#include "usart.h"
#include "gpio.h"
#include <string.h>

/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

UART_HandleTypeDef huart1;

/* USART1 init function */

/* The USART1 clock and pins are set up here, before HAL_UART_Init, rather
 * than in a HAL_UART_MspInit override: the HAL fixes that callback's handle
 * as a pointer to non-const, though the board code only reads it.
 * MX_USART1_UART_DeInit below undoes it after HAL_UART_DeInit, in place of
 * HAL_UART_MspDeInit. The HAL's own weak, empty callbacks run in their place.
 * If CubeMX regenerates this file, keep the set-up here and drop the
 * regenerated callbacks. */
static void usart1_clock_and_pins_init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct;

  /* USART1 clock enable */
  __HAL_RCC_USART1_CLK_ENABLE();

  /**USART1 GPIO Configuration
  PA9     ------> USART1_TX
  PA10     ------> USART1_RX
  */
  GPIO_InitStruct.Pin = GPIO_PIN_9;
  GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  GPIO_InitStruct.Pin = GPIO_PIN_10;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);
}

void MX_USART1_UART_Init(void)
{
  usart1_clock_and_pins_init();

  huart1.Instance = USART1;
  huart1.Init.BaudRate = 9600;
  huart1.Init.WordLength = UART_WORDLENGTH_8B;
  huart1.Init.StopBits = UART_STOPBITS_1;
  huart1.Init.Parity = UART_PARITY_NONE;
  huart1.Init.Mode = UART_MODE_TX_RX;
  huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart1.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart1) != HAL_OK)
  {
    _Error_Handler(__FILE__, __LINE__);
  }

}

/* Undoes MX_USART1_UART_Init: stops USART1 through the HAL, then turns its
 * clock off and releases PA9/PA10, as the CubeMX HAL_UART_MspDeInit did. */
void MX_USART1_UART_DeInit(void)
{
  (void) HAL_UART_DeInit(&huart1);

  /* Peripheral clock disable */
  __HAL_RCC_USART1_CLK_DISABLE();

  /**USART1 GPIO Configuration
  PA9     ------> USART1_TX
  PA10     ------> USART1_RX
  */
  HAL_GPIO_DeInit(GPIOA, GPIO_PIN_9|GPIO_PIN_10);
}

/* USER CODE BEGIN 1 */

/* HAL_UART_Transmit (STM32Cube FW_F1 V1.6.1) takes the data as a pointer to
 * non-const, so console output goes out through a local copy, CONSOLE_CHUNK
 * bytes at a time, each chunk with the given timeout. Output stops at the
 * first chunk the UART fails to send. */
enum { CONSOLE_CHUNK = 64 };

static void console_send(const uint8_t *data, size_t len, uint32_t timeout)
{
  uint8_t chunk[CONSOLE_CHUNK];
  size_t sent = 0;

  while (sent < len)
  {
    size_t n = len - sent;
    if (n > CONSOLE_CHUNK)
    {
      n = CONSOLE_CHUNK;
    }
    memcpy(chunk, &data[sent], n);
    if (HAL_UART_Transmit(&huart1, chunk, (uint16_t) n, timeout) != HAL_OK)
    {
      return;
    }
    sent += n;
  }
}

int _write(int fd, const void *buf, size_t count){
	(void) fd;
	console_send(buf, (uint16_t) count, 20);
	return count;
}
int puts(const char * s){
	uint8_t len = strlen(s);
	console_send((const uint8_t *) s, len, 20);
	return len;
}

int putchar(int c){
	uint8_t ch = (uint8_t) c;
	HAL_UART_Transmit(&huart1, &ch, 1,10);
	return ch;
}
/* USER CODE END 1 */

/**
  * @}
  */

/**
  * @}
  */

/************************ (C) COPYRIGHT STMicroelectronics *****END OF FILE****/
