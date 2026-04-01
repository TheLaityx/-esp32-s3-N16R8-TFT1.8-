// ============================================================
// iOS 风格智能手表表盘
// ESP32-S3 (无PSRAM) + ST7735 128x160 SPI
// ============================================================
// 关键修复：绕过 PSRAM 问题，手动初始化 SPI
// ============================================================

#ifdef BOARD_HAS_PSRAM
#undef BOARD_HAS_PSRAM
#endif

#include <Arduino.h>
#include <WiFi.h>
#include <time.h>
#include <SPI.h>

// ========== ST7735 引脚（与你的接线一致）==========
#define TFT_CS   10
#define TFT_DC   9
#define TFT_RST  8
#define TFT_BL   4
#define TFT_MOSI 11
#define TFT_SCLK 12
#define TFT_MISO -1

// ========== ST7735 命令 ==========
#define ST7735_NOP      0x00
#define ST7735_SWRESET  0x01
#define ST7735_SLPIN    0x10
#define ST7735_SLPOUT   0x11
#define ST7735_NORON    0x13
#define ST7735_INVOFF   0x20
#define ST7735_DISPON   0x29
#define ST7735_CASET    0x2A
#define ST7735_RASET    0x2B
#define ST7735_RAMWR    0x2C
#define ST7735_MADCTL   0x36
#define ST7735_COLMOD   0x3A

// ========== 屏幕尺寸 ==========
#define SCR_W 128
#define SCR_H 160

// ========== 颜色主题 ==========
#define COLOR_BG 0x0000
#define COLOR_TIME 0xFFFF
#define COLOR_SHADOW 0x2104
#define COLOR_WEEKDAY 0xF800
#define COLOR_DATE 0x7BEF
#define COLOR_SEC_ARC 0xFD20
#define COLOR_RING 0x2104
#define COLOR_BAR_BG 0x2104
#define COLOR_BAR_FILL 0xFD20
#define COLOR_SMALL 0x630C
#define COLOR_SEC_NUM 0x4208
#define COLOR_WIFI_ON 0x07E0
#define COLOR_WIFI_OFF 0x630C

// ========== WiFi配置 ==========
#define WIFI_SSID "sy"
#define WIFI_PASSWORD "12345678"

// ========== NTP配置 ==========
#define NTP_SERVER1 "ntp.aliyun.com"
#define NTP_SERVER2 "cn.pool.ntp.org"

// ========== 表盘几何 ==========
#define CLOCK_CX 64
#define CLOCK_CY 60
#define ARC_OUTER_R 56
#define ARC_INNER_R 51
#define SEC_BAR_Y 128
#define SEC_BAR_H 3

// ========== 全局变量 ==========
struct tm timeinfo;
int lastSec = -1;
int lastMin = -1;
int lastDay = -1;
bool wifiOK = false;
unsigned long ntpRetryMs = 0;

const char *weekName[] = {"日", "一", "二", "三", "四", "五", "六"};

// ============================================================
// ST7735 驱动（不依赖 TFT_eSPI）
// ============================================================
static SPIClass tftSPI(SPI);

void spiCmd(uint8_t cmd) {
    digitalWrite(TFT_DC, LOW);
    digitalWrite(TFT_CS, LOW);
    tftSPI.transfer(cmd);
    digitalWrite(TFT_CS, HIGH);
}

void spiData8(uint8_t d) {
    digitalWrite(TFT_DC, HIGH);
    digitalWrite(TFT_CS, LOW);
    tftSPI.transfer(d);
    digitalWrite(TFT_CS, HIGH);
}

void spiData16(uint16_t d) {
    digitalWrite(TFT_DC, HIGH);
    digitalWrite(TFT_CS, LOW);
    tftSPI.transfer(d >> 8);
    tftSPI.transfer(d & 0xFF);
    digitalWrite(TFT_CS, HIGH);
}

