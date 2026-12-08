# I2C_OLED_Driver

> 面向 STM32F103 的 128×64 单色 OLED 驱动：纯软件 I2C、两线驱动、自带帧缓冲，不依赖 HAL、DMA 和中断。

| 项目 | 说明 |
| --- | --- |
| 屏幕 | 128×64 单色 OLED，SSD1315 主控（兼容 SSD1306 指令集） |
| MCU | STM32F103，标准外设库（`stm32f10x.h`） |
| 通信 | 软件模拟 I2C（bit-banging），从机地址 `0x78` |
| 引脚 | 默认 `SCL = PA7`，`SDA = PA8`（改宏即可换脚） |
| 显存 | `OLED_GRAM[144][8]`，列优先、页寻址，128×64 位 |
| 实测帧率 | 约 96 fps（72 MHz，板A，PA5/PA7 接线） |
| 许可 | MIT |


---

## 特性

- 做了**I2C事务合并**，全屏刷新速度提高**三倍**
- 引脚、地址、控制字节全部走宏定义，移植只改 `.h` 顶部几行
- **绘图与刷新解耦**：所有绘制函数只改显存，调 `OLED_Refrash()` 才真正上屏
- 8×16 ASCII 字库显示，`x > 120` 自动换行到下一行
- Bresenham 画线 / 清线，任意方向
- 整帧位图贴图（1024 字节，页格式），可播放 Flash 里的动画或串口收到的一帧
- SSD1315 初始化序列逐条带注释，标注了手册命令名，便于对照排查

---

## 硬件接线

| OLED 模块 | STM32F103 | 说明 |
| --- | --- | --- |
| VCC | 3.3V | 模块板载稳压的可用 5V，认模块丝印 |
| GND | GND | 共地，必须接 |
| D0 / SCL | PA7 | 时钟 |
| D1 / SDA | PA8 | 数据 |

改引脚只动 `OLED_Driver.h` 这两行：

```c
#define OLED_SCL_PIN    GPIO_Pin_7
#define OLED_SDA_PIN    GPIO_Pin_8
```

---

## 快速开始

```c
#include "OLED_Driver.h"

int main(void)
{
    OLED_Init();                          // 配 GPIO + 发 28 字节初始化序列
    OLED_Clear();                         // 清显存并刷新

    OLED_ShowString(0, 0, "Hello STM32"); // 只写显存
    OLED_Draw_Line(0, 20, 127, 20);       // 只写显存
    OLED_Refrash();                       // 整帧上屏

    while (1) { }
}
```

三条约定：

1. `OLED_Init()` 内部已经包含 **开电荷泵（`8Dh, 14h`）** 和 **开显示（`AFh`）**，正常情况下不需要再调 `OLED_Display_On()`。屏一直黑，先怀疑初始化没跑完、接线不对，而不是没开显示。
2. 除了 `OLED_Init` / `OLED_Display_On` / `OLED_Clear` / `OLED_Refrash`，其余函数**都只改显存**。画完不刷新等于没画。
3. 上电延时在 `OLED_Init` 里固定 100 ms（手册要求 ≥ 20 ms）。

---

## API 参考

### 初始化与刷新（立即生效）

| 函数 | 作用 |
| --- | --- |
| `void OLED_Init(void)` | 配置 GPIO 为推挽输出 50 MHz，拉高空闲电平，延时 100 ms，逐条发送 28 字节初始化命令 |
| `void OLED_Display_On(void)` | 开电荷泵 + 开显示（`Init` 已含，一般不用单独调） |
| `void OLED_Display_On2(void)` | 同上，用 `Send_Bytes` 合并成一次发送；**测试遗留，别用** |
| `void OLED_Refrash(void)` | 把整块显存拆成 8 页推给屏幕 |
| `void OLED_Clear(void)` | 清空显存并立即刷新 |

### 绘图（只改显存，需手动刷新）

| 函数 | 作用 |
| --- | --- |
| `void OLED_DrawPoint(uint8_t x, uint8_t y)` | 点亮一个像素 |
| `void OLED_CleanPoint(uint8_t x, uint8_t y)` | 熄灭一个像素 |
| `void OLED_Draw_Line(int32_t x1, int32_t y1, int32_t x2, int32_t y2)` | Bresenham 画线，任意方向 |
| `void OLED_Clean_Line(int32_t x1, int32_t y1, int32_t x2, int32_t y2)` | 沿同一条路径擦除 |
| `void OLED_ShowChar(uint8_t x, uint8_t y, uint8_t chr)` | 显示一个 8×16 字符，`y` 须为 8 的倍数 |
| `void OLED_ShowString(uint8_t x, uint8_t y, const char *s)` | 显示字符串，超出右边界自动换行 |
| `void OLED_ShowPicture2(const unsigned char *bmp)` | 把 1024 字节整帧位图贴进显存 |

### 底层 I2C

