/***
	************************************************************************************************************************************************************************************************
	*	@file  	lcd_rgb.c
	*	@version V1.1
	*  @date    2020-10-13
	*	@author  反客科技
	*	@brief   驱动RGB显示屏进行显示	
   **********************************************************************************************************************************************************************************************
   *  @description
	*
	*	实验平台：反客STM32F429BIT6核心板(型号：FK429M1) + 800*480分辨率的RGB屏幕
	*	淘宝地址：https://shop212360197.taobao.com
	*	QQ交流群：536665479
	*
>>>>> V1.1 版本变更说明：
	*
	*	1. 增加汉字显示函数，基于小字库(只取模用到的汉字)，存储在单片机片内flash，
	*	2. 增加简单的图片显示函数，图片数据存储在单片机片内flash，这种方式只适用于单色图片
	*	3.	增加对 ARGB4444 的支持
	*	4. 刷屏时，不再开辟新的显存作为缓冲，而是改为判断寄存器，等待 垂直数据使能显示状态，有效避免刷屏时带来的撕裂
	*	5. 完善各个函数的注释，进一步简化程序
	*	6. 将多款800*480分辨率的屏幕整合到一起
	*
>>>>> 重要说明：
	*
	*	1. FK429M1 核心板 使用的是外部SDRAM作为显存，起始地址0xD0000000, SDRAM 大小为16M字节
	*	2. 不管是单层显示还是双层显示，都不能超过 SDRAM 的大小
	*	3. 在刚下载完程序时，屏幕有轻微抖动和闪烁属于正常现象，等待片刻或者重新上电即可恢复正常
	* 	4. LTDC时钟在 lcd_rgb.h 文件里的宏 LCD_CLK 设置，配置为33MHz，即刷新率在60帧左右，过高或者过低都会造成闪烁	
	*
>>>>> 其他说明：
	*
	*	1. 中文字库使用的是小字库，即用到了对应的汉字再去取模，用户可以根据需求自行增添或删减
	*	2. 各个函数的功能和使用可以参考函数的说明以及 lcd_test.c 文件里的测试函数
	*
	*********************************************************************************************************************************************************************************************FANKE*****
***/

#include "lcd_rgb.h"

LTDC_HandleTypeDef hltdc;		// LTDC_HandleTypeDef 结构体变量
DMA2D_HandleTypeDef hdma2d;	// DMA2D句柄


//LCD相关参数结构体
struct	
{
	uint32_t Color; 				//	LCD当前画笔颜色
	uint32_t BackColor;			//	背景色
	uint32_t ColorMode;			//	颜色格式
	uint32_t LayerMemoryAdd;	//	层显存地址
	uint8_t  BytesPerPixel;		//	每个像素所占字节数	
	uint8_t  Layer; 				//	当前层
	uint8_t  Direction;			//	显示方向
	uint8_t  ShowNum_Mode;		// 设置变量显示时多余位补0还是补空格
}LCD;

/*************************************************************************************************
*	函 数 名:	LCD_PanelModify
*	入口参数:	无
*	返 回 值:	无
*	函数功能:	旧面板识别修改，此函数只对旧款5寸屏有用，也就是 RGB050M1  V1.0的版本
*	说    明:	因为旧款5寸屏面板只引出了18位的接口，所以需要相应的把低2位的数据脚输出低电平,
*					其它屏幕无需理会
*************************************************************************************************/