void initST7735() {
    // 硬件复位
    digitalWrite(TFT_RST, LOW);
    delay(10);
    digitalWrite(TFT_RST, HIGH);
    delay(120);

    spiCmd(ST7735_SLPOUT);
    delay(500);

    // 帧率
    spiCmd(0xB1); spiData8(0x01); spiData8(0x2C); spiData8(0x2D);
    spiCmd(0xB2); spiData8(0x01); spiData8(0x2C); spiData8(0x2D);
    spiCmd(0xB3); spiData8(0x01); spiData8(0x2C); spiData8(0x2D);
                     spiData8(0x01); spiData8(0x2C); spiData8(0x2D);

    // 列反色
    spiCmd(0xB4); spiData8(0x07);

    // 电源
    spiCmd(0xC0); spiData8(0xA2); spiData8(0x02); spiData8(0x84);
    spiCmd(0xC1); spiData8(0xC5);
    spiCmd(0xC2); spiData8(0x0A); spiData8(0x00);
    spiCmd(0xC3); spiData8(0x8A); spiData8(0x2A);
    spiCmd(0xC4); spiData8(0x8A); spiData8(0xEE);
    spiCmd(0xC5); spiData8(0x0E);

    // 16bit 颜色
    spiCmd(ST7735_COLMOD); spiData8(0x05);

    // MADCTL
    spiCmd(ST7735_MADCTL); spiData8(0x00);

    // Gamma
    spiCmd(0xE0);
    spiData8(0x02); spiData8(0x1C); spiData8(0x07); spiData8(0x12);
    spiData8(0x37); spiData8(0x32); spiData8(0x29); spiData8(0x2D);
    spiData8(0x29); spiData8(0x25); spiData8(0x2B); spiData8(0x39);
    spiData8(0x00); spiData8(0x01); spiData8(0x03); spiData8(0x10);

    spiCmd(0xE1);
    spiData8(0x03); spiData8(0x1D); spiData8(0x07); spiData8(0x06);
    spiData8(0x2E); spiData8(0x2C); spiData8(0x29); spiData8(0x2D);
    spiData8(0x2E); spiData8(0x2E); spiData8(0x37); spiData8(0x3F);
    spiData8(0x00); spiData8(0x00); spiData8(0x02); spiData8(0x10);

    spiCmd(ST7735_NORON);
    delay(10);
    spiCmd(ST7735_DISPON);
    delay(100);
}

void tftSetAddrWindow(int x, int y, int w, int h) {
    // 偏移量: col+0, row+0（尝试无偏移）
    spiCmd(ST7735_CASET);
    spiData8(0); spiData8(x);
    spiData8(0); spiData8(x + w - 1);

    spiCmd(ST7735_RASET);
    spiData8(0); spiData8(y);
    spiData8(0); spiData8(y + h - 1);
}

void tftFillScreen(uint16_t color) {
    tftSetAddrWindow(0, 0, SCR_W, SCR_H);
    spiCmd(ST7735_RAMWR);
    digitalWrite(TFT_DC, HIGH);
    digitalWrite(TFT_CS, LOW);
    uint8_t hi = color >> 8, lo = color & 0xFF;
    // 用 DMA 方式批量发送
    for (int i = 0; i < SCR_W * SCR_H; i++) {
        tftSPI.transfer(hi);
        tftSPI.transfer(lo);
    }
    digitalWrite(TFT_CS, HIGH);
}

void tftFillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) {
    tftSetAddrWindow(x, y, w, h);
    spiCmd(ST7735_RAMWR);
    digitalWrite(TFT_DC, HIGH);
    digitalWrite(TFT_CS, LOW);
    uint8_t hi = color >> 8, lo = color & 0xFF;
    for (int i = 0; i < w * h; i++) {
        tftSPI.transfer(hi);
        tftSPI.transfer(lo);
    }
    digitalWrite(TFT_CS, HIGH);
}

void tftDrawPixel(int16_t x, int16_t y, uint16_t color) {
    if (x < 0 || x >= SCR_W || y < 0 || y >= SCR_H) return;
    tftSetAddrWindow(x, y, 1, 1);
    spiCmd(ST7735_RAMWR);
    spiData16(color);
}

void tftDrawCircle(int16_t cx, int16_t cy, int16_t r, uint16_t color) {
    int x = r, y = 0, err = 1 - r;
    while (x >= y) {
        tftDrawPixel(cx + x, cy + y, color);
        tftDrawPixel(cx - x, cy + y, color);
        tftDrawPixel(cx + x, cy - y, color);
        tftDrawPixel(cx - x, cy - y, color);
        tftDrawPixel(cx + y, cy + x, color);
        tftDrawPixel(cx - y, cy + x, color);
        tftDrawPixel(cx + y, cy - x, color);
        tftDrawPixel(cx - y, cy - x, color);
        y++;
        if (err < 0) {
            err += 2 * y + 1;
        } else {
            x--;
            err += 2 * (y - x) + 1;
        }
    }
}

