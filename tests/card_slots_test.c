/* Use the firmware's slot logic and the same two-halfword read/write API. */
#include "card_slots.h"
#include <stddef.h>

static uint16_t page[CARD_COUNT][2];
static unsigned writes;
static enum { NORMAL, FAIL_WRITE, BAD_READBACK, NEIGHBOR_CHANGED } fault;

void stmflash_read(uint32_t address, uint16_t *buf, uint16_t length)
{
    unsigned slot = (address - RFID_FLASH_BASE) / 4U;
    if (slot >= CARD_COUNT || length != 2) __builtin_trap();
    buf[0] = page[slot][0];
    buf[1] = page[slot][1];
}

HAL_StatusTypeDef stmflash_write(uint32_t address, uint16_t *buf, uint16_t length)
{
    unsigned slot = (address - RFID_FLASH_BASE) / 4U;
    if (slot >= CARD_COUNT || length != 2 || address % 4) __builtin_trap();
    ++writes;
    if (fault == FAIL_WRITE) return HAL_ERROR;
    page[slot][0] = buf[0];
    page[slot][1] = buf[1];
    if (fault == BAD_READBACK) page[slot][1] ^= 1U;
    if (fault == NEIGHBOR_CHANGED) page[(slot + 1) % CARD_COUNT][0] ^= 1U;
    return HAL_OK;
}

int run_tests(void)
{
    CardSlots table;
    const uint8_t empty[4] = {0}, erased[4] = {255, 255, 255, 255};
    const uint8_t id[4] = {0x12, 0x34, 0x56, 0x78}, other[4] = {0x23, 0x45, 0x67, 0x89};
    writes = 0;
    fault = NORMAL;
    for (unsigned i = 0; i < CARD_COUNT; ++i)
        page[i][0] = page[i][1] = UINT16_MAX;
    cards_load(&table);
    if (cards_find(&table, erased) >= 0) return 1;
    if (cards_store(&table, 0, empty) == HAL_OK ||
        cards_store(&table, 1, erased) == HAL_OK ||
        cards_store(&table, CARD_COUNT, id) == HAL_OK || writes) return 2;
    for (unsigned i = 0; i < CARD_COUNT; ++i) {
        if (cards_store(&table, i, id) != HAL_OK ||
            page[i][0] != 0x1234 || page[i][1] != 0x5678) return 3;
        cards_load(&table);
        if (cards_find(&table, id) != (int)i || cards_find(&table, other) >= 0) return 4;
        if (cards_store(&table, i, NULL) != HAL_OK || table.active[i]) return 5;
        cards_load(&table);
        if (cards_find(&table, empty) >= 0 || cards_find(&table, id) >= 0) return 6;
    }
    if (cards_store(&table, 2, id) != HAL_OK) return 7;
    if (cards_store(&table, 2, empty) == HAL_OK || cards_find(&table, id) != 2) return 14;
    fault = FAIL_WRITE;
    if (cards_store(&table, 2, NULL) == HAL_OK || table.active[2]) return 8;
    fault = NORMAL;
    if (cards_store(&table, 0, other) != HAL_OK || table.active[2]) return 9;
    /* On restart the unchanged persisted record is read again. */
    cards_load(&table);
    if (cards_find(&table, id) != 2 || cards_find(&table, other) != 0) return 10;
    fault = BAD_READBACK;
    if (cards_store(&table, 1, other) == HAL_OK || table.active[1] || !table.active[2]) return 11;
    fault = NEIGHBOR_CHANGED;
    if (cards_store(&table, 1, other) == HAL_OK || table.active[1] || table.active[2]) return 12;
    fault = NORMAL;
    if (cards_store(&table, 2, id) != HAL_OK || cards_find(&table, id) != 2) return 13;
    fault = FAIL_WRITE;
    if (cards_store(&table, 2, id) == HAL_OK || table.active[2]) return 15;
    return 0;
}
