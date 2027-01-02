/* The recording fake HAL, LCD bus and RTOS: see stm32f1xx_hal.h and cmsis_os.h. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cmsis_os.h"
#include "stm32f1xx_hal.h"

static fake_registers_t fake_regs;
static fake_hal_t fake_hal;
static fake_lcd_t fake_lcd;
static fake_rtos_t fake_rtos;

fake_registers_t *fake_registers(void) { return &fake_regs; }
fake_hal_t *fake_hal_state(void) { return &fake_hal; }
fake_lcd_t *fake_lcd_state(void) { return &fake_lcd; }
fake_rtos_t *fake_rtos_state(void) { return &fake_rtos; }

/* The LCD control lines, all on port C (see Inc/main.h). */
enum { LCD_RS = GPIO_PIN_8, LCD_CS = GPIO_PIN_9, LCD_WR = GPIO_PIN_10, LCD_RD = GPIO_PIN_11 };
enum { LCD_WIDTH = 240, LCD_HEIGHT = 320, LCD_GRAM_INDEX = 0x22 };

static uint32_t lcd_address;

void fake_hal_reset(void) {
    memset(fake_regs.gpio, 0, sizeof(fake_regs.gpio));
    memset(&fake_regs.tim4, 0, sizeof(fake_regs.tim4));
    memset(&fake_regs.rcc, 0, sizeof(fake_regs.rcc));
    memset(&fake_regs.scb, 0, sizeof(fake_regs.scb));
    memset(&fake_hal, 0, sizeof(fake_hal));
    memset(&fake_lcd, 0, sizeof(fake_lcd));
    memset(&fake_rtos, 0, sizeof(fake_rtos));
    lcd_address = 0;
    for (int i = 0; i < FAKE_IRQ_COUNT; i++) {
        fake_hal.core.irq_priority[i] = -1;
    }
    fake_hal.rcc.hclk_hz = 72000000U;
    fake_hal.rcc.pclk1_hz = 36000000U;
    fake_hal.failing_status = HAL_ERROR;
    fake_rtos.run_thread = -1;
}

int fake_irq_index(IRQn_Type irq) { return (int)irq + FAKE_IRQ_OFFSET; }

static HAL_StatusTypeDef result_of(const char *call) {
    return fake_hal.failing_call != NULL && strcmp(fake_hal.failing_call, call) == 0 ? fake_hal.failing_status : HAL_OK;
}

static int port_index(const GPIO_TypeDef *port) { return (int)(port - fake_regs.gpio); }

/* ---- The simulated ILI9320 ---- */

static uint16_t lcd_bus_out(void) { return (uint16_t)((GPIOB->ODR & 0xff00U) | (GPIOC->ODR & 0x00ffU)); }

static void lcd_move_cursor(void) {
    uint32_t h = fake_lcd.reg[0x20] % LCD_WIDTH;
    uint32_t v = fake_lcd.reg[0x21] % LCD_HEIGHT;
    if (fake_lcd.index == 0x4e || fake_lcd.index == 0x4f) {
        h = fake_lcd.reg[0x4e] % LCD_WIDTH;
        v = fake_lcd.reg[0x4f] % LCD_HEIGHT;
    }
    lcd_address = v * LCD_WIDTH + h;
}

static void lcd_write(uint16_t data) {
    if (fake_lcd.index == LCD_GRAM_INDEX) {
        fake_lcd.gram[lcd_address % LCD_WIDTH][lcd_address / LCD_WIDTH] = data;
        fake_lcd.pixel_writes++;
        lcd_address = (lcd_address + 1U) % (LCD_WIDTH * LCD_HEIGHT);
    } else if (fake_lcd.index < 256U) {
        fake_lcd.reg[fake_lcd.index] = data;
        if (fake_lcd.index == 0x20 || fake_lcd.index == 0x21 || fake_lcd.index == 0x4e || fake_lcd.index == 0x4f) {
            lcd_move_cursor();
        }
    }
}

