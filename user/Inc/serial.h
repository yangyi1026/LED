/***********************************************************
*	文件名：serial.h
*	描  述：串口功能
*	时  间：2022-10-12
*	作  者：CQ
***********************************************************/

#ifndef __SERIAL_H__
#define __SERIAL_H__

#ifdef _cplusplus
extern "C" {
#endif

#include "gd32f30x.h"


void Serial_Init(void);

uint16_t Serial_Read(uint8_t *data);

void Serial_Send(uint8_t *data, uint16_t length);

void Serial_DealSend(uint32_t tick);



#ifdef _cplusplus
}
#endif

#endif
