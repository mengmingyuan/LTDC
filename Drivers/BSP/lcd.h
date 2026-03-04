/**
 ******************************************************************************
 * @file    lcd.h
 * @brief   RGB LCD BSP 驱动头文件（800×480, RGB565, SDRAM 帧缓冲）
 ******************************************************************************
 */
#ifndef __LCD_H
#define __LCD_H

#ifdef __cplusplus
extern "C"
{
#endif

#include "main.h"
#include "fmc.h" /* SDRAM_BANK_ADDR */

/* -------------------------------------------------------------------------
 * 屏幕基本参数
 * -----------------------------------------------------------------------*/
#define LCD_WIDTH 800
#define LCD_HEIGHT 480
#define LCD_PIXEL_FORMAT LTDC_PIXEL_FORMAT_RGB565
#define LCD_BPP 2                                      /* Bytes Per Pixel */
#define LCD_FB_ADDR SDRAM_BANK_ADDR                    /* 帧缓冲起始地址  */
#define LCD_FB_SIZE (LCD_WIDTH * LCD_HEIGHT * LCD_BPP) /* 768 KB      */

/* -------------------------------------------------------------------------
 * 常用颜色（RGB565）
 * -----------------------------------------------------------------------*/
#define LCD_COLOR_BLACK 0x0000
#define LCD_COLOR_WHITE 0xFFFF
#define LCD_COLOR_RED 0xF800
#define LCD_COLOR_GREEN 0x07E0
#define LCD_COLOR_BLUE 0x001F
#define LCD_COLOR_YELLOW 0xFFE0
#define LCD_COLOR_CYAN 0x07FF
#define LCD_COLOR_MAGENTA 0xF81F
#define LCD_COLOR_GRAY 0x8410
#define LCD_COLOR_ORANGE 0xFD20

/* RGB888 转 RGB565 宏 */
#define RGB565(r, g, b) ((uint16_t)(((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | (((b) & 0xF8) >> 3))

    /* -------------------------------------------------------------------------
     * 函数声明
     * -----------------------------------------------------------------------*/

    /* 基础 */
    void LCD_Init(void);
    void LCD_BacklightOn(void);
    void LCD_BacklightOff(void);

    /* 绘图 */
    void LCD_Clear(uint16_t color);
    void LCD_DrawPixel(uint16_t x, uint16_t y, uint16_t color);
    uint16_t LCD_ReadPixel(uint16_t x, uint16_t y);
    void LCD_Fill(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, uint16_t color);
    void LCD_DrawLine(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, uint16_t color);
    void LCD_DrawRect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color);
    void LCD_DrawCircle(uint16_t cx, uint16_t cy, uint16_t r, uint16_t color);

    /* DMA2D 批量刷新 */
    void LCD_CopyBuffer(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t *buf);

#ifdef __cplusplus
}
#endif

#endif /* __LCD_H */
