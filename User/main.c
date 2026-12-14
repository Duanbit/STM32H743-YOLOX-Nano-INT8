/**
 ****************************************************************************************************
 * @file        main.c
 * @brief       OV2640 160x120 RGB565 -> ST7796 LCD live display via fast GPIO bit-bang
 ****************************************************************************************************
 */
#include "./SYSTEM/sys/sys.h"
#include "./SYSTEM/usart/usart.h"
#include "./SYSTEM/delay/delay.h"
#include "./BSP/LED/led.h"
#include "./BSP/MPU/mpu.h"
#include "./BSP/OV2640/ov2640.h"
#include "./BSP/DCMI/dcmi.h"
#include "ai_yolox.h"

ai_yolox_det_t g_ai_dets[10];
static int g_ai_det_count = 0;

#define LCD_CS_PIN    GPIO_PIN_7
#define LCD_WR_PIN    GPIO_PIN_5
#define LCD_RD_PIN    GPIO_PIN_4
#define LCD_RS_PIN    GPIO_PIN_3
#define LCD_RST_PIN   GPIO_PIN_8
#define LCD_BL_PIN    GPIO_PIN_1

#define CAM_W       160
#define CAM_H       120
#define CAM_PIXELS  (CAM_W * CAM_H)
#define SHIFT_X     (0)     /* no horizontal shift */
#define SHIFT_Y     (0)     /* no vertical shift */

uint8_t g_ov_mode = 0;
extern uint8_t g_ov_frame;
void jpeg_data_process(void) {}

__ALIGNED(32) uint16_t g_frame_buf[2][CAM_PIXELS];
volatile uint8_t g_frame_ready = 0;
volatile uint8_t g_frame_index = 0;
volatile uint32_t g_frames_displayed = 0;
volatile uint32_t g_capture_timeouts = 0;

void frame_dma_callback(void)
{
    if (g_frame_ready == 0)
    {
        g_frame_index = (DMA1_Stream1->CR & (1UL << 19)) ? 0 : 1;
        g_frame_ready = 1;
    }
}

