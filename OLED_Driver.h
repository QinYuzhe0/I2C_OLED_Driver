#ifndef __OLED_DRIVER_H
#define __OLED_DRIVER_H

#include "stm32f10x.h"

/* ================= 引脚（换接线只改这两行） ================= */
/* 必须和模块 D0(SCL)/D1(SDA) 实际插的位置一致。
 * 板A 原来跑通 96fps 的是 PA5/PA7；现在这里写的是 PA7/PA8。 */
#define OLED_SCL_PIN    GPIO_Pin_7
#define OLED_SDA_PIN    GPIO_Pin_8

#define OLED_SCL_SET()    GPIO_SetBits(GPIOA, OLED_SCL_PIN)
#define OLED_SCL_RESET()  GPIO_ResetBits(GPIOA, OLED_SCL_PIN)
#define OLED_SDA_SET()    GPIO_SetBits(GPIOA, OLED_SDA_PIN)
#define OLED_SDA_RESET()  GPIO_ResetBits(GPIOA, OLED_SDA_PIN)

/* ================= 控制字节 ================= */
/* Co=0,D/C#=0 -> 0x00 命令 ; Co=0,D/C#=1 -> 0x40 数据 */
#define OLED_CMD   0x00
#define OLED_DATA  0x40


void I2C_Start(void);
void I2C_Stop(void);
void I2C_Wait_Ack(void);
void Send_Byte(uint8_t data);
void Send_Bytes(uint32_t data, uint8_t num);
void I2C_Wake_Up(uint8_t mode);       /* 注意：它只开事务，不 Stop */
void OLED_Write_Byte(uint8_t data, uint8_t mode);
void OLED_Display_On(void);
void OLED_Display_On2(void);
void OLED_DrawPoint(uint8_t x, uint8_t y);
void OLED_CleanPoint(uint8_t x, uint8_t y);
void OLED_Refrash(void);
void OLED_Init(void);
void OLED_Draw_Line(int32_t x1, int32_t y1, int32_t x2, int32_t y2);
void OLED_Clean_Line(int32_t x1, int32_t y1, int32_t x2, int32_t y2);
void OLED_ShowChar(uint8_t x, uint8_t y, uint8_t chr);
void OLED_ShowString(uint8_t x, uint8_t y, const char *s);
/* ================= 还没写的（先留着声明） ================= */

void OLED_Display_Off(void);



void OLED_Clear(void);
void OLED_ShowPicture2(const unsigned char *bmp);

#endif
