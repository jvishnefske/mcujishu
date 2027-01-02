/*
 * Host stand-in for the parts of the STM32F1 HAL and CMSIS device header
 * the firmware uses. Peripherals are plain structs (fake_registers()) and
 * HAL calls are recorded in fake_hal_state() (fake_hal.c), so tests can
 * check what the firmware set up. The LCD data bus (PC0-7, PB8-15) and its
 * control pins drive a simulated ILI9320 controller (fake_lcd_state()). Not
 * the real HAL: only what the code in Src/ and Middlewares/liblcd needs.
 * C++ tests reach the three through fake_hal(), fake_lcd() and
 * fake_registers().
 */
#ifndef FAKE_STM32F1XX_HAL_H
#define FAKE_STM32F1XX_HAL_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define __IO volatile
#define RESET 0U
#define DISABLE 0U
#define ENABLE 1U

typedef enum { HAL_OK = 0, HAL_ERROR = 1, HAL_BUSY = 2, HAL_TIMEOUT = 3 } HAL_StatusTypeDef;

typedef enum {
    NonMaskableInt_IRQn = -14,
    HardFault_IRQn = -13,
    MemoryManagement_IRQn = -12,
    BusFault_IRQn = -11,
    UsageFault_IRQn = -10,
    SVCall_IRQn = -5,
    DebugMonitor_IRQn = -4,
    PendSV_IRQn = -2,
    SysTick_IRQn = -1,
    USB_LP_CAN1_RX0_IRQn = 20,
    TIM4_IRQn = 30
} IRQn_Type;
#define FAKE_IRQ_OFFSET 16
#define FAKE_IRQ_COUNT 64
#define NVIC_PRIORITYGROUP_4 0x00000003U
#define TICK_INT_PRIORITY 0x0FU

/* ---- Peripherals ---- */
typedef struct {
    __IO uint32_t CRL;
    __IO uint32_t CRH;
    __IO uint32_t IDR;
    __IO uint32_t ODR;
} GPIO_TypeDef;
typedef struct {
    uint32_t unused;
} SPI_TypeDef;
typedef struct {
    uint32_t unused;
} USART_TypeDef;
typedef struct {
    uint32_t unused;
} ADC_TypeDef;
typedef struct {
    uint32_t unused;
} IWDG_TypeDef;
typedef struct {
    uint32_t unused;
} USB_TypeDef;
typedef struct {
    __IO uint32_t DIER;
} TIM_TypeDef;
typedef struct {
    __IO uint32_t CR;
    __IO uint32_t CFGR;
    __IO uint32_t CIR;
    __IO uint32_t APB2ENR;
    __IO uint32_t AHBENR;
} RCC_TypeDef;
typedef struct {
    __IO uint32_t VTOR;
    __IO uint32_t SCR;
} SCB_Type;

/* The peripherals' registers, one set for the whole program (fake_hal.c). */
typedef struct {
    GPIO_TypeDef gpio[5];
    SPI_TypeDef spi1;
    USART_TypeDef usart1;
    ADC_TypeDef adc1;
    IWDG_TypeDef iwdg;
    USB_TypeDef usb;
    TIM_TypeDef tim4;
    RCC_TypeDef rcc;
    SCB_Type scb;
} fake_registers_t;
fake_registers_t *fake_registers(void);

#define GPIOA (&fake_registers()->gpio[0])
#define GPIOB (&fake_registers()->gpio[1])
#define GPIOC (&fake_registers()->gpio[2])
#define GPIOD (&fake_registers()->gpio[3])
#define GPIOE (&fake_registers()->gpio[4])
#define SPI1 (&fake_registers()->spi1)
#define USART1 (&fake_registers()->usart1)
#define ADC1 (&fake_registers()->adc1)
#define IWDG (&fake_registers()->iwdg)
#define USB (&fake_registers()->usb)
#define TIM4 (&fake_registers()->tim4)
#define RCC (&fake_registers()->rcc)
#define SCB (&fake_registers()->scb)
#define FLASH_BASE 0x08000000U
#define SRAM_BASE 0x20000000U
#define SCB_SCR_SLEEPDEEP_Msk 0x00000004U
#define SCB_SCR_SLEEPONEXIT_Msk 0x00000002U