void tftFillCircle(int16_t cx, int16_t cy, int16_t r, uint16_t color) {
    tftFillRect(cx - r, cy - r, 2 * r, 1, color);
    int16_t i;
    for (i = 1; i <= r; i++) {
        int16_t dx = (int16_t)sqrt((float)(r * r - i * i));
        tftFillRect(cx - dx, cy - i, 2 * dx, 1, color);
        tftFillRect(cx - dx, cy + i, 2 * dx, 1, color);
    }
}

void tftDrawRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) {
    tftFillRect(x, y, w, 1, color);
    tftFillRect(x, y + h - 1, w, 1, color);
    tftFillRect(x, y, 1, h, color);
    tftFillRect(x + w - 1, y, 1, h, color);
}

// ========== 简单文字绘制（5x7 点阵字体）==========
// 数字 0-9, 冒号, 周X, 月日
const uint8_t font5x7[][5] = {
    {0x3E,0x51,0x49,0x45,0x3E}, // 0
    {0x00,0x42,0x7F,0x40,0x00}, // 1
    {0x42,0x61,0x51,0x49,0x46}, // 2
    {0x21,0x41,0x45,0x4B,0x31}, // 3
    {0x18,0x14,0x12,0x7F,0x10}, // 4
    {0x27,0x45,0x45,0x45,0x39}, // 5
    {0x3C,0x4A,0x49,0x49,0x30}, // 6
    {0x01,0x71,0x09,0x05,0x03}, // 7
    {0x36,0x49,0x49,0x49,0x36}, // 8
    {0x06,0x49,0x49,0x29,0x1E}, // 9
};

const uint8_t char5x7_colon[5] = {0x00,0x36,0x36,0x00,0x00}; // :
const uint8_t char5x7_underline[5] = {0x00,0x00,0x00,0x00,0x3F}; // _

// 简单的中文字符 (8x8 点阵)
// "周日一二三四五六"  -> cn_week[0]="周", cn_week[1..7]="日一二三四五六"
const uint8_t cn_week[8][8] = {
    {0x00,0x00,0x3F,0x10,0x10,0x10,0x10,0x00}, // 0: 周
    {0x02,0x02,0x02,0x7F,0x02,0x02,0x02,0x00}, // 1: 日
    {0x04,0x04,0x04,0x7F,0x04,0x04,0x04,0x00}, // 2: 一
    {0x04,0x04,0x04,0x3F,0x04,0x04,0x44,0x00}, // 3: 二
    {0x04,0x04,0x04,0x3F,0x04,0x04,0x04,0x00}, // 4: 三
    {0x44,0x24,0x14,0x0C,0x14,0x24,0x44,0x00}, // 5: 四
    {0x08,0x08,0x08,0x3F,0x08,0x08,0x08,0x00}, // 6: 五
    {0x02,0x02,0x04,0x0F,0x04,0x02,0x02,0x00}, // 7: 六
};

// "月" "日"
const uint8_t cn_month[8] = {0x02,0x02,0x7F,0x02,0x02,0x7F,0x02,0x00};
const uint8_t cn_day[8] = {0x02,0x02,0x02,0x7F,0x02,0x02,0x02,0x00};

void drawChar5x7(int16_t x, int16_t y, const uint8_t* ch, uint16_t color, int scale) {
    for (int col = 0; col < 5; col++) {
        uint8_t row = ch[col];
        for (int bit = 0; bit < 7; bit++) {
            if (row & (1 << bit)) {
                if (scale == 1) {
                    tftDrawPixel(x + col, y + bit, color);
                } else {
                    tftFillRect(x + col * scale, y + bit * scale, scale, scale, color);
                }
            }
        }
    }
}

void drawNum3x(int16_t x, int16_t y, int num, uint16_t color) {
    // 3 倍大小的数字 (15x21)
    if (num < 0 || num > 9) return;
    for (int col = 0; col < 5; col++) {
        uint8_t row = font5x7[num][col];
        for (int bit = 0; bit < 7; bit++) {
            if (row & (1 << bit)) {
                tftFillRect(x + col * 3, y + bit * 3, 3, 3, color);
            }
        }
    }
}

