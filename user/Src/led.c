#include "systick.h"
#include "led.h"
#include "gd32f30x.h"
#include <stdint.h>

#define ABS(x) ((x) > 0 ? (x) : -(x))

typedef struct
{
    uint8_t r;
    uint8_t g;
    uint8_t b;
} RGB_T;

typedef struct   //单枪 LED 状态结构体
{
    uint8_t r;
    uint8_t g;
    uint8_t b;

    LED_Mode_t mode;
    uint32_t period;    // 周期（闪烁间隔/流水速度）
 
		// 闪烁状态
    uint8_t blink_on;
    uint32_t last_blink_tick;

		// 流水灯状态
    uint8_t flow_index;
    uint8_t flow_dir;
    uint32_t last_flow_tick;
	
		uint8_t breath_level;       // 呼吸亮度，0~255
    uint8_t breath_dir;         // 0=变亮，1=变暗
    uint32_t last_breath_tick;  // 上一次呼吸更新时间
	
		uint8_t battery_soc;  //电量百分比
		uint8_t battery_flow_index;      // 电量绿色流水位置
		uint32_t last_battery_tick;      // 电量流水更新时间
	
} GUN_LED_STATE_T;

static RGB_T s_pixels[LED_TOTAL_NUM];   // 30颗灯珠的最终颜色缓存

/** 两组枪灯状态：s_gun_state[0]：枪1，默认 LED1  ~ LED15  s_gun_state[1]：枪2，默认 LED16 ~ LED30*/
static GUN_LED_STATE_T s_gun_state[2];

/** 有状态变化时置 1，LED_StatusRefresh() 再发送整条灯带数据。*/
static volatile uint8_t s_led_dirty = 1;

#define DEMCR        (*((volatile uint32_t *)0xE000EDFC))
#define DWT_CTRL     (*((volatile uint32_t *)0xE0001000))
#define DWT_CYCCNT   (*((volatile uint32_t *)0xE0001004))

static uint8_t s_dwt_ok = 0;

static uint32_t s_t0h_cycles = 0;
static uint32_t s_t0l_cycles = 0;
static uint32_t s_t1h_cycles = 0;
static uint32_t s_t1l_cycles = 0;
static uint32_t s_reset_cycles = 0;

/*
 * ns 转 CPU cycle。
 * 例如 SystemCoreClock = 120MHz 时：
 * 1us ≈ 120 cycles。
 */
static uint32_t WS2812_NsToCycles(uint32_t ns)
{
    return (SystemCoreClock / 1000000U) * ns / 1000U;
}

/*
 * 初始化 DWT 计数器，并检测 DWT_CYCCNT 是否真的在递增。
 */
static void DWT_Init(void)
{
    volatile uint32_t i;

    DEMCR |= (1UL << 24);   // 使能 DWT/ITM
    DWT_CYCCNT = 0;
    DWT_CTRL |= 1UL;        // 启动 cycle counter

    for (i = 0; i < 1000; i++)
    {
        __NOP();
    }

    if (DWT_CYCCNT > 0)
    {
        s_dwt_ok = 1;
    }
    else
    {
        s_dwt_ok = 0;
    }
}

static inline void DelayCycles(uint32_t cycles)
{
    volatile uint32_t i;
    /*用纯 NOP 延时，避免 DWT 异常导致程序卡死。*/
    for (i = 0; i < cycles; i++)
    {
        __NOP();
    }
}

/* WS2812B 时序初始化。*/
static void WS2812_TimingInit(void)
{
    s_t0h_cycles = 2;
    s_t0l_cycles = 8;

    s_t1h_cycles = 8;
    s_t1l_cycles = 2;

    s_reset_cycles = 12000;
}

static inline void WS2812_High(void)
{
    GPIO_BOP(WS2812_PORT) = WS2812_PIN;
}

static inline void WS2812_Low(void)
{
    GPIO_BC(WS2812_PORT) = WS2812_PIN;
}

static void WS2812_SendBit(uint8_t bit)
{
    if (bit)
    {
        WS2812_High();
        DelayCycles(s_t1h_cycles);
        WS2812_Low();
        DelayCycles(s_t1l_cycles);
    }
    else
    {
        WS2812_High();
        DelayCycles(s_t0h_cycles);
        WS2812_Low();
        DelayCycles(s_t0l_cycles);
    }
}