#define RCC_CFGR_SWS 0x0000000CU
#define RCC_CFGR_HPRE 0x000000F0U
#define RCC_CFGR_PLLSRC 0x00010000U
#define RCC_CFGR_PLLXTPRE 0x00020000U
#define RCC_CFGR_PLLMULL 0x003C0000U

/* ---- GPIO ---- */
#define GPIO_PIN_0 0x0001U
#define GPIO_PIN_1 0x0002U
#define GPIO_PIN_2 0x0004U
#define GPIO_PIN_3 0x0008U
#define GPIO_PIN_4 0x0010U
#define GPIO_PIN_5 0x0020U
#define GPIO_PIN_6 0x0040U
#define GPIO_PIN_7 0x0080U
#define GPIO_PIN_8 0x0100U
#define GPIO_PIN_9 0x0200U
#define GPIO_PIN_10 0x0400U
#define GPIO_PIN_11 0x0800U
#define GPIO_PIN_12 0x1000U
#define GPIO_PIN_13 0x2000U
#define GPIO_PIN_14 0x4000U
#define GPIO_PIN_15 0x8000U
#define GPIO_MODE_INPUT 0x00000000U
#define GPIO_MODE_OUTPUT_PP 0x00000001U
#define GPIO_MODE_AF_PP 0x00000002U
#define GPIO_MODE_ANALOG 0x00000003U
#define GPIO_NOPULL 0x00000000U
#define GPIO_SPEED_FREQ_LOW 0x00000002U
#define GPIO_SPEED_FREQ_HIGH 0x00000003U
typedef enum { GPIO_PIN_RESET = 0, GPIO_PIN_SET } GPIO_PinState;
typedef struct {
    uint32_t Pin;
    uint32_t Mode;
    uint32_t Pull;
    uint32_t Speed;
} GPIO_InitTypeDef;
void HAL_GPIO_Init(GPIO_TypeDef *port, const GPIO_InitTypeDef *init);
void HAL_GPIO_DeInit(const GPIO_TypeDef *port, uint32_t pin);
void HAL_GPIO_WritePin(GPIO_TypeDef *port, uint16_t pin, GPIO_PinState state);
void HAL_GPIO_TogglePin(GPIO_TypeDef *port, uint16_t pin);

/* ---- SPI ---- */
#define SPI_MODE_MASTER 0x00000104U
#define SPI_DIRECTION_2LINES 0x00000000U
#define SPI_DATASIZE_8BIT 0x00000000U
#define SPI_POLARITY_LOW 0x00000000U
#define SPI_PHASE_1EDGE 0x00000000U
#define SPI_NSS_SOFT 0x00000200U
#define SPI_BAUDRATEPRESCALER_8 0x00000010U
#define SPI_FIRSTBIT_MSB 0x00000000U
#define SPI_TIMODE_DISABLE 0x00000000U
#define SPI_CRCCALCULATION_DISABLE 0x00000000U
typedef struct {
    uint32_t Mode;
    uint32_t Direction;
    uint32_t DataSize;
    uint32_t CLKPolarity;
    uint32_t CLKPhase;
    uint32_t NSS;
    uint32_t BaudRatePrescaler;
    uint32_t FirstBit;
    uint32_t TIMode;
    uint32_t CRCCalculation;
    uint32_t CRCPolynomial;
} SPI_InitTypeDef;
typedef struct {
    SPI_TypeDef *Instance;
    SPI_InitTypeDef Init;
} SPI_HandleTypeDef;
HAL_StatusTypeDef HAL_SPI_Init(SPI_HandleTypeDef *hspi);
void HAL_SPI_MspInit(SPI_HandleTypeDef *hspi);
void HAL_SPI_MspDeInit(SPI_HandleTypeDef *hspi);

