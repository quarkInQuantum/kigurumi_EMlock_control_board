#include "stm32c0xx.h"
#include <stdint.h>

#define FLASH_KEY1  0x45670123UL
#define FLASH_KEY2  0xCDEF89ABUL

#define FLASH_OK             0
#define FLASH_ERR_TIMEOUT    4

__attribute__((section(".RamFunc")))
static int Flash_Unlock(void)
{
    if ((FLASH->CR & FLASH_CR_LOCK) != 0U) {
        FLASH->KEYR = FLASH_KEY1;
        FLASH->KEYR = FLASH_KEY2;
    }
    return ((FLASH->CR & FLASH_CR_LOCK) == 0U) ? FLASH_OK : FLASH_ERR_TIMEOUT;
}

__attribute__((section(".RamFunc")))
static int Flash_Lock(void)
{
    FLASH->CR |= FLASH_CR_LOCK;
    return FLASH_OK;
}

__attribute__((section(".RamFunc")))
int Flash_ErasePage(uint32_t page_num)
{
    int ret = FLASH_OK;
    volatile uint32_t to = 100000U;
    while ((FLASH->SR & FLASH_SR_BSY1) != 0U) { if (--to == 0U) return FLASH_ERR_TIMEOUT; }

    FLASH->SR = (FLASH_SR_EOP | FLASH_SR_PROGERR | FLASH_SR_WRPERR |
                 FLASH_SR_PGAERR | FLASH_SR_SIZERR | FLASH_SR_PGSERR);

    if (Flash_Unlock() != FLASH_OK) return FLASH_ERR_TIMEOUT;

    FLASH->CR &= ~(FLASH_CR_PNB_Msk | FLASH_CR_PER | FLASH_CR_PG | FLASH_CR_MER1);
    FLASH->CR |= FLASH_CR_PER | ((page_num << FLASH_CR_PNB_Pos) & FLASH_CR_PNB_Msk);
    FLASH->CR |= FLASH_CR_STRT;

    to = 100000U;
    while ((FLASH->SR & FLASH_SR_BSY1) != 0U) { if (--to == 0U) { ret = FLASH_ERR_TIMEOUT; break; } }

    if ((FLASH->SR & FLASH_SR_PROGERR) != 0U) ret = 1;
    if ((FLASH->SR & FLASH_SR_WRPERR)  != 0U) ret = 2;
    if ((FLASH->SR & FLASH_SR_PGAERR)  != 0U) ret = 3;

    FLASH->CR &= ~(FLASH_CR_PER | FLASH_CR_PNB_Msk);
    Flash_Lock();
    return ret;
}

__attribute__((section(".RamFunc")))
int Flash_ProgramWord(uint32_t addr, uint32_t data)
{
    int ret = FLASH_OK;
    volatile uint32_t to = 100000U;
    while ((FLASH->SR & FLASH_SR_BSY1) != 0U) { if (--to == 0U) return FLASH_ERR_TIMEOUT; }

    FLASH->SR = (FLASH_SR_EOP | FLASH_SR_PROGERR | FLASH_SR_WRPERR |
                 FLASH_SR_PGAERR | FLASH_SR_SIZERR | FLASH_SR_PGSERR);

    if (Flash_Unlock() != FLASH_OK) return FLASH_ERR_TIMEOUT;

    FLASH->CR &= ~(FLASH_CR_PER | FLASH_CR_PG | FLASH_CR_MER1);
    FLASH->CR |= FLASH_CR_PG;

    *(volatile uint32_t *)addr = data;

    to = 100000U;
    while ((FLASH->SR & FLASH_SR_BSY1) != 0U) { if (--to == 0U) { ret = FLASH_ERR_TIMEOUT; break; } }

    if ((FLASH->SR & FLASH_SR_PROGERR) != 0U) ret = 1;
    if ((FLASH->SR & FLASH_SR_WRPERR)  != 0U) ret = 2;
    if ((FLASH->SR & FLASH_SR_PGAERR)  != 0U) ret = 3;

    if (ret == FLASH_OK && *(volatile uint32_t *)addr != data) ret = 1;

    FLASH->CR &= ~FLASH_CR_PG;
    Flash_Lock();
    return ret;
}

/* OTA request: write config to trigger bootloader OTA mode */
int OTA_RequestUpdate(void)
{
    __disable_irq();

    /* erase config page */
    if (Flash_ErasePage(15) != FLASH_OK) {
        __enable_irq();
        return -1;
    }

    /* write magic (last, serves as commit) */
    const uint32_t words[] = {
        0xFFFFFFFFU,  /* magic placeholder, written last */
        1,            /* state = OTA_REQUEST */
        0, 0, 0       /* crc, size, copy_index = 0 */
    };
    uint32_t addr = 0x08007F00UL;

    for (int i = 1; i < 5; i++) {
        if (Flash_ProgramWord(addr + i * 4, words[i]) != FLASH_OK) {
            __enable_irq();
            return -1;
        }
    }
    /* write magic */
    if (Flash_ProgramWord(addr, 0x4F544143UL) != FLASH_OK) {
        __enable_irq();
        return -1;
    }

    __enable_irq();
    return 0;
}
