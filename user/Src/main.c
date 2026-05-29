#include "systick.h"
#include "led.h"
#include "serial.h"
#include "message.h"
#include "bootloader.h"
#include "flash.h"

// #define ENABLE_BOOTLOADER
extern void HeartBeatSend(void);
#define ABS(x) ((x) > 0 ? (x) : -(x))  //返回绝对值

extern uint8_t LED_mode;
extern uint8_t Cur_LED_mode;

uint32_t test = 0;
uint32_t selftest = 0;
uint32_t selftestTick = 0;

const LED_COLOR_T color_table[] = {       // LED颜色表：定义所有支持的灯光颜色（枚举数组）
    LED_COLOR_R,
    LED_COLOR_G,
    LED_COLOR_B,
    LED_COLOR_RG,
    LED_COLOR_GB,
    LED_COLOR_BR,
    LED_COLOR_ALL};
#define COLOR_COUNT (sizeof(color_table) / sizeof(color_table[0]))  //计算颜色总数

// 生成 [min, max] 范围内的整数
uint8_t GetRandom(uint8_t min, uint8_t max)
{
    uint32_t rnd = get_systick();   //get_systick() 返回当前毫秒数
    rnd = rnd * 1103515245 + 12345;
    return (rnd % (max - min + 1)) + min;
}


static void LightShow_Task(uint32_t now)
{
    static uint8_t lightshow_active = 0;
    static uint8_t color_index = 0;
    static uint32_t color_tick = 0;

    /*
     * 灯光秀颜色表：
     * 红、绿、蓝、紫、黄、白
     * 亮度先用 0x80，避免全亮太刺眼、电流太大。
     */
    static const uint8_t color_table[][3] =
    {
        {0x80, 0x00, 0x00},   // 红
        {0x00, 0x80, 0x00},   // 绿
        {0x00, 0x00, 0x80},   // 蓝
        {0x80, 0x00, 0x80},   // 紫
        {0x80, 0x80, 0x00},   // 黄
        {0x80, 0x80, 0x80},   // 白
    };

    if (LED_mode != LED_MODE_LIGHTSHOW)
    {
        lightshow_active = 0;
        return;
    }

    /*
     * 第一次进入灯光秀时，立即启动。
     */
    if (!lightshow_active)
    {
        lightshow_active = 1;
        color_index = 0;
        color_tick = 0;
    }

    /*
     * 每 1500ms 换一种颜色。
     * 每种颜色使用流水模式。
     */
    if (color_tick == 0 || (now - color_tick) >= 1500)
    {
        color_tick = now;

        LED_ControlRGB(0,
                       color_table[color_index][0],
                       color_table[color_index][1],
                       color_table[color_index][2],
                       LED_MODE_FLOW,
                       100);

        color_index++;

        if (color_index >= (sizeof(color_table) / sizeof(color_table[0])))
        {
            color_index = 0;
        }
    }
}

int main(void)
{
    systick_config();

    LED_Init();

    Serial_Init();

    /*上电默认绿色，表示程序运行*/
    LED_ControlRGB(0, 0x00, 0x20, 0x00, LED_MODE_SOLID, 0);

    uint32_t runTick = 0;

    while (1)
    {
        uint32_t now = get_systick();

        DealMessage(now);
        Serial_DealSend(now);

        /*灯光秀任务。收到 mode=0x05 后，LED_mode 会变成 LED_MODE_LIGHTSHOW，*/
        LightShow_Task(now);

        LED_StatusRefresh(now);

        if (now - runTick >= 500)
        {
            runTick = now;
            LED_RunFlip();
        }
    }
}
//0F 00 01 01 00 07  R  G  B  gunid  mode  freq  00（SOC）  CRC高   CRC低  16