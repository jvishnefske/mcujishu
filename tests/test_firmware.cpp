// The firmware as a whole (Src/main.c renamed firmware_main): boot, then one
// RTOS thread run on the fake scheduler until a step limit, where the
// scenario checks what the thread did and exits. One scenario per process,
// chosen by argv[1]: "default" (USB device and watchdog loop) or "blink"
// (LCD bring-up, test pattern and the LED/line animation).
#include <cstdlib>
#include <cstring>
#include <string>

extern "C" {
#include "cmsis_os.h"
#include "ili9320.h"
#include "usb_device.h"
#include "usbd_core.h"
int firmware_main(void);
}

#include "check.h"

namespace {

constexpr int kDefaultTask = 0;
constexpr int kBlinkTask = 1;
// Ten steps, so the last LED update (count 9) changes a bit.
constexpr int kSteps = 10;

uint16_t pixel(u16 x, u16 y) { return fake_lcd().gram[y][0x13f - x]; }

void check_boot(Checker &expect) {
    expect(fake_hal().core.hal_init_calls == 1, "HAL initialised");
    expect(fake_hal().rcc.osc.PLL.PLLMUL == RCC_PLL_MUL9, "clock configured");
    expect(fake_hal().gpio.init_count >= 7, "pins configured");
    expect(fake_hal().periph.iwdg != nullptr && fake_hal().uart.handle != nullptr && fake_hal().periph.spi != nullptr && fake_hal().periph.adc != nullptr,
           "watchdog, UART, SPI and ADC initialised");
    expect(fake_rtos().thread_count == 2 && fake_rtos().kernel_started == 1, "threads created, scheduler started");
}

void at_default_limit() {
    Checker expect;
    check_boot(expect);
    expect(fake_usbd().starts == 1 && fake_hal().usb.pcd_starts == 1, "USB device started by the default task");
    expect(fake_hal().periph.iwdg_refreshes == kSteps, "watchdog refreshed every loop");
    expect(fake_rtos().delays == kSteps && fake_rtos().delayed_ms == kSteps, "1 ms per loop");
    std::exit(expect.failures() == 0 ? EXIT_SUCCESS : EXIT_FAILURE);
}

void at_blink_limit() {
    Checker expect;
    check_boot(expect);
    expect(std::string(fake_hal().uart.out).find("device code 9320") != std::string::npos,
           "detected controller reported on the console");
    expect((GPIOC->ODR & BL_EN_Pin) != 0, "backlight on");
    expect(fake_lcd().reg[0x07] == 0x0173, "ILI9320 display on");
    expect(pixel(1, 1) == 20 && pixel(1, 2) == 30 && pixel(2, 1) == 40 && pixel(2, 2) == 50, "picture drawn");
    const uint16_t last = ili9320_BGR2RGB(kSteps - 1);
    expect(pixel(10, 10) == last && pixel(10, 109) == last, "line redrawn in the latest colour");
    expect(pixel(10, 110) == 100 && pixel(11, 10) == 100, "rest of the screen keeps the clear colour");
    const int lit = ((GPIOA->ODR & led1_Pin) == 0 ? 1 : 0) + ((GPIOB->ODR & led2_Pin) == 0 ? 1 : 0) +
                    ((GPIOA->ODR & led3_Pin) == 0 ? 1 : 0);
    expect(lit == 1, "one LED lit per animation step");
    expect(fake_rtos().yields == kSteps, "thread yields once per step");
    std::exit(expect.failures() == 0 ? EXIT_SUCCESS : EXIT_FAILURE);
}

} // namespace

int main(int argc, char **argv) {
    if (argc != 2) {
        return EXIT_FAILURE;
    }
    fake_hal_reset();
    fake_usbd_reset();
    fake_rtos().step_limit = kSteps;
    if (std::strcmp(argv[1], "default") == 0) {
        fake_rtos().run_thread = kDefaultTask;
        fake_rtos().at_step_limit = at_default_limit;
    } else if (std::strcmp(argv[1], "blink") == 0) {
        fake_rtos().run_thread = kBlinkTask;
        fake_rtos().at_step_limit = at_blink_limit;
        fake_lcd().device_code = 0x9320;
    } else {
        return EXIT_FAILURE;
    }
    firmware_main();
    return EXIT_FAILURE;
}
