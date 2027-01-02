// The ILI9320 LCD driver (Middlewares/liblcd/ili9320.c) against a simulated
// controller on the 16-bit parallel bus (tests/fakes/fake_hal.c): register
// writes and reads, controller detection and init sequences, cursor and
// window addressing, drawing, and pixel read-back.
#include <array>
#include <cstdint>

#include "check.h"
#include "firmware.h"

namespace {

/** The controller code ili9320.c detected (its DeviceCode). */
uint16_t &device_code() { return *firmware_lcd_device_code(); }

constexpr int kWidth = 240;
constexpr int kHeight = 320;
constexpr uint16_t kCs = GPIO_PIN_9;
constexpr uint16_t kBacklight = GPIO_PIN_12;

/** A powered-up board: every LCD control line idle (high). */
void idle_bus() {
    fake_hal_reset();
    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10 | GPIO_PIN_11, GPIO_PIN_SET);
}

/** GRAM cell for screen point (x, y) under the default (ILI9320) addressing. */
uint16_t pixel(uint16_t x, uint16_t y) { return fake_lcd().gram[y][0x13f - x]; }

void test_bgr2rgb(Checker &expect) {
    expect(ili9320_BGR2RGB(0xF800) == 0x001F, "red becomes blue");
    expect(ili9320_BGR2RGB(0x001F) == 0xF800, "blue becomes red");
    expect(ili9320_BGR2RGB(0x07E0) == 0x07E0, "green stays");
    expect(ili9320_BGR2RGB(0x1234) == ((0x14 << 11) | (0x11 << 5) | 0x02), "fields swap");
}

void test_data_lines(Checker &expect) {
    fake_hal_reset();
    GPIOB->ODR = 0x00A5;
    GPIOC->ODR = 0x5A00;
    ili9320_WriteData(0xABCD);
    expect(GPIOB->ODR == 0xABA5, "high byte on PB8-15, PB0-7 kept");
    expect(GPIOC->ODR == 0x5ACD, "low byte on PC0-7, PC8-15 kept");

    GPIOB->IDR = 0x1234;
    GPIOC->IDR = 0x5678;
    expect(ili9320_ReadData() == 0x1278, "read takes PB8-15 and PC0-7");
    expect(GPIOB->CRH == 0x33333333 && GPIOC->CRL == 0x33333333, "bus back to outputs after a read");
}

void test_registers(Checker &expect) {
    idle_bus();
    ili9320_WriteRegister(0x0003, 0x1030);
    expect(fake_lcd().reg[0x03] == 0x1030, "register written");
    expect(fake_lcd().index_writes == 1 && fake_lcd().data_writes == 1, "one index and one data cycle");
    expect((GPIOC->ODR & kCs) != 0, "chip deselected after a write");

    expect(ili9320_ReadRegister(0x0003) == 0x1030, "register read back");
    expect((GPIOC->ODR & kCs) != 0, "chip deselected after a read");

    fake_lcd().device_code = 0x9325;
    expect(ili9320_ReadRegister(0x0000) == 0x9325, "register 0 reads the device code");

    HAL_GPIO_WritePin(GPIOC, kCs, GPIO_PIN_RESET);
    ili9320_WriteIndex(0x0050);
    expect(fake_lcd().index == 0x0050, "index cycle selects a register");
    expect((GPIOC->ODR & GPIO_PIN_8) != 0, "RS high again after an index cycle");
}

struct InitCase {
    uint16_t code;
    uint16_t marker_reg;
    uint16_t marker_value;
    uint16_t display_control;
};

void test_initialization(Checker &expect) {
    const std::array<InitCase, 8> cases = {{
        {0x9325, 0xe7, 0x0010, 0x0133},
        {0x9328, 0xe7, 0x0010, 0x0133},
        {0x9320, 0x60, 0x2700, 0x0173},
        {0x9324, 0x60, 0x2700, 0x0173},
        {0x9919, 0x28, 0x0006, 0x0033},
        {0x4531, 0x15, 0x0050, 0x0133},
        {0x7783, 0xff, 0x0001, 0x0133},
        {0x1234, 0x00, 0x0001, 0x0000},
    }};
    for (const InitCase &c : cases) {
        idle_bus();
        fake_lcd().device_code = c.code;
        ili9320_Initializtion();
        expect(device_code() == c.code, "controller detected");
        expect(fake_lcd().reg[c.marker_reg] == c.marker_value, "controller's own init sequence ran");
        expect(fake_lcd().reg[0x07] == c.display_control, "display control set for the controller");
        expect(fake_lcd().pixel_writes == 2U * kWidth * kHeight, "screen cleared twice");
        expect(fake_lcd().gram[0][0] == 0xf800 && fake_lcd().gram[kWidth - 1][kHeight - 1] == 0xf800,
               "screen left red");
    }
}

void test_cursor(Checker &expect) {
    idle_bus();
    device_code() = 0x8989;
    ili9320_SetCursor(10, 20);
    expect(fake_lcd().reg[0x4e] == 20 && fake_lcd().reg[0x4f] == 0x13f - 10, "SSD1289 cursor");

    device_code() = 0x9919;
    ili9320_SetCursor(10, 20);
    expect(fake_lcd().reg[0x4e] == 10 && fake_lcd().reg[0x4f] == 20, "ILI9919 cursor");

    device_code() = 0x9320;
    ili9320_SetCursor(10, 20);
    expect(fake_lcd().reg[0x20] == 20 && fake_lcd().reg[0x21] == 0x13f - 10, "ILI9320 cursor");

    ili9320_SetWindows(1, 2, 30, 40);
    expect(fake_lcd().reg[0x50] == 1 && fake_lcd().reg[0x52] == 2, "window start");
    expect(fake_lcd().reg[0x51] == 30 && fake_lcd().reg[0x53] == 40, "window end");
    expect(fake_lcd().reg[0x20] == 2 && fake_lcd().reg[0x21] == 0x13f - 1, "cursor at window start");
}