void	LCD_PanelModify(void)
{
	GPIO_InitTypeDef GPIO_InitStruct;	

	GPIO_InitStruct.Mode 	= GPIO_MODE_OUTPUT_PP;				//	输出模式
	GPIO_InitStruct.Pull 	= GPIO_NOPULL;							//	无上下拉
	GPIO_InitStruct.Speed 	= GPIO_SPEED_FREQ_LOW;				// 速度等级2M
	
	GPIO_InitStruct.Pin 		= LTDC_R0_PIN; 			//	R0
	HAL_GPIO_Init(LTDC_R0_PORT, &GPIO_InitStruct);		
	
	GPIO_InitStruct.Pin 		= LTDC_R1_PIN; 			//	R1
	HAL_GPIO_Init(LTDC_R1_PORT, &GPIO_InitStruct);		
	
	GPIO_InitStruct.Pin 		= LTDC_G0_PIN; 			//	G0
	HAL_GPIO_Init(LTDC_G0_PORT, &GPIO_InitStruct);		
	
	GPIO_InitStruct.Pin 		= LTDC_G1_PIN; 			//	G1
	HAL_GPIO_Init(LTDC_G1_PORT, &GPIO_InitStruct);	
	
	GPIO_InitStruct.Pin 		= LTDC_B0_PIN; 			//	B0
	HAL_GPIO_Init(LTDC_B0_PORT, &GPIO_InitStruct);		

	GPIO_InitStruct.Pin 		= LTDC_B1_PIN; 			//	B1
	HAL_GPIO_Init(LTDC_B1_PORT, &GPIO_InitStruct);			
	
	// 旧款5寸屏只引出了18位的接口，其余数据脚是接地的
	// 因此需要将LTDC对应的低2位数据脚输出低电平
	
	HAL_GPIO_WritePin(LTDC_R0_PORT, LTDC_R0_PIN, GPIO_PIN_RESET);	
	HAL_GPIO_WritePin(LTDC_R1_PORT, LTDC_R1_PIN, GPIO_PIN_RESET);	
	HAL_GPIO_WritePin(LTDC_G0_PORT, LTDC_G0_PIN, GPIO_PIN_RESET);	
	HAL_GPIO_WritePin(LTDC_G1_PORT, LTDC_G1_PIN, GPIO_PIN_RESET);	
	HAL_GPIO_WritePin(LTDC_B0_PORT, LTDC_B0_PIN, GPIO_PIN_RESET);	
	HAL_GPIO_WritePin(LTDC_B1_PORT, LTDC_B1_PIN, GPIO_PIN_RESET);	
			
}


/*************************************************************************************************
*	函 数 名:	HAL_LTDC_MspInit
*	入口参数:	无
*	返 回 值:	无
*	函数功能:	初始化LTDC引脚的IO口
*	说    明:	无	
*************************************************************************************************/