/* ---- UART ---- */
#define UART_WORDLENGTH_8B 0x00000000U
#define UART_STOPBITS_1 0x00000000U
#define UART_PARITY_NONE 0x00000000U
#define UART_MODE_TX_RX 0x0000000CU
#define UART_HWCONTROL_NONE 0x00000000U
#define UART_OVERSAMPLING_16 0x00000000U
typedef struct {
    uint32_t BaudRate;
    uint32_t WordLength;
    uint32_t StopBits;
    uint32_t Parity;
    uint32_t Mode;
    uint32_t HwFlowCtl;
    uint32_t OverSampling;
} UART_InitTypeDef;
typedef struct {
    USART_TypeDef *Instance;
    UART_InitTypeDef Init;
} UART_HandleTypeDef;
HAL_StatusTypeDef HAL_UART_Init(UART_HandleTypeDef *huart);
HAL_StatusTypeDef HAL_UART_Transmit(const UART_HandleTypeDef *huart, const uint8_t *data, uint16_t size,
                                    uint32_t timeout);
void HAL_UART_MspInit(const UART_HandleTypeDef *huart);
void HAL_UART_MspDeInit(const UART_HandleTypeDef *huart);
HAL_StatusTypeDef HAL_UART_DeInit(const UART_HandleTypeDef *huart);

/* ---- ADC ---- */
#define ADC_SCAN_DISABLE 0x00000000U
#define ADC_SOFTWARE_START 0x000E0000U
#define ADC_DATAALIGN_RIGHT 0x00000000U
#define ADC_CHANNEL_TEMPSENSOR 0x00000010U
#define ADC_REGULAR_RANK_1 0x00000001U
#define ADC_SAMPLETIME_1CYCLE_5 0x00000000U
typedef struct {
    uint32_t DataAlign;
    uint32_t ScanConvMode;
    uint32_t ContinuousConvMode;
    uint32_t NbrOfConversion;
    uint32_t DiscontinuousConvMode;
    uint32_t NbrOfDiscConversion;
    uint32_t ExternalTrigConv;
} ADC_InitTypeDef;
typedef struct {
    ADC_TypeDef *Instance;
    ADC_InitTypeDef Init;
} ADC_HandleTypeDef;
typedef struct {
    uint32_t Channel;
    uint32_t Rank;
    uint32_t SamplingTime;
} ADC_ChannelConfTypeDef;
HAL_StatusTypeDef HAL_ADC_Init(ADC_HandleTypeDef *hadc);
HAL_StatusTypeDef HAL_ADC_ConfigChannel(const ADC_HandleTypeDef *hadc, const ADC_ChannelConfTypeDef *config);
void HAL_ADC_MspInit(ADC_HandleTypeDef *hadc);
void HAL_ADC_MspDeInit(ADC_HandleTypeDef *hadc);

/* ---- IWDG ---- */
#define IWDG_PRESCALER_4 0x00000000U
typedef struct {
    uint32_t Prescaler;
    uint32_t Reload;
} IWDG_InitTypeDef;
typedef struct {
    IWDG_TypeDef *Instance;
    IWDG_InitTypeDef Init;
} IWDG_HandleTypeDef;
HAL_StatusTypeDef HAL_IWDG_Init(IWDG_HandleTypeDef *hiwdg);
HAL_StatusTypeDef HAL_IWDG_Refresh(const IWDG_HandleTypeDef *hiwdg);

