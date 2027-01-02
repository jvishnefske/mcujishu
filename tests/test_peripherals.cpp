// The CubeMX peripheral set-up, interrupt handlers, clock code, USB device
// glue (Src/usb*.c, Src/usbd_*.c) and LED helpers, each against the recording
// fake HAL and USB core in tests/fakes.
#include <array>
#include <cstdint>
#include <cstring>
#include <functional>
#include <string>

extern "C" {
#include "adc.h"
#include "cmsis_os.h"
#include "gpio.h"
#include "iwdg.h"
#include "spi.h"
#include "stm32f1xx_it.h"
#include "usart.h"
#include "usb_device.h"
#include "usbd_cdc_if.h"
#include "usbd_desc.h"

extern PCD_HandleTypeDef hpcd_USB_FS;
extern TIM_HandleTypeDef htim4;
extern osThreadId defaultTaskHandle;
extern uint8_t UserRxBufferFS[];
extern uint8_t UserTxBufferFS[];
extern uint32_t SystemCoreClock;
void SystemInit(void);
void SystemCoreClockUpdate(void);
void SystemClock_Config(void);
int _write(int fd, const void *buf, size_t count);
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
void setLeds(uint8_t bitfield);
void updateLed(void);
void StartDefaultTask(void const *argument);
void StartBlinkTask(void const *argument);
void MX_FREERTOS_Init(void);
}

#include "check.h"