void HAL_LTDC_MspInit(LTDC_HandleTypeDef* hltdc)
{ 
   uint8_t Modify_Flag = 0;	// 面板识别改标志位
	
	GPIO_InitTypeDef GPIO_InitStruct = {0};
	if(hltdc->Instance==LTDC)
	{
		__HAL_RCC_LTDC_CLK_ENABLE();	// 开启LTDC时钟

		GPIO_LTDC_Black_CLK_ENABLE;	// 开启背光引脚端口时钟
		__HAL_RCC_GPIOI_CLK_ENABLE();
		__HAL_RCC_GPIOJ_CLK_ENABLE();
		__HAL_RCC_GPIOK_CLK_ENABLE();
		
		 /**LTDC GPIO Configuration    
		 PI12     ------> LTDC_HSYNC
		 PI13     ------> LTDC_VSYNC
		 PI14     ------> LTDC_CLK
		 PK7      ------> LTDC_DE 
			
		 PI15    ------> LTDC_R0		 PJ7     ------> LTDC_G0		    PJ12     ------> LTDC_B0
		 PJ0     ------> LTDC_R1       PJ8     ------> LTDC_G1          PJ13     ------> LTDC_B1
		 PJ1     ------> LTDC_R2       PJ9     ------> LTDC_G2          PJ14     ------> LTDC_B2
		 PJ2     ------> LTDC_R3       PJ10    ------> LTDC_G3          PJ15     ------> LTDC_B3
		 PJ3     ------> LTDC_R4       PJ11    ------> LTDC_G4          PK3      ------> LTDC_B4
		 PJ4     ------> LTDC_R5       PK0     ------> LTDC_G5          PK4      ------> LTDC_B5
		 PJ5     ------> LTDC_R6       PK1     ------> LTDC_G6          PK5      ------> LTDC_B6
		 PJ6     ------> LTDC_R7       PK2     ------> LTDC_G7          PK6      ------> LTDC_B7

		*******/
	
/*----------------------------旧面板识别---------------------------------*/
	

		GPIO_InitStruct.Mode 	= GPIO_MODE_INPUT;		//	输入模式
		GPIO_InitStruct.Pull 	= GPIO_NOPULL;				//	不上下拉
		
		GPIO_InitStruct.Pin 		= LTDC_R0_PIN; 			//	R0
		HAL_GPIO_Init(LTDC_R0_PORT, &GPIO_InitStruct);		

		GPIO_InitStruct.Pin 		= LTDC_G0_PIN; 			//	G0
		HAL_GPIO_Init(LTDC_G0_PORT, &GPIO_InitStruct);		

		GPIO_InitStruct.Pin 		= LTDC_B0_PIN; 			//	B0
		HAL_GPIO_Init(LTDC_B0_PORT, &GPIO_InitStruct);		


		// 旧面板识别修改，此处只对旧款5寸屏有用，也就是 RGB050M1  V1.0的版本
		// 旧款5寸屏只引出了18位的接口，低2位数据脚直接接地，如果对应的引脚为低电平则可以确定接入的是旧款5寸屏
		// 其它面板无需理会此处，用户移植的时候可以直接删掉
		if(   (HAL_GPIO_ReadPin(LTDC_R0_PORT,LTDC_R0_PIN) == 0) \
			&& (HAL_GPIO_ReadPin(LTDC_G0_PORT,LTDC_G0_PIN) == 0) \
			&& (HAL_GPIO_ReadPin(LTDC_B0_PORT,LTDC_B0_PIN) == 0) )	
		{

			Modify_Flag	= 1;	// 如果检测到了旧款5寸屏，则置位标志位	
		}

/*-----------------------------------------------------------------------*/

	
		GPIO_InitStruct.Pin = GPIO_PIN_12|GPIO_PIN_13|GPIO_PIN_14|GPIO_PIN_15;
		GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
		GPIO_InitStruct.Pull = GPIO_PULLUP;
		GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
		GPIO_InitStruct.Alternate = GPIO_AF14_LTDC;
		HAL_GPIO_Init(GPIOI, &GPIO_InitStruct);

		GPIO_InitStruct.Pin = GPIO_PIN_0|GPIO_PIN_1|GPIO_PIN_2|GPIO_PIN_3 
								  |GPIO_PIN_4|GPIO_PIN_5|GPIO_PIN_6|GPIO_PIN_7 
								  |GPIO_PIN_8|GPIO_PIN_9|GPIO_PIN_10|GPIO_PIN_11 
								  |GPIO_PIN_12|GPIO_PIN_13|GPIO_PIN_14|GPIO_PIN_15;
		GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
		GPIO_InitStruct.Pull = GPIO_PULLUP;
		GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
		GPIO_InitStruct.Alternate = GPIO_AF14_LTDC;
		HAL_GPIO_Init(GPIOJ, &GPIO_InitStruct);

		GPIO_InitStruct.Pin = GPIO_PIN_0|GPIO_PIN_1|GPIO_PIN_2|GPIO_PIN_3 
								  |GPIO_PIN_4|GPIO_PIN_5|GPIO_PIN_6|GPIO_PIN_7;
		GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
		GPIO_InitStruct.Pull = GPIO_PULLUP;
		GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
		GPIO_InitStruct.Alternate = GPIO_AF14_LTDC;
		HAL_GPIO_Init(GPIOK, &GPIO_InitStruct);


		// 背光引脚
		GPIO_InitStruct.Pin 		= LTDC_Black_PIN;
		GPIO_InitStruct.Mode 	= GPIO_MODE_OUTPUT_PP;
		GPIO_InitStruct.Pull 	= GPIO_PULLUP;
		GPIO_InitStruct.Speed 	= GPIO_SPEED_FREQ_LOW;
		HAL_GPIO_Init(LTDC_Black_PORT, &GPIO_InitStruct);

		HAL_GPIO_WritePin(LTDC_Black_PORT, LTDC_Black_PIN, GPIO_PIN_RESET);	// 先关闭背光引脚，初始化之后再开启
	}

// 旧面板识别修改，此处只对旧款5寸屏有用，也就是 RGB050M1  V1.0的版本
// 旧款5寸屏只引出了18位的接口，低2位数据脚直接接地，如果对应的引脚为低电平则可以确定接入的是旧款5寸屏
// 其它面板无需理会此处，用户移植的时候可以直接删掉
	if( Modify_Flag == 1 )
	{
		LCD_PanelModify();	// 将对应的低2位引脚输出低电平，否则单片机功耗会很高
	}

}