/* ---- TIM ---- */
#define TIM_COUNTERMODE_UP 0x00000000U
#define TIM_IT_UPDATE 0x00000001U
typedef struct {
    uint32_t Prescaler;
    uint32_t CounterMode;
    uint32_t Period;
    uint32_t ClockDivision;
    uint32_t RepetitionCounter;
} TIM_Base_InitTypeDef;
typedef struct {
    TIM_TypeDef *Instance;
    TIM_Base_InitTypeDef Init;
} TIM_HandleTypeDef;
#define __HAL_TIM_ENABLE_IT(handle, it) ((handle)->Instance->DIER |= (it))
#define __HAL_TIM_DISABLE_IT(handle, it) ((handle)->Instance->DIER &= ~(it))
HAL_StatusTypeDef HAL_TIM_Base_Init(TIM_HandleTypeDef *htim);
HAL_StatusTypeDef HAL_TIM_Base_Start_IT(TIM_HandleTypeDef *htim);
void HAL_TIM_IRQHandler(TIM_HandleTypeDef *htim);
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim);

/* ---- USB device controller (PCD) ---- */
#define PCD_SPEED_FULL 2U
#define PCD_SNG_BUF 0U
#define DEP0CTL_MPS_8 3U
typedef struct {
    uint8_t *xfer_buff;
    uint32_t xfer_count;
    uint8_t is_stall;
} PCD_EPTypeDef;
typedef struct {
    uint32_t dev_endpoints;
    uint32_t speed;
    uint32_t ep0_mps;
    uint32_t phy_itface;
    uint32_t Sof_enable;
    uint32_t low_power_enable;
    uint32_t lpm_enable;
    uint32_t battery_charging_enable;
} PCD_InitTypeDef;
typedef struct {
    USB_TypeDef *Instance;
    PCD_InitTypeDef Init;
    PCD_EPTypeDef IN_ep[8];
    PCD_EPTypeDef OUT_ep[8];
    uint32_t Setup[12];
    void *pData;
} PCD_HandleTypeDef;
HAL_StatusTypeDef HAL_PCD_Init(PCD_HandleTypeDef *hpcd);
HAL_StatusTypeDef HAL_PCD_DeInit(PCD_HandleTypeDef *hpcd);
HAL_StatusTypeDef HAL_PCD_Start(PCD_HandleTypeDef *hpcd);
HAL_StatusTypeDef HAL_PCD_Stop(PCD_HandleTypeDef *hpcd);
HAL_StatusTypeDef HAL_PCD_EP_Open(PCD_HandleTypeDef *hpcd, uint8_t ep_addr, uint16_t ep_mps, uint8_t ep_type);
HAL_StatusTypeDef HAL_PCD_EP_Close(PCD_HandleTypeDef *hpcd, uint8_t ep_addr);
HAL_StatusTypeDef HAL_PCD_EP_Flush(PCD_HandleTypeDef *hpcd, uint8_t ep_addr);
HAL_StatusTypeDef HAL_PCD_EP_SetStall(PCD_HandleTypeDef *hpcd, uint8_t ep_addr);
HAL_StatusTypeDef HAL_PCD_EP_ClrStall(PCD_HandleTypeDef *hpcd, uint8_t ep_addr);
HAL_StatusTypeDef HAL_PCD_SetAddress(PCD_HandleTypeDef *hpcd, uint8_t address);
HAL_StatusTypeDef HAL_PCD_EP_Transmit(PCD_HandleTypeDef *hpcd, uint8_t ep_addr, uint8_t *buf, uint32_t len);
HAL_StatusTypeDef HAL_PCD_EP_Receive(PCD_HandleTypeDef *hpcd, uint8_t ep_addr, uint8_t *buf, uint32_t len);
uint32_t HAL_PCD_EP_GetRxCount(PCD_HandleTypeDef *hpcd, uint8_t ep_addr);
void HAL_PCD_IRQHandler(const PCD_HandleTypeDef *hpcd);
HAL_StatusTypeDef HAL_PCDEx_PMAConfig(const PCD_HandleTypeDef *hpcd, uint16_t ep_addr, uint16_t ep_kind,
                                      uint32_t address);
void HAL_PCD_MspInit(PCD_HandleTypeDef *hpcd);
void HAL_PCD_MspDeInit(PCD_HandleTypeDef *hpcd);

