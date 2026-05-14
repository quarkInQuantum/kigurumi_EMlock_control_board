#include <stdint.h>
#include <stdbool.h>
#include "stm32c0xx.h"
#include "flash_if.h"
#include "ota_config.h"

/* ------------------------------------------------------------------ */
/* XMODEM protocol constants                                           */
/* ------------------------------------------------------------------ */
#define X_SOH       0x01
#define X_STX       0x02
#define X_EOT       0x04
#define X_ACK       0x06
#define X_NAK       0x15
#define X_CAN       0x18
#define X_CRC_REQ   'C'
#define X_PKT_1K    1024
#define X_PKT_128   128
#define X_RETRY_MAX 10
#define X_TIMEOUT_MS 3000

/* ------------------------------------------------------------------ */
/* GPIO helpers                                                         */
/* ------------------------------------------------------------------ */
#define GPIO_MODE_INPUT      0U
#define GPIO_MODE_OUTPUT     1U
#define GPIO_MODE_AF         2U
#define GPIO_MODE_ANALOG     3U

#define GPIO_OSPEED_LOW      0U
#define GPIO_OSPEED_HIGH     3U

#define GPIO_PUPD_NONE       0U
#define GPIO_PUPD_PU         1U
#define GPIO_PUPD_PD         2U

#define GPIO_AF1             1U

static void gpio_set(uint8_t pin, uint8_t mode, uint8_t af,
                     uint8_t ospeed, uint8_t pupd)
{
    uint32_t m  = GPIOA->MODER;
    uint32_t os = GPIOA->OSPEEDR;
    uint32_t pu = GPIOA->PUPDR;
    uint32_t sh = pin * 2U;

    m  = (m  & ~(3U << sh))  | ((mode   & 3U) << sh);
    os = (os & ~(3U << sh))  | ((ospeed & 3U) << sh);
    pu = (pu & ~(3U << sh))  | ((pupd   & 3U) << sh);

    GPIOA->MODER   = m;
    GPIOA->OSPEEDR = os;
    GPIOA->PUPDR   = pu;

    if (mode == GPIO_MODE_AF) {
        volatile uint32_t *afr = (pin < 8) ? &GPIOA->AFR[0] : &GPIOA->AFR[1];
        uint32_t ash = (pin & 7U) * 4U;
        *afr = (*afr & ~(0xFU << ash)) | ((af & 0xFU) << ash);
    }
}

/* ------------------------------------------------------------------ */
/* global buffers                                                       */
/* ------------------------------------------------------------------ */
static uint8_t xbuf[X_PKT_1K];
static uint8_t page_buf[FLASH_PAGE_SIZE] __attribute__((aligned(4)));

/* ------------------------------------------------------------------ */
/* minimal SystemInit                                                   */
/* ------------------------------------------------------------------ */
void SystemInit(void) { (void)0; }

/* ------------------------------------------------------------------ */
/* 48 MHz clock from HSI, 1 wait-state, using direct register access    */
/* ------------------------------------------------------------------ */
static void SystemClock_Config_48MHz(void)
{
    /* Enable HSI (HSION = bit 8) */
    RCC->CR |= RCC_CR_HSION;
    while (!(RCC->CR & RCC_CR_HSIRDY)) {}

    /* HSI divider = /1 (HSIDIV[2:0] = 000, bits [13:11] clear) */
    RCC->CR &= ~RCC_CR_HSIDIV_Msk;

    /* Flash 1 wait-state for 48 MHz */
    FLASH->ACR = (FLASH->ACR & ~FLASH_ACR_LATENCY_Msk) | 0x01U;

    /* AHB prescaler /1, APB prescaler /1 */
    RCC->CFGR &= ~(RCC_CFGR_HPRE_Msk | RCC_CFGR_PPRE_Msk);

    /* Switch SYSCLK to HSI (SW[1:0]=00, SWS[1:0] reads 00) */
    RCC->CFGR &= ~RCC_CFGR_SW_Msk;
    while ((RCC->CFGR & RCC_CFGR_SWS_Msk) != 0U) {}
}