static uint16_t lcd_read(void) {
    if (fake_lcd.index == LCD_GRAM_INDEX) {
        if (fake_lcd.dummy_read_pending) {
            fake_lcd.dummy_read_pending = 0;
            return 0xdeadU;
        }
        return fake_lcd.gram[lcd_address % LCD_WIDTH][lcd_address / LCD_WIDTH];
    }
    if (fake_lcd.index == 0) {
        return fake_lcd.device_code;
    }
    return fake_lcd.index < 256U ? fake_lcd.reg[fake_lcd.index] : 0U;
}

static void lcd_bus_update(void) {
    const int cs_low = (GPIOC->ODR & LCD_CS) == 0U;
    const int wr = (GPIOC->ODR & LCD_WR) != 0U;
    const int rd = (GPIOC->ODR & LCD_RD) != 0U;
    if (cs_low && wr && !fake_lcd.last_wr) {
        const uint16_t data = lcd_bus_out();
        if ((GPIOC->ODR & LCD_RS) == 0U) {
            fake_lcd.index = data;
            fake_lcd.index_writes++;
            fake_lcd.dummy_read_pending = data == LCD_GRAM_INDEX;
        } else {
            fake_lcd.data_writes++;
            lcd_write(data);
        }
    }
    if (cs_low && !rd && fake_lcd.last_rd) {
        const uint16_t value = lcd_read();
        GPIOB->IDR = (GPIOB->IDR & 0x00ffU) | (value & 0xff00U);
        GPIOC->IDR = (GPIOC->IDR & 0xff00U) | (value & 0x00ffU);
    }
    fake_lcd.last_wr = wr;
    fake_lcd.last_rd = rd;
}

/* ---- GPIO ---- */

void HAL_GPIO_Init(GPIO_TypeDef *port, const GPIO_InitTypeDef *init) {
    if (fake_hal.gpio.init_count < FAKE_MAX_GPIO_INITS) {
        fake_hal.gpio.inits[fake_hal.gpio.init_count].port = port;
        fake_hal.gpio.inits[fake_hal.gpio.init_count].init = *init;
        fake_hal.gpio.init_count++;
    }
}

void HAL_GPIO_DeInit(const GPIO_TypeDef *port, uint32_t pin) { fake_hal.gpio.deinit[port_index(port)] |= pin; }

void HAL_GPIO_WritePin(GPIO_TypeDef *port, uint16_t pin, GPIO_PinState state) {
    if (state == GPIO_PIN_RESET) {
        port->ODR &= ~(uint32_t)pin;
    } else {
        port->ODR |= pin;
    }
    fake_hal.gpio.writes++;
    if (port == GPIOC) {
        lcd_bus_update();
    }
}

void HAL_GPIO_TogglePin(GPIO_TypeDef *port, uint16_t pin) {
    HAL_GPIO_WritePin(port, pin, (port->ODR & pin) ? GPIO_PIN_RESET : GPIO_PIN_SET);
}

/* ---- Peripherals ---- */

HAL_StatusTypeDef HAL_SPI_Init(SPI_HandleTypeDef *hspi) {
    fake_hal.periph.spi = hspi;
    HAL_SPI_MspInit(hspi);
    return result_of("HAL_SPI_Init");
}

HAL_StatusTypeDef HAL_UART_Init(UART_HandleTypeDef *huart) {
    fake_hal.uart.handle = huart;
    fake_hal.uart.init_clocks = fake_hal.rcc.clocks;
    fake_hal.uart.init_gpio_inits = fake_hal.gpio.init_count;
    HAL_UART_MspInit(huart);
    return result_of("HAL_UART_Init");
}

/* The HAL's own weak, empty MSP callbacks, which the firmware does not
 * override for the UART (Src/usart.c sets USART1 up itself). */
__attribute__((weak)) void HAL_UART_MspInit(const UART_HandleTypeDef *huart) { (void)huart; }
__attribute__((weak)) void HAL_UART_MspDeInit(const UART_HandleTypeDef *huart) { (void)huart; }

HAL_StatusTypeDef HAL_UART_DeInit(const UART_HandleTypeDef *huart) {
    fake_hal.uart.deinits++;
    HAL_UART_MspDeInit(huart);
    return result_of("HAL_UART_DeInit");
}

