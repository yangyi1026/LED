/***********************************************************
*	文件名：buffer.h
*	描  述：缓冲器
*	时  间：2022-10-12
*	作  者：CQ
***********************************************************/

#ifndef __BUFFER_H__
#define __BUFFER_H__

#ifdef _cplusplus
extern "C" {
#endif

#include "gd32f30x.h"

#define BUFFER_SIZE				128
#define BUFFER_NODE_SIZE	5

typedef struct{
	uint16_t length;
	uint8_t data[128];
}BUFFER_NODE_T;

typedef struct{
	volatile uint8_t head;
	volatile uint8_t tail;
	BUFFER_NODE_T node[10];
}BUFFER_T;


uint8_t BUF_IsFull(BUFFER_T *handle);

uint8_t BUF_IsEmpty(BUFFER_T *handle);

BUFFER_NODE_T *BUF_GetIdleNode(BUFFER_T *handle);

void BUF_PushDone(BUFFER_T *handle);

BUFFER_NODE_T *BUF_GerDataNode(BUFFER_T *handle);

void BUF_PopDone(BUFFER_T *handle);

uint16_t BUF_Pop(BUFFER_T *handle, uint8_t *data);

void BUF_Push(BUFFER_T *handle, uint16_t length, uint8_t *data);

#ifdef _cplusplus
}
#endif

#endif