void drawColon3x(int16_t x, int16_t y, uint16_t color) {
    // 3 倍冒号
    tftFillRect(x, y + 4, 3, 5, color);
    tftFillRect(x, y + 13, 3, 5, color);
}

void drawSmallNum(int16_t x, int16_t y, int num, uint16_t color) {
    if (num < 0 || num > 9) return;
    drawChar5x7(x, y, font5x7[num], color, 1);
}

// ========================================================
// WiFi + NTP
// ========================================================
void connectWiFi()
{
    Serial.println("[WiFi] 连接中...");
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    int tries = 0;
    while (WiFi.status() != WL_CONNECTED && tries < 15)
    {
        delay(500);
        Serial.print(".");
        tries++;
    }
    if (WiFi.status() == WL_CONNECTED)
    {
        wifiOK = true;
        Serial.println("\n[WiFi] OK!");

        // WiFi 连接后重新初始化 SPI（WiFi 驱动会改变 SPI 寄存器）
        Serial.println("[SPI] 重新初始化...");
        tftSPI.end();
        delay(50);
        tftSPI.begin(TFT_SCLK, -1, TFT_MOSI, TFT_CS);
        tftSPI.setFrequency(27000000);
        pinMode(TFT_CS, OUTPUT);
        digitalWrite(TFT_CS, HIGH);
        pinMode(TFT_DC, OUTPUT);
        digitalWrite(TFT_DC, HIGH);
        delay(10);
        // 只需重新唤醒屏幕，不需要完整初始化
        spiCmd(0x11); // SLPOUT
        delay(120);
        spiCmd(0x29); // DISPON
        delay(100);
        Serial.println("[SPI] OK");

        // 强制全量重绘
        lastMin = -1;

        configTime(8 * 3600, 0, NTP_SERVER1, NTP_SERVER2, "pool.ntp.org");
        for (int i = 0; i < 10; i++)
        {
            if (getLocalTime(&timeinfo))
            {
                Serial.printf("[NTP] %02d:%02d:%02d\n",
                              timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);
                return;
            }
            delay(1000);
        }
    }
    else
    {
        wifiOK = false;
        Serial.println("\n[WiFi] 失败");
    }
}

bool updateTime()
{
    if (getLocalTime(&timeinfo))
        return true;
    static unsigned long startMs = 0;
    if (startMs == 0)
        startMs = millis();
    unsigned long e = (millis() - startMs) / 1000;
    timeinfo.tm_hour = e / 3600 % 24;
    timeinfo.tm_min = e / 60 % 60;
    timeinfo.tm_sec = e % 60;
    timeinfo.tm_wday = 0;
    timeinfo.tm_mday = 1;
    timeinfo.tm_mon = 0;
    return false;
}

// ========================================================
// 绘制函数
// ========================================================

void drawArcLine(int cx, int cy, int outerR, int innerR,
                 int sa, int ea, uint16_t color)
{
    for (int r = innerR; r <= outerR; r++)
    {
        for (int a = sa; a < ea; a++)
        {
            float rad = a * 0.01745329;
            int px = cx + r * cos(rad);
            int py = cy + r * sin(rad);
            if (px >= 0 && px < SCR_W && py >= 0 && py < SCR_H)
                tftDrawPixel(px, py, color);
        }
    }
}

void drawWiFiIcon(int x, int y)
{
    uint16_t c = wifiOK ? COLOR_WIFI_ON : COLOR_WIFI_OFF;
    tftDrawPixel(x + 2, y + 5, c);
    tftDrawPixel(x, y + 3, c);
    tftDrawPixel(x + 1, y + 2, c);
    tftDrawPixel(x + 2, y + 2, c);
    tftDrawPixel(x + 3, y + 2, c);
    tftDrawPixel(x + 4, y + 3, c);
    tftDrawPixel(x, y + 1, c);
    tftDrawPixel(x + 1, y, c);
    tftDrawPixel(x + 2, y, c);
    tftDrawPixel(x + 3, y, c);
    tftDrawPixel(x + 4, y + 1, c);
}

void drawSecondArc(int sec)
{
    tftDrawCircle(CLOCK_CX, CLOCK_CY, ARC_OUTER_R, COLOR_RING);
    tftDrawCircle(CLOCK_CX, CLOCK_CY, ARC_INNER_R, COLOR_RING);
    for (int h = 0; h < 12; h++)
    {
        float rad = (-90 + h * 30) * 0.01745329;
        int px = CLOCK_CX + (ARC_OUTER_R + 2) * cos(rad);
        int py = CLOCK_CY + (ARC_OUTER_R + 2) * sin(rad);
        if (px >= 0 && px < SCR_W && py >= 0 && py < SCR_H)
            tftFillCircle(px, py, 1, COLOR_SMALL);
    }
    if (sec > 0)
    {
        drawArcLine(CLOCK_CX, CLOCK_CY, ARC_OUTER_R, ARC_INNER_R,
                    -90, -90 + sec * 6, COLOR_SEC_ARC);
        float endRad = (-90 + sec * 6) * 0.01745329;
        int midR = (ARC_OUTER_R + ARC_INNER_R) / 2;
        int dx = CLOCK_CX + midR * cos(endRad);
        int dy = CLOCK_CY + midR * sin(endRad);
        if (dx >= 0 && dx < SCR_W && dy >= 0 && dy < SCR_H)
            tftFillCircle(dx, dy, 3, COLOR_TIME);
    }
}

void drawTime(int hour, int minute, int second)
{
    // 3 倍大小大数字: 15x21, 数字之间间隔 2 像素
    // 总宽度: 15+2+3+2+15+2+15 = 54, 居中
    int x0 = (SCR_W - 54) / 2;
    int y0 = CLOCK_CY - 10;

    // 阴影
    int h1 = hour / 10, h2 = hour % 10;
    int m1 = minute / 10, m2 = minute % 10;

    drawNum3x(x0 + 1, y0 + 1, h1, COLOR_SHADOW);
    drawNum3x(x0 + 17, y0 + 1, h2, COLOR_SHADOW);
    drawColon3x(x0 + 33, y0 + 1, COLOR_SHADOW);
    drawNum3x(x0 + 39, y0 + 1, m1, COLOR_SHADOW);
    drawNum3x(x0 + 56, y0 + 1, m2, COLOR_SHADOW);

    // 主时间
    drawNum3x(x0, y0, h1, COLOR_TIME);
    drawNum3x(x0 + 16, y0, h2, COLOR_TIME);
    drawColon3x(x0 + 32, y0, COLOR_TIME);
    drawNum3x(x0 + 38, y0, m1, COLOR_TIME);
    drawNum3x(x0 + 55, y0, m2, COLOR_TIME);

    // 秒数（右上角小字）
    int s1 = second / 10, s2 = second % 10;
    drawSmallNum(SCR_W - 14, y0, s1, COLOR_SEC_NUM);
    drawSmallNum(SCR_W - 9, y0, s2, COLOR_SEC_NUM);
}

void drawDate(int day, int mon, int wday)
{
    // "周X" 用中文字符 8x8
    int y1 = CLOCK_CY + 16;
    int x1 = (SCR_W - 8) / 2;
    // 周
    for (int col = 0; col < 8; col++) {
        uint8_t row = cn_week[0][col];
        for (int bit = 0; bit < 8; bit++) {
            if (row & (1 << bit))
                tftDrawPixel(x1 + col, y1 + bit, COLOR_WEEKDAY);
        }
    }
    // 星期
    x1 += 10;
    for (int col = 0; col < 8; col++) {
        uint8_t row = cn_week[wday][col];
        for (int bit = 0; bit < 8; bit++) {
            if (row & (1 << bit))
                tftDrawPixel(x1 + col, y1 + bit, COLOR_WEEKDAY);
        }
    }

    // "X月X日" 格式：加大间距
    int y2 = CLOCK_CY + 28;
    int m1 = (mon + 1) / 10, m2 = (mon + 1) % 10;
    int d1 = day / 10, d2 = day % 10;
    // "4  月  2  日" 格式，各元素间距 2px
    int tx = (SCR_W - 28) / 2;  // 5+2+5+2+8+2+5+2+5+2+8 = 约 46px 宽
    drawSmallNum(tx, y2, m1, COLOR_DATE);       // 月十位
    drawSmallNum(tx + 5, y2, m2, COLOR_DATE);   // 月个位
    // 月
    int mx = tx + 13;
    for (int col = 0; col < 8; col++) {
        uint8_t row = cn_month[col];
        for (int bit = 0; bit < 8; bit++) {
            if (row & (1 << bit))
                tftDrawPixel(mx + col, y2 + bit, COLOR_DATE);
        }
    }
    drawSmallNum(tx + 24, y2, d1, COLOR_DATE);  // 日十位
    drawSmallNum(tx + 29, y2, d2, COLOR_DATE);  // 日个位
    // 日
    int dx = tx + 36;
    for (int col = 0; col < 8; col++) {
        uint8_t row = cn_day[col];
        for (int bit = 0; bit < 8; bit++) {
            if (row & (1 << bit))
                tftDrawPixel(dx + col, y2 + bit, COLOR_DATE);
        }
    }
}

