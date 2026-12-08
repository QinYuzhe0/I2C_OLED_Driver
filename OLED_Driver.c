#include <stdio.h>
#include "OLED_Driver.h"
#include "Delay.h"


/**
 * @brief 显存缓冲区
 * @note 数组的第一个维度是x轴的位置，第二个维度是页数。每页分为8行，数组内的 uint8_t 的每个bit代表像素的点亮情况。
 */
uint8_t OLED_GRAM[144][8];

/**
 * @brief I2C开始信号
 */
void I2C_Start(void)            
{
    OLED_SCL_SET();
    OLED_SDA_RESET();
    OLED_SCL_RESET();
    OLED_SDA_SET();
}

/**
 * @brief I2C结束信号
 */
void I2C_Stop(void)
{
    OLED_SCL_RESET();
    OLED_SDA_RESET();
    OLED_SCL_SET(); 
    OLED_SDA_SET();
}

/**
 * @brief I2C假装接收到Ack信号
 * @note 实际上屏幕根本不发送Ack信号，所以只做一个空的时钟周期
 */
void I2C_Wait_Ack(void)
{
    OLED_SCL_SET();
    OLED_SCL_RESET();
}

/**
 * @brief 软件模拟I2C发送1个字节的数据
 * @param data 要传输的数据（一字节）
 * @note 不做I2C的起始与终止，需要调用I2C_Wake_Up与I2C_Stop函数自己由高位到低位发送，无需自行调整顺序
 */
void Send_Byte(uint8_t data)
{
    for (uint8_t i = 0; i < 8; i++) {
        OLED_SCL_RESET();
       
        (data & 0x80) ?  OLED_SDA_SET() : OLED_SDA_RESET();
        
        OLED_SCL_SET();
        OLED_SCL_RESET();
        
        data <<= 1;
    }
    I2C_Wait_Ack();
}

/**
 * @brief 软件模拟I2C发送4个字节的数据（算了算了，这东西真的跟一串Send_Byte一样）
 * @param data 要传输的数据（4字节）
 * @note 函数自己由高位到低位发送，无需自行调整顺序
 */
void Send_Bytes(uint32_t data, uint8_t num)
{
    uint32_t mask;
    //mask = 1 << (8 * num - 1);            //孩子们被AI打败了，AI想出来了一种更牛逼的写法
    static const uint32_t mask_table[5] = {0, 0x80, 0x8000, 0x800000, 0x80000000};
    mask = mask_table[num];
    
    for (uint8_t j = 0; j < num; j++){
        for (uint8_t i = 0; i < 8; i++) {
            OLED_SCL_RESET();
            
            (data & mask) ? OLED_SDA_SET() : OLED_SDA_RESET();
            
            OLED_SCL_SET();
            OLED_SCL_RESET();
            
            mask >>= 1;
        }
        I2C_Wait_Ack();
    }
}

/**
  * @brief  唤醒屏幕
  * @param  mode  OLED_CMD(0) = 命令；OLED_DATA(1) = 显存数据
  * @note   完整的I2C通讯流程的唤醒部分，结束要接I2C_Stop();
  */
void I2C_Wake_Up(uint8_t mode)
{
    I2C_Start();
    Send_Byte(0x78);
    Send_Byte(mode ? 0x40 : 0x00);
}

/**
  * @brief  向屏幕发送一个字节的数据
  * @param  data 需要发送的数据
  * @param  mode  OLED_CMD(0) = 命令；OLED_DATA(1) = 显存数据
  */
void OLED_Write_Byte(uint8_t data, uint8_t mode)
{
    I2C_Start();
    Send_Byte(0x78);
    
    Send_Byte(mode ? 0x40 : 0x00);
    
    Send_Byte(data);
    I2C_Stop();
}

/**
  * @brief  点亮屏幕（开电荷泵 + 开显示）
  */
void OLED_Display_On(void)
{
    I2C_Wake_Up(OLED_CMD);
    Send_Byte(0x8D);        /* 8Dh：电荷泵设置 */
    Send_Byte(0x14);        /* 14h：开启电荷泵 */
    Send_Byte(0xAF);        /* AFh：开显示 */
    I2C_Stop();
}

void OLED_Display_On2(void)             //测试函数，别用
{
    I2C_Wake_Up(OLED_CMD);
    Send_Bytes(0X8d14AF, 3);
    I2C_Stop();
}

/**
 * @brief 刷新屏幕
 */
