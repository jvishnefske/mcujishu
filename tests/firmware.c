/*
 * The accessors of firmware.h. This file includes both firmware.h and the
 * firmware's own headers, so the compiler checks firmware.h's declarations
 * against them.
 */
#include "firmware.h"

#include "adc.h"
#include "gpio.h"
#include "ili9320.h"
#include "iwdg.h"
#include "main.h"
#include "spi.h"
#include "stm32f1xx_it.h"
#include "usart.h"
#include "usb_device.h"
#include "usbd_cdc_if.h"
#include "usbd_desc.h"

/* Defined in the firmware's sources without a declaration in Inc/. */
extern PCD_HandleTypeDef hpcd_USB_FS;        /* usbd_conf.c */
extern TIM_HandleTypeDef htim4;              /* stm32f1xx_hal_timebase_TIM.c */
extern osThreadId defaultTaskHandle;         /* freertos.c */
extern uint8_t UserRxBufferFS[];             /* usbd_cdc_if.c */
extern uint8_t UserTxBufferFS[];             /* usbd_cdc_if.c */
extern uint32_t SystemCoreClock;             /* system_stm32f1xx.c */
extern u16 DeviceCode;                       /* ili9320.c */
extern const unsigned char ascii_8x16[1536]; /* ili9320_font.h, via ili9320.c */

ADC_HandleTypeDef *firmware_hadc1(void) { return &hadc1; }
IWDG_HandleTypeDef *firmware_hiwdg(void) { return &hiwdg; }
SPI_HandleTypeDef *firmware_hspi1(void) { return &hspi1; }
UART_HandleTypeDef *firmware_huart1(void) { return &huart1; }
TIM_HandleTypeDef *firmware_htim4(void) { return &htim4; }
PCD_HandleTypeDef *firmware_hpcd_usb_fs(void) { return &hpcd_USB_FS; }
USBD_HandleTypeDef *firmware_usb_device(void) { return &hUsbDeviceFS; }
USBD_DescriptorsTypeDef *firmware_usb_descriptors(void) { return &FS_Desc; }
USBD_CDC_ItfTypeDef *firmware_cdc_interface(void) { return &USBD_Interface_fops_FS; }
uint8_t *firmware_usb_rx_buffer(void) { return UserRxBufferFS; }
uint8_t *firmware_usb_tx_buffer(void) { return UserTxBufferFS; }
osThreadId firmware_default_task(void) { return defaultTaskHandle; }
uint32_t *firmware_system_core_clock(void) { return &SystemCoreClock; }
uint16_t *firmware_lcd_device_code(void) { return &DeviceCode; }
const unsigned char *firmware_font_glyph(char c) { return &ascii_8x16[(c - 0x20) * 16]; }

const uint16_t firmware_led1_pin = led1_Pin;
const uint16_t firmware_led2_pin = led2_Pin;
const uint16_t firmware_led3_pin = led3_Pin;
GPIO_TypeDef *firmware_led1_port(void) { return led1_GPIO_Port; }
GPIO_TypeDef *firmware_led2_port(void) { return led2_GPIO_Port; }
GPIO_TypeDef *firmware_led3_port(void) { return led3_GPIO_Port; }
const uint16_t firmware_lcd_rs_pin = lcd_rs_Pin;
const uint16_t firmware_lcd_cs_pin = lcd_cs_Pin;
const uint16_t firmware_lcd_wr_pin = lcd_wr_Pin;
const uint16_t firmware_backlight_pin = BL_EN_Pin;