static void WS2812_SendByte(uint8_t data)
{
    uint8_t mask;

    for (mask = 0x80; mask != 0; mask >>= 1)
    {
        WS2812_SendBit(data & mask);
    }
}

/* 发送整条灯带数据。 * 发送时必须关中断，避免 SysTick/串口中断打断 WS2812B 时序。*/
static void WS2812_Show(void)
{
    uint16_t i;				// 定义循环变量，用于遍历所有LED灯

    __disable_irq();				// 关闭全局中断

    for (i = 0; i < LED_TOTAL_NUM; i++)
    {
        WS2812_SendByte(s_pixels[i].g);
        WS2812_SendByte(s_pixels[i].r);
        WS2812_SendByte(s_pixels[i].b);
    }

    WS2812_Low();  // 拉低数据总线引脚

    /* * 复位低电平，直接用 NOP 延时。 */
    DelayCycles(s_reset_cycles);			 // 执行复位延时

    __enable_irq();			 // 开启全局中断
}

static void WS2812_Clear(void)
{
    uint16_t i;

    for (i = 0; i < LED_TOTAL_NUM; i++)
    {
        s_pixels[i].r = 0;
        s_pixels[i].g = 0;
        s_pixels[i].b = 0;
    }

    WS2812_Show();
}

static void Pixel_Set(uint16_t index, uint8_t r, uint8_t g, uint8_t b)
{
    if (index >= LED_TOTAL_NUM)
    {
        return;
    }

    s_pixels[index].r = r;
    s_pixels[index].g = g;
    s_pixels[index].b = b;
}

static void Pixel_FillRange(uint16_t start, uint16_t count, uint8_t r, uint8_t g, uint8_t b)
{
    uint16_t i;

    for (i = 0; i < count; i++)
    {
        Pixel_Set(start + i, r, g, b);
    }
}

static void Pixel_FillGun(uint8_t gun_index, uint8_t r, uint8_t g, uint8_t b)
{
    uint16_t start;

    if (gun_index == 0)
    {
        start = GUN1_START_INDEX;
    }
    else
    {
        start = GUN2_START_INDEX;
    }

    Pixel_FillRange(start, GUN_LED_NUM, r, g, b);
}


static uint16_t Battery_GetPixelIndex(uint8_t gun_index, uint8_t logical_index)
{
    uint16_t start;

    if (logical_index >= GUN_LED_NUM)
    {
        logical_index = GUN_LED_NUM - 1;
    }

    if (gun_index == 0)
    {
        start = GUN1_START_INDEX;

        /*
         * 枪1：正方向
         * logical_index = 0,1,2...14
         * 实际位置 = start + 0, start + 1, ...
         */
        return start + logical_index;
    }
    else
    {
        start = GUN2_START_INDEX;

        /*
         * 枪2：镜像方向
         * logical_index = 0,1,2...14
         * 实际位置 = start + 14, start + 13, ...
         */
        return start + (GUN_LED_NUM - 1 - logical_index);
    }
}

