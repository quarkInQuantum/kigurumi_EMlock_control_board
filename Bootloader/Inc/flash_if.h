#ifndef FLASH_IF_H
#define FLASH_IF_H

#include <stdint.h>

#define FLASH_KEY1  0x45670123UL
#define FLASH_KEY2  0xCDEF89ABUL

#define FLASH_OK             0
#define FLASH_ERR_PROG       1
#define FLASH_ERR_WRP        2
#define FLASH_ERR_PGA        3
#define FLASH_ERR_TIMEOUT    4

int Flash_Unlock(void) __attribute__((section(".RamFunc")));
int Flash_Lock(void) __attribute__((section(".RamFunc")));
int Flash_ErasePage(uint32_t page_num) __attribute__((section(".RamFunc")));
int Flash_ProgramDoubleWord(uint32_t addr, uint32_t data0, uint32_t data1) __attribute__((section(".RamFunc")));

#endif
