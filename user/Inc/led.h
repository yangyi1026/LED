#ifndef __LED_H__
#define __LED_H__

#include "gd32f30x.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

#define LED_TOTAL_NUM       30
#define GUN_LED_NUM         15

#define GUN1_START_INDEX    0
#define GUN2_START_INDEX    15

/*
#define GUN1_START_INDEX    15
#define GUN2_START_INDEX    0        //GUN:  left right change
*/


#define WS2812_PORT         GPIOA
#define WS2812_PIN          GPIO_PIN_1     //PA1
#define WS2812_RCU          RCU_GPIOA


#define LED_RUN_PORT        GPIOC
#define LED_RUN_PIN         GPIO_PIN_13

#define LED_COM_PORT        GPIOC
#define LED_COM_PIN         GPIO_PIN_14

#define LED_RUN_RCU         RCU_GPIOC
#define LED_COM_RCU         RCU_GPIOC

    typedef enum
    {
        LED_OFF = 0,
        LED_ON = 1

    } LED_STA_T;

    typedef enum
    {
        LED_NUM_1 = (1 << 1),
        LED_NUM_2 = (1 << 2),
        LED_NUM_3 = (1 << 3),
        LED_NUM_ALL = ((1 << 1) | (1 << 2) | (1 << 3)),
    } LED_NUM_T;

    typedef enum
    {
        LED_COLOR_OFF = 0,
        LED_COLOR_R = (1 << 1),
        LED_COLOR_G = (1 << 2),
        LED_COLOR_B = (1 << 3),
        LED_COLOR_RG = ((1 << 1) | (1 << 2)),
        LED_COLOR_GB = ((1 << 2) | (1 << 3)),
        LED_COLOR_BR = ((1 << 1) | (1 << 3)),
        LED_COLOR_ALL = ((1 << 1) | (1 << 2) | (1 << 3))
    } LED_COLOR_T;

    typedef enum
    {
        PWM_COLOR_R = 3,
        PWM_COLOR_G = 2,
        PWM_COLOR_B = 1,
    } PWM_COLOR_T;

    typedef enum
    {
        LED_MODE_OFF = 0,   //  ³£Ãð
        LED_MODE_SOLID,     //  ³£ÁÁ
        LED_MODE_BLINK,     //	ÉÁË¸
        LED_MODE_BREATH,    //	ºôÎü
        LED_MODE_FLOW,      //	Á÷Ë®
        LED_MODE_LIGHTSHOW, //	µÆ¹âÐã
				LED_MODE_BATTERY,
    } LED_Mode_t;

    void LED_Init(void);

    void LED_RunFlip(void);
    void LED_TestFlip(void);
    void Update_PWM_Duty(void);
    void Apply_PWM(void);
    void LED_Update(void);
    void LED_Flow_Update(void);

    void LED_ComFlip(void);

    void delay(uint32_t num, uint32_t time);

    void GUN1_StatusRefresh(uint32_t tick);
    void GUN2_StatusRefresh(uint32_t tick);

    void LED_Control(uint8_t gunid, LED_COLOR_T color, LED_STA_T sta, LED_Mode_t mode, uint32_t blinkTick); // LED_Control(uint8_t gunid, LED_COLOR_T color, LED_STA_T sta, uint32_t binkTick,uint8_t light);
				
    void PWM_Control(LED_NUM_T num, uint8_t color, uint8_t pwmrate);
///////////////
		void LED_ControlRGB(uint8_t gunid,
                    uint8_t r,
                    uint8_t g,
                    uint8_t b,
                    LED_Mode_t mode,
                    uint32_t blinkTick);  //new
		void LED_StatusRefresh(uint32_t tick);//new
		
		
		void LED_ForceAllRGB(uint8_t r, uint8_t g, uint8_t b); //new
		
		void LED_ControlBattery(uint8_t gunid, uint8_t soc);  //show battery 
////////////////
#ifdef __cplusplus
}
#endif

#endif /* end __LED_H__ define */
		