void OLED_Refrash(void)
{
    for(uint8_t j = 0; j <8; j++) {
        I2C_Wake_Up(OLED_CMD);
        Send_Byte(0xB0 + j);
        Send_Byte(0x00);
        Send_Byte(0x10);
        I2C_Stop();
        I2C_Wake_Up(OLED_DATA);
        for (uint8_t i = 0; i < 128; i++) {
            Send_Byte(OLED_GRAM[i][j]);
        }
        I2C_Stop();
    }
}

/**
 * @brief 绘制一个点
 * @param x 点的x坐标
 * @param y 点的y坐标
 */
void OLED_DrawPoint(uint8_t x, uint8_t y)
{
    uint8_t i, m, n;
    i = y / 8;
    m = y % 8;
    n = 1 << m;
    OLED_GRAM[x][i] |= n;
}

/**
 * @brief 清除一个点的像素
 * @param x 像素的x坐标
 * @param y 像素的y坐标
 */
void OLED_CleanPoint(uint8_t x, uint8_t y)
{
    uint8_t i, m, n;
    i = y / 8;
    m = y % 8;
    n = OLED_GRAM[x][i];
    n = ~(1 << m);
    OLED_GRAM[x][i] &= n;
}

/**
 * @brief 屏幕初始化
 */
void OLED_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;
    uint8_t i;

    /* SSD1315 上电配置序列（共 28 字节）。
     * 顺序不能乱：先关显示(AE) -> 配参数 -> 开电荷泵(8D 14) -> 最后开显示(AF)。
     * 每条后面的括号是手册里的命令名，出处见规格书 PDF 第 37~40 页。 */
    static const uint8_t oled_init_cmds[] = {
        0xAE,             /* AEh  关显示（配置期间避免花屏） */
        0x00,             /* 00h  列地址低 4 位 = 0 */
        0x10,             /* 10h  列地址高 3 位 = 0 -> 起点(0,0) */
        0x40,             /* 40h  显示起始行 = 0 */
        0x81, 0xCF,       /* 81h  对比度 = 0xCF（越大越亮，0x00~0xFF） */
        0xA1,             /* A1h  列方向镜像（左右翻）；A0h 正常 */
        0xC8,             /* C8h  行方向反向扫描（上下翻）；C0h 正常 */
        0xA6,             /* A6h  正常显示（白字黑底）；A7h 反色 */
        0xA8, 0x3F,       /* A8h  复用率 = 0x3F+1 = 64 行（128x64 屏固定） */
        0xD3, 0x00,       /* D3h  显示垂直偏移 = 0 */
        0xD5, 0x80,       /* D5h  分频=1、振荡档位=8（约 100 帧/秒） */
        0xD9, 0xF1,       /* D9h  预充电 15 个时钟、放电 1 个时钟 */
        0xDA, 0x12,       /* DAh  COM 交替排列，关左右反转 */
        0xDB, 0x40,       /* DBh  VCOMH 约 0.83 x VCC */
        0x20, 0x02,       /* 20h  内存寻址模式 = 页寻址（本驱动必须） */
        0x8D, 0x14,       /* 8Dh  开电荷泵 7.5V（不开屏永远黑！） */
        0xA4,             /* A4h  显示内容跟随显存 */
        0xA6,             /* A6h  再确认一次正常显示 */
        0xAF              /* AFh  开显示 —— 到这里屏才真正亮 */
    };

    /* ---- 1. 配 GPIO：SCL/SDA 推挽输出 50MHz ---- */
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Pin   = OLED_SCL_PIN | OLED_SDA_PIN;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &GPIO_InitStructure);

    /* ---- 2. 空闲态：两根都拉高 ---- */
    GPIO_SetBits(GPIOA, OLED_SCL_PIN | OLED_SDA_PIN);

    /* ---- 3. 等模块上电稳定（手册 t0 >= 20ms，这里给 100ms） ---- */
    Delay_ms(100);

    /* ---- 4. 逐条发初始化命令（每条 1 个事务，够用且好查错） ---- */
    for (i = 0; i < sizeof(oled_init_cmds); i++) {
        OLED_Write_Byte(oled_init_cmds[i], OLED_CMD);
    }
}

/**
  * @brief  画一条线，任意方向（需要手动刷新）
  * @param  x1  起始x
  * @param  y1  起始y
  * @param  x2  终止x
  * @param  y2  终止y
  * @note   用的快速画线算法，无需在意方向，需刷新。
  */
