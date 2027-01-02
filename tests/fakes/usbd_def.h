/*
 * Host stand-in for the STM32 USB device library's usbd_def.h, as far as
 * Src/usb*.c use it. The real library is not part of this repository.
 */
#ifndef FAKE_USBD_DEF_H
#define FAKE_USBD_DEF_H

#include <stdint.h>

#include "usbd_conf.h"

#ifdef __cplusplus
extern "C" {
#endif

#define USB_LEN_DEV_DESC 0x12U
#define USB_LEN_LANGID_STR_DESC 0x04U
#define USB_DESC_TYPE_DEVICE 0x01U
#define USB_DESC_TYPE_STRING 0x03U
#define USB_MAX_EP0_SIZE 64U
#define USBD_IDX_MFC_STR 0x01U
#define USBD_IDX_PRODUCT_STR 0x02U
#define USBD_IDX_SERIAL_STR 0x03U
#define LOBYTE(x) ((uint8_t)((x) & 0x00FFU))
#define HIBYTE(x) ((uint8_t)(((x) & 0xFF00U) >> 8U))
#define __ALIGN_BEGIN
#define __ALIGN_END

typedef enum { USBD_SPEED_HIGH = 0, USBD_SPEED_FULL = 1, USBD_SPEED_LOW = 2 } USBD_SpeedTypeDef;
typedef enum { USBD_OK = 0, USBD_BUSY, USBD_FAIL } USBD_StatusTypeDef;

typedef struct {
    uint8_t *(*GetDeviceDescriptor)(USBD_SpeedTypeDef speed, uint16_t *length);
    uint8_t *(*GetLangIDStrDescriptor)(USBD_SpeedTypeDef speed, uint16_t *length);
    uint8_t *(*GetManufacturerStrDescriptor)(USBD_SpeedTypeDef speed, uint16_t *length);
    uint8_t *(*GetProductStrDescriptor)(USBD_SpeedTypeDef speed, uint16_t *length);
    uint8_t *(*GetSerialStrDescriptor)(USBD_SpeedTypeDef speed, uint16_t *length);
    uint8_t *(*GetConfigurationStrDescriptor)(USBD_SpeedTypeDef speed, uint16_t *length);
    uint8_t *(*GetInterfaceStrDescriptor)(USBD_SpeedTypeDef speed, uint16_t *length);
} USBD_DescriptorsTypeDef;

typedef struct {
    const char *name;
} USBD_ClassTypeDef;

typedef struct {
    uint8_t id;
    USBD_SpeedTypeDef dev_speed;
    USBD_DescriptorsTypeDef *pDesc;
    const USBD_ClassTypeDef *pClass;
    void *pClassData;
    void *pUserData;
    void *pData;
} USBD_HandleTypeDef;

#ifdef __cplusplus
}
#endif

#endif
