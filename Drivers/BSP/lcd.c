/**
 ******************************************************************************
 * @file    lcd.c
 * @brief   RGB LCD BSP 驱动（800×480, RGB565, SDRAM 帧缓冲）
 *          移植自反客科技 lcd_rgb.c，精简为核心绘图功能
 ******************************************************************************
 */
#include "lcd.h"
#include "ltdc.h" /* hltdc */
#include "main.h"
/* =========================================================================
 * 内部辅助宏
 * ======================================================================= */

/* 帧缓冲像素地址（uint16_t 指针） */
#define LCD_FB_PTR(x, y) \
    ((uint16_t *)(LCD_FB_ADDR + ((uint32_t)(y) * LCD_WIDTH + (x)) * LCD_BPP))

/* 坐标越界检查 */
#define LCD_CLAMP_X(x)    \
    if ((x) >= LCD_WIDTH) \
    return
#define LCD_CLAMP_Y(y)     \
    if ((y) >= LCD_HEIGHT) \
    return

/* =========================================================================
 * 背光引脚（与 lcd_rgb.c 保持一致，按实际硬件修改）
 * ======================================================================= */


/* =========================================================================
 * 公共 API
 * ======================================================================= */

/**
 * @brief  LCD 初始化
 *         LTDC 硬件由 MX_LTDC_Init() 负责，此处仅初始化背光并清屏
 */
void LCD_Init(void)
{

    /* 清屏为黑色 */
    LCD_Clear(LCD_COLOR_BLACK);

    /* 开启背光 */
    LCD_BacklightOn();
}

/**
 * @brief  开启背光
 */
void LCD_BacklightOn(void)
{
    HAL_GPIO_WritePin(LCD_BL_GPIO_Port, LCD_BL_Pin, GPIO_PIN_SET);
}

/**
 * @brief  关闭背光
 */
void LCD_BacklightOff(void)
{
    HAL_GPIO_WritePin(LCD_BL_GPIO_Port, LCD_BL_Pin, GPIO_PIN_RESET);
}

/* =========================================================================
 * 绘图
 * ======================================================================= */

/**
 * @brief  全屏填充单色（使用 DMA2D 寄存器操作加速）
 */
void LCD_Clear(uint16_t color)
{
    /* DMA2D 寄存器到存储器（纯色填充） */
    DMA2D->CR = DMA2D_R2M;                       /* 寄存器到存储器模式 */
    DMA2D->OCOLR = color;                        /* 输出颜色           */
    DMA2D->OPFCCR = DMA2D_OUTPUT_RGB565;         /* 输出格式           */
    DMA2D->OOR = 0;                              /* 无行偏移           */
    DMA2D->OMAR = LCD_FB_ADDR;                   /* 目标地址           */
    DMA2D->NLR = (LCD_WIDTH << 16) | LCD_HEIGHT; /* 宽×高              */
    DMA2D->CR |= DMA2D_CR_START;
    while (DMA2D->CR & DMA2D_CR_START)
        ; /* 等待完成           */
}

/**
 * @brief  画单个像素
 */
void LCD_DrawPixel(uint16_t x, uint16_t y, uint16_t color)
{
    LCD_CLAMP_X(x);
    LCD_CLAMP_Y(y);
    *LCD_FB_PTR(x, y) = color;
}

/**
 * @brief  读取像素颜色
 */
uint16_t LCD_ReadPixel(uint16_t x, uint16_t y)
{
    if (x >= LCD_WIDTH || y >= LCD_HEIGHT)
        return 0;
    return *LCD_FB_PTR(x, y);
}

/**
 * @brief  矩形区域填充（使用 DMA2D 加速）
 * @param  x0,y0  左上角坐标
 * @param  x1,y1  右下角坐标（包含）
 */
void LCD_Fill(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, uint16_t color)
{
    if (x0 >= LCD_WIDTH || y0 >= LCD_HEIGHT)
        return;
    if (x1 >= LCD_WIDTH)
        x1 = LCD_WIDTH - 1;
    if (y1 >= LCD_HEIGHT)
        y1 = LCD_HEIGHT - 1;
    if (x0 > x1 || y0 > y1)
        return;

    uint16_t w = x1 - x0 + 1;
    uint16_t h = y1 - y0 + 1;

    DMA2D->CR = DMA2D_R2M;
    DMA2D->OCOLR = color;
    DMA2D->OPFCCR = DMA2D_OUTPUT_RGB565;
    DMA2D->OOR = LCD_WIDTH - w;
    DMA2D->OMAR = LCD_FB_ADDR + ((uint32_t)y0 * LCD_WIDTH + x0) * LCD_BPP;
    DMA2D->NLR = ((uint32_t)w << 16) | h;
    DMA2D->CR |= DMA2D_CR_START;
    while (DMA2D->CR & DMA2D_CR_START)
        ;
}

