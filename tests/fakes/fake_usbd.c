/* The recording fake USB device core and CDC class: see usbd_core.h and usbd_cdc.h. */
#include <string.h>

#include "usbd_cdc.h"
#include "usbd_core.h"

static fake_usbd_t fake_usbd;
const USBD_ClassTypeDef USBD_CDC = {"CDC"};

fake_usbd_t *fake_usbd_state(void) { return &fake_usbd; }

void fake_usbd_reset(void) { memset(&fake_usbd, 0, sizeof(fake_usbd)); }

USBD_StatusTypeDef USBD_Init(USBD_HandleTypeDef *pdev, USBD_DescriptorsTypeDef *pdesc, uint8_t id) {
    fake_usbd.desc = pdesc;
    fake_usbd.id = id;
    pdev->pDesc = pdesc;
    pdev->id = id;
    pdev->pClass = NULL;
    return USBD_LL_Init(pdev);
}

USBD_StatusTypeDef USBD_RegisterClass(USBD_HandleTypeDef *pdev, const USBD_ClassTypeDef *pclass) {
    pdev->pClass = pclass;
    fake_usbd.registered_class = pclass;
    return USBD_OK;
}

USBD_StatusTypeDef USBD_Start(USBD_HandleTypeDef *pdev) {
    fake_usbd.starts++;
    return USBD_LL_Start(pdev);
}

void USBD_GetString(const uint8_t *desc, uint8_t *unicode, uint16_t *len) {
    const size_t chars = strlen((const char *)desc);
    uint16_t idx = 0;
    *len = (uint16_t)(chars * 2U + 2U);
    unicode[idx++] = (uint8_t)*len;
    unicode[idx++] = USB_DESC_TYPE_STRING;
    for (size_t i = 0; i < chars; i++) {
        unicode[idx++] = desc[i];
        unicode[idx++] = 0;
    }
}

static USBD_StatusTypeDef seen(USBD_HandleTypeDef *pdev, int *counter) {
    fake_usbd.last_dev = pdev;
    (*counter)++;
    return USBD_OK;
}

USBD_StatusTypeDef USBD_LL_SetupStage(USBD_HandleTypeDef *pdev, uint8_t *psetup) {
    fake_usbd.last_dev = pdev;
    fake_usbd.setup = psetup;
    return USBD_OK;
}

USBD_StatusTypeDef USBD_LL_DataOutStage(USBD_HandleTypeDef *pdev, uint8_t epnum, uint8_t *pdata) {
    fake_usbd.last_epnum = epnum;
    fake_usbd.last_data = pdata;
    return seen(pdev, &fake_usbd.data_out);
}

USBD_StatusTypeDef USBD_LL_DataInStage(USBD_HandleTypeDef *pdev, uint8_t epnum, uint8_t *pdata) {
    fake_usbd.last_epnum = epnum;
    fake_usbd.last_data = pdata;
    return seen(pdev, &fake_usbd.data_in);
}

USBD_StatusTypeDef USBD_LL_SOF(USBD_HandleTypeDef *pdev) { return seen(pdev, &fake_usbd.sofs); }

USBD_StatusTypeDef USBD_LL_SetSpeed(USBD_HandleTypeDef *pdev, USBD_SpeedTypeDef speed) {
    fake_usbd.last_dev = pdev;
    fake_usbd.speed = speed;
    return USBD_OK;
}

USBD_StatusTypeDef USBD_LL_Reset(USBD_HandleTypeDef *pdev) { return seen(pdev, &fake_usbd.resets); }

USBD_StatusTypeDef USBD_LL_Suspend(USBD_HandleTypeDef *pdev) { return seen(pdev, &fake_usbd.suspends); }

USBD_StatusTypeDef USBD_LL_Resume(USBD_HandleTypeDef *pdev) { return seen(pdev, &fake_usbd.resumes); }

USBD_StatusTypeDef USBD_LL_IsoOUTIncomplete(USBD_HandleTypeDef *pdev, uint8_t epnum) {
    fake_usbd.last_epnum = epnum;
    return seen(pdev, &fake_usbd.iso_out);
}

USBD_StatusTypeDef USBD_LL_IsoINIncomplete(USBD_HandleTypeDef *pdev, uint8_t epnum) {
    fake_usbd.last_epnum = epnum;
    return seen(pdev, &fake_usbd.iso_in);
}

USBD_StatusTypeDef USBD_LL_DevConnected(USBD_HandleTypeDef *pdev) { return seen(pdev, &fake_usbd.connects); }

USBD_StatusTypeDef USBD_LL_DevDisconnected(USBD_HandleTypeDef *pdev) { return seen(pdev, &fake_usbd.disconnects); }

/* ---- CDC class ---- */

uint8_t USBD_CDC_RegisterInterface(USBD_HandleTypeDef *pdev, USBD_CDC_ItfTypeDef *fops) {
    pdev->pUserData = fops;
    return USBD_OK;
}

uint8_t USBD_CDC_SetTxBuffer(USBD_HandleTypeDef *pdev, uint8_t *pbuff, uint16_t length) {
    USBD_CDC_HandleTypeDef *hcdc = (USBD_CDC_HandleTypeDef *)pdev->pClassData;
    hcdc->TxBuffer = pbuff;
    hcdc->TxLength = length;
    return USBD_OK;
}

uint8_t USBD_CDC_SetRxBuffer(USBD_HandleTypeDef *pdev, uint8_t *pbuff) {
    USBD_CDC_HandleTypeDef *hcdc = (USBD_CDC_HandleTypeDef *)pdev->pClassData;
    hcdc->RxBuffer = pbuff;
    return USBD_OK;
}

uint8_t USBD_CDC_ReceivePacket(USBD_HandleTypeDef *pdev) {
    USBD_CDC_HandleTypeDef *hcdc = (USBD_CDC_HandleTypeDef *)pdev->pClassData;
    return (uint8_t)USBD_LL_PrepareReceive(pdev, CDC_OUT_EP, hcdc->RxBuffer, CDC_DATA_FS_MAX_PACKET_SIZE);
}

uint8_t USBD_CDC_TransmitPacket(USBD_HandleTypeDef *pdev) {
    USBD_CDC_HandleTypeDef *hcdc = (USBD_CDC_HandleTypeDef *)pdev->pClassData;
    if (hcdc->TxState != 0U) {
        return USBD_BUSY;
    }
    hcdc->TxState = 1U;
    return (uint8_t)USBD_LL_Transmit(pdev, CDC_IN_EP, hcdc->TxBuffer, (uint16_t)hcdc->TxLength);
}

uint8_t fake_usbd_cdc_class_init(USBD_HandleTypeDef *pdev) {
    pdev->pClassData = USBD_malloc(sizeof(USBD_CDC_HandleTypeDef));
    USBD_CDC_HandleTypeDef *hcdc = (USBD_CDC_HandleTypeDef *)pdev->pClassData;
    hcdc->TxState = 0U;
    hcdc->RxState = 0U;
    return (uint8_t)((USBD_CDC_ItfTypeDef *)pdev->pUserData)->Init();
}