namespace {

bool has_clock(int clock) { return (fake_hal().rcc.clocks & (1U << clock)) != 0; }

int priority(IRQn_Type irq) { return fake_hal().core.irq_priority[fake_irq_index(irq)]; }

bool enabled(IRQn_Type irq) { return fake_hal().core.irq_enabled[fake_irq_index(irq)] != 0; }

const fake_gpio_init_t &gpio_init(int n) { return fake_hal().gpio.inits[n]; }

void test_gpio(Checker &expect) {
    fake_hal_reset();
    MX_GPIO_Init();
    expect(has_clock(FAKE_CLOCK_GPIOA) && has_clock(FAKE_CLOCK_GPIOB) && has_clock(FAKE_CLOCK_GPIOC) &&
               has_clock(FAKE_CLOCK_GPIOD),
           "GPIO ports clocked");
    expect(fake_hal().gpio.init_count == 7, "seven pin groups set up");
    expect(gpio_init(0).port == GPIOC && (gpio_init(0).init.Pin & lcd_cs_Pin) != 0 &&
               gpio_init(0).init.Mode == GPIO_MODE_OUTPUT_PP,
           "LCD control lines are outputs");
    expect(gpio_init(3).port == GPIOA && (gpio_init(3).init.Pin & led1_Pin) != 0, "LEDs are outputs");
    expect(gpio_init(6).port == GPIOA && gpio_init(6).init.Pin == GPIO_PIN_8 &&
               gpio_init(6).init.Mode == GPIO_MODE_AF_PP,
           "PA8 drives MCO");
}

void test_spi(Checker &expect) {
    fake_hal_reset();
    MX_SPI1_Init();
    expect(fake_hal().periph.spi == &hspi1 && hspi1.Instance == SPI1, "SPI1 initialised");
    expect(hspi1.Init.Mode == SPI_MODE_MASTER && hspi1.Init.BaudRatePrescaler == SPI_BAUDRATEPRESCALER_8,
           "SPI1 master at PCLK/8");
    expect(has_clock(FAKE_CLOCK_SPI1), "SPI1 clocked");
    expect(fake_hal().gpio.init_count == 2 && gpio_init(0).init.Pin == (GPIO_PIN_5 | GPIO_PIN_7) &&
               gpio_init(1).init.Pin == GPIO_PIN_6,
           "SCK and MOSI alternate function, MISO input");
    HAL_SPI_MspDeInit(&hspi1);
    expect(!has_clock(FAKE_CLOCK_SPI1), "SPI1 clock off");
    expect(fake_hal().gpio.deinit[0] == (GPIO_PIN_5 | GPIO_PIN_6 | GPIO_PIN_7), "SPI pins released");

    fake_hal_reset();
    SPI_HandleTypeDef other{};
    HAL_SPI_MspInit(&other);
    HAL_SPI_MspDeInit(&other);
    expect(fake_hal().rcc.clocks == 0 && fake_hal().gpio.init_count == 0 && fake_hal().gpio.deinit[0] == 0,
           "another SPI is left alone");
}

void test_uart(Checker &expect) {
    fake_hal_reset();
    MX_USART1_UART_Init();
    expect(fake_hal().uart.handle == &huart1 && huart1.Init.BaudRate == 9600, "USART1 at 9600 baud");
    expect(huart1.Init.Mode == UART_MODE_TX_RX, "USART1 transmits and receives");
    expect(has_clock(FAKE_CLOCK_USART1), "USART1 clocked");
    expect(fake_hal().gpio.init_count == 2 && gpio_init(0).init.Pin == GPIO_PIN_9 && gpio_init(1).init.Pin == GPIO_PIN_10,
           "TX alternate function, RX input");

    MX_USART1_UART_DeInit();
    expect(fake_hal().uart.deinits == 1, "USART1 stopped through the HAL");
    expect(!has_clock(FAKE_CLOCK_USART1), "USART1 clock off");
    expect(fake_hal().gpio.deinit[0] == (GPIO_PIN_9 | GPIO_PIN_10), "UART pins released");

    /* USART1 is set up before HAL_UART_Init, so the HAL's MSP callbacks are its own
       empty ones: they touch no clock or pin, for USART1 or any other UART. */
    fake_hal_reset();
    HAL_UART_MspInit(&huart1);
    HAL_UART_MspDeInit(&huart1);
    UART_HandleTypeDef other{};
    HAL_UART_MspInit(&other);
    HAL_UART_MspDeInit(&other);
    expect(fake_hal().rcc.clocks == 0 && fake_hal().gpio.init_count == 0 && fake_hal().gpio.deinit[0] == 0,
           "the HAL's UART MSP callbacks are left to the HAL");

    fake_hal_reset();
    MX_USART1_UART_Init();
    expect((fake_hal().uart.init_clocks & (1U << FAKE_CLOCK_USART1)) != 0 && fake_hal().uart.init_gpio_inits == 2,
           "USART1 clock and pins set before HAL_UART_Init");
}

void test_console(Checker &expect) {
    fake_hal_reset();
    expect(_write(1, "hello", 5) == 5, "write reports every byte");
    expect(puts("abc") == 3, "puts reports its length");
    expect(putchar('x') == 'x', "putchar returns the character");
    expect(std::string(fake_hal().uart.out) == "helloabcx", "console goes out on USART1");
    expect(fake_hal().uart.transmits == 3, "one transmit per short write");

    // Writes longer than the 64-byte copy go out in order, 64 bytes at a time.
    fake_hal_reset();
    std::string text;
    for (int i = 0; i < 150; i++) {
        text += static_cast<char>('a' + i % 26);
    }
    expect(_write(1, text.data(), text.size()) == 150, "long write reports every byte");
    expect(std::string(fake_hal().uart.out) == text, "long write goes out whole and in order");
    expect(fake_hal().uart.transmits == 3, "150 bytes in chunks of 64, 64 and 22");

    fake_hal_reset();
    expect(_write(1, "", 0) == 0 && fake_hal().uart.transmits == 0, "empty write transmits nothing");

    // Output stops at the first chunk the UART fails to send.
    fake_hal_reset();
    fake_hal().failing_call = "HAL_UART_Transmit";
    fake_hal().failing_status = HAL_TIMEOUT;
    expect(_write(1, text.data(), text.size()) == 150, "a timed-out write still reports its size");
    expect(fake_hal().uart.transmits == 1 && fake_hal().uart.out_len == 0, "nothing more is sent after a timeout");
    expect(puts("abc") == 3 && fake_hal().uart.transmits == 2, "puts tries once and stops");
}

void test_adc_and_watchdog(Checker &expect) {
    fake_hal_reset();
    MX_ADC1_Init();
    expect(fake_hal().periph.adc == &hadc1 && hadc1.Init.NbrOfConversion == 1, "ADC1 single conversion");
    expect(fake_hal().periph.adc_channel.Channel == ADC_CHANNEL_TEMPSENSOR, "ADC1 reads the temperature sensor");
    expect(has_clock(FAKE_CLOCK_ADC1), "ADC1 clocked");
    HAL_ADC_MspDeInit(&hadc1);
    expect(!has_clock(FAKE_CLOCK_ADC1), "ADC1 clock off");

    ADC_HandleTypeDef other{};
    HAL_ADC_MspInit(&other);
    HAL_ADC_MspDeInit(&other);
    expect(fake_hal().rcc.clocks == 0, "another ADC is left alone");

    MX_IWDG_Init();
    expect(fake_hal().periph.iwdg == &hiwdg && hiwdg.Init.Reload == 4095 && hiwdg.Init.Prescaler == IWDG_PRESCALER_4,
           "watchdog at its longest reload");
}

void test_timebase(Checker &expect) {
    fake_hal_reset();
    expect(HAL_InitTick(3) == HAL_OK, "tick timer starts");
    expect(priority(TIM4_IRQn) == 3 && enabled(TIM4_IRQn), "TIM4 interrupt at the tick priority");
    expect(has_clock(FAKE_CLOCK_TIM4), "TIM4 clocked");
    expect(htim4.Init.Prescaler == 71 && htim4.Init.Period == 999, "1 MHz counter, 1 kHz update");
    expect(fake_hal().periph.tim_started == 1 && (TIM4->DIER & TIM_IT_UPDATE) != 0, "update interrupt on");
    HAL_SuspendTick();
    expect((TIM4->DIER & TIM_IT_UPDATE) == 0, "suspend masks the tick");
    HAL_ResumeTick();
    expect((TIM4->DIER & TIM_IT_UPDATE) != 0, "resume unmasks the tick");

    fake_hal_reset();
    fake_hal().failing_call = "HAL_TIM_Base_Init";
    expect(HAL_InitTick(3) == HAL_ERROR, "tick set-up failure reported");
    expect(fake_hal().periph.tim_started == 0, "timer not started after a failure");
}

void test_msp_and_interrupts(Checker &expect) {
    fake_hal_reset();
    HAL_MspInit();
    expect(has_clock(FAKE_CLOCK_AFIO) && fake_hal().core.priority_group == NVIC_PRIORITYGROUP_4, "AFIO and grouping");
    expect(priority(PendSV_IRQn) == 15 && priority(SysTick_IRQn) == 15, "PendSV and SysTick lowest");
    expect(priority(MemoryManagement_IRQn) == 0 && priority(UsageFault_IRQn) == 0, "faults highest");
    expect(fake_hal().core.swj_remapped == 1, "SWJ remap kept");

    fake_hal_reset();
    NMI_Handler();
    DebugMon_Handler();
    expect(fake_hal().core.ticks == 0 && fake_rtos().systicks == 0, "NMI and debug monitor do nothing");
    SysTick_Handler();
    expect(fake_rtos().systicks == 1, "SysTick drives the RTOS");
    USB_LP_CAN1_RX0_IRQHandler();
    expect(fake_hal().usb.pcd_irqs == 1, "USB interrupt goes to the PCD driver");
    HAL_InitTick(TICK_INT_PRIORITY);
    TIM4_IRQHandler();
    expect(fake_hal().periph.tim_irq_calls == 1 && fake_hal().core.ticks == 1, "TIM4 update advances the HAL tick");
    TIM_HandleTypeDef other{};
    HAL_TIM_PeriodElapsedCallback(&other);
    expect(fake_hal().core.ticks == 1, "another timer does not tick");
}

void test_clock_config(Checker &expect) {
    fake_hal_reset();
    SystemClock_Config();
    expect(fake_hal().rcc.osc.HSEState == RCC_HSE_ON && fake_hal().rcc.osc.PLL.PLLSource == RCC_PLLSOURCE_HSE &&
               fake_hal().rcc.osc.PLL.PLLMUL == RCC_PLL_MUL9,
           "PLL from HSE x9");
    expect(fake_hal().rcc.clk.SYSCLKSource == RCC_SYSCLKSOURCE_PLLCLK && fake_hal().rcc.clk.APB1CLKDivider == RCC_HCLK_DIV2,
           "system clock from the PLL, APB1 halved");
    expect(fake_hal().rcc.flash_latency == FLASH_LATENCY_2, "two flash wait states");
    expect(fake_hal().rcc.periph_clk.PeriphClockSelection == (RCC_PERIPHCLK_ADC | RCC_PERIPHCLK_USB) &&
               fake_hal().rcc.periph_clk.UsbClockSelection == RCC_USBCLKSOURCE_PLL_DIV1_5,
           "USB clock is PLL/1.5");
    expect(fake_hal().rcc.mco_source == RCC_MCO1SOURCE_PLLCLK, "PLL on MCO");
    expect(fake_hal().core.systick_reload == 72000 && fake_hal().core.systick_source == SYSTICK_CLKSOURCE_HCLK, "1 ms SysTick");
    expect(priority(SysTick_IRQn) == 15, "SysTick lowest priority");
}

struct ClockCase {
    uint32_t cfgr;
    uint32_t hz;
    const char *what;
};

void test_system(Checker &expect) {
    fake_hal_reset();
    RCC->CR = 0x01090000U;
    RCC->CFGR = 0xFFFFFFFFU;
    SystemInit();
    expect(RCC->CR == 0x00000001U, "HSI on, HSE, CSS, PLL and bypass off");
    expect(RCC->CFGR == 0xF8800000U, "clock tree reset");
    expect(RCC->CIR == 0x009F0000U, "clock interrupts cleared and disabled");
    expect(SCB->VTOR == FLASH_BASE, "vectors in flash");

    const std::array<ClockCase, 7> cases = {{
        {0x00000000U, 8000000U, "HSI"},
        {0x00000004U, 8000000U, "HSE"},
        {0x00000008U | RCC_CFGR_PLLSRC | (7U << 18), 72000000U, "PLL from HSE x9"},
        {0x00000008U | RCC_CFGR_PLLSRC | RCC_CFGR_PLLXTPRE | (7U << 18), 36000000U, "PLL from HSE/2 x9"},
        {0x00000008U | (7U << 18), 36000000U, "PLL from HSI/2 x9"},
        {0x0000000CU, 8000000U, "reserved switch status falls back to HSI"},
        {0x00000080U, 4000000U, "AHB prescaler /2"},
    }};
    for (const ClockCase &c : cases) {
        RCC->CFGR = c.cfgr;
        SystemCoreClockUpdate();
        expect(SystemCoreClock == c.hz, c.what);
    }
}

void test_usb_device(Checker &expect) {
    fake_hal_reset();
    fake_usbd_reset();
    MX_USB_DEVICE_Init();
    expect(fake_usbd().desc == &FS_Desc && fake_usbd().id == DEVICE_FS, "full-speed descriptors");
    expect(fake_usbd().registered_class == &USBD_CDC, "CDC class");
    expect(hUsbDeviceFS.pUserData == &USBD_Interface_fops_FS, "CDC callbacks registered");
    expect(fake_usbd().starts == 1 && fake_hal().usb.pcd_starts == 1, "device started");
    expect(fake_hal().usb.pcd == &hpcd_USB_FS && hpcd_USB_FS.pData == &hUsbDeviceFS && hUsbDeviceFS.pData == &hpcd_USB_FS,
           "PCD and device linked");
    expect(hpcd_USB_FS.Init.dev_endpoints == 8 && hpcd_USB_FS.Init.speed == PCD_SPEED_FULL, "8 endpoints, full speed");
    expect(fake_hal().usb.pma_configs == 5, "five packet buffers");
    expect(fake_hal().usb.pma[0] == 0x18 && fake_hal().usb.pma[4] == 0x58 && fake_hal().usb.pma[5] == 0xC0 && fake_hal().usb.pma[1] == 0x110 &&
               fake_hal().usb.pma[6] == 0x100,
           "packet buffer layout");
    expect(has_clock(FAKE_CLOCK_USB) && enabled(USB_LP_CAN1_RX0_IRQn) && priority(USB_LP_CAN1_RX0_IRQn) == 5,
           "USB clocked, interrupt on at priority 5");

    HAL_PCD_MspDeInit(&hpcd_USB_FS);
    expect(!has_clock(FAKE_CLOCK_USB) && !enabled(USB_LP_CAN1_RX0_IRQn), "USB clock and interrupt off");
    PCD_HandleTypeDef other{};
    HAL_PCD_MspInit(&other);
    expect(!has_clock(FAKE_CLOCK_USB), "another PCD is left alone");
    HAL_PCD_MspDeInit(&other);
}

void test_cdc_interface(Checker &expect) {
    fake_hal_reset();
    fake_usbd_reset();
    MX_USB_DEVICE_Init();
    expect(fake_usbd_cdc_class_init(&hUsbDeviceFS) == USBD_OK, "CDC init succeeds");
    auto *hcdc = static_cast<USBD_CDC_HandleTypeDef *>(hUsbDeviceFS.pClassData);
    expect(hcdc->TxBuffer == UserTxBufferFS && hcdc->TxLength == 0, "transmit buffer set, empty");
    expect(hcdc->RxBuffer == UserRxBufferFS, "receive buffer set");

    const std::array<uint8_t, 10> commands = {CDC_SEND_ENCAPSULATED_COMMAND,
                                              CDC_GET_ENCAPSULATED_RESPONSE,
                                              CDC_SET_COMM_FEATURE,
                                              CDC_GET_COMM_FEATURE,
                                              CDC_CLEAR_COMM_FEATURE,
                                              CDC_SET_LINE_CODING,
                                              CDC_GET_LINE_CODING,
                                              CDC_SET_CONTROL_LINE_STATE,
                                              CDC_SEND_BREAK,
                                              0x7F};
    std::array<uint8_t, 7> line_coding{};
    bool all_ok = true;
    for (const uint8_t cmd : commands) {
        all_ok = all_ok && USBD_Interface_fops_FS.Control(cmd, line_coding.data(), line_coding.size()) == USBD_OK;
    }
    expect(all_ok, "every class request accepted");
    expect(USBD_Interface_fops_FS.DeInit() == USBD_OK, "CDC de-init succeeds");

    std::array<uint8_t, 4> packet = {'{', '}', '\r', '\n'};
    uint32_t length = packet.size();
    expect(USBD_Interface_fops_FS.Receive(packet.data(), &length) == USBD_OK, "packet received");
    expect(fake_hal().usb.ep_receives == 1 && fake_hal().usb.last_ep == CDC_OUT_EP && fake_hal().usb.last_len == 64,
           "next packet requested on the OUT endpoint");
    expect(hcdc->RxBuffer == UserRxBufferFS, "receive buffer reused");

    std::array<uint8_t, 3> reply = {'o', 'k', '\n'};
    expect(CDC_Transmit_FS(reply.data(), reply.size()) == USBD_OK, "reply sent");
    expect(fake_hal().usb.ep_transmits == 1 && fake_hal().usb.last_ep == CDC_IN_EP && fake_hal().usb.last_len == 3,
           "reply on the IN endpoint");
    expect(CDC_Transmit_FS(reply.data(), reply.size()) == USBD_BUSY, "busy while a transfer is in flight");
    expect(fake_hal().usb.ep_transmits == 1, "nothing sent while busy");
}

std::string string_descriptor(uint8_t *(*get)(USBD_SpeedTypeDef, uint16_t *), USBD_SpeedTypeDef speed,
                              bool &well_formed) {
    uint16_t length = 0;
    const uint8_t *desc = get(speed, &length);
    well_formed = well_formed && desc[0] == length && desc[1] == USB_DESC_TYPE_STRING;
    std::string text;
    for (uint16_t i = 2; i + 1 < length; i += 2) {
        well_formed = well_formed && desc[i + 1] == 0;
        text.push_back(static_cast<char>(desc[i]));
    }
    return text;
}

void test_descriptors(Checker &expect) {
    uint16_t length = 0;
    const uint8_t *device = FS_Desc.GetDeviceDescriptor(USBD_SPEED_FULL, &length);
    expect(device[0] == 0x12 && device[1] == USB_DESC_TYPE_DEVICE, "device descriptor header");
    expect(device[8] == 0x83 && device[9] == 0x04, "ST vendor id 0x0483");
    expect(device[10] == 0x40 && device[11] == 0x57, "virtual COM port product id 0x5740");
    expect(device[4] == 0x02, "communications device class");
    const uint8_t *lang = FS_Desc.GetLangIDStrDescriptor(USBD_SPEED_FULL, &length);
    expect(lang[2] == 0x09 && lang[3] == 0x04, "US English");

    bool well_formed = true;
    for (const USBD_SpeedTypeDef speed : {USBD_SPEED_HIGH, USBD_SPEED_FULL}) {
        expect(string_descriptor(FS_Desc.GetManufacturerStrDescriptor, speed, well_formed) == "STMicroelectronics",
               "manufacturer string");
        expect(string_descriptor(FS_Desc.GetProductStrDescriptor, speed, well_formed) == "STM32 Virtual ComPort",
               "product string");
        expect(string_descriptor(FS_Desc.GetSerialStrDescriptor, speed, well_formed) == "00000000001A",
               "serial number string");
        expect(string_descriptor(FS_Desc.GetConfigurationStrDescriptor, speed, well_formed) == "CDC Config",
               "configuration string");
        expect(string_descriptor(FS_Desc.GetInterfaceStrDescriptor, speed, well_formed) == "CDC Interface",
               "interface string");
    }
    expect(well_formed, "string descriptors are UTF-16LE with a correct header");
}

void test_pcd_callbacks(Checker &expect) {
    fake_hal_reset();
    fake_usbd_reset();
    MX_USB_DEVICE_Init();
    PCD_HandleTypeDef &pcd = hpcd_USB_FS;
    std::array<uint8_t, 8> out{};
    std::array<uint8_t, 8> in{};

    HAL_PCD_SetupStageCallback(&pcd);
    expect(fake_usbd().last_dev == &hUsbDeviceFS && fake_usbd().setup == reinterpret_cast<uint8_t *>(pcd.Setup),
           "setup packet forwarded");
    pcd.OUT_ep[1].xfer_buff = out.data();
    HAL_PCD_DataOutStageCallback(&pcd, 1);
    expect(fake_usbd().data_out == 1 && fake_usbd().last_epnum == 1 && fake_usbd().last_data == out.data(), "OUT data");
    pcd.IN_ep[2].xfer_buff = in.data();
    HAL_PCD_DataInStageCallback(&pcd, 2);
    expect(fake_usbd().data_in == 1 && fake_usbd().last_epnum == 2 && fake_usbd().last_data == in.data(), "IN data");
    HAL_PCD_SOFCallback(&pcd);
    expect(fake_usbd().sofs == 1, "start of frame");

    fake_usbd().speed = USBD_SPEED_HIGH;
    HAL_PCD_ResetCallback(&pcd);
    expect(fake_usbd().resets == 1 && fake_usbd().speed == USBD_SPEED_FULL, "reset at full speed");
    fake_usbd().speed = USBD_SPEED_HIGH;
    pcd.Init.speed = 0;
    HAL_PCD_ResetCallback(&pcd);
    expect(fake_usbd().resets == 2 && fake_usbd().speed == USBD_SPEED_FULL, "unknown speed reset as full speed");
    pcd.Init.speed = PCD_SPEED_FULL;

    HAL_PCD_SuspendCallback(&pcd);
    expect(fake_usbd().suspends == 1 && SCB->SCR == 0, "suspend without low power keeps the core awake");
    pcd.Init.low_power_enable = 1;
    HAL_PCD_SuspendCallback(&pcd);
    expect(SCB->SCR == (SCB_SCR_SLEEPDEEP_Msk | SCB_SCR_SLEEPONEXIT_Msk), "low-power suspend sleeps deep");
    pcd.Init.low_power_enable = 0;

    HAL_PCD_ResumeCallback(&pcd);
    HAL_PCD_ISOOUTIncompleteCallback(&pcd, 3);
    HAL_PCD_ISOINIncompleteCallback(&pcd, 4);
    HAL_PCD_ConnectCallback(&pcd);
    HAL_PCD_DisconnectCallback(&pcd);
    expect(fake_usbd().resumes == 1 && fake_usbd().iso_out == 1 && fake_usbd().iso_in == 1 && fake_usbd().last_epnum == 4,
           "resume and isochronous events forwarded");
    expect(fake_usbd().connects == 1 && fake_usbd().disconnects == 1, "connect and disconnect forwarded");

    HAL_PCDEx_SetConnectionState(&pcd, 1);
    HAL_PCDEx_SetConnectionState(&pcd, 0);
    expect(fake_hal().gpio.writes == 0, "connection state needs no pull-up pin on this board");
}

struct LowLevelCall {
    const char *hal_call;
    std::function<USBD_StatusTypeDef()> call;
};

void test_low_level_status(Checker &expect) {
    fake_hal_reset();
    fake_usbd_reset();
    MX_USB_DEVICE_Init();
    USBD_HandleTypeDef *dev = &hUsbDeviceFS;
    std::array<uint8_t, 4> buffer{};
    const std::array<LowLevelCall, 11> calls = {{
        {"HAL_PCD_DeInit", [dev] { return USBD_LL_DeInit(dev); }},
        {"HAL_PCD_Start", [dev] { return USBD_LL_Start(dev); }},
        {"HAL_PCD_Stop", [dev] { return USBD_LL_Stop(dev); }},
        {"HAL_PCD_EP_Open", [dev] { return USBD_LL_OpenEP(dev, 0x81, 2, 64); }},
        {"HAL_PCD_EP_Close", [dev] { return USBD_LL_CloseEP(dev, 0x81); }},
        {"HAL_PCD_EP_Flush", [dev] { return USBD_LL_FlushEP(dev, 0x81); }},
        {"HAL_PCD_EP_SetStall", [dev] { return USBD_LL_StallEP(dev, 0x81); }},
        {"HAL_PCD_EP_ClrStall", [dev] { return USBD_LL_ClearStallEP(dev, 0x81); }},
        {"HAL_PCD_SetAddress", [dev] { return USBD_LL_SetUSBAddress(dev, 5); }},
        {"HAL_PCD_EP_Transmit", [dev, &buffer] { return USBD_LL_Transmit(dev, 0x81, buffer.data(), 4); }},
        {"HAL_PCD_EP_Receive", [dev, &buffer] { return USBD_LL_PrepareReceive(dev, 0x01, buffer.data(), 4); }},
    }};
    struct Mapping {
        HAL_StatusTypeDef hal;
        USBD_StatusTypeDef usb;
    };
    const std::array<Mapping, 5> mappings = {{
        {HAL_OK, USBD_OK},
        {HAL_ERROR, USBD_FAIL},
        {HAL_BUSY, USBD_BUSY},
        {HAL_TIMEOUT, USBD_FAIL},
        {static_cast<HAL_StatusTypeDef>(7), USBD_FAIL},
    }};
    for (const LowLevelCall &c : calls) {
        bool mapped = true;
        for (const Mapping &m : mappings) {
            fake_hal().failing_call = c.hal_call;
            fake_hal().failing_status = m.hal;
            mapped = mapped && c.call() == m.usb;
        }
        expect(mapped, c.hal_call);
    }
    fake_hal().failing_call = nullptr;
    expect(fake_hal().usb.address == 5, "address passed to the PCD");
}

void test_low_level_helpers(Checker &expect) {
    fake_hal_reset();
    fake_usbd_reset();
    MX_USB_DEVICE_Init();
    USBD_HandleTypeDef *dev = &hUsbDeviceFS;
    USBD_LL_StallEP(dev, 0x81);
    expect(USBD_LL_IsStallEP(dev, 0x81) == 1 && USBD_LL_IsStallEP(dev, 0x01) == 0, "IN endpoint stalled");
    USBD_LL_StallEP(dev, 0x01);
    expect(USBD_LL_IsStallEP(dev, 0x01) == 1, "OUT endpoint stalled");
    USBD_LL_ClearStallEP(dev, 0x81);
    expect(USBD_LL_IsStallEP(dev, 0x81) == 0, "stall cleared");

    hpcd_USB_FS.OUT_ep[1].xfer_count = 12;
    expect(USBD_LL_GetRxDataSize(dev, 0x01) == 12, "received byte count");
    USBD_LL_Delay(5);
    expect(fake_hal().core.delay_ms == 5, "delay through the HAL");

    void *first = USBD_static_malloc(sizeof(USBD_CDC_HandleTypeDef));
    void *second = USBD_static_malloc(sizeof(USBD_CDC_HandleTypeDef));
    expect(first != nullptr && first == second, "one static block for the class data");
    USBD_static_free(first);
    expect(USBD_static_malloc(1) == first, "freeing keeps the static block");
}

bool lit(GPIO_TypeDef *port, uint16_t pin) { return (port->ODR & pin) == 0; }

int lit_count() {
    return (lit(led1_GPIO_Port, led1_Pin) ? 1 : 0) + (lit(led2_GPIO_Port, led2_Pin) ? 1 : 0) +
           (lit(led3_GPIO_Port, led3_Pin) ? 1 : 0);
}

void test_leds(Checker &expect) {
    fake_hal_reset();
    setLeds(0x05);
    expect(lit(led1_GPIO_Port, led1_Pin) && !lit(led2_GPIO_Port, led2_Pin) && lit(led3_GPIO_Port, led3_Pin),
           "LEDs are active low, one per bit");

    // The 3-bit Gray code repeats a value every 8 steps (count 0, 8, ...),
    // and then no bit changes, so no LED is lit.
    bool one_at_a_time = true;
    for (int step = 0; step < 16; step++) {
        updateLed();
        one_at_a_time = one_at_a_time && lit_count() == (step % 8 == 0 ? 0 : 1);
    }
    expect(one_at_a_time, "Gray-code walk lights exactly the LED whose bit changed");
}

void test_threads(Checker &expect) {
    fake_hal_reset();
    MX_FREERTOS_Init();
    expect(fake_rtos().thread_count == 2, "two threads");
    expect(std::strcmp(fake_rtos().threads[0].name, "defaultTask") == 0 &&
               fake_rtos().threads[0].pthread == StartDefaultTask && fake_rtos().threads[0].tpriority == osPriorityNormal,
           "default task at normal priority");
    expect(std::strcmp(fake_rtos().threads[1].name, "idleTask") == 0 && fake_rtos().threads[1].pthread == StartBlinkTask &&
               fake_rtos().threads[1].tpriority == osPriorityIdle,
           "blink task at idle priority");
    expect(defaultTaskHandle == &fake_rtos().threads[0], "default task handle kept");
}

} // namespace

int main() {
    Checker expect;
    test_gpio(expect);
    test_spi(expect);
    test_uart(expect);
    test_console(expect);
    test_adc_and_watchdog(expect);
    test_timebase(expect);
    test_msp_and_interrupts(expect);
    test_clock_config(expect);
    test_system(expect);
    test_usb_device(expect);
    test_cdc_interface(expect);
    test_descriptors(expect);
    test_pcd_callbacks(expect);
    test_low_level_status(expect);
    test_low_level_helpers(expect);
    test_leds(expect);
    test_threads(expect);
    return expect.failures() == 0 ? 0 : 1;
}
