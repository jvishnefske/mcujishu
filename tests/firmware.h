/*
 * The firmware as the C++ tests see it: the functions they call, and its
 * handles, state and pin assignments through the accessors in firmware.c.
 * The C++ tests include this instead of the firmware's headers in Inc/,
 * which are C. firmware.c includes both this file and Inc/, so the C
 * compiler checks every declaration here against the firmware's own.
 */
#ifndef TESTS_FIRMWARE_H
#define TESTS_FIRMWARE_H

#include <stddef.h>
#include <stdint.h>

#include "cmsis_os.h"
#include "stm32f1xx_hal.h"
#include "usbd_cdc.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ---- Src/main.c, built with main() renamed firmware_main() ---- */
int firmware_main(void);
void SystemClock_Config(void);
void setLeds(uint8_t bitfield);
void updateLed(void);
int _write(int fd, const void *buf, size_t count);

/* ---- CubeMX peripheral set-up (Src/gpio.c, spi.c, usart.c, adc.c, iwdg.c) ---- */
void MX_GPIO_Init(void);
void MX_SPI1_Init(void);
void MX_USART1_UART_Init(void);
void MX_USART1_UART_DeInit(void);
void MX_ADC1_Init(void);
void MX_IWDG_Init(void);

/* ---- Src/freertos.c ---- */
void MX_FREERTOS_Init(void);
void StartDefaultTask(void const *argument);
void StartBlinkTask(void const *argument);

/* ---- Src/stm32f1xx_it.c ---- */
void NMI_Handler(void);
void DebugMon_Handler(void);
void SysTick_Handler(void);
void TIM4_IRQHandler(void);
void USB_LP_CAN1_RX0_IRQHandler(void);

/* ---- Src/system_stm32f1xx.c ---- */
void SystemInit(void);
void SystemCoreClockUpdate(void);

/* ---- USB device (Src/usb_device.c, usbd_conf.c, usbd_cdc_if.c) ---- */
void MX_USB_DEVICE_Init(void);
uint8_t CDC_Transmit_FS(uint8_t *Buf, uint16_t Len);
void HAL_PCDEx_SetConnectionState(PCD_HandleTypeDef *hpcd, uint8_t state);
void HAL_PCD_SetupStageCallback(PCD_HandleTypeDef *hpcd);
void HAL_PCD_DataOutStageCallback(PCD_HandleTypeDef *hpcd, uint8_t epnum);
void HAL_PCD_DataInStageCallback(PCD_HandleTypeDef *hpcd, uint8_t epnum);
void HAL_PCD_SOFCallback(PCD_HandleTypeDef *hpcd);
void HAL_PCD_ResetCallback(PCD_HandleTypeDef *hpcd);
void HAL_PCD_SuspendCallback(PCD_HandleTypeDef *hpcd);
void HAL_PCD_ResumeCallback(PCD_HandleTypeDef *hpcd);
void HAL_PCD_ISOOUTIncompleteCallback(PCD_HandleTypeDef *hpcd, uint8_t epnum);
void HAL_PCD_ISOINIncompleteCallback(PCD_HandleTypeDef *hpcd, uint8_t epnum);
void HAL_PCD_ConnectCallback(PCD_HandleTypeDef *hpcd);
void HAL_PCD_DisconnectCallback(PCD_HandleTypeDef *hpcd);

/* ---- The bit-banged LCD writer (Src/jdvlcd.c) ---- */
void lcd_write16(uint16_t data, uint8_t is_data);
void LCD_CtrlWrite_ILI9320(uint32_t arg1, uint32_t arg2);
void init_lcd(void);
void test_scan(void);

/* ---- The ILI9320 driver (Middlewares/liblcd/ili9320.c), with u16 as uint16_t ---- */
void Lcd_Configuration(void);
void ili9320_Initializtion(void);
void ili9320_Reset(void);
void ili9320_WriteRegister(uint16_t index, uint16_t dat);
void ili9320_SetCursor(uint16_t x, uint16_t y);
void ili9320_SetWindows(uint16_t StartX, uint16_t StartY, uint16_t EndX, uint16_t EndY);
void ili9320_DrawPicture(uint16_t x0, uint16_t y0, uint16_t dX, uint16_t dY, const uint16_t *pic);
void ili9320_SetPoint(uint16_t x, uint16_t y, uint16_t point);
void ili9320_PutChar(uint16_t x, uint16_t y, uint8_t c, uint16_t charColor, uint16_t bkColor);
void ili9320_Clear(uint16_t dat);
void ili9320_Delay(uint32_t nCount);
void ili9320_Test(void);
void ili9320_WriteData(uint16_t dat);
void ili9320_WriteIndex(uint16_t idx);
void ili9320_VLine(uint16_t x0, uint16_t y0, uint16_t h, uint16_t color);
void ili9320_BackLight(uint8_t status);
uint16_t ili9320_BGR2RGB(uint16_t c);
uint16_t ili9320_GetPoint(uint16_t x, uint16_t y);
uint16_t ili9320_ReadData(void);
uint16_t ili9320_ReadRegister(uint16_t index);

/* ---- The firmware's handles and state (firmware.c) ---- */
ADC_HandleTypeDef *firmware_hadc1(void);
IWDG_HandleTypeDef *firmware_hiwdg(void);
SPI_HandleTypeDef *firmware_hspi1(void);
UART_HandleTypeDef *firmware_huart1(void);
TIM_HandleTypeDef *firmware_htim4(void);
PCD_HandleTypeDef *firmware_hpcd_usb_fs(void);
USBD_HandleTypeDef *firmware_usb_device(void);
USBD_DescriptorsTypeDef *firmware_usb_descriptors(void);
USBD_CDC_ItfTypeDef *firmware_cdc_interface(void);
uint8_t *firmware_usb_rx_buffer(void);
uint8_t *firmware_usb_tx_buffer(void);
osThreadId firmware_default_task(void);
uint32_t *firmware_system_core_clock(void);
uint16_t *firmware_lcd_device_code(void);
/* The 8x16 font's bitmap for character c (ili9320_font.h): 16 rows of 8 bits. */
const unsigned char *firmware_font_glyph(char c);

/* ---- Inc/main.h's pin assignments ---- */
extern const uint16_t firmware_led1_pin;
extern const uint16_t firmware_led2_pin;
extern const uint16_t firmware_led3_pin;
GPIO_TypeDef *firmware_led1_port(void);
GPIO_TypeDef *firmware_led2_port(void);
GPIO_TypeDef *firmware_led3_port(void);
extern const uint16_t firmware_lcd_rs_pin;
extern const uint16_t firmware_lcd_cs_pin;
extern const uint16_t firmware_lcd_wr_pin;
extern const uint16_t firmware_backlight_pin;

#ifdef __cplusplus
}
#endif

#endif