/*************************************************************************************************
*	函 数 名:	LTDC_Init
*	入口参数:	无
*	返 回 值:	无
*	函数功能:	初始化LTDC引脚的IO口、全局参数、层设置等
*	说    明:	无			
*************************************************************************************************/

void LTDC_Init(void)
{ 
	__HAL_RCC_DMA2D_CLK_ENABLE();	// 使能DMA2D
	
	LTDC_LayerCfgTypeDef pLayerCfg = {0};

	hltdc.Instance 		 = LTDC;		
	hltdc.Init.HSPolarity = LTDC_HSPOLARITY_AL;	// 低电平有效
	hltdc.Init.VSPolarity = LTDC_VSPOLARITY_AL;	// 低电平有效
	hltdc.Init.DEPolarity = LTDC_DEPOLARITY_AL;	// 低电平有效，要注意的是，很多面板都是高电平有效，但是429需要设置成低电平才能正常显示
	hltdc.Init.PCPolarity = LTDC_PCPOLARITY_IPC;	// 正常时钟信号

	hltdc.Init.HorizontalSync 		= HSW - 1;									// 根据屏幕设置参数即可
	hltdc.Init.VerticalSync 		= VSW	-1 ;
	hltdc.Init.AccumulatedHBP		= HBP + HSW -1;
	hltdc.Init.AccumulatedVBP 		= VBP + VSW -1;
	hltdc.Init.AccumulatedActiveW = LCD_Width  + HSW + HBP -1;
	hltdc.Init.AccumulatedActiveH = LCD_Height + VSW + VBP -1;
	hltdc.Init.TotalWidth 			= LCD_Width  + HSW + HBP + HFP - 1; 
	hltdc.Init.TotalHeigh 			= LCD_Height + VSW + VBP + VFP - 1;
	hltdc.Init.Backcolor.Blue 		= 0;
	hltdc.Init.Backcolor.Green 	= 0;
	hltdc.Init.Backcolor.Red 		= 0;
	
	HAL_LTDC_Init(&hltdc);	// 初始化LTDC

	/*---------------------------------- layer0 显示配置 --------------------------------*/

	pLayerCfg.WindowX0 			= 0;										// 水平起点
	pLayerCfg.WindowX1 			= LCD_Width;							// 水平终点
	pLayerCfg.WindowY0 			= 0;										// 垂直起点
	pLayerCfg.WindowY1 			= LCD_Height;							// 垂直终点
	pLayerCfg.PixelFormat		= ColorMode_0;							// 颜色格式
	pLayerCfg.ImageWidth 		= LCD_Width;							// 显示区域宽度
	pLayerCfg.ImageHeight 		= LCD_Height;							// 显示区域高度	
	
// 配置 layer0 的恒定透明度，最终写入 LTDC_LxCACR 寄存器 
//	需要注意的是，这个参数是直接配置整个 layer0 的透明度，这里设置为255即不透明 	
	pLayerCfg.Alpha 				= 255;									// 透明度
	
	
// 设置 layer1 的层混合系数，最终写入 LTDC_LxBFCR 寄存器 
// 该参数用于设置 layer1 和 (layer0+背景）之间的颜色混合系数，计算公式为 ：
// 混合后的颜色 =  BF1 * layer1的颜色 + BF2 * (layer0+背景混合后的颜色）
// 如果 layer1 使用了透明色，则必须配置成 LTDC_BLENDING_FACTOR1_PAxCA 和 LTDC_BLENDING_FACTOR2_PAxCA，否则ARGB中的A通道不起作用
//	更多的介绍可以查阅 参考手册关于 LTDC_LxBFCR 寄存器的介绍	
	pLayerCfg.BlendingFactor1 	= LTDC_BLENDING_FACTOR1_PAxCA;	// 混合系数
	pLayerCfg.BlendingFactor2 	= LTDC_BLENDING_FACTOR2_PAxCA;	// 混合系数
	
// layer0 的显存地址，本例程使用外部的SDRAM作为显存，起始地址0xD0000000，SDRAM大小为16M
// layer0 显存大小等于 = LCD_Width * LCD_Width * BytesPerPixel_0（每个像素所占字节大小）
// 因为 SDRAM 大小为16M，用户设置的区域一定不能超过这个值！		
	pLayerCfg.FBStartAdress 	= LCD_MemoryAdd;						// 显存地址
	
// 配置layer1 的初始默认颜色，包括A,R,G,B 的值 ，最终写入 LTDC_LxDCCR 寄存器 	
	pLayerCfg.Alpha0 				= 0;										// 透明度
	pLayerCfg.Backcolor.Blue 	= 0;										//	初始颜色
	pLayerCfg.Backcolor.Green 	= 0;										//	初始颜色
	pLayerCfg.Backcolor.Red 	= 0;										//	初始颜色
	
	HAL_LTDC_ConfigLayer(&hltdc, &pLayerCfg, 0) ;					// 配置层0，背景层

	#if ( ( ColorMode_0 == LTDC_PIXEL_FORMAT_RGB888 )||( ColorMode_0 == LTDC_PIXEL_FORMAT_ARGB8888 ) ) // 判断是否使用24位或者32位色

	//使能颜色抖动，24位以上的颜色必须打开，否则无法达到相应的效果
		HAL_LTDC_EnableDither(&hltdc); // 开启颜色抖动
		
	// 当颜色格式为24位色时，重新设置帧缓冲区的寄存器，按照32位格式来设置，即每个像素占4字节
	//	如果使用HAL库默认的设置，在刷屏或者显示字符的时候，容易造成屏幕花屏
	// 这里设置的只是帧缓冲区的格式，和SDRAM显存无关		
		LTDC_Layer1->CFBLR 	= (LCD_Width * 4 << 16 ) | (LCD_Width * 4 + 3) ;	
		HAL_LTDC_Reload(&hltdc, LTDC_RELOAD_VERTICAL_BLANKING);		// 重新载入参数	
	#endif

	HAL_LTDC_ProgramLineEvent(&hltdc, 0 );			// 设置行中断，第0行
	HAL_NVIC_SetPriority(LTDC_IRQn, 0xE, 0);		// 设置优先级
	HAL_NVIC_EnableIRQ(LTDC_IRQn);					// 使能中断


//
//	HAL_Delay(200);
  	HAL_GPIO_WritePin(LTDC_Black_PORT, LTDC_Black_PIN, GPIO_PIN_SET);	// 开启背光
}  


