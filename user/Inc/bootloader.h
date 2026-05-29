/***********************************************************
*	文件名: bootloader.h
*	描  述: 验证并加载App
*	时  间: 2022-10-17
*	作  者: CQ
***********************************************************/

#ifndef __BOOT_TRANSLANT_H__
#define __BOOT_TRANSLANT_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "gd32f30x.h"
#include "flash.h"

#define BOOTLOADER_ADDRESS			(FLASH_TOTAL_START)													//END:0x08002000
#define BOOTLOADER_SIZE					(0x00002000UL)//8KByte
#define FRIMWARE_INFO_ADDRESS		(FLASH_TOTAL_START + BOOTLOADER_SIZE)				//END:0x08004000
#define FRIMWARE_INFO_SIZE			(0x00002000UL)//8KByte
#define APP_ADDRESS       			(FRIMWARE_INFO_ADDRESS + FRIMWARE_INFO_SIZE)//END:0x0800E000
#define APP_SIZE								(0x0000A000UL)//40KByte
#define APP_BACKUP_ADDRESS			(APP_ADDRESS + APP_SIZE)										//END:0x08018000
#define APP_BACKUP_SIZE					(0x0000A000UL)//40KByte
#define OTHER_PARA_ADDRESS			(APP_BACKUP_ADDRESS + APP_BACKUP_SIZE)			//END:0x08020000 SIZE:0x8000->32KB

typedef void (*APP_ENTRY)(void);


typedef struct
{
    uint32_t FirmwareSize;
    uint8_t FirmwareMD5[16];
} FIRMWAREINFO_t;


void bootloader(void);

void ClearUpdateInfo(void);

void ClearAppBackupArea(void);

#ifdef __cplusplus
}
#endif

#endif