/* ------------------------------------------------------------------ */
/* GPIO: clock enable, PA6(TPS2116_ST in), USART1 pins                  */
/* ------------------------------------------------------------------ */
static void GPIO_Init(void)
{
    /* Enable GPIOA, SYSCFG, USART1 clocks */
    RCC->IOPENR   |= RCC_IOPENR_GPIOAEN;
    RCC->APBENR2  |= RCC_APBENR2_SYSCFGEN | RCC_APBENR2_USART1EN;

    /* SYSCFG remap: PA9→PA11, PA10→PA12 */
    SYSCFG->CFGR1 |= SYSCFG_CFGR1_PA11_RMP | SYSCFG_CFGR1_PA12_RMP;

    /* PA6: input, no pull (TPS2116_ST) */
    gpio_set(6, GPIO_MODE_INPUT, 0, GPIO_OSPEED_LOW, GPIO_PUPD_NONE);

    /* PA9(maps to PA11): AF1, high speed, pull-up (USART1_TX) */
    gpio_set(9, GPIO_MODE_AF, GPIO_AF1, GPIO_OSPEED_HIGH, GPIO_PUPD_PU);

    /* PA10(maps to PA12): AF1, high speed, pull-up (USART1_RX) */
    gpio_set(10, GPIO_MODE_AF, GPIO_AF1, GPIO_OSPEED_HIGH, GPIO_PUPD_PU);
}

/* ------------------------------------------------------------------ */
/* USART1 at 2 Mbps                                                     */
/* ------------------------------------------------------------------ */
static void USART1_Init_2M(void)
{
    /* clock source = SYSCLK (USART1SEL[1:0] = 01) */
    RCC->CCIPR = (RCC->CCIPR & ~RCC_CCIPR_USART1SEL_Msk) | (1U << RCC_CCIPR_USART1SEL_Pos);

    USART1->CR1 = 0;
    USART1->CR2 = 0;
    USART1->CR3 = 0;
    USART1->CR1 = USART_CR1_TE | USART_CR1_RE;

    /* 2 Mbps: BRR = 48 MHz / 2 MHz = 24 */
    USART1->BRR = 24U << 4;

    USART1->CR1 |= USART_CR1_UE;
    while (!(USART1->ISR & USART_ISR_TEACK)) {}
    while (!(USART1->ISR & USART_ISR_REACK)) {}
}

/* ------------------------------------------------------------------ */
/* USART polled helpers                                                 */
/* ------------------------------------------------------------------ */
static void uart_putc(uint8_t c)
{
    while (!(USART1->ISR & USART_ISR_TXE_TXFNF)) {}
    USART1->TDR = c;
}

static int uart_getc_timeout(uint32_t ms)
{
    uint32_t deadline = ms * 48000U;
    uint32_t cnt = 0;
    while (!(USART1->ISR & USART_ISR_RXNE_RXFNE)) {
        if (++cnt >= deadline) return -1;
    }
    return (int)(USART1->RDR & 0xFFU);
}

/* ------------------------------------------------------------------ */
/* TPS2116_ST check                                                     */
/* ------------------------------------------------------------------ */
static inline bool PWR_IsUSB(void)
{
    return (GPIOA->IDR & (1U << 6)) != 0U;
}

/* ------------------------------------------------------------------ */
/* CRC16-CCITT for XMODEM                                               */
/* ------------------------------------------------------------------ */
static uint16_t crc16_ccitt(const uint8_t *data, uint32_t len)
{
    uint16_t crc = 0;
    while (len--) {
        crc ^= (uint16_t)(*data++) << 8;
        for (int i = 0; i < 8; i++)
            crc = (crc & 0x8000U) ? (crc << 1) ^ 0x1021U : (crc << 1);
    }
    return crc;
}

/* ------------------------------------------------------------------ */
/* software CRC32 for firmware image verification                       */
/* ------------------------------------------------------------------ */
static uint32_t crc32_update(uint32_t crc, const uint8_t *data, uint32_t len)
{
    while (len--) {
        crc ^= (uint32_t)(*data++);
        for (int i = 0; i < 8; i++)
            crc = (crc & 1U) ? (crc >> 1) ^ 0xEDB88320U : (crc >> 1);
    }
    return crc;
}

static uint32_t crc32_val(const uint8_t *data, uint32_t len)
{
    return ~crc32_update(0xFFFFFFFFU, data, len);
}

/* ------------------------------------------------------------------ */
/* Config helpers: write to Config_B (page 15, tail of App_B)          */
/* ------------------------------------------------------------------ */
static bool config_write_b(const OTA_Config *cfg)
{
    if (Flash_ErasePage(CONFIG_B_PAGE) != FLASH_OK) return false;

    uint32_t addr = CONFIG_B_ADDR;

    /* double-word 1 @ addr+8: {app_b_crc, app_b_size} */
    if (Flash_ProgramDoubleWord(addr + 8U, cfg->app_b_crc, cfg->app_b_size) != FLASH_OK)
        return false;

    /* double-word 2 @ addr+16: {copy_page_index, 0xFFFFFFFF} */
    if (Flash_ProgramDoubleWord(addr + 16U, cfg->copy_page_index, 0xFFFFFFFFU) != FLASH_OK)
        return false;

    /* double-word 3 @ addr+0: {magic, state} -- atomic commit */
    if (Flash_ProgramDoubleWord(addr, cfg->magic, cfg->state) != FLASH_OK)
        return false;

    return true;
}

/* ------------------------------------------------------------------ */
/* App validity check                                                   */
/* ------------------------------------------------------------------ */
static bool app_is_valid(uint32_t base)
{
    uint32_t sp = *(volatile uint32_t *)base;
    uint32_t pc = *(volatile uint32_t *)(base + 4);
    if (sp < 0x20000000U || sp > 0x20001800U) return false;
    if ((pc & 0xFFF00000U) != 0x08000000U) return false;
    if ((pc & 1U) == 0U) return false;
    return true;
}

/* ------------------------------------------------------------------ */
/* Jump to application                                                  */
/* ------------------------------------------------------------------ */
__attribute__((noreturn))
static void jump_to_app(uint32_t app_addr)
{
    uint32_t sp = *(volatile uint32_t *)app_addr;
    uint32_t pc = *(volatile uint32_t *)(app_addr + 4);

    __disable_irq();

    /* disable and clear all interrupts */
    NVIC->ICER[0] = 0xFFFFFFFFU;
    NVIC->ICPR[0] = 0xFFFFFFFFU;

    SysTick->CTRL = 0;
    SysTick->LOAD = 0;
    SysTick->VAL  = 0;

    USART1->CR1 = 0;

    SCB->VTOR = app_addr & SCB_VTOR_TBLOFF_Msk;

    __set_MSP(sp);
    __DSB();
    __ISB();

    ((void (*)(void))pc)();
    __builtin_unreachable();
}

/* ------------------------------------------------------------------ */
/* XMODEM-1K receive                                                    */
/* ------------------------------------------------------------------ */
static bool xmodem_receive(uint32_t *out_size, uint32_t *out_crc)
{
    int      hs_retry = 0;   /* initial handshake retries */
    int      retry    = 0;   /* per-packet NAK retries */
    bool     hs_done  = false;
    uint8_t  seq      = 1;
    uint32_t written  = 0;
    uint32_t crc_acc  = 0xFFFFFFFFU;
    bool     done     = false;

    /* erase App_B: pages 9-15 (7 pages, 14KB) */
    for (uint32_t p = 9U; p < 16U; p++) {
        if (Flash_ErasePage(p) != FLASH_OK) return false;
    }

    uart_putc(X_CRC_REQ);

    while (!done) {
        int c;
        uint32_t elapsed = 0;
        do {
            c = uart_getc_timeout(1);
            if (c < 0 && ++elapsed >= (uint32_t)X_TIMEOUT_MS) {
                if (!hs_done) {
                    if (hs_retry++ >= X_RETRY_MAX) return false;
                    uart_putc(X_CRC_REQ);
                } else {
                    if (retry++ >= X_RETRY_MAX) return false;
                    uart_putc(X_NAK);
                }
                elapsed = 0;
            }
        } while (c < 0);

        switch (c) {
        default:
            break;
        case X_EOT:
            uart_putc(X_ACK);
            done = true;
            break;
        case X_CAN:
            return false;
        case X_SOH:
        case X_STX: {
            hs_done = true;  /* handshake complete, switch to packet retries */
            retry   = 0;
            uint32_t pkt_size = (c == X_STX) ? X_PKT_1K : X_PKT_128;
            uint8_t  blk      = (uint8_t)uart_getc_timeout(100);
            uint8_t  blk_inv  = (uint8_t)uart_getc_timeout(100);

            for (uint32_t i = 0; i < pkt_size; i++) {
                int b = uart_getc_timeout(100);
                xbuf[i] = (b >= 0) ? (uint8_t)b : 0x1AU;
            }

            int crc_hi = uart_getc_timeout(100);
            int crc_lo = uart_getc_timeout(100);
            uint16_t recv_crc = (uint16_t)(
                (((crc_hi >= 0 ? (uint8_t)crc_hi : 0) << 8) |
                 (crc_lo >= 0 ? (uint8_t)crc_lo : 0)));

            uint16_t calc_crc = crc16_ccitt(xbuf, pkt_size);

            if (blk == (uint8_t)(seq - 1) && calc_crc == recv_crc) {
                uart_putc(X_ACK); /* duplicate, skip */
                break;
            }

            if (blk != seq || (uint8_t)(blk + blk_inv) != 0xFFU || calc_crc != recv_crc) {
                uart_putc(X_NAK);
                if (++retry >= X_RETRY_MAX) return false;
                break;
            }

            /* write to App_B with double-word programming + bounds check */
            uint32_t fa = APP_B_ADDR + written;
            uint32_t limit = APP_B_ADDR + APP_MAX_SIZE;
            for (uint32_t i = 0; i < pkt_size; i += 8) {
                if (fa + i + 8U > limit) break;
                uint32_t w0 = ((uint32_t)xbuf[i])   | ((uint32_t)xbuf[i+1] << 8) |
                              ((uint32_t)xbuf[i+2] << 16) | ((uint32_t)xbuf[i+3] << 24);
                uint32_t w1 = ((uint32_t)xbuf[i+4]) | ((uint32_t)xbuf[i+5] << 8) |
                              ((uint32_t)xbuf[i+6] << 16) | ((uint32_t)xbuf[i+7] << 24);
                __disable_irq();
                int r = Flash_ProgramDoubleWord(fa + i, w0, w1);
                __enable_irq();
                if (r != FLASH_OK) return false;
            }

            crc_acc = crc32_update(crc_acc, xbuf, pkt_size);

            written += pkt_size;
            seq++;
            retry = 0;
            uart_putc(X_ACK);

            if (written >= APP_MAX_SIZE) done = true;
            break;
        }
        }
    }

    *out_size = written;
    *out_crc  = ~crc_acc;
    return true;
}

