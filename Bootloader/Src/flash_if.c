#include "flash_if.h"
#include "stm32c0xx.h"

__attribute__((section(".RamFunc")))
int Flash_Unlock(void)
{
    if ((FLASH->CR & FLASH_CR_LOCK) != 0U) {
        FLASH->KEYR = FLASH_KEY1;
        FLASH->KEYR = FLASH_KEY2;
    }
    if ((FLASH->CR & FLASH_CR_LOCK) != 0U) {
        return FLASH_ERR_TIMEOUT;
    }
    return FLASH_OK;
}

__attribute__((section(".RamFunc")))
int Flash_Lock(void)
{
    FLASH->CR |= FLASH_CR_LOCK;
    return FLASH_OK;
}

__attribute__((section(".RamFunc")))
int Flash_ErasePage(uint32_t page_num)
{
    int ret = FLASH_OK;
    volatile uint32_t timeout;

    timeout = 100000U;
    while ((FLASH->SR & FLASH_SR_BSY1) != 0U) {
        if (--timeout == 0U) return FLASH_ERR_TIMEOUT;
    }

    FLASH->SR = (FLASH_SR_EOP | FLASH_SR_PROGERR | FLASH_SR_WRPERR |
                 FLASH_SR_PGAERR | FLASH_SR_SIZERR | FLASH_SR_PGSERR);

    if (Flash_Unlock() != FLASH_OK) return FLASH_ERR_TIMEOUT;

    FLASH->CR &= ~(FLASH_CR_PNB_Msk | FLASH_CR_PER | FLASH_CR_PG | FLASH_CR_MER1);
    FLASH->CR |= FLASH_CR_PER;
    FLASH->CR |= (page_num << FLASH_CR_PNB_Pos) & FLASH_CR_PNB_Msk;

    FLASH->CR |= FLASH_CR_STRT;

    timeout = 100000U;
    while ((FLASH->SR & FLASH_SR_BSY1) != 0U) {
        if (--timeout == 0U) { ret = FLASH_ERR_TIMEOUT; break; }
    }

    if ((FLASH->SR & FLASH_SR_PROGERR) != 0U) ret = FLASH_ERR_PROG;
    if ((FLASH->SR & FLASH_SR_WRPERR)  != 0U) ret = FLASH_ERR_WRP;
    if ((FLASH->SR & FLASH_SR_PGAERR)  != 0U) ret = FLASH_ERR_PGA;

    FLASH->CR &= ~(FLASH_CR_PER | FLASH_CR_PNB_Msk);

    Flash_Lock();
    return ret;
}

__attribute__((section(".RamFunc")))
int Flash_ProgramDoubleWord(uint32_t addr, uint32_t data0, uint32_t data1)
{
    int ret = FLASH_OK;
    volatile uint32_t timeout;

    timeout = 100000U;
    while ((FLASH->SR & FLASH_SR_BSY1) != 0U) {
        if (--timeout == 0U) return FLASH_ERR_TIMEOUT;
    }

    FLASH->SR = (FLASH_SR_EOP | FLASH_SR_PROGERR | FLASH_SR_WRPERR |
                 FLASH_SR_PGAERR | FLASH_SR_SIZERR | FLASH_SR_PGSERR);

    if (Flash_Unlock() != FLASH_OK) return FLASH_ERR_TIMEOUT;

    FLASH->CR &= ~(FLASH_CR_PER | FLASH_CR_PG | FLASH_CR_MER1);
    FLASH->CR |= FLASH_CR_PG;

    *(volatile uint32_t *)(addr)      = data0;
    *(volatile uint32_t *)(addr + 4U) = data1;

    timeout = 100000U;
    while ((FLASH->SR & FLASH_SR_BSY1) != 0U) {
        if (--timeout == 0U) { ret = FLASH_ERR_TIMEOUT; break; }
    }

    if ((FLASH->SR & FLASH_SR_PROGERR) != 0U) ret = FLASH_ERR_PROG;
    if ((FLASH->SR & FLASH_SR_WRPERR)  != 0U) ret = FLASH_ERR_WRP;
    if ((FLASH->SR & FLASH_SR_PGAERR)  != 0U) ret = FLASH_ERR_PGA;

    if (ret == FLASH_OK && *(volatile uint32_t *)addr != data0) {
        ret = FLASH_ERR_PROG;
    }

    FLASH->CR &= ~FLASH_CR_PG;

    Flash_Lock();
    return ret;
}
