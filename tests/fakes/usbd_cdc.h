/*
 * Host stand-in for the STM32 USB device library's CDC class (usbd_cdc.h).
 * fake_usbd_cdc_class_init() does what the class's Init does when the host
 * selects a configuration: allocate the class data and call the
 * application's CDC Init callback.
 */
#ifndef FAKE_USBD_CDC_H
#define FAKE_USBD_CDC_H

#include "usbd_core.h"

#ifdef __cplusplus
extern "C" {
#endif

#define CDC_IN_EP 0x81U
#define CDC_OUT_EP 0x01U
#define CDC_DATA_FS_MAX_PACKET_SIZE 64U

#define CDC_SEND_ENCAPSULATED_COMMAND 0x00U
#define CDC_GET_ENCAPSULATED_RESPONSE 0x01U
#define CDC_SET_COMM_FEATURE 0x02U
#define CDC_GET_COMM_FEATURE 0x03U
#define CDC_CLEAR_COMM_FEATURE 0x04U
#define CDC_SET_LINE_CODING 0x20U
#define CDC_GET_LINE_CODING 0x21U
#define CDC_SET_CONTROL_LINE_STATE 0x22U
#define CDC_SEND_BREAK 0x23U

typedef struct {
    int8_t (*Init)(void);
    int8_t (*DeInit)(void);
    int8_t (*Control)(uint8_t cmd, uint8_t *pbuf, uint16_t length);
    int8_t (*Receive)(uint8_t *Buf, uint32_t *Len);
} USBD_CDC_ItfTypeDef;

typedef struct {
    uint32_t data[CDC_DATA_FS_MAX_PACKET_SIZE / 4U];
    uint8_t *RxBuffer;
    uint8_t *TxBuffer;
    uint32_t RxLength;
    uint32_t TxLength;
    volatile uint32_t TxState;
    volatile uint32_t RxState;
} USBD_CDC_HandleTypeDef;

extern const USBD_ClassTypeDef USBD_CDC;

uint8_t USBD_CDC_RegisterInterface(USBD_HandleTypeDef *pdev, USBD_CDC_ItfTypeDef *fops);
uint8_t USBD_CDC_SetTxBuffer(USBD_HandleTypeDef *pdev, uint8_t *pbuff, uint16_t length);
uint8_t USBD_CDC_SetRxBuffer(USBD_HandleTypeDef *pdev, uint8_t *pbuff);
uint8_t USBD_CDC_ReceivePacket(USBD_HandleTypeDef *pdev);
uint8_t USBD_CDC_TransmitPacket(USBD_HandleTypeDef *pdev);

uint8_t fake_usbd_cdc_class_init(USBD_HandleTypeDef *pdev);

#ifdef __cplusplus
}
#endif

#endif
