#include "stm32c0xx.h"
#include <stdint.h>

#define FLASH_KEY1  0x45670123UL
#define FLASH_KEY2  0xCDEF89ABUL

#define FLASH_OK             0
#define FLASH_ERR_PROG       1
#define FLASH_ERR_WRP        2
#define FLASH_ERR_PGA        3
#define FLASH_ERR_TIMEOUT    4

#define OTA_MAGIC            0x4F544143UL
#define OTA_STATE_IDLE        0U
#define OTA_STATE_OTA_REQUEST 1U
#define CONFIG_B_ADDR        0x08007F00UL
#define CONFIG_B_PAGE        15U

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

    if ((FLASH->SR & FLASH_SR_PROGERR) != 0U) ret = FLASH_ERR_PROG;
    if ((FLASH->SR & FLASH_SR_WRPERR)  != 0U) ret = FLASH_ERR_WRP;
    if ((FLASH->SR & FLASH_SR_PGAERR)  != 0U) ret = FLASH_ERR_PGA;

    FLASH->CR &= ~(FLASH_CR_PER | FLASH_CR_PNB_Msk);
    Flash_Lock();
    return ret;
}

__attribute__((section(".RamFunc")))
static int Flash_ProgramDoubleWord(uint32_t addr, uint32_t data0, uint32_t data1)
{
    int ret = FLASH_OK;
    volatile uint32_t to = 100000U;
    while ((FLASH->SR & FLASH_SR_BSY1) != 0U) { if (--to == 0U) return FLASH_ERR_TIMEOUT; }

    FLASH->SR = (FLASH_SR_EOP | FLASH_SR_PROGERR | FLASH_SR_WRPERR |
                 FLASH_SR_PGAERR | FLASH_SR_SIZERR | FLASH_SR_PGSERR);

    if (Flash_Unlock() != FLASH_OK) return FLASH_ERR_TIMEOUT;

    FLASH->CR &= ~(FLASH_CR_PER | FLASH_CR_PG | FLASH_CR_MER1);
    FLASH->CR |= FLASH_CR_PG;

    *(volatile uint32_t *)(addr)      = data0;
    *(volatile uint32_t *)(addr + 4U) = data1;

    to = 100000U;
    while ((FLASH->SR & FLASH_SR_BSY1) != 0U) { if (--to == 0U) { ret = FLASH_ERR_TIMEOUT; break; } }

    if ((FLASH->SR & FLASH_SR_PROGERR) != 0U) ret = FLASH_ERR_PROG;
    if ((FLASH->SR & FLASH_SR_WRPERR)  != 0U) ret = FLASH_ERR_WRP;
    if ((FLASH->SR & FLASH_SR_PGAERR)  != 0U) ret = FLASH_ERR_PGA;

    if (ret == FLASH_OK && *(volatile uint32_t *)addr != data0) ret = FLASH_ERR_PROG;

    FLASH->CR &= ~FLASH_CR_PG;
    Flash_Lock();
    return ret;
}

/* OTA request: write OTA_REQUEST to Config_B */
int OTA_RequestUpdate(void)
{
    __disable_irq();

    /* erase config page */
    if (Flash_ErasePage(CONFIG_B_PAGE) != FLASH_OK) {
        __enable_irq();
        return -1;
    }

    uint32_t addr = CONFIG_B_ADDR;

    /* double-word 1 @ addr+8: {0, 0} (crc/size placeholders) */
    if (Flash_ProgramDoubleWord(addr + 8U, 0U, 0U) != FLASH_OK) {
        __enable_irq();
        return -1;
    }

    /* double-word 2 @ addr+0: {OTA_MAGIC, OTA_STATE_OTA_REQUEST} -- atomic commit */
    if (Flash_ProgramDoubleWord(addr, OTA_MAGIC, OTA_STATE_OTA_REQUEST) != FLASH_OK) {
        __enable_irq();
        return -1;
    }

    __enable_irq();
    return 0;
}

/* Init OTA config area to IDLE state on first boot.
 * Writes {magic=OTA_MAGIC, state=IDLE, app_b_crc=0, app_b_size=1,
 *         copy_page_index=0} to Config_B (page 15 tail).
 * Returns 0 on success, negative on error.
 */
int OTA_ConfigInit(void)
{
    /* Already initialized — skip erase to preserve flash endurance */
    volatile uint32_t *cfg_magic = (volatile uint32_t *)CONFIG_B_ADDR;
    if (*cfg_magic == OTA_MAGIC) {
        return 0;
    }

    __disable_irq();

    if (Flash_ErasePage(CONFIG_B_PAGE) != FLASH_OK) {
        __enable_irq();
        return -1;
    }

    uint32_t addr = CONFIG_B_ADDR;

    /* dw1 @ addr+8: {app_b_crc=0, app_b_size=1 (>0 to pass OTA_ConfigIsValid)} */
    if (Flash_ProgramDoubleWord(addr + 8U, 0U, 1U) != FLASH_OK) {
        __enable_irq();
        return -2;
    }

    /* dw2 @ addr+16: {copy_page_index=0, reserved=0xFFFFFFFF} */
    if (Flash_ProgramDoubleWord(addr + 16U, 0U, 0xFFFFFFFFU) != FLASH_OK) {
        __enable_irq();
        return -3;
    }

    /* dw3 @ addr+0: {magic, state=IDLE} — atomic commit last */
    if (Flash_ProgramDoubleWord(addr, OTA_MAGIC, OTA_STATE_IDLE) != FLASH_OK) {
        __enable_irq();
        return -4;
    }

    __enable_irq();
    return 0;
}
