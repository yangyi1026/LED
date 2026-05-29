/***********************************************************
*	文件名: flash.h
*	描  述: 内部flash操作
*	时  间: 2022-10-17
*	作  者: CQ
***********************************************************/

#ifndef __FLASH_H__
#define __FLASH_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "gd32f30x.h"

#define FLASH_TOTAL_START	0x08000000UL
#define FLASH_TOTAL_END		0x08020000UL
#define FLASH_TOTAL_SIZE	0x00020000UL	//总大小128KB

#define	FLASH_PAGE_SIZE		0x00000800UL
#define FLASH_PAGE_NUM		(FLASH_TOTAL_SIZE / FLASH_PAGE_SIZE)


void Flash_ErasePage(uint32_t startAddr, uint16_t counter);

void Flash_Program(uint32_t addr, uint32_t *data, uint16_t size);

void Flash_Read(uint32_t addr, uint32_t *data, uint16_t size);


#ifdef __cplusplus
}
#endif

#endif