static void Pixel_ShowBattery(uint8_t gun_index, GUN_LED_STATE_T *state, uint32_t tick)
{
    uint8_t green_count;     // 已充电灯数
    uint8_t empty_count;     // 未充电灯数
    uint8_t i;
    uint8_t soc;						// 电池电量百分比
    uint16_t pixel_index;			// LED硬件像素索引
	
    const uint32_t flow_period = 100;   // 流水速度：100ms刷新一次

    soc = state->battery_soc;   // 从状态结构体获取电量

    if (soc > 100)
    {
        soc = 100;
    }

    /* * 根据 soc 计算   已充电灯珠   数量。 */
    green_count = (uint8_t)(((uint16_t)soc * GUN_LED_NUM + 50U) / 100U);

    if (green_count > GUN_LED_NUM)  // 防止灯数超过总灯数
    {
        green_count = GUN_LED_NUM;
    }

    empty_count = GUN_LED_NUM - green_count;  // 未充电灯数 = 总灯数 - 已充灯数

    // 遍历单枪所有LED灯珠
    for (i = 0; i < GUN_LED_NUM; i++)
    {
			    // 自动处理枪1正方向/枪2镜像方向    枪1：i=0→左灯，枪2：i=0→右灯
        pixel_index = Battery_GetPixelIndex(gun_index, i);

        if (i < green_count)
        {
            /* 已充电区域*/
            Pixel_Set(pixel_index, 0x00, 0x00, 0xFF);
        }
        else
        {
            /* 未充电区域*/
            Pixel_Set(pixel_index, 0x00, 0x00, 0x00);
        }
    }

    /* 如果已经满电，没有正在充电的流水区域。*/
    if (empty_count == 0)
    {
        state->battery_flow_index = 0;
        return;
    }

    /* 流水索引 < 未充灯数：正常递进点亮（走过的灯保持亮）*/
    if (state->battery_flow_index < empty_count)
    {
        for (i = 0; i <= state->battery_flow_index; i++)
        {
            uint8_t logical_index;

            /*正在充电区域位于已充电区域之后。 */
            logical_index = green_count + i;

            if (logical_index >= GUN_LED_NUM)
            {
                break;												// 防止越界
            }

            pixel_index = Battery_GetPixelIndex(gun_index, logical_index);// 获取镜像后的硬件灯珠位置

            /* 未充流水区域*/
            Pixel_Set(pixel_index, 0xFF, 0x00, 0xFF);
        }
    }

    /* 流水运行逻辑。*/
    if ((tick - state->last_battery_tick) >= flow_period)
    {
        state->last_battery_tick = tick;				// 更新时间戳

        state->battery_flow_index++;			 // 流水索引+1，递进点亮

        // 索引超过未充灯数 → 重置为0，实现：全灭 → 重新从头流水
        if (state->battery_flow_index > empty_count)
        {
            state->battery_flow_index = 0;
        }

        s_led_dirty = 1;
    }
}


static uint8_t Color_Scale(uint8_t value, uint8_t level)
{
    return (uint8_t)(((uint16_t)value * level) / 255U);
}

static void Gun_SetState(uint8_t gun_index,
                         uint8_t r,
                         uint8_t g,
                         uint8_t b,
                         LED_Mode_t mode,
                         uint32_t blinkTick)
{
    if (gun_index >= 2)
    {
        return;
    }

    s_gun_state[gun_index].r = r;
    s_gun_state[gun_index].g = g;
    s_gun_state[gun_index].b = b;

    s_gun_state[gun_index].mode = mode;
    s_gun_state[gun_index].period = blinkTick ? blinkTick : 500;

    s_gun_state[gun_index].blink_on = 1;
    s_gun_state[gun_index].last_blink_tick = get_systick();

    s_gun_state[gun_index].flow_index = 0;
    s_gun_state[gun_index].flow_dir = 0;
    s_gun_state[gun_index].last_flow_tick = get_systick();
		
		s_gun_state[gun_index].breath_level = 0;
		s_gun_state[gun_index].breath_dir = 0;
		s_gun_state[gun_index].last_breath_tick = get_systick();

    s_led_dirty = 1;
}


void LED_ControlRGB(uint8_t gunid,
                    uint8_t r,
                    uint8_t g,
                    uint8_t b,
                    LED_Mode_t mode,
                    uint32_t blinkTick)
{
    if (gunid == 0)
    {
        Gun_SetState(0, r, g, b, mode, blinkTick);
        Gun_SetState(1, r, g, b, mode, blinkTick);
    }
    else if (gunid == 1)
    {
        Gun_SetState(0, r, g, b, mode, blinkTick);
    }
    else if (gunid == 2)
    {
        Gun_SetState(1, r, g, b, mode, blinkTick);
    }
    else
    {
        return;
    }

    s_led_dirty = 1;
}


static void Gun_SetBattery(uint8_t gun_index, uint8_t soc)
{
    if (gun_index >= 2)
    {
        return;
    }

    if (soc > 100)
    {
        soc = 100;
    }

    s_gun_state[gun_index].mode = LED_MODE_BATTERY;
    s_gun_state[gun_index].battery_soc = soc;
		
		s_gun_state[gun_index].battery_flow_index = 0;
    s_gun_state[gun_index].last_battery_tick = get_systick();

    s_led_dirty = 1;
}

