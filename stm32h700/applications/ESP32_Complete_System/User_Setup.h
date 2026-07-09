/**
 * =========================================================================
 *  TFT_eSPI 用户配置文件
 * =========================================================================
 *  复制此文件到你的 TFT_eSPI 库目录，替换原有的 User_Setup.h
 *  路径通常为: Arduino/libraries/TFT_eSPI/User_Setup.h
 * =========================================================================
 */

// ========================================
// 选择显示屏驱动 (取消注释你使用的屏幕)
// ========================================

// ST7735 系列 (128x160, 80x160 等小屏幕)
//#define ST7735_DRIVER
//#define TFT_WIDTH  128
//#define TFT_HEIGHT 160

// ST7789 系�� (240x240, 240x320 等)
#define ST7789_DRIVER
#define TFT_WIDTH  240
#define TFT_HEIGHT 135

// ILI9341 系列 (240x320 常见屏幕)
//#define ILI9341_DRIVER
//#define TFT_WIDTH  240
//#define TFT_HEIGHT 320

// ========================================
// ESP32-S3 引脚配置
// ========================================

// SPI引脚定义
#define TFT_MISO    -1      // 不需要读取
#define TFT_MOSI    23      // SDA/DIN
#define TFT_SCLK    18      // SCL/CLK
#define TFT_CS      5       // CS
#define TFT_DC      2       // DC/RS
#define TFT_RST     4       // RST (如果接VCC可设为-1)
#define TFT_BL      15      // 背光控制 (可选)

// ========================================
// 显示选项
// ========================================

// 颜色顺序
#define TFT_RGB_ORDER TFT_RGB

// SPI频率 (根据屏幕支持调整)
#define SPI_FREQUENCY       40000000
#define SPI_READ_FREQUENCY  20000000
#define SPI_TOUCH_FREQUENCY 2500000

// 字体支持
#define LOAD_GLCD   // 原始字体
#define LOAD_FONT2  // 小字体
#define LOAD_FONT4  // 中等字体
#define LOAD_FONT6  // 数字字体
#define LOAD_FONT7  // 7段数码管字体
#define LOAD_FONT8  // 大数字字体
#define LOAD_GFXFF  // FreeFonts

// 平滑字体
#define SMOOTH_FONT

// ========================================
// 备选引脚配置 (其他常见ESP32开发板)
// ========================================

/*
// ESP32 DevKit V1 配置
#define TFT_MOSI    23
#define TFT_SCLK    18
#define TFT_CS      5
#define TFT_DC      2
#define TFT_RST     4

// ESP32-S3 DevKitC 配置
#define TFT_MOSI    11
#define TFT_SCLK    12
#define TFT_CS      10
#define TFT_DC      9
#define TFT_RST     8

// TTGO T-Display 配置 (内置屏幕)
#define TFT_MOSI    19
#define TFT_SCLK    18
#define TFT_CS      5
#define TFT_DC      16
#define TFT_RST     23
#define TFT_BL      4
*/