void test_points(Checker &expect) {
    idle_bus();
    device_code() = 0x9320;
    ili9320_SetPoint(10, 20, 0x1234);
    expect(pixel(10, 20) == 0x1234, "point drawn");
    expect(ili9320_GetPoint(10, 20) == ili9320_BGR2RGB(0x1234), "ILI9320 reads back BGR");

    for (const uint16_t code : {uint16_t{0x7783}, uint16_t{0x4531}}) {
        device_code() = code;
        expect(ili9320_GetPoint(10, 20) == 0x1234, "RGB controllers read back unchanged");
    }

    device_code() = 0x9320;
    const uint32_t before = fake_lcd().pixel_writes;
    ili9320_SetPoint(320, 0, 0xffff);
    ili9320_SetPoint(0, 240, 0xffff);
    expect(fake_lcd().pixel_writes == before, "points off the screen are ignored");
    ili9320_SetPoint(319, 239, 0x0001);
    expect(pixel(319, 239) == 0x0001, "last point on the screen drawn");
}

void test_lines_and_pictures(Checker &expect) {
    idle_bus();
    device_code() = 0x9320;
    ili9320_VLine(5, 6, 4, 0x0F0F);
    expect(fake_lcd().pixel_writes == 4, "line of four pixels");
    bool line = true;
    for (uint16_t y = 6; y < 10; y++) {
        line = line && pixel(5, y) == 0x0F0F;
    }
    expect(line, "line runs down from its start");
    expect(pixel(5, 10) == 0, "line stops at its height");

    std::array<uint16_t, 4> picture = {20, 30, 40, 50};
    ili9320_DrawPicture(1, 1, 2, 2, picture.data());
    expect(pixel(1, 1) == 20 && pixel(1, 2) == 30, "first picture column");
    expect(pixel(2, 1) == 40 && pixel(2, 2) == 50, "second picture column");
    expect((GPIOC->ODR & kCs) != 0, "chip deselected after drawing");
}

void test_put_char(Checker &expect) {
    idle_bus();
    device_code() = 0x9320;
    const uint16_t ink = 0xFFFF;
    const uint16_t paper = 0x0001;
    ili9320_PutChar(8, 16, 'A', ink, paper);
    expect(fake_lcd().pixel_writes == 8 * 16, "every cell of the 8x16 glyph drawn");
    bool glyph = true;
    int inked = 0;
    for (uint16_t row = 0; row < 16; row++) {
        const unsigned bits = firmware_font_glyph('A')[row];
        for (uint16_t col = 0; col < 8; col++) {
            const bool on = ((bits >> (7 - col)) & 1U) != 0;
            inked += on ? 1 : 0;
            glyph = glyph && pixel(8 + col, 16 + row) == (on ? ink : paper);
        }
    }
    expect(glyph, "glyph matches the font");
    expect(inked > 0, "glyph has ink");
}

void test_pattern_and_clear(Checker &expect) {
    idle_bus();
    device_code() = 0x9320;
    ili9320_Test();
    expect(fake_lcd().pixel_writes == static_cast<uint32_t>(kWidth * kHeight), "test pattern fills the screen");
    expect(fake_lcd().reg[0x51] == 239 && fake_lcd().reg[0x53] == 319, "pattern window is the whole screen");
    expect(fake_lcd().gram[0][kHeight - 1] == 0, "pattern starts black");
    expect(fake_lcd().gram[kWidth - 1][kHeight - 1] == (29 << 11), "red ramps up along a row");
    expect((GPIOC->ODR & kCs) != 0, "chip deselected after the pattern");

    ili9320_Clear(0x1111);
    bool cleared = true;
    for (const auto &column : fake_lcd().gram) {
        for (const uint16_t cell : column) {
            cleared = cleared && cell == 0x1111;
        }
    }
    expect(cleared, "clear fills every pixel");
}

void test_board_controls(Checker &expect) {
    fake_hal_reset();
    ili9320_BackLight(1);
    expect((GPIOC->ODR & kBacklight) != 0, "backlight on");
    ili9320_BackLight(0);
    expect((GPIOC->ODR & kBacklight) == 0, "backlight off");

    const int writes = fake_hal().gpio.writes;
    ili9320_Reset();
    expect(fake_hal().gpio.writes == writes, "reset touches no pin (not wired)");

    device_code() = 0;
    Lcd_Configuration();
    expect(device_code() == 0x9320, "configuration assumes an ILI9320");

    ili9320_Delay(0);
    ili9320_Delay(5);
    expect(true, "delays return");
}

} // namespace

int main() {
    Checker expect;
    test_bgr2rgb(expect);
    test_data_lines(expect);
    test_registers(expect);
    test_initialization(expect);
    test_cursor(expect);
    test_points(expect);
    test_lines_and_pictures(expect);
    test_put_char(expect);
    test_pattern_and_clear(expect);
    test_board_controls(expect);
    return expect.failures() == 0 ? 0 : 1;
}