void LED_ControlBattery(uint8_t gunid, uint8_t soc)
{
    if (soc > 100)
    {
        soc = 100;
    }

    if (gunid == 0)
    {
        Gun_SetBattery(0, soc);
        Gun_SetBattery(1, soc);
    }
    else if (gunid == 1)
    {
        Gun_SetBattery(0, soc);
    }
    else if (gunid == 2)
    {
        Gun_SetBattery(1, soc);
    }
}


/*
 * 兼容旧版 LED_Control() 接口。
 */
void LED_Control(uint8_t gunid,
                 LED_COLOR_T color,
                 LED_STA_T sta,
                 LED_Mode_t mode,
                 uint32_t blinkTick)
{
    uint8_t r = 0;
    uint8_t g = 0;
    uint8_t b = 0;

    if (gunid > 2)
    {
        return;
    }

    if ((sta == LED_ON) && (color != LED_COLOR_OFF))
    {
        if (color & LED_COLOR_R)
        {
            r = 0xFF;
        }

        if (color & LED_COLOR_G)
        {
            g = 0xFF;
        }

        if (color & LED_COLOR_B)
        {
            b = 0xFF;
        }
    }

    LED_ControlRGB(gunid, r, g, b, mode, blinkTick);
}


/*
 * 强制设置全部灯珠颜色。
 * 调试 WS2812B 底层时优先使用这个函数。
 */
void LED_ForceAllRGB(uint8_t r, uint8_t g, uint8_t b)
{
    uint16_t i;

    for (i = 0; i < LED_TOTAL_NUM; i++)
    {
        s_pixels[i].r = r;
        s_pixels[i].g = g;
        s_pixels[i].b = b;
    }

    WS2812_Show();
}


static void Gun_UpdatePixels(uint8_t gun_index, uint32_t tick)
{
    GUN_LED_STATE_T *state;
    uint16_t start;
    uint8_t i;

    if (gun_index >= 2)
    {
        return;
    }

    state = &s_gun_state[gun_index];

    if (gun_index == 0)
    {
        start = GUN1_START_INDEX;
    }
    else
    {
        start = GUN2_START_INDEX;
    }

    switch (state->mode)
    {
    case LED_MODE_OFF:
    {
        Pixel_FillGun(gun_index, 0, 0, 0);
        break;
    }

    case LED_MODE_SOLID:
    {
        Pixel_FillGun(gun_index, state->r, state->g, state->b);
        break;
    }

    case LED_MODE_BLINK:
    {
        uint32_t period = state->period ? state->period : 500;

        if ((tick - state->last_blink_tick) >= period)
        {
            state->last_blink_tick = tick;
            state->blink_on = !state->blink_on;
            s_led_dirty = 1;
        }

        if (state->blink_on)
        {
            Pixel_FillGun(gun_index, state->r, state->g, state->b);
        }
        else
        {
            Pixel_FillGun(gun_index, 0, 0, 0);
        }

        break;
    }

    case LED_MODE_FLOW:
		{
				uint32_t period = state->period ? state->period : 100;
				uint8_t i;

				if ((tick - state->last_flow_tick) >= period)
				{
						state->last_flow_tick = tick;
						state->flow_index++;
						// 填满后全灭，重置从头开始
						if (state->flow_index > GUN_LED_NUM)
						{
								state->flow_index = 0;
						}				
						s_led_dirty = 1;
				}

				Pixel_FillGun(gun_index, 0, 0, 0);

				// 核心：未全灭时，正/镜像点亮
				if (state->flow_index < GUN_LED_NUM)
				{
						for (i = 0; i <= state->flow_index; i++)
						{
								uint16_t led_pos;
								if (gun_index == 0)
								{
										// 枪1：正方向 → 从左到右
										led_pos = start + i;
								}
								else
								{
										// 枪2：镜像方向 → 从右到左
										led_pos = start + (GUN_LED_NUM - 1 - i);
								}
								Pixel_Set(led_pos, state->r, state->g, state->b);
						}
				}
				break;
		}

    case LED_MODE_BREATH:   //呼吸灯
    {
    uint32_t step_interval;
    uint8_t r_now;
    uint8_t g_now;
    uint8_t b_now;

    /* step_interval 越小，呼吸越快。*/
    step_interval = state->period / 50U;

    if (step_interval < 10U)
    {
        step_interval = 10U;
    }

    if ((tick - state->last_breath_tick) >= step_interval)
    {
        state->last_breath_tick = tick;

        if (state->breath_dir == 0)    //渐亮
        {
            if (state->breath_level < 250)
            {
                state->breath_level += 3;    //变亮速度
            }
            else
            {
                state->breath_level = 255;      /// 锁定最大亮度
                state->breath_dir = 1;
            }
        }
        else         //渐灭
        {
            if (state->breath_level > 10)
            {
                state->breath_level -= 3.5;    //变暗速度
            }
            else
            {
                state->breath_level = 10;     // 锁定最小亮度（全黑）
                state->breath_dir = 0;
            }
        }

        s_led_dirty = 1;
    }

    r_now = Color_Scale(state->r, state->breath_level);
    g_now = Color_Scale(state->g, state->breath_level);
    b_now = Color_Scale(state->b, state->breath_level);

    Pixel_FillGun(gun_index, r_now, g_now, b_now);
    break;
		}

    case LED_MODE_LIGHTSHOW:
    {
        /*
         * 灯光秀仍由 main.c 或上层逻辑周期性调用 LED_ControlRGB() 实现。
         */
        Pixel_FillGun(gun_index, state->r, state->g, state->b);
        break;
    }

		case LED_MODE_BATTERY:
		{
				Pixel_ShowBattery(gun_index, state, tick);
				break;
		}
		
		
    default:
    {
        Pixel_FillGun(gun_index, 0, 0, 0);
        break;
    }
    }
}