/***************************************************************************************************************************************
*	函 数 名: LCD_CopyBuffer
*
*	入口参数: x - 水平坐标，取值范围 0~479
*			 	 y - 垂直坐标，取值范围 0~271
*			 	 width  - 图片的水平宽度，最大取值480
*				 height - 图片的垂直宽度，最大取值272
*				 *color - 要复制的缓冲区地址
*				
*	函数功能: 在坐标 (x,y) 起始处复制缓冲区到显示区
*
*	说    明: 1. 使用DMA2D实现
*				 2. 要绘制的区域不能超过屏幕的显示区域
*				 3. 在 lv_port_disp.c 文件中，被函数 disp_flush() 调用，用以刷新显示区域			 
*
*****************************************************************************************************************************************/

void LCD_CopyBuffer(uint16_t x, uint16_t y, uint16_t width, uint16_t height,uint32_t *color)
{

	DMA2D->CR	  &=	~(DMA2D_CR_START);				//	停止DMA2D
	DMA2D->CR		=	DMA2D_M2M;							//	存储器到存储器
	DMA2D->FGPFCCR	=	LTDC_PIXEL_FORMAT_RGB565;		//	设置颜色格式
   DMA2D->FGOR    =  0;										// 
	DMA2D->OOR		=	LCD_Width - width;				//	设置行偏移 	
	DMA2D->FGMAR   =  (uint32_t)color;		
	DMA2D->OMAR		=	LCD_MemoryAdd + BytesPerPixel_0*(LCD_Width * y + x);	// 地址;
	DMA2D->NLR		=	(width<<16)|(height);			//	设定长度和宽度		
	DMA2D->CR	  |=	DMA2D_CR_START;					//	启动DMA2D
		
	while (DMA2D->CR & DMA2D_CR_START) ;			//	等待传输完成

}