/**
 * @brief  Bresenham 直线
 */
void LCD_DrawLine(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, uint16_t color)
{
    int16_t dx = (int16_t)(x1 > x0 ? x1 - x0 : x0 - x1);
    int16_t dy = -(int16_t)(y1 > y0 ? y1 - y0 : y0 - y1);
    int16_t sx = (x0 < x1) ? 1 : -1;
    int16_t sy = (y0 < y1) ? 1 : -1;
    int16_t err = dx + dy;

    while (1)
    {
        LCD_DrawPixel(x0, y0, color);
        if (x0 == x1 && y0 == y1)
            break;
        int16_t e2 = 2 * err;
        if (e2 >= dy)
        {
            err += dy;
            x0 = (uint16_t)((int16_t)x0 + sx);
        }
        if (e2 <= dx)
        {
            err += dx;
            y0 = (uint16_t)((int16_t)y0 + sy);
        }
    }
}

/**
 * @brief  空心矩形
 * @param  x,y  左上角坐标
 * @param  w,h  宽高（像素）
 */
void LCD_DrawRect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color)
{
    uint16_t x1 = x + w - 1;
    uint16_t y1 = y + h - 1;
    LCD_DrawLine(x, y, x1, y, color);   /* 上 */
    LCD_DrawLine(x, y1, x1, y1, color); /* 下 */
    LCD_DrawLine(x, y, x, y1, color);   /* 左 */
    LCD_DrawLine(x1, y, x1, y1, color); /* 右 */
}

/**
 * @brief  空心圆（中点圆算法）
 * @param  cx,cy  圆心坐标
 * @param  r      半径
 */
void LCD_DrawCircle(uint16_t cx, uint16_t cy, uint16_t r, uint16_t color)
{
    int16_t x = 0, y = (int16_t)r;
    int16_t d = 3 - 2 * (int16_t)r;

    while (x <= y)
    {
        LCD_DrawPixel((uint16_t)(cx + x), (uint16_t)(cy + y), color);
        LCD_DrawPixel((uint16_t)(cx - x), (uint16_t)(cy + y), color);
        LCD_DrawPixel((uint16_t)(cx + x), (uint16_t)(cy - y), color);
        LCD_DrawPixel((uint16_t)(cx - x), (uint16_t)(cy - y), color);
        LCD_DrawPixel((uint16_t)(cx + y), (uint16_t)(cy + x), color);
        LCD_DrawPixel((uint16_t)(cx - y), (uint16_t)(cy + x), color);
        LCD_DrawPixel((uint16_t)(cx + y), (uint16_t)(cy - x), color);
        LCD_DrawPixel((uint16_t)(cx - y), (uint16_t)(cy - x), color);
        if (d < 0)
            d += 4 * x + 6;
        else
        {
            d += 4 * (x - y) + 10;
            y--;
        }
        x++;
    }
}

/**
 * @brief  使用 DMA2D 将外部缓冲区（RGB565）复制到帧缓冲指定区域
 * @param  x,y   目标左上角坐标
 * @param  w,h   区域宽高
 * @param  buf   源数据指针（RGB565 格式）
 */
void LCD_CopyBuffer(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t *buf)
{
    DMA2D->CR = DMA2D_M2M;               /* 存储器到存储器     */
    DMA2D->FGPFCCR = DMA2D_INPUT_RGB565; /* 前景（源）格式     */
    DMA2D->FGOR = 0;                     /* 源行偏移           */
    DMA2D->OPFCCR = DMA2D_OUTPUT_RGB565; /* 输出格式           */
    DMA2D->OOR = LCD_WIDTH - w;          /* 目标行偏移         */
    DMA2D->FGMAR = (uint32_t)buf;        /* 源地址             */
    DMA2D->OMAR = LCD_FB_ADDR + ((uint32_t)y * LCD_WIDTH + x) * LCD_BPP;
    DMA2D->NLR = ((uint32_t)w << 16) | h;
    DMA2D->CR |= DMA2D_CR_START;
    while (DMA2D->CR & DMA2D_CR_START)
        ; /* 等待完成           */
}
