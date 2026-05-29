/***********************************************************
*	文件名: bootloader.c
*	描  述: 验证并加载App
*	时  间: 2022-10-17
*	作  者: CQ
***********************************************************/

#include "bootloader.h"
#include "md5.h"
#include "string.h"

static FIRMWAREINFO_t firmwareInfo;
static uint32_t CarryBuf[FLASH_PAGE_SIZE / sizeof(uint32_t)];//缓冲区为页大小


/*****************************************************************************
 函 数 名  : ClearUpdateSign
 功能描述  : 清除固件信息存储区
 输入参数  :
 输出参数  :
 返 回 值  :
 调用函数  :
 被调函数  :
*****************************************************************************/
void ClearUpdateInfo()
{
    /* 擦除升级标志所在的块8KByte */
    Flash_ErasePage(FRIMWARE_INFO_ADDRESS, FRIMWARE_INFO_SIZE / FLASH_PAGE_SIZE);
}

/*****************************************************************************
 函 数 名  : ClearAppBackupArea
 功能描述  : 擦除App备份区
 输入参数  :
 输出参数  :
 返 回 值  :
 调用函数  :
 被调函数  :
*****************************************************************************/
void ClearAppBackupArea()
{
    Flash_ErasePage(APP_BACKUP_ADDRESS, APP_BACKUP_SIZE / FLASH_PAGE_SIZE);
}

/*****************************************************************************
 函 数 名  : CopyApp
 功能描述  : 拷贝App
 输入参数  :
 输出参数  :
 返 回 值  :
 调用函数  :
 被调函数  :
*****************************************************************************/
void CopyApp(uint32_t SrcAddress, uint32_t DestAddress)
{
    uint32_t i;
    uint32_t pageNum;

    /* 擦除目标区域的40KByte */
    Flash_ErasePage(DestAddress, APP_SIZE / FLASH_PAGE_SIZE);

    pageNum	= (firmwareInfo.FirmwareSize / FLASH_PAGE_SIZE) + ((firmwareInfo.FirmwareSize % FLASH_PAGE_SIZE) != 0);
    /* 按页copy内容 */
    for(i = 0; i < pageNum; i++)
    {
        Flash_Program(DestAddress, (void*)SrcAddress, FLASH_PAGE_SIZE / 4);

        SrcAddress += FLASH_PAGE_SIZE;

        DestAddress += FLASH_PAGE_SIZE;
    }
    /* 擦除App备份区域的40KByte */
    ClearAppBackupArea();
}

/*****************************************************************************
 函 数 名  : LoadApp
 功能描述  : 加载备份区的App到App区
 输入参数  :
 输出参数  :
 返 回 值  :
 调用函数  :
 被调函数  :
*****************************************************************************/
void LoadApp()
{
    /* 从App备份区拷贝到App区 */
    CopyApp(APP_BACKUP_ADDRESS, APP_ADDRESS);
}


/*****************************************************************************
 函 数 名  : CheckFirmware
 功能描述  : App固件校验
 输入参数  :
 输出参数  :
 返 回 值  :
 调用函数  :
 被调函数  :
*****************************************************************************/
uint8_t CheckFirmware()
{
    uint32_t i;
    uint32_t pageNum;
    uint32_t addr = APP_BACKUP_ADDRESS;
    /* MD5初始化 */
    MD5_CTX md5;
    MD5Init(&md5);
    /* 先按页读取 */
    pageNum = firmwareInfo.FirmwareSize / FLASH_PAGE_SIZE;
    /* 读取并计算MD5 */
    for(i = 0; i < pageNum; i++)
    {
        Flash_Read(addr, CarryBuf, FLASH_PAGE_SIZE / 4);
        MD5Update(&md5, (void*)CarryBuf, FLASH_PAGE_SIZE);

        addr += FLASH_PAGE_SIZE;
    }
    /* 读取一页数据并计算剩下不足一页的数据的MD5 */
    Flash_Read(addr, CarryBuf, FLASH_PAGE_SIZE / 4);
    MD5Update(&md5, (void*)CarryBuf, firmwareInfo.FirmwareSize % FLASH_PAGE_SIZE);
    /* MD5计算完成 */
    MD5Final(&md5);
    /* MD5比对 */
    if(memcmp(firmwareInfo.FirmwareMD5, md5.digest, sizeof(md5.digest)))
    {
        return 0;
    }
    else
    {
        return 1;
    }
}

/*****************************************************************************
 函 数 名  : RunApplication
 功能描述  : 运行App
 输入参数  :
 输出参数  :
 返 回 值  :
 调用函数  :
 被调函数  :
*****************************************************************************/
void RunApplication(void)
{
    uint32_t msp            = *(uint32_t *)(APP_ADDRESS);
    uint32_t reset_vector   = *(uint32_t *)(APP_ADDRESS + 4);

    if (msp == 0xffffffff)
    {
        return;
    }

    __set_MSP(msp);

    APP_ENTRY app_entry = (APP_ENTRY)reset_vector;

		//重设中断向量表
		nvic_vector_table_set(FLASH_BASE, APP_ADDRESS - FLASH_BASE);
		
    app_entry();
}

/*****************************************************************************
 函 数 名  : bootloader_Check
 功能描述  : 检测是否需要加载App
 输入参数  :
 输出参数  :
 返 回 值  :
 调用函数  :
 被调函数  :
*****************************************************************************/
uint8_t bootloader_Check(void)
{
    Flash_Read(FRIMWARE_INFO_ADDRESS, (void*)&firmwareInfo, sizeof(firmwareInfo) / 4);

    return firmwareInfo.FirmwareSize != 0xFFFFFFFF;
}

/*****************************************************************************
 函 数 名  : bootloader
 功能描述  : bootloader入口
 输入参数  :
 输出参数  :
 返 回 值  :
 调用函数  :
 被调函数  :
*****************************************************************************/
void bootloader(void)
{
    /* 检查是否有新的固件需要加载 */
    if(bootloader_Check())
    {
        /* 检查校验固件 */
        if(CheckFirmware())
        {
            /* 加载App */
            LoadApp();
        }

        /* 清除升级标志 */
        ClearUpdateInfo();

        /* 复位 */
        NVIC_SystemReset();
    }

    /* 不需要升级，则直接运行App程序 */
    RunApplication();

    while(1)
    {
    }
}