HAL_StatusTypeDef HAL_UART_Transmit(const UART_HandleTypeDef *huart, const uint8_t *data, uint16_t size,
                                    uint32_t timeout) {
    (void)huart;
    (void)timeout;
    fake_hal.uart.transmits++;
    if (result_of("HAL_UART_Transmit") != HAL_OK) {
        return fake_hal.failing_status;
    }
    for (uint16_t i = 0; i < size && fake_hal.uart.out_len < sizeof(fake_hal.uart.out) - 1U; i++) {
        fake_hal.uart.out[fake_hal.uart.out_len++] = (char)data[i];
    }
    fake_hal.uart.out[fake_hal.uart.out_len] = '\0';
    return HAL_OK;
}

HAL_StatusTypeDef HAL_ADC_Init(ADC_HandleTypeDef *hadc) {
    fake_hal.periph.adc = hadc;
    HAL_ADC_MspInit(hadc);
    return result_of("HAL_ADC_Init");
}

HAL_StatusTypeDef HAL_ADC_ConfigChannel(const ADC_HandleTypeDef *hadc, const ADC_ChannelConfTypeDef *config) {
    (void)hadc;
    fake_hal.periph.adc_channel = *config;
    return result_of("HAL_ADC_ConfigChannel");
}

HAL_StatusTypeDef HAL_IWDG_Init(IWDG_HandleTypeDef *hiwdg) {
    fake_hal.periph.iwdg = hiwdg;
    return result_of("HAL_IWDG_Init");
}

HAL_StatusTypeDef HAL_IWDG_Refresh(const IWDG_HandleTypeDef *hiwdg) {
    (void)hiwdg;
    fake_hal.periph.iwdg_refreshes++;
    return HAL_OK;
}

HAL_StatusTypeDef HAL_TIM_Base_Init(TIM_HandleTypeDef *htim) {
    fake_hal.periph.tim = htim;
    return result_of("HAL_TIM_Base_Init");
}

HAL_StatusTypeDef HAL_TIM_Base_Start_IT(TIM_HandleTypeDef *htim) {
    __HAL_TIM_ENABLE_IT(htim, TIM_IT_UPDATE);
    fake_hal.periph.tim_started++;
    return HAL_OK;
}

void HAL_TIM_IRQHandler(TIM_HandleTypeDef *htim) {
    fake_hal.periph.tim_irq_calls++;
    HAL_TIM_PeriodElapsedCallback(htim);
}

/* ---- PCD ---- */

HAL_StatusTypeDef HAL_PCD_Init(PCD_HandleTypeDef *hpcd) {
    fake_hal.usb.pcd = hpcd;
    fake_hal.usb.pcd_inits++;
    HAL_PCD_MspInit(hpcd);
    return result_of("HAL_PCD_Init");
}

HAL_StatusTypeDef HAL_PCD_DeInit(PCD_HandleTypeDef *hpcd) {
    fake_hal.usb.pcd_deinits++;
    HAL_PCD_MspDeInit(hpcd);
    return result_of("HAL_PCD_DeInit");
}

HAL_StatusTypeDef HAL_PCD_Start(PCD_HandleTypeDef *hpcd) {
    fake_hal.usb.last_pcd = hpcd;
    fake_hal.usb.pcd_starts++;
    return result_of("HAL_PCD_Start");
}

HAL_StatusTypeDef HAL_PCD_Stop(PCD_HandleTypeDef *hpcd) {
    fake_hal.usb.last_pcd = hpcd;
    fake_hal.usb.pcd_stops++;
    return result_of("HAL_PCD_Stop");
}

HAL_StatusTypeDef HAL_PCD_EP_Open(PCD_HandleTypeDef *hpcd, uint8_t ep_addr, uint16_t ep_mps, uint8_t ep_type) {
    fake_hal.usb.last_pcd = hpcd;
    (void)ep_type;
    fake_hal.usb.last_ep = ep_addr;
    fake_hal.usb.last_len = ep_mps;
    fake_hal.usb.ep_opens++;
    return result_of("HAL_PCD_EP_Open");
}

HAL_StatusTypeDef HAL_PCD_EP_Close(PCD_HandleTypeDef *hpcd, uint8_t ep_addr) {
    fake_hal.usb.last_pcd = hpcd;
    fake_hal.usb.last_ep = ep_addr;
    fake_hal.usb.ep_closes++;
    return result_of("HAL_PCD_EP_Close");
}