| 函数 | 作用 |
| --- | --- |
| `void I2C_Start(void)` / `void I2C_Stop(void)` | 起始 / 终止信号 |
| `void I2C_Wake_Up(uint8_t mode)` | 发起一次事务并发送地址+控制字节，**不含 Stop**，需自己收尾 |
| `void Send_Byte(uint8_t data)` | 发送 1 字节，高位先出 |
| `void Send_Bytes(uint32_t data, uint8_t num)` | 一次发送 1~4 字节（内部按 `num` 选掩码） |
| `void I2C_Wait_Ack(void)` | **空转一个时钟周期**，屏幕不应答，仅维持时序 |
| `void OLED_Write_Byte(uint8_t data, uint8_t mode)` | 完整事务：Start + 地址 + 控制字节 + 数据 + Stop |

`mode` 取值：`OLED_CMD`(0) 发命令，`OLED_DATA`(1) 发显存数据。

---

## 显存模型

这是理解本驱动唯一需要记住的东西。

```
OLED_GRAM[x][page]
        │    └─ 0..7，每页 8 个像素（纵向）
        └────── 0..127 为可见列，128..143 保留未用
```

- 数组里**一个字节 = 一列的 8 个像素**，bit0 在最上、bit7 在最下；
- **第二维是「页」不是「行」**，8 页 × 8 行 = 64 行；
- 像素 `(x, y)` 的落点：`OLED_GRAM[x][y / 8]` 的第 `y % 8` 位。

```c
i = y / 8;          // 页
m = y % 8;          // 页内第几行
OLED_GRAM[x][i] |= (1 << m);
```

这个布局和 SSD1315 的页寻址模式完全一致，所以刷新时 `OLED_GRAM[i][j]` 可以按列顺序直接连续发出，中间不需要任何转换。

数组第一维声明成 144 而不是 128，留了 16 列余量；`OLED_Refrash()` 只发前 128 列。

---

## 刷新流程

对 8 页中的每一页：

```
命令事务:  Start | 0x78 | 0x00 | 0xB0+j | 0x00 | 0x10 | Stop
数据事务:  Start | 0x78 | 0x40 | 128 × OLED_GRAM[i][j] | Stop
```

`0xB0+j` 选页，`0x00` + `0x10` 把列地址归零，然后一口气发 128 个字节。

一帧总计 8 × (3 命令 + 128 数据) ≈ **1054 字节事务**，全部由 CPU 逐位翻转完成。

---

## 性能与限制

| 指标 | 数值 | 条件 |
| --- | --- | --- |
| 整帧刷新 | ~96 fps（≈10.4 ms/帧） | 72 MHz，软件 I2C，板A，PA5/PA7 接线 |
| CPU 占用 | 刷新期间 100% 阻塞 | 无 DMA、无中断双缓冲 |


---

## 依赖

| 依赖 | 用途 | 是否随仓库提供 |
| --- | --- | --- |
| `stm32f10x.h` | 标准外设库，GPIO / RCC | 否（工程自带） |
| `Delay.h` | `Delay_ms(100)` 上电延时 | 否（工程自带） |
| `oledfont.h` | `asc2_1608` 8×16 ASCII 字库 | **否，需要自备** |

`oledfont.h` 只在 `OLED_Driver.c` 末尾为了文字显示而 include，因此：

- 只需要点、线、位图时，可以不提供字库，把 `OLED_ShowChar` / `OLED_ShowString` 两个函数一并删掉；
- 需要显示文字时，准备一张 `const unsigned char asc2_1608[95][16]`，按「空格起到 `~` 止、每字符 8 列 × 2 字节」排布即可。

---

## 已知问题

1. **`OLED_Display_Off()` 只有声明没有实现**
   还没开始写。
2. **`OLED_GRAM` 声明 144 列，实际只用 128 列**
   这是为后面实现物体滚动预留的空间。
---

## 目录结构

```
I2C_OLED_Driver/
├── OLED_Driver.c    驱动实现（底层 I2C、初始化、绘图、刷新）
├── OLED_Driver.h    对外接口、引脚宏、控制字节定义
├── README.md        使用文档
└── LICENSE          MIT 许可全文
```

---

## 许可

本项目以 **MIT License** 发布，全文见 [LICENSE](LICENSE)。

你可以自由地使用、修改、分发、商用，唯一要求是保留原始的版权声明与许可声明，并接受「按原样提供、不附带任何担保」。

---

## 致谢

字库格式与页寻址的初始化序列参考 SSD1315 规格书与常见开源 OLED 例程。

> **第三方素材提示**：`oledfont.h` 中的 `asc2_1608` 字模表不包含在本仓库内，其可通用商家驱动中的字模。
> 若你用的是一张从某个教程或开源工程迁移来的字模表，该表的授权以其原始来源为准，
> **不受本项目 MIT 许可覆盖**。商用前请自行确认字模来源。
# I2C_OLED_Driver
