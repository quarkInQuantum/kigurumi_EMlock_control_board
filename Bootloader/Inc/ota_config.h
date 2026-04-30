#ifndef OTA_CONFIG_H
#define OTA_CONFIG_H

#include <stdint.h>
#include <stdbool.h>

#define OTA_MAGIC            0x4F544143UL

#define APP_A_ADDR           0x08001000UL
#define APP_B_ADDR           0x08004800UL
#define APP_MAX_SIZE         0x00003700UL  /* 13.75KB */
#define FLASH_PAGE_SIZE      2048U
#define FLASH_PAGE_COUNT     16U
#define APP_PAGE_OFFSET      2U            /* App_A starts at page 2 */
#define APP_PAGE_COUNT       7U            /* 7 pages = 14KB */

/* dual config: one at tail of each partition, outside firmware area */
#define CONFIG_A_ADDR        0x08004780UL
#define CONFIG_B_ADDR        0x08007F00UL
#define CONFIG_A_PAGE        8U
#define CONFIG_B_PAGE        15U

typedef enum {
    OTA_STATE_IDLE          = 0,
    OTA_STATE_OTA_REQUEST   = 1,
    OTA_STATE_DOWNLOAD_DONE = 2,
    OTA_STATE_COPY_IN_PROG  = 3
} OTA_State;

typedef struct {
    uint32_t magic;
    uint32_t state;
    uint32_t app_b_crc;
    uint32_t app_b_size;
    uint32_t copy_page_index;
} OTA_Config;

static inline bool OTA_ConfigIsValid(const volatile OTA_Config *cfg) {
    return cfg->magic == OTA_MAGIC
        && cfg->state <= OTA_STATE_COPY_IN_PROG
        && cfg->app_b_size > 0
        && cfg->app_b_size <= APP_MAX_SIZE
        && cfg->copy_page_index < APP_PAGE_COUNT;
}

#endif
