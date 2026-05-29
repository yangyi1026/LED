/***********************************************************
*	文件名: message.h
*	描  述: 消息处理
*	时  间: 2022-10-17
*	作  者: CQ
***********************************************************/

#ifndef __MESSAGE_H__
#define __MESSAGE_H__

#ifdef _cplusplus
extern "C" {
#endif

#include "gd32f30x.h"

#define OFFLINE_CHECK_TIME	10000

#define MAJOR_VERSION 1
#define MINOR_VERSION 0
#define PATCH_VERSION 0
	

uint8_t IsOnline(uint32_t tick);

uint8_t DealMessage(uint32_t tick);

void CheckOnline(uint32_t tick);

//uint8_t CtrlLed(uint16_t length, uint8_t *data);
	
//void SendReply(uint8_t cmd, uint8_t gunid,uint8_t status, const uint8_t *ver);
	
#ifdef _cplusplus
}
#endif

#endif