/* ------------------------------------------------------------------ */
/* Copy from App_B to App_A                                              */
/* ------------------------------------------------------------------ */
static bool copy_app_b_to_a(uint32_t size, uint32_t expected_crc)
{
    uint32_t pages = (size + FLASH_PAGE_SIZE - 1U) / FLASH_PAGE_SIZE;

    for (uint32_t p = 0; p < pages; p++) {
        OTA_Config cfg = {
            .magic = OTA_MAGIC, .state = OTA_STATE_COPY_IN_PROG,
            .app_b_crc = expected_crc, .app_b_size = size,
            .copy_page_index = p,
        };
        config_write_b(&cfg);

        const uint8_t *src = (const uint8_t *)(APP_B_ADDR + p * FLASH_PAGE_SIZE);
        for (uint32_t i = 0; i < FLASH_PAGE_SIZE; i++) page_buf[i] = src[i];

        __disable_irq();
        if (Flash_ErasePage(APP_PAGE_OFFSET + p) != FLASH_OK) {
            __enable_irq();
            return false;
        }

        uint32_t tgt = APP_A_ADDR + p * FLASH_PAGE_SIZE;
        for (uint32_t i = 0; i < FLASH_PAGE_SIZE; i += 8) {
            uint32_t w0 = ((uint32_t)page_buf[i])   | ((uint32_t)page_buf[i+1] << 8) |
                          ((uint32_t)page_buf[i+2] << 16) | ((uint32_t)page_buf[i+3] << 24);
            uint32_t w1 = ((uint32_t)page_buf[i+4]) | ((uint32_t)page_buf[i+5] << 8) |
                          ((uint32_t)page_buf[i+6] << 16) | ((uint32_t)page_buf[i+7] << 24);
            if (Flash_ProgramDoubleWord(tgt + i, w0, w1) != FLASH_OK) {
                __enable_irq();
                return false;
            }
        }
        __enable_irq();
    }

    return crc32_val((const uint8_t *)APP_A_ADDR, size) == expected_crc;
}

/* ------------------------------------------------------------------ */
/* main                                                                 */
/* ------------------------------------------------------------------ */
int main(void)
{
    SystemClock_Config_48MHz();
    GPIO_Init();
    USART1_Init_2M();

    /* dual config: prefer Config_B, fall back to Config_A */
    const volatile OTA_Config *cfg = (const volatile OTA_Config *)CONFIG_B_ADDR;
    bool cfg_valid = OTA_ConfigIsValid(cfg);
    if (!cfg_valid) {
        cfg = (const volatile OTA_Config *)CONFIG_A_ADDR;
        cfg_valid = OTA_ConfigIsValid(cfg);
    }
    OTA_State state = cfg_valid ? (OTA_State)cfg->state : OTA_STATE_IDLE;

    /* --- COPY_IN_PROGRESS: resume --- */
    if (cfg_valid && state == OTA_STATE_COPY_IN_PROG) {
        bool ok = true;
        uint32_t pages = (cfg->app_b_size + FLASH_PAGE_SIZE - 1U) / FLASH_PAGE_SIZE;
        for (uint32_t p = cfg->copy_page_index; p < pages; p++) {
            OTA_Config prog = {
                .magic = OTA_MAGIC, .state = OTA_STATE_COPY_IN_PROG,
                .app_b_crc = cfg->app_b_crc, .app_b_size = cfg->app_b_size,
                .copy_page_index = p,
            };
            config_write_b(&prog);

            const uint8_t *src = (const uint8_t *)(APP_B_ADDR + p * FLASH_PAGE_SIZE);
            for (uint32_t i = 0; i < FLASH_PAGE_SIZE; i++) page_buf[i] = src[i];

            __disable_irq();
            if (Flash_ErasePage(APP_PAGE_OFFSET + p) != FLASH_OK) {
                __enable_irq();
                ok = false;
                break;
            }

            uint32_t tgt = APP_A_ADDR + p * FLASH_PAGE_SIZE;
            bool prog_fail = false;
            for (uint32_t i = 0; i < FLASH_PAGE_SIZE; i += 8) {
                uint32_t w0 = ((uint32_t)page_buf[i])   | ((uint32_t)page_buf[i+1] << 8) |
                              ((uint32_t)page_buf[i+2] << 16) | ((uint32_t)page_buf[i+3] << 24);
                uint32_t w1 = ((uint32_t)page_buf[i+4]) | ((uint32_t)page_buf[i+5] << 8) |
                              ((uint32_t)page_buf[i+6] << 16) | ((uint32_t)page_buf[i+7] << 24);
                if (Flash_ProgramDoubleWord(tgt + i, w0, w1) != FLASH_OK) {
                    prog_fail = true;
                    break;
                }
            }
            __enable_irq();
            if (prog_fail) { ok = false; break; }
        }
        if (ok && crc32_val((const uint8_t *)APP_A_ADDR, cfg->app_b_size) == cfg->app_b_crc) {
            OTA_Config d = { .magic = OTA_MAGIC, .state = OTA_STATE_IDLE };
            config_write_b(&d);
            jump_to_app(APP_A_ADDR);
        }
    }

    /* --- DOWNLOAD_DONE: copy B→A --- */
    if (cfg_valid && state == OTA_STATE_DOWNLOAD_DONE) {
        if (copy_app_b_to_a(cfg->app_b_size, cfg->app_b_crc)) {
            OTA_Config d = { .magic = OTA_MAGIC, .state = OTA_STATE_IDLE };
            config_write_b(&d);
            jump_to_app(APP_A_ADDR);
        }
    }

    /* --- OTA_REQUEST: download --- */
    if (cfg_valid && state == OTA_STATE_OTA_REQUEST) {
        if (PWR_IsUSB()) {
            uint32_t sz = 0, crc = 0;
            if (xmodem_receive(&sz, &crc) && sz > 0) {
                OTA_Config d = {
                    .magic = OTA_MAGIC, .state = OTA_STATE_DOWNLOAD_DONE,
                    .app_b_crc = crc, .app_b_size = sz,
                };
                config_write_b(&d);
                if (copy_app_b_to_a(sz, crc)) {
                    OTA_Config idl = { .magic = OTA_MAGIC, .state = OTA_STATE_IDLE };
                    config_write_b(&idl);
                    jump_to_app(APP_A_ADDR);
                }
            }
        }
        OTA_Config clr = { .magic = OTA_MAGIC, .state = OTA_STATE_IDLE };
        config_write_b(&clr);
    }

    /* --- IDLE / fallback --- */
    if (app_is_valid(APP_A_ADDR)) jump_to_app(APP_A_ADDR);

    /* recovery: USB present → try download */
    if (PWR_IsUSB()) {
        uint32_t sz = 0, crc = 0;
        if (xmodem_receive(&sz, &crc) && sz > 0) {
            if (copy_app_b_to_a(sz, crc)) {
                OTA_Config idl = { .magic = OTA_MAGIC, .state = OTA_STATE_IDLE };
                config_write_b(&idl);
                jump_to_app(APP_A_ADDR);
            }
        }
    }

    while (1) { __WFI(); }
}