HAL_StatusTypeDef HAL_PCD_EP_Flush(PCD_HandleTypeDef *hpcd, uint8_t ep_addr) {
    fake_hal.usb.last_pcd = hpcd;
    fake_hal.usb.last_ep = ep_addr;
    fake_hal.usb.ep_flushes++;
    return result_of("HAL_PCD_EP_Flush");
}

static PCD_EPTypeDef *endpoint(PCD_HandleTypeDef *hpcd, uint8_t ep_addr) {
    return (ep_addr & 0x80U) ? &hpcd->IN_ep[ep_addr & 0x7U] : &hpcd->OUT_ep[ep_addr & 0x7U];
}

HAL_StatusTypeDef HAL_PCD_EP_SetStall(PCD_HandleTypeDef *hpcd, uint8_t ep_addr) {
    endpoint(hpcd, ep_addr)->is_stall = 1;
    fake_hal.usb.last_ep = ep_addr;
    fake_hal.usb.ep_stalls++;
    return result_of("HAL_PCD_EP_SetStall");
}

HAL_StatusTypeDef HAL_PCD_EP_ClrStall(PCD_HandleTypeDef *hpcd, uint8_t ep_addr) {
    endpoint(hpcd, ep_addr)->is_stall = 0;
    fake_hal.usb.last_ep = ep_addr;
    fake_hal.usb.ep_clear_stalls++;
    return result_of("HAL_PCD_EP_ClrStall");
}

HAL_StatusTypeDef HAL_PCD_SetAddress(PCD_HandleTypeDef *hpcd, uint8_t address) {
    fake_hal.usb.last_pcd = hpcd;
    fake_hal.usb.address = address;
    return result_of("HAL_PCD_SetAddress");
}

HAL_StatusTypeDef HAL_PCD_EP_Transmit(PCD_HandleTypeDef *hpcd, uint8_t ep_addr, uint8_t *buf, uint32_t len) {
    endpoint(hpcd, ep_addr)->xfer_buff = buf;
    fake_hal.usb.last_ep = ep_addr;
    fake_hal.usb.last_len = len;
    fake_hal.usb.ep_transmits++;
    return result_of("HAL_PCD_EP_Transmit");
}

HAL_StatusTypeDef HAL_PCD_EP_Receive(PCD_HandleTypeDef *hpcd, uint8_t ep_addr, uint8_t *buf, uint32_t len) {
    endpoint(hpcd, ep_addr)->xfer_buff = buf;
    fake_hal.usb.last_ep = ep_addr;
    fake_hal.usb.last_len = len;
    fake_hal.usb.ep_receives++;
    return result_of("HAL_PCD_EP_Receive");
}

uint32_t HAL_PCD_EP_GetRxCount(PCD_HandleTypeDef *hpcd, uint8_t ep_addr) { return endpoint(hpcd, ep_addr)->xfer_count; }

void HAL_PCD_IRQHandler(const PCD_HandleTypeDef *hpcd) {
    (void)hpcd;
    fake_hal.usb.pcd_irqs++;
}

HAL_StatusTypeDef HAL_PCDEx_PMAConfig(const PCD_HandleTypeDef *hpcd, uint16_t ep_addr, uint16_t ep_kind,
                                      uint32_t address) {
    (void)hpcd;
    (void)ep_kind;
    fake_hal.usb.pma[(ep_addr & 0x80U) ? 4U + (ep_addr & 0x3U) : (ep_addr & 0x3U)] = address;
    fake_hal.usb.pma_configs++;
    return HAL_OK;
}

/* ---- RCC ---- */

HAL_StatusTypeDef HAL_RCC_OscConfig(const RCC_OscInitTypeDef *osc) {
    fake_hal.rcc.osc = *osc;
    return result_of("HAL_RCC_OscConfig");
}

HAL_StatusTypeDef HAL_RCC_ClockConfig(const RCC_ClkInitTypeDef *clk, uint32_t flash_latency) {
    fake_hal.rcc.clk = *clk;
    fake_hal.rcc.flash_latency = flash_latency;
    return result_of("HAL_RCC_ClockConfig");
}

HAL_StatusTypeDef HAL_RCCEx_PeriphCLKConfig(const RCC_PeriphCLKInitTypeDef *periph) {
    fake_hal.rcc.periph_clk = *periph;
    return result_of("HAL_RCCEx_PeriphCLKConfig");
}

void HAL_RCC_MCOConfig(uint32_t mco, uint32_t source, uint32_t div) {
    (void)mco;
    (void)div;
    fake_hal.rcc.mco_source = source;
}

void HAL_RCC_GetClockConfig(RCC_ClkInitTypeDef *clk, uint32_t *flash_latency) {
    *clk = fake_hal.rcc.clk;
    *flash_latency = fake_hal.rcc.flash_latency;
}

uint32_t HAL_RCC_GetHCLKFreq(void) { return fake_hal.rcc.hclk_hz; }

uint32_t HAL_RCC_GetPCLK1Freq(void) { return fake_hal.rcc.pclk1_hz; }

void fake_clock(int clock, int on) {
    if (on) {
        fake_hal.rcc.clocks |= 1U << clock;
    } else {
        fake_hal.rcc.clocks &= ~(1U << clock);
    }
}

void fake_swj_remap(void) { fake_hal.core.swj_remapped++; }

/* ---- Cortex and HAL core ---- */

HAL_StatusTypeDef HAL_Init(void) {
    fake_hal.core.hal_init_calls++;
    HAL_NVIC_SetPriorityGrouping(NVIC_PRIORITYGROUP_4);
    const HAL_StatusTypeDef status = HAL_InitTick(TICK_INT_PRIORITY);
    HAL_MspInit();
    return status;
}

void HAL_IncTick(void) { fake_hal.core.ticks++; }

void HAL_Delay(uint32_t delay) { fake_hal.core.delay_ms += delay; }

void HAL_NVIC_SetPriorityGrouping(uint32_t group) { fake_hal.core.priority_group = group; }

void HAL_NVIC_SetPriority(IRQn_Type irq, uint32_t preempt, uint32_t sub) {
    (void)sub;
    fake_hal.core.irq_priority[fake_irq_index(irq)] = (int)preempt;
}

void HAL_NVIC_EnableIRQ(IRQn_Type irq) { fake_hal.core.irq_enabled[fake_irq_index(irq)] = 1; }

void HAL_NVIC_DisableIRQ(IRQn_Type irq) { fake_hal.core.irq_enabled[fake_irq_index(irq)] = 0; }

uint32_t HAL_SYSTICK_Config(uint32_t ticks) {
    fake_hal.core.systick_reload = ticks;
    return 0;
}

void HAL_SYSTICK_CLKSourceConfig(uint32_t source) { fake_hal.core.systick_source = source; }

/* ---- RTOS ---- */

osThreadId osThreadCreate(const osThreadDef_t *thread_def, void *argument) {
    if (fake_rtos.thread_count >= FAKE_MAX_THREADS) {
        return NULL;
    }
    const int slot = fake_rtos.thread_count++;
    fake_rtos.threads[slot] = *thread_def;
    fake_rtos.arguments[slot] = argument;
    return &fake_rtos.threads[slot];
}

osStatus osKernelStart(void) {
    fake_rtos.kernel_started++;
    if (fake_rtos.run_thread >= 0 && fake_rtos.run_thread < fake_rtos.thread_count) {
        const int slot = fake_rtos.run_thread;
        fake_rtos.threads[slot].pthread(fake_rtos.arguments[slot]);
    }
    return osOK;
}

static void rtos_step(void) {
    if (fake_rtos.on_step != NULL) {
        fake_rtos.on_step();
    }
    if (fake_rtos.step_limit > 0 && fake_rtos.yields + fake_rtos.delays >= fake_rtos.step_limit &&
        fake_rtos.at_step_limit != NULL) {
        fake_rtos.at_step_limit();
    }
}

osStatus osThreadYield(void) {
    fake_rtos.yields++;
    rtos_step();
    return osOK;
}

osStatus osDelay(uint32_t millisec) {
    fake_rtos.delays++;
    fake_rtos.delayed_ms += millisec;
    rtos_step();
    return osOK;
}

void osSystickHandler(void) { fake_rtos.systicks++; }