void OLED_Draw_Line(int32_t x1, int32_t y1, int32_t x2, int32_t y2)
{
    int32_t dx = (x2 > x1) ? x2 - x1 : x1 - x2;        
    int32_t dy = (y2 > y1) ? y2 - y1 : y1 - y2;
    
    int32_t sx = (x1 < x2) ? 1 : -1;       //方向
    int32_t sy = (y1 < y2) ? 1 : -1;
    
    int32_t err = dx - dy;                  //误差
    
    while(1)
    {
        OLED_DrawPoint(x1, y1);
        if (x1 == x2 && y1 == y2) break;
        int32_t e2 = 2 * err;
        if (e2 > -dy) { err -= dy; x1 += sx; }
        if (e2 <  dx) { err += dx; y1 += sy; }
    }
}

/**
 * @brief 清除一条线上的像素（需要手动刷新）
 * 
 * @param x1 起始x
 * @param y1 起始y
 * @param x2 终止x
 * @param y2 终止y
 * @note 使用的是快速画线算法，速度快，不需要考虑方向
 */
void OLED_Clean_Line(int32_t x1, int32_t y1, int32_t x2, int32_t y2)
{
    int32_t dx = (x2 > x1) ? x2 - x1 : x1 - x2;        
    int32_t dy = (y2 > y1) ? y2 - y1 : y1 - y2;
    
    int32_t sx = (x1 < x2) ? 1 : -1;       //方向
    int32_t sy = (y1 < y2) ? 1 : -1;
    
    int32_t err = dx - dy;                  //误差
    
    while(1)
    {
        OLED_CleanPoint(x1, y1);
        if (x1 == x2 && y1 == y2) break;
        int32_t e2 = 2 * err;
        if (e2 > -dy) { err -= dy; x1 += sx; }
        if (e2 <  dx) { err += dx; y1 += sy; }
    }
}



/* ==================== 文字显示（8x16，需要 oledfont.h） ==================== */
#include "oledfont.h"

/**
  * @brief  显示一个 ASCII 字符（8x16 点阵）
  * @param  x    左上角列坐标，0~120（每个字符占 8 列）
  * @param  y    左上角行坐标，必须是 8 的倍数（0/8/16/24/32/40/48/56）
  * @param  chr  字符，' ' ~ '~'（0x20~0x7E）
  * @retval 无
  * @note   字库里每个字符 16 字节 = 8 列 x 2 字节（上下两页），
  *         布局和 OLED_GRAM[x][page] 完全一致，所以是直接拷贝。
  *         只改显存，要显示出来还得调 OLED_Refrash()。
  */
void OLED_ShowChar(uint8_t x, uint8_t y, uint8_t chr)
{
    uint8_t i, c;
    uint8_t page = y / 8;

    if (chr < 32 || chr > 126) chr = '?';   /* 不认识的字符显示问号 */
    chr -= 32;                                /* 字库从空格开始索引 */

    for (i = 0; i < 8; i++) {                 /* 8 列 */
        for (c = 0; c < 2; c++) {             /* 每列 2 字节 = 2 页 */
            OLED_GRAM[x + i][page + c] = asc2_1608[chr][i * 2 + c];
        }
    }
}

/**
  * @brief  显示一个 ASCII 字符串
  * @param  x  左上角列坐标
  * @param  y  左上角行坐标（16 的倍数）
  * @param  s  以 0 结尾的字符串
  * @note   一个字符宽 8 像素；x 超过 120 自动换到下一行（y += 16）。如果换行后打印的第一个字符为空格自动忽略。
  */
void OLED_ShowString(uint8_t x, uint8_t y, const char *s)
{
    while (*s) {
        if(*s == ' ' && x > 120) {s++; continue;}
        else if (x > 120 && *s != ' ') {x = 0; y += 16;}
        OLED_ShowChar(x, y, (uint8_t)(*s));
        x += 8;
        s++;
    }
}

/** @brief 清屏（清显存 + 立即刷新） */
void OLED_Clear(void)
{
    uint8_t i, j;
    for (i = 0; i < 144; i++) {
        for (j = 0; j < 8; j++) OLED_GRAM[i][j] = 0;
    }
    OLED_Refrash();
}

/**
  * @brief  把一整帧 1024 字节贴进显存
  * @param  bmp 页格式数据
  * @note   和数据来源无关（Flash 里的 anim[]、串口收到的一帧都可以）。
  *         只改显存，要显示出来还得调 OLED_Refrash()。
  *         索引 = 页*128 + 列，bit0 = 最上面
  */
void OLED_ShowPicture2(const unsigned char *bmp)
{
    uint8_t p, x;
    for (p = 0; p < 8; p++) {
        for (x = 0; x < 128; x++) {
            OLED_GRAM[x][p] = bmp[p * 128 + x];   /* 页优先 -> 列优先，就地转置 */
        }
    }
}