void LED_StatusRefresh(uint32_t tick)
{
    Gun_UpdatePixels(0, tick);
    Gun_UpdatePixels(1, tick);

    if (s_led_dirty)
    {
        WS2812_Show();
        s_led_dirty = 0;
    }
}


void GUN1_StatusRefresh(uint32_t tick)
{
    LED_StatusRefresh(tick);
}

void GUN2_StatusRefresh(uint32_t tick)
{
    (void)tick;
}

void LED_RunFlip(void)
{
    static uint8_t status = 0;

    if (status)
    {
        status = 0;
        gpio_bit_set(LED_RUN_PORT, LED_RUN_PIN);
    }
    else
    {
        status = 1;
        gpio_bit_reset(LED_RUN_PORT, LED_RUN_PIN);
    }
}

void LED_ComFlip(void)
{
    static uint8_t status = 0;

    if (status)
    {
        status = 0;
        gpio_bit_set(LED_COM_PORT, LED_COM_PIN);
    }
    else
    {
        status = 1;
        gpio_bit_reset(LED_COM_PORT, LED_COM_PIN);
    }
}


/* =========================================================
 *                    初始化
 * ========================================================= */

void LED_Init(void)
{
    uint8_t i;

    rcu_periph_clock_enable(WS2812_RCU);
    rcu_periph_clock_enable(LED_RUN_RCU);
    rcu_periph_clock_enable(LED_COM_RCU);
    rcu_periph_clock_enable(RCU_AF);

    /** 保留 SWD，关闭 JTAG。*/
    gpio_pin_remap_config(GPIO_SWJ_SWDPENABLE_REMAP, ENABLE);

    /** LED_CH1 数据线。*/
    gpio_init(WS2812_PORT,
              GPIO_MODE_OUT_PP,
              GPIO_OSPEED_50MHZ,
              WS2812_PIN);

    WS2812_Low();

    /* * LED_RUN / LED_COM。 */
    gpio_init(LED_RUN_PORT,
              GPIO_MODE_OUT_PP,
              GPIO_OSPEED_50MHZ,
              LED_RUN_PIN);

    gpio_init(LED_COM_PORT,
              GPIO_MODE_OUT_PP,
              GPIO_OSPEED_50MHZ,
              LED_COM_PIN);

    gpio_bit_reset(LED_RUN_PORT, LED_RUN_PIN);
    gpio_bit_reset(LED_COM_PORT, LED_COM_PIN);

    //DWT_Init();
    WS2812_TimingInit();

    for (i = 0; i < 2; i++)
    {
        s_gun_state[i].r = 0;
        s_gun_state[i].g = 0;
        s_gun_state[i].b = 0;

        s_gun_state[i].mode = LED_MODE_OFF;
        s_gun_state[i].period = 500;

        s_gun_state[i].blink_on = 0;
        s_gun_state[i].last_blink_tick = 0;

        s_gun_state[i].flow_index = 0;
        s_gun_state[i].flow_dir = 0;
        s_gun_state[i].last_flow_tick = 0;
			
				s_gun_state[i].breath_level = 0;
				s_gun_state[i].breath_dir = 0;
				s_gun_state[i].last_breath_tick = 0;
			
				s_gun_state[i].battery_soc = 0;
				s_gun_state[i].battery_flow_index = 0;
				s_gun_state[i].last_battery_tick = 0;
    }

    WS2812_Clear();

    s_led_dirty = 0;
}