/* ---- RCC ---- */
#define RCC_OSCILLATORTYPE_HSE 0x00000001U
#define RCC_OSCILLATORTYPE_LSI 0x00000008U
#define RCC_HSE_ON 0x00010000U
#define RCC_HSE_PREDIV_DIV1 0x00000000U
#define RCC_HSI_ON 0x00000001U
#define RCC_LSI_ON 0x00000001U
#define RCC_PLL_ON 0x00000002U
#define RCC_PLLSOURCE_HSE 0x00010000U
#define RCC_PLL_MUL9 0x001C0000U
#define RCC_CLOCKTYPE_SYSCLK 0x00000001U
#define RCC_CLOCKTYPE_HCLK 0x00000002U
#define RCC_CLOCKTYPE_PCLK1 0x00000004U
#define RCC_CLOCKTYPE_PCLK2 0x00000008U
#define RCC_SYSCLKSOURCE_PLLCLK 0x00000002U
#define RCC_SYSCLK_DIV1 0x00000000U
#define RCC_HCLK_DIV1 0x00000000U
#define RCC_HCLK_DIV2 0x00000400U
#define RCC_PERIPHCLK_ADC 0x00000002U
#define RCC_PERIPHCLK_USB 0x00000010U
#define RCC_ADCPCLK2_DIV6 0x00008000U
#define RCC_USBCLKSOURCE_PLL_DIV1_5 0x00000000U
#define RCC_MCO 0x00000000U
#define RCC_MCO1SOURCE_PLLCLK 0x07000000U
#define RCC_MCODIV_1 0x00000000U
#define FLASH_LATENCY_2 0x00000002U
#define SYSTICK_CLKSOURCE_HCLK 0x00000004U
typedef struct {
    uint32_t PLLState;
    uint32_t PLLSource;
    uint32_t PLLMUL;
} RCC_PLLInitTypeDef;
typedef struct {
    uint32_t OscillatorType;
    uint32_t HSEState;
    uint32_t HSEPredivValue;
    uint32_t LSEState;
    uint32_t HSIState;
    uint32_t HSICalibrationValue;
    uint32_t LSIState;
    RCC_PLLInitTypeDef PLL;
} RCC_OscInitTypeDef;
typedef struct {
    uint32_t ClockType;
    uint32_t SYSCLKSource;
    uint32_t AHBCLKDivider;
    uint32_t APB1CLKDivider;
    uint32_t APB2CLKDivider;
} RCC_ClkInitTypeDef;
typedef struct {
    uint32_t PeriphClockSelection;
    uint32_t RTCClockSelection;
    uint32_t AdcClockSelection;
    uint32_t UsbClockSelection;
} RCC_PeriphCLKInitTypeDef;
HAL_StatusTypeDef HAL_RCC_OscConfig(const RCC_OscInitTypeDef *osc);
HAL_StatusTypeDef HAL_RCC_ClockConfig(const RCC_ClkInitTypeDef *clk, uint32_t flash_latency);
HAL_StatusTypeDef HAL_RCCEx_PeriphCLKConfig(const RCC_PeriphCLKInitTypeDef *periph);
void HAL_RCC_MCOConfig(uint32_t mco, uint32_t source, uint32_t div);
void HAL_RCC_GetClockConfig(RCC_ClkInitTypeDef *clk, uint32_t *flash_latency);
uint32_t HAL_RCC_GetHCLKFreq(void);
uint32_t HAL_RCC_GetPCLK1Freq(void);

/* Peripheral clocks; fake_hal_state()->rcc.clocks has one bit per FAKE_CLOCK_* value. */
enum {
    FAKE_CLOCK_GPIOA,
    FAKE_CLOCK_GPIOB,
    FAKE_CLOCK_GPIOC,
    FAKE_CLOCK_GPIOD,
    FAKE_CLOCK_AFIO,
    FAKE_CLOCK_SPI1,
    FAKE_CLOCK_USART1,
    FAKE_CLOCK_ADC1,
    FAKE_CLOCK_TIM4,
    FAKE_CLOCK_USB
};
void fake_clock(int clock, int on);
#define __HAL_RCC_GPIOA_CLK_ENABLE() fake_clock(FAKE_CLOCK_GPIOA, 1)
#define __HAL_RCC_GPIOB_CLK_ENABLE() fake_clock(FAKE_CLOCK_GPIOB, 1)
#define __HAL_RCC_GPIOC_CLK_ENABLE() fake_clock(FAKE_CLOCK_GPIOC, 1)
#define __HAL_RCC_GPIOD_CLK_ENABLE() fake_clock(FAKE_CLOCK_GPIOD, 1)
#define __HAL_RCC_AFIO_CLK_ENABLE() fake_clock(FAKE_CLOCK_AFIO, 1)
#define __HAL_RCC_SPI1_CLK_ENABLE() fake_clock(FAKE_CLOCK_SPI1, 1)
#define __HAL_RCC_SPI1_CLK_DISABLE() fake_clock(FAKE_CLOCK_SPI1, 0)
#define __HAL_RCC_USART1_CLK_ENABLE() fake_clock(FAKE_CLOCK_USART1, 1)
#define __HAL_RCC_USART1_CLK_DISABLE() fake_clock(FAKE_CLOCK_USART1, 0)
#define __HAL_RCC_ADC1_CLK_ENABLE() fake_clock(FAKE_CLOCK_ADC1, 1)
#define __HAL_RCC_ADC1_CLK_DISABLE() fake_clock(FAKE_CLOCK_ADC1, 0)
#define __HAL_RCC_TIM4_CLK_ENABLE() fake_clock(FAKE_CLOCK_TIM4, 1)
#define __HAL_RCC_USB_CLK_ENABLE() fake_clock(FAKE_CLOCK_USB, 1)
#define __HAL_RCC_USB_CLK_DISABLE() fake_clock(FAKE_CLOCK_USB, 0)
void fake_swj_remap(void);
#define __HAL_AFIO_REMAP_SWJ_ENABLE() fake_swj_remap()

/* ---- Cortex and HAL core ---- */
HAL_StatusTypeDef HAL_Init(void);
void HAL_IncTick(void);
void HAL_Delay(uint32_t delay);
void HAL_NVIC_SetPriorityGrouping(uint32_t group);
void HAL_NVIC_SetPriority(IRQn_Type irq, uint32_t preempt, uint32_t sub);
void HAL_NVIC_EnableIRQ(IRQn_Type irq);
void HAL_NVIC_DisableIRQ(IRQn_Type irq);
uint32_t HAL_SYSTICK_Config(uint32_t ticks);
void HAL_SYSTICK_CLKSourceConfig(uint32_t source);
void HAL_MspInit(void);
HAL_StatusTypeDef HAL_InitTick(uint32_t priority);
void HAL_SuspendTick(void);
void HAL_ResumeTick(void);

/* ---- What the fake records ---- */
#define FAKE_MAX_GPIO_INITS 24
typedef struct {
    GPIO_TypeDef *port;
    GPIO_InitTypeDef init;
} fake_gpio_init_t;

/* GPIO calls. */
typedef struct {
    fake_gpio_init_t inits[FAKE_MAX_GPIO_INITS];
    int init_count;
    uint32_t deinit[5]; /* pins deinitialised, one word per port */
    int writes;
} fake_gpio_record_t;

/* HAL core, NVIC, SysTick and AFIO. */
typedef struct {
    int hal_init_calls;
    uint32_t ticks;
    uint32_t delay_ms;
    uint32_t priority_group;
    int irq_priority[FAKE_IRQ_COUNT];
    int irq_enabled[FAKE_IRQ_COUNT];
    uint32_t systick_reload;
    uint32_t systick_source;
    int swj_remapped;
} fake_core_record_t;

