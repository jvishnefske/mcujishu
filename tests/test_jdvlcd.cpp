// The bit-banged LCD writer (Src/jdvlcd.c) against the simulated ILI9320 on
// the parallel bus (tests/fakes/fake_hal.c).
#include <cstdint>

extern "C" {
#include "cmsis_os.h"
#include "main.h"
#include "stm32f1xx_hal.h"
void lcd_write16(uint16_t data, uint8_t is_data);
void LCD_CtrlWrite_ILI9320(uint32_t arg1, uint32_t arg2);
void init_lcd(void);
void test_scan(void);
}

#include "check.h"

namespace {

void test_write16(Checker &expect) {
    fake_hal_reset();
    lcd_write16(0xA55A, 1);
    expect((GPIOC->ODR & 0x00ff) == 0x5A, "low byte on PC0-7");
    expect((GPIOB->ODR & 0xff00) == 0xA500, "high byte on PB8-15");
    expect((GPIOC->ODR & lcd_rs_Pin) != 0, "RS high for data");
    expect((GPIOC->ODR & lcd_wr_Pin) != 0, "WR ends high");
    expect((GPIOC->ODR & lcd_cs_Pin) != 0, "chip select released");
    expect(fake_lcd().data_writes == 1 && fake_lcd().index_writes == 0, "controller latched one data word");

    lcd_write16(0x0003, 0);
    expect((GPIOC->ODR & lcd_rs_Pin) == 0, "RS low for an index");
    expect(fake_lcd().index == 0x0003, "controller latched the index");
}

void test_register_write(Checker &expect) {
    fake_hal_reset();
    LCD_CtrlWrite_ILI9320(0x0003, 0x1030);
    expect(fake_lcd().reg[0x03] == 0x1030, "register written through index then data");
}

void test_init(Checker &expect) {
    fake_hal_reset();
    init_lcd();
    expect(fake_lcd().reg[0xE5] == 0x8000, "Vcore set");
    expect(fake_lcd().reg[0x60] == 0x2700, "gate scan line set");
    expect(fake_lcd().reg[0x51] == 0x00EF && fake_lcd().reg[0x53] == 0x013F, "GRAM area is the whole panel");
    expect(fake_lcd().reg[0x07] == 0x0173, "display on");
    expect(fake_rtos().delays == 3 && fake_rtos().delayed_ms == 300, "power-up waits 200 + 50 + 50 ms");
}

void test_scan_all_indexes(Checker &expect) {
    fake_hal_reset();
    test_scan();
    expect(fake_lcd().index_writes == 65535 && fake_lcd().data_writes == 65535, "every index written once");
    expect(fake_lcd().reg[0x07] == 0 && fake_lcd().reg[0xE5] == 0, "registers written with colour 0");
    expect((GPIOC->ODR & lcd_cs_Pin) != 0, "chip deselected after the scan");
}

} // namespace

int main() {
    Checker expect;
    test_write16(expect);
    test_register_write(expect);
    test_init(expect);
    test_scan_all_indexes(expect);
    return expect.failures() == 0 ? 0 : 1;
}