/* =========================================================
 *                    旧接口保留，避免链接错误
 * ========================================================= */

void PWM_Control(LED_NUM_T num, uint8_t color, uint8_t pwmrate)
{
    (void)num;
    (void)color;
    (void)pwmrate;
}

void LedPWMSet(uint32_t ledport, uint32_t ledpin, uint32_t pwmpin, uint32_t pwmrate)
{
    (void)ledport;
    (void)ledpin;
    (void)pwmpin;
    (void)pwmrate;
}

void LED_Set(uint8_t gunid, uint8_t index, uint8_t color)
{
    uint8_t r = 0;
    uint8_t g = 0;
    uint8_t b = 0;
    uint16_t real_index = 0;

    if (gunid == 1)
    {
        if (index >= GUN_LED_NUM)
        {
            return;
        }

        real_index = GUN1_START_INDEX + index;
    }
    else if (gunid == 2)
    {
        if (index >= GUN_LED_NUM)
        {
            return;
        }

        real_index = GUN2_START_INDEX + index;
    }
    else
    {
        return;
    }

    if (color == 0)
    {
        r = 0xFF;
    }
    else if (color == 2)
    {
        g = 0xFF;
    }
    else if (color == 3)
    {
        b = 0xFF;
    }

    Pixel_Set(real_index, r, g, b);
    s_led_dirty = 1;
}

void LED_Flow_Update(void)
{
    LED_StatusRefresh(get_systick());
}

void LED_TestFlip(void)
{
    static uint8_t status = 0;

    switch (status)
    {
    case 0:
        LED_ControlRGB(0, 0xFF, 0x00, 0x00, LED_MODE_SOLID, 0);
        break;

    case 1:
        LED_ControlRGB(0, 0x00, 0xFF, 0x00, LED_MODE_SOLID, 0);
        break;

    case 2:
        LED_ControlRGB(0, 0x00, 0x00, 0xFF, LED_MODE_SOLID, 0);
        break;

    case 3:
        LED_ControlRGB(0, 0xFF, 0xFF, 0xFF, LED_MODE_SOLID, 0);
        break;

    case 4:
        LED_ControlRGB(0, 0x00, 0x00, 0x00, LED_MODE_OFF, 0);
        break;

    default:
        break;
    }

    status++;

    if (status >= 5)
    {
        status = 0;
    }
}

void Update_PWM_Duty(void)
{
}

void Apply_PWM(void)
{
}

void LED_Update(void)
{
    LED_StatusRefresh(get_systick());
}

void delay(uint32_t num, uint32_t time)
{
    uint32_t i;

    for (i = 0; i < num; i++)
    {
        delay_1ms(time);
    }
}

void setGunLed(uint8_t gunid, uint8_t func)
{
    (void)gunid;
    (void)func;
}

void Gun_StatusRefresh(void)
{
    LED_StatusRefresh(get_systick());
}