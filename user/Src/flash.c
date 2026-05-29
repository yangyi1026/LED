/***********************************************************
*	文件名: flash.c
*	描  述: 内部flash操作
*	时  间: 2022-10-17
*	作  者: CQ
***********************************************************/
#include "flash.h"
#include "gd32f30x_fmc.h"


/**********************************************************
*	函数名:	Flash_ErasePage
*	描  述:	檫除flash指定地址开始的指定页数
*	时  间:	2022-10-18
*	作  者:	CQ
*	参  数:	none
**********************************************************/
void Flash_ErasePage(uint32_t startAddr, uint16_t counter)
{
	/* unlock the flash program/erase controller */
	fmc_unlock();
	
	/* clear all pending flags */
  fmc_flag_clear(FMC_FLAG_BANK0_END);
  fmc_flag_clear(FMC_FLAG_BANK0_WPERR);
  fmc_flag_clear(FMC_FLAG_BANK0_PGERR);
	
	/* erase the flash pages */
  for(int EraseCounter = 0; EraseCounter < counter; EraseCounter++){
      fmc_page_erase(startAddr + (FLASH_PAGE_SIZE * EraseCounter));
      fmc_flag_clear(FMC_FLAG_BANK0_END);
      fmc_flag_clear(FMC_FLAG_BANK0_WPERR);
      fmc_flag_clear(FMC_FLAG_BANK0_PGERR);
  }

  /* lock the main FMC after the erase operation */
  fmc_lock();	
}

/**********************************************************
*	函数名:	FLASH_Program
*	描  述:	写flash
*	时  间:	2022-10-18
*	作  者:	CQ
*	参  数:	none
**********************************************************/
void Flash_Program(uint32_t addr, uint32_t *data, uint16_t size)
{
		uint32_t ProgramAddr = addr;
    /* unlock the flash program/erase controller */
    fmc_unlock();

    /* program flash */
		for(int counter = 0; counter < size; counter++)
		{
        fmc_word_program(ProgramAddr, data[counter]);
        ProgramAddr += 4;
        fmc_flag_clear(FMC_FLAG_BANK0_END);
        fmc_flag_clear(FMC_FLAG_BANK0_WPERR);
        fmc_flag_clear(FMC_FLAG_BANK0_PGERR);
    }

    /* lock the main FMC after the program operation */
    fmc_lock();
}

/**********************************************************
*	函数名:	Flash_Read
*	描  述:	读flash
*	时  间:	2022-10-18
*	作  者:	CQ
*	参  数:	none
**********************************************************/
void Flash_Read(uint32_t addr, uint32_t *data, uint16_t size)
{
		uint32_t *srcData = (uint32_t *)addr;
	
		for(int counter = 0; counter < size; counter++)
		{
				data[counter] = srcData[counter];
    }
}