/* Clocks: one bit per FAKE_CLOCK_* value, and the RCC configuration. */
typedef struct {
    uint32_t clocks;
    RCC_OscInitTypeDef osc;
    RCC_ClkInitTypeDef clk;
    RCC_PeriphCLKInitTypeDef periph_clk;
    uint32_t mco_source;
    uint32_t flash_latency;
    uint32_t hclk_hz;
    uint32_t pclk1_hz;
} fake_rcc_record_t;

/* SPI, ADC, watchdog and timer: the handles initialised, and their use. */
typedef struct {
    SPI_HandleTypeDef *spi;
    ADC_HandleTypeDef *adc;
    ADC_ChannelConfTypeDef adc_channel;
    IWDG_HandleTypeDef *iwdg;
    int iwdg_refreshes;
    TIM_HandleTypeDef *tim;
    int tim_started;
    int tim_irq_calls;
} fake_periph_record_t;

/* The UART. */
typedef struct {
    UART_HandleTypeDef *handle; /* the one HAL_UART_Init was given */
    char out[256];              /* what was transmitted, NUL-terminated */
    size_t out_len;
    int transmits;           /* HAL_UART_Transmit calls */
    int deinits;             /* HAL_UART_DeInit calls */
    uint32_t init_clocks;    /* clocks on when HAL_UART_Init was called */
    int init_gpio_inits;     /* HAL_GPIO_Init calls before HAL_UART_Init */
} fake_uart_record_t;

/* The USB device controller (PCD). */
typedef struct {
    PCD_HandleTypeDef *pcd;      /* the handle HAL_PCD_Init was given */
    PCD_HandleTypeDef *last_pcd; /* the handle of the last start, stop, endpoint or address call */
    int pcd_inits;
    int pcd_deinits;
    int pcd_starts;
    int pcd_stops;
    int pcd_irqs;
    uint32_t pma[8];
    int pma_configs;
    uint8_t last_ep;
    uint32_t last_len;
    uint8_t address;
    int ep_opens;
    int ep_closes;
    int ep_flushes;
    int ep_stalls;
    int ep_clear_stalls;
    int ep_transmits;
    int ep_receives;
    uint32_t ep_stalled; /* bit n: IN endpoint n stalled; bit n + 16: OUT endpoint n */
} fake_usb_record_t;

typedef struct {
    fake_gpio_record_t gpio;
    fake_core_record_t core;
    fake_rcc_record_t rcc;
    fake_periph_record_t periph;
    fake_uart_record_t uart;
    fake_usb_record_t usb;
    /* HAL call that answers with failing_status, by name; NULL: none. */
    const char *failing_call;
    HAL_StatusTypeDef failing_status;
} fake_hal_t;

/* What the fake HAL has recorded since fake_hal_reset(). */
fake_hal_t *fake_hal_state(void);

/* The simulated ILI9320 on the LCD bus. */
typedef struct {
    uint16_t device_code; /* what register 0 reads back */
    uint16_t reg[256];    /* registers written */
    uint16_t index;       /* register the next data access goes to */
    uint16_t gram[240][320];
    uint32_t pixel_writes;
    int dummy_read_pending;
    int last_wr; /* level of nWR at the last write to it */
    int last_rd;
    uint32_t data_writes;  /* data cycles (RS high) */
    uint32_t index_writes; /* index cycles (RS low) */
} fake_lcd_t;

/* The simulated controller's state. */
fake_lcd_t *fake_lcd_state(void);

void fake_hal_reset(void);
int fake_irq_index(IRQn_Type irq);

#ifdef __cplusplus
}

/** The fake HAL's record, for C++ tests. */
inline fake_hal_t &fake_hal() { return *fake_hal_state(); }
/** The simulated ILI9320, for C++ tests. */
inline fake_lcd_t &fake_lcd() { return *fake_lcd_state(); }
#endif

#endif