static void gpio_init_all(void)
{
    GPIO_InitTypeDef g = {0};

    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_GPIOD_CLK_ENABLE();
    __HAL_RCC_GPIOE_CLK_ENABLE();

    g.Mode = GPIO_MODE_OUTPUT_PP;
    g.Pull = GPIO_NOPULL;
    g.Speed = GPIO_SPEED_FREQ_VERY_HIGH;

    g.Pin = GPIO_PIN_8;
    HAL_GPIO_Init(GPIOA, &g);          /* RST */
    g.Pin = GPIO_PIN_1;
    HAL_GPIO_Init(GPIOB, &g);          /* BL */

    g.Pin = GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_4 | GPIO_PIN_5 |
            GPIO_PIN_7 | GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10 |
            GPIO_PIN_14 | GPIO_PIN_15;
    HAL_GPIO_Init(GPIOD, &g);          /* D0,D1,D2,D3,D13,D14,D15 + CS/WR/RD */

    g.Pin = GPIO_PIN_3 | GPIO_PIN_7 | GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10 |
            GPIO_PIN_11 | GPIO_PIN_12 | GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15;
    HAL_GPIO_Init(GPIOE, &g);          /* RS + D4..D12 */

    HAL_GPIO_WritePin(GPIOD, LCD_CS_PIN, GPIO_PIN_SET);
    HAL_GPIO_WritePin(GPIOD, LCD_WR_PIN, GPIO_PIN_SET);
    HAL_GPIO_WritePin(GPIOD, LCD_RD_PIN, GPIO_PIN_SET);
    HAL_GPIO_WritePin(GPIOE, LCD_RS_PIN, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(GPIOB, LCD_BL_PIN, GPIO_PIN_SET);
}

#define CS_LOW      (1UL << (7 + 16))
#define CS_HIGH     (1UL << 7)
#define WR_LOW      (1UL << (5 + 16))
#define WR_HIGH     (1UL << 5)
#define RS_LOW_E    (1UL << (3 + 16))
#define RS_HIGH_E   (1UL << 3)

static uint32_t g_d_lo[256], g_e_lo[256], g_d_hi[256], g_e_hi[256];

static void lcd_build_tables(void)
{
    for (uint32_t v = 0; v < 256; v++)
    {
        uint32_t dset = 0, dclr = 0, eset = 0, eclr = 0;

        if (v & 0x01) dset |= 1UL << 14; else dclr |= 1UL << 14; /* D0  PD14 */
        if (v & 0x02) dset |= 1UL << 15; else dclr |= 1UL << 15; /* D1  PD15 */
        if (v & 0x04) dset |= 1UL << 0;  else dclr |= 1UL << 0;  /* D2  PD0  */
        if (v & 0x08) dset |= 1UL << 1;  else dclr |= 1UL << 1;  /* D3  PD1  */
        if (v & 0x10) eset |= 1UL << 7;  else eclr |= 1UL << 7;  /* D4  PE7  */
        if (v & 0x20) eset |= 1UL << 8;  else eclr |= 1UL << 8;  /* D5  PE8  */
        if (v & 0x40) eset |= 1UL << 9;  else eclr |= 1UL << 9;  /* D6  PE9  */
        if (v & 0x80) eset |= 1UL << 10; else eclr |= 1UL << 10; /* D7  PE10 */
        g_d_lo[v] = dset | (dclr << 16);
        g_e_lo[v] = eset | (eclr << 16);

        dset = dclr = eset = eclr = 0;
        if (v & 0x01) eset |= 1UL << 11; else eclr |= 1UL << 11; /* D8  PE11 */
        if (v & 0x02) eset |= 1UL << 12; else eclr |= 1UL << 12; /* D9  PE12 */
        if (v & 0x04) eset |= 1UL << 13; else eclr |= 1UL << 13; /* D10 PE13 */
        if (v & 0x08) eset |= 1UL << 14; else eclr |= 1UL << 14; /* D11 PE14 */
        if (v & 0x10) eset |= 1UL << 15; else eclr |= 1UL << 15; /* D12 PE15 */
        if (v & 0x20) dset |= 1UL << 8;  else dclr |= 1UL << 8;  /* D13 PD8  */
        if (v & 0x40) dset |= 1UL << 9;  else dclr |= 1UL << 9;  /* D14 PD9  */
        if (v & 0x80) dset |= 1UL << 10; else dclr |= 1UL << 10; /* D15 PD10 */
        g_d_hi[v] = dset | (dclr << 16);
        g_e_hi[v] = eset | (eclr << 16);
    }
}

static inline void lcd_set_bus(uint16_t d, uint8_t rs)
{
    uint32_t lo = d & 0xFF;
    uint32_t hi = d >> 8;
    GPIOD->BSRR = g_d_lo[lo] | g_d_hi[hi];
    GPIOE->BSRR = g_e_lo[lo] | g_e_hi[hi] | (rs ? RS_HIGH_E : RS_LOW_E);
}

static void lcd_cmd(uint16_t cmd)
{
    lcd_set_bus(cmd, 0);
    GPIOD->BSRR = CS_LOW;
    __NOP(); __NOP();
    GPIOD->BSRR = WR_LOW;
    for (volatile int i = 0; i < 6; i++) __NOP();
    GPIOD->BSRR = WR_HIGH | CS_HIGH;
    __NOP(); __NOP();
}

static void lcd_data(uint16_t data)
{
    lcd_set_bus(data, 1);
    GPIOD->BSRR = CS_LOW;
    __NOP(); __NOP();
    GPIOD->BSRR = WR_LOW;
    for (volatile int i = 0; i < 6; i++) __NOP();
    GPIOD->BSRR = WR_HIGH | CS_HIGH;
    __NOP(); __NOP();
}

static void lcd_reset(void)
{
    HAL_GPIO_WritePin(GPIOA, LCD_RST_PIN, GPIO_PIN_RESET);
    delay_ms(30);
    HAL_GPIO_WritePin(GPIOA, LCD_RST_PIN, GPIO_PIN_SET);
    delay_ms(120);
}

static void fill_screen(uint16_t color)
{
    lcd_cmd(0x2A);
    lcd_data(0); lcd_data(0); lcd_data(0x01); lcd_data(0x3F);
    lcd_cmd(0x2B);
    lcd_data(0); lcd_data(0); lcd_data(0x01); lcd_data(0xDF);
    lcd_cmd(0x2C);

    uint32_t lo = color & 0xFF;
    uint32_t hi = color >> 8;
    uint32_t d = g_d_lo[lo] | g_d_hi[hi];
    uint32_t e = g_e_lo[lo] | g_e_hi[hi] | RS_HIGH_E;

    GPIOD->BSRR = CS_LOW;
    for (uint32_t i = 0; i < 320UL * 480UL; i++)
    {
        GPIOD->BSRR = d;
        GPIOE->BSRR = e;
        GPIOD->BSRR = WR_LOW;
        __NOP(); __NOP(); __NOP(); __NOP(); __NOP(); __NOP();
        GPIOD->BSRR = WR_HIGH;
    }
    GPIOD->BSRR = CS_HIGH;
}



static void fill_rect_fast(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, uint16_t color)
{
    lcd_cmd(0x2A);
    lcd_data(x0 >> 8); lcd_data(x0 & 0xFF);
    lcd_data(x1 >> 8); lcd_data(x1 & 0xFF);
    lcd_cmd(0x2B);
    lcd_data(y0 >> 8); lcd_data(y0 & 0xFF);
    lcd_data(y1 >> 8); lcd_data(y1 & 0xFF);
    lcd_cmd(0x2C);

    uint32_t lo = color & 0xFF;
    uint32_t hi = color >> 8;
    uint32_t d = g_d_lo[lo] | g_d_hi[hi];
    uint32_t e = g_e_lo[lo] | g_e_hi[hi] | RS_HIGH_E;
    uint32_t n = (uint32_t)(x1 - x0 + 1) * (y1 - y0 + 1);

    GPIOD->BSRR = CS_LOW;
    for (uint32_t i = 0; i < n; i++)
    {
        GPIOD->BSRR = d;
        GPIOE->BSRR = e;
        GPIOD->BSRR = WR_LOW;
        __NOP(); __NOP(); __NOP(); __NOP();
        GPIOD->BSRR = WR_HIGH;
    }
    GPIOD->BSRR = CS_HIGH;
}

static void draw_overlay(void)
{
    /* white border around the 320x240 camera area */
    fill_rect_fast(0, 116, 319, 119, 0xFFFF);
    fill_rect_fast(0, 360, 319, 363, 0xFFFF);
    fill_rect_fast(0, 120, 1, 359, 0xFFFF);
    fill_rect_fast(318, 120, 319, 359, 0xFFFF);

    /* red center crosshair */
    fill_rect_fast(150, 239, 170, 240, 0xF800);
    fill_rect_fast(159, 230, 160, 250, 0xF800);
}


static const uint8_t s_font5x7[][7] = {
    { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, /* SP */
    { 0x19, 0x1B, 0x04, 0x04, 0x04, 0x19, 0x19 }, /* % */
    { 0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E }, /* 0 */
    { 0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x04 }, /* 1 */
    { 0x0E, 0x11, 0x01, 0x06, 0x08, 0x10, 0x1F }, /* 2 */
    { 0x0E, 0x11, 0x01, 0x06, 0x01, 0x11, 0x0E }, /* 3 */
    { 0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02 }, /* 4 */
    { 0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E }, /* 5 */
    { 0x06, 0x09, 0x11, 0x1F, 0x11, 0x11, 0x0E }, /* 6 */
    { 0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x10 }, /* 7 */
    { 0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E }, /* 8 */
    { 0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C }, /* 9 */
    { 0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x0E }, /* A */
    { 0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E }, /* B */
    { 0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E }, /* C */
    { 0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E }, /* D */
    { 0x1F, 0x10, 0x1E, 0x10, 0x10, 0x10, 0x1F }, /* E */
    { 0x1F, 0x10, 0x1E, 0x10, 0x10, 0x10, 0x10 }, /* F */
    { 0x0E, 0x11, 0x10, 0x10, 0x13, 0x11, 0x0E }, /* G */
    { 0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11 }, /* H */
    { 0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E }, /* I */
    { 0x04, 0x04, 0x04, 0x04, 0x04, 0x14, 0x0E }, /* J */
    { 0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11 }, /* K */
    { 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F }, /* L */
    { 0x11, 0x1B, 0x15, 0x15, 0x15, 0x1B, 0x11 }, /* M */
    { 0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11 }, /* N */
    { 0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E }, /* O */
    { 0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10 }, /* P */
    { 0x0E, 0x11, 0x11, 0x11, 0x15, 0x13, 0x0E }, /* Q */
    { 0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11 }, /* R */
    { 0x0E, 0x11, 0x10, 0x07, 0x01, 0x11, 0x0E }, /* S */
    { 0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04 }, /* T */
    { 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E }, /* U */
    { 0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04 }, /* V */
    { 0x11, 0x11, 0x15, 0x15, 0x15, 0x11, 0x11 }, /* W */
    { 0x11, 0x12, 0x04, 0x08, 0x04, 0x12, 0x11 }, /* X */
    { 0x11, 0x11, 0x0A, 0x04, 0x04, 0x0A, 0x11 }, /* Y */
    { 0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F }, /* Z */
};


static int font5x7_index(char c)
{
    if (c == ' ') return 0;
    if (c == '%') return 1;
    if (c >= '0' && c <= '9') return 2 + (c - '0');
    if (c >= 'A' && c <= 'Z') return 12 + (c - 'A');
    if (c >= 'a' && c <= 'z') return 12 + (c - 'a');
    return 0;
}

static void lcd_draw_char_5x7_mirror(int x, int y, char c, uint16_t color)
{
    int idx = font5x7_index(c);
    for (int row = 0; row < 7; row++)
    {
        uint8_t bits = s_font5x7[idx][row];
        for (int col = 0; col < 5; col++)
        {
            if (bits & (1u << (4 - col)))
            {
                int xp = x + (4 - col) * 2;
                fill_rect_fast(xp, y + row * 2, xp + 1, y + row * 2 + 1, color);
            }
        }
    }
}

/* x_right is the physical-left edge in LCD coordinates (x grows right-to-left on this panel). */
static void lcd_draw_label_5x7_mirror(int x_right, int y, const char *str, uint16_t fg, uint16_t bg)
{
    int len = 0;
    while (str[len] && len < 14) len++;
    int w = len * 12 + 4;
    int h = 18;

    int bg_min = x_right - w;
    if (bg_min < 2) bg_min = 2;
    if (x_right > 317) x_right = 317;
    fill_rect_fast(bg_min, y, x_right, y + h, bg);

    for (int i = 0; i < len; i++)
    {
        int x = bg_min + 2 + (len - 1 - i) * 12;
        lcd_draw_char_5x7_mirror(x, y + 2, str[i], fg);
    }
}

static void draw_ai_boxes(const ai_yolox_det_t *dets, int n)
{
    for (int i = 0; i < n; i++)
    {
        int x0 = dets[i].x0;
        int y0 = dets[i].y0;
        int x1 = dets[i].x1;
        int y1 = dets[i].y1;

        if (x0 < 0) x0 = 0;
        if (y0 < 120) y0 = 120;
        if (x1 > 319) x1 = 319;
        if (y1 > 359) y1 = 359;

        /* inset so a full-frame box remains visible inside the white border */
        x0 += 3; y0 += 3; x1 -= 3; y1 -= 3;
        if (x0 < 2) x0 = 2;
        if (y0 < 122) y0 = 122;
        if (x1 > 317) x1 = 317;
        if (y1 > 357) y1 = 357;
        if (x1 <= x0 || y1 <= y0) continue;

        /* 2-pixel green rectangle */
        fill_rect_fast(x0, y0, x1, y0 + 1, 0x07E0);
        fill_rect_fast(x0, y1 - 1, x1, y1, 0x07E0);
        fill_rect_fast(x0, y0, x0 + 1, y1, 0x07E0);
        fill_rect_fast(x1 - 1, y0, x1, y1, 0x07E0);

        const char *name = ai_yolox_class_name(dets[i].cls);
        char label[20];
        int j = 0;
        while (name[j] && j < 12) { label[j] = name[j]; j++; }
        label[j++] = ' ';
        int sc = (int)(dets[i].score * 100.0f);
        if (sc > 99) sc = 99;
        if (sc >= 10) { label[j++] = (char)('0' + sc / 10); }
        label[j++] = (char)('0' + sc % 10);
        label[j++] = '%';
        label[j] = 0;

        lcd_draw_label_5x7_mirror(x1 - 2, y0 + 2, label, 0xFFFF, 0x0000);
    }
}

static void st7796_init(void)
{
    lcd_cmd(0x11);
    delay_ms(120);
    lcd_cmd(0x36);
    lcd_data(0x48);
    lcd_cmd(0x3A);
    lcd_data(0x55);
    lcd_cmd(0xF0);
    lcd_data(0xC3);
    lcd_cmd(0xF0);
    lcd_data(0x96);
    lcd_cmd(0xB4);
    lcd_data(0x01);
    lcd_cmd(0xB6);
    lcd_data(0x0A);
    lcd_data(0xA2);
    lcd_cmd(0xB7);
    lcd_data(0xC6);
    lcd_cmd(0xB9);
    lcd_data(0x02);
    lcd_data(0xE0);
    lcd_cmd(0xC0);
    lcd_data(0x80);
    lcd_data(0x16);
    lcd_cmd(0xC1);
    lcd_data(0x19);
    lcd_cmd(0xC2);
    lcd_data(0xA7);
    lcd_cmd(0xC5);
    lcd_data(0x16);
    lcd_cmd(0xE8);
    lcd_data(0x40);
    lcd_data(0x8A);
    lcd_data(0x00);
    lcd_data(0x00);
    lcd_data(0x29);
    lcd_data(0x19);
    lcd_data(0xA5);
    lcd_data(0x33);
    lcd_cmd(0xE0);
    lcd_data(0xF0);
    lcd_data(0x07);
    lcd_data(0x0D);
    lcd_data(0x04);
    lcd_data(0x05);
    lcd_data(0x14);
    lcd_data(0x36);
    lcd_data(0x54);
    lcd_data(0x4C);
    lcd_data(0x38);
    lcd_data(0x13);
    lcd_data(0x14);
    lcd_data(0x2E);
    lcd_data(0x34);
    lcd_cmd(0xE1);
    lcd_data(0xF0);
    lcd_data(0x10);
    lcd_data(0x14);
    lcd_data(0x0E);
    lcd_data(0x0C);
    lcd_data(0x08);
    lcd_data(0x35);
    lcd_data(0x44);
    lcd_data(0x4C);
    lcd_data(0x26);
    lcd_data(0x10);
    lcd_data(0x12);
    lcd_data(0x2C);
    lcd_data(0x32);
    lcd_cmd(0xF0);
    lcd_data(0x3C);
    lcd_cmd(0xF0);
    lcd_data(0x69);
    delay_ms(120);
    lcd_cmd(0x21);
    lcd_cmd(0x29);
    lcd_cmd(0x1100);
    lcd_cmd(0x2900);


}

static int camera_capture(void)
{
    uint32_t timeout = 0;
    g_frame_ready = 0;
    dcmi_dma_init((uint32_t)g_frame_buf[0],
                  (uint32_t)g_frame_buf[1],
                  CAM_PIXELS,
                  DMA_MDATAALIGN_HALFWORD,
                  DMA_MINC_ENABLE);
    dcmi_start();

    while (g_frame_ready == 0 && timeout < 500)
    {
        delay_ms(1);
        timeout++;
    }
    dcmi_stop();
    if (g_frame_ready == 0)
    {
        g_capture_timeouts++;
        return 0;
    }
    return 1;
}

static void display_camera_frame(const uint16_t *frame)
{
    /* 320x240 centered: y=120..359 */
    lcd_cmd(0x2A);
    lcd_data(0); lcd_data(0); lcd_data(0x01); lcd_data(0x3F); /* x 0..319 */
    lcd_cmd(0x2B);
    lcd_data(0); lcd_data(120); lcd_data(0x01); lcd_data(0x67); /* y 120..359 */
    lcd_cmd(0x2C);

    GPIOD->BSRR = CS_LOW;
    for (uint32_t y = 0; y < CAM_H; y++)
    {
        /* horizontal mirror + source offset (move image left/up) */
        int sy = (int)y + SHIFT_Y;
        const uint16_t *row = (sy >= 0 && sy < CAM_H) ? &frame[sy * CAM_W] : 0;
        for (uint32_t ry = 0; ry < 2; ry++)
        {
            for (uint32_t x = 0; x < CAM_W; x++)
            {
                int sx = (int)(CAM_W - 1 - x) + SHIFT_X;
                uint16_t c = (row && sx >= 0 && sx < CAM_W) ? row[sx] : 0x0000;
                uint32_t lo = c & 0xFF;
                uint32_t hi = c >> 8;
                uint32_t d = g_d_lo[lo] | g_d_hi[hi];
                uint32_t e = g_e_lo[lo] | g_e_hi[hi] | RS_HIGH_E;

                GPIOD->BSRR = d;
                GPIOE->BSRR = e;
                GPIOD->BSRR = WR_LOW;
                __NOP(); __NOP(); __NOP(); __NOP();
                GPIOD->BSRR = WR_HIGH;

                GPIOD->BSRR = d;
                GPIOE->BSRR = e;
                GPIOD->BSRR = WR_LOW;
                __NOP(); __NOP(); __NOP(); __NOP();
                GPIOD->BSRR = WR_HIGH;
            }
        }
    }
    GPIOD->BSRR = CS_HIGH;
    draw_overlay();
}

int main(void)
{
    sys_cache_enable();
    HAL_Init();
    sys_stm32_clock_init(160, 5, 2, 4);
    delay_init(400);
    usart_init(115200);
    led_init();
    mpu_memory_protection();

    gpio_init_all();
    lcd_build_tables();
    lcd_reset();
    st7796_init();
    fill_screen(0x0000);   /* black background */

    if (ov2640_init())
    {
        while (1) { LED0_TOGGLE(); delay_ms(200); }
    }
    ov2640_rgb565_mode();
    ov2640_outsize_set(CAM_W, CAM_H);
    dcmi_init();
    dcmi_rx_callback = frame_dma_callback;

    while (1)
    {
        if (camera_capture())
        {
            display_camera_frame(g_frame_buf[g_frame_index]);
            if (g_ai_det_count > 0)
            {
                draw_ai_boxes(g_ai_dets, g_ai_det_count);
            }
            g_frames_displayed++;
            LED0_TOGGLE();

            /* AI is slow (~1.87 s); run it only every 20 frames so live display stays responsive. */
            if ((g_frames_displayed % 20U) == 0U)
            {
                g_ai_det_count = ai_yolox_detect_frame(g_frame_buf[g_frame_index], g_ai_dets, 10);
            }
        }
    }
}