void drawSecondBar(int sec)
{
    int bw = SCR_W - 20, bx = 10;
    tftFillRect(bx, SEC_BAR_Y, bw, SEC_BAR_H, COLOR_BAR_BG);
    int fw = (int)((float)sec / 60.0 * bw);
    if (fw > 0)
        tftFillRect(bx, SEC_BAR_Y, fw, SEC_BAR_H, COLOR_BAR_FILL);
}

void drawStatusBar()
{
    drawWiFiIcon(4, 3);
    int bx = SCR_W - 18, by = 4;
    tftDrawRect(bx, by, 12, 6, COLOR_SMALL);
    tftFillRect(bx + 12, by + 1, 2, 4, COLOR_SMALL);
    tftFillRect(bx + 2, by + 2, 8, 2, COLOR_WIFI_ON);
}

void drawWatchFace()
{
    updateTime();
    int h = timeinfo.tm_hour, m = timeinfo.tm_min, s = timeinfo.tm_sec;
    int d = timeinfo.tm_mday, mo = timeinfo.tm_mon, wd = timeinfo.tm_wday;
    bool full = (lastMin == -1 || lastDay != d);
    if (full)
    {
        tftFillScreen(COLOR_BG);
        drawStatusBar();
        drawSecondArc(s);
        drawTime(h, m, s);
        drawDate(d, mo, wd);
        drawSecondBar(s);
    }
    else
    {
        if (lastSec != s)
        {
            // 清除秒弧区域
            for (int r = ARC_INNER_R - 2; r <= ARC_OUTER_R + 3; r++)
                tftDrawCircle(CLOCK_CX, CLOCK_CY, r, COLOR_BG);
            drawSecondArc(s);
            // 清除日期区域
            tftFillRect(0, CLOCK_CY + 14, SCR_W, 18, COLOR_BG);
            drawDate(d, mo, wd);
            // 清除进度条区域
            tftFillRect(8, SEC_BAR_Y - 2, SCR_W - 16, SEC_BAR_H + 6, COLOR_BG);
            drawSecondBar(s);
        }
        if (lastMin != m)
        {
            // 清除时间区域
            tftFillRect(0, CLOCK_CY - 12, SCR_W, 24, COLOR_BG);
            drawTime(h, m, s);
        }
    }
    lastSec = s;
    lastMin = m;
    lastDay = d;
}

// ========================================================
// Arduino 入口
// ========================================================
void setup()
{
    Serial.begin(115200);
    delay(500);
    Serial.println("\n========================================");
    Serial.println("  iOS Watch - ESP32-S3 + ST7735 128x160");
    Serial.println("  (无 TFT_eSPI，纯 SPI 驱动)");
    Serial.println("========================================");

    // 初始化引脚
    pinMode(TFT_CS, OUTPUT);
    pinMode(TFT_DC, OUTPUT);
    pinMode(TFT_RST, OUTPUT);
    pinMode(TFT_BL, OUTPUT);
    digitalWrite(TFT_CS, HIGH);
    digitalWrite(TFT_DC, HIGH);
    digitalWrite(TFT_RST, HIGH);
    digitalWrite(TFT_BL, HIGH); // 开背光

    // 初始化 SPI
    tftSPI.begin(TFT_SCLK, -1, TFT_MOSI, TFT_CS);
    tftSPI.setFrequency(27000000);
    Serial.println("[SPI] OK");

    // 初始化 ST7735
    Serial.println("[TFT] init...");
    initST7735();
    Serial.println("[TFT] OK");

    Serial.println("[OK] 表盘启动!");
    drawWatchFace();

    delay(1000);
    connectWiFi();
}

void loop()
{
    drawWatchFace();
    delay(100);
    if (!wifiOK && millis() - ntpRetryMs > 60000)
    {
        ntpRetryMs = millis();
        connectWiFi();
    }
}
