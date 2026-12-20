#ifndef CARD_SLOTS_H
#define CARD_SLOTS_H

#include "myflash.h"

/* Keep the existing two-halfword format. Deleted and erased slots are empty. */
enum { CARD_COUNT = 4 };
typedef struct {
    uint16_t words[CARD_COUNT][2];
    uint8_t active[CARD_COUNT];
} CardSlots;

extern CardSlots cards;

static inline int card_present(const uint16_t words[2])
{
    return !(words[0] == 0 && words[1] == 0) &&
           !(words[0] == UINT16_MAX && words[1] == UINT16_MAX);
}

static inline void card_encode(uint16_t words[2], const uint8_t uid[4])
{
    words[0] = (uint16_t)(uid[0] << 8 | uid[1]);
    words[1] = (uint16_t)(uid[2] << 8 | uid[3]);
}

static inline void cards_load(CardSlots *table)
{
    for (unsigned i = 0; i < CARD_COUNT; ++i) {
        stmflash_read(RFID_FLASH_BASE + 4U * i, table->words[i], 2);
        table->active[i] = card_present(table->words[i]);
    }
}

/* Returns the zero-based slot, or -1 if the UID is unregistered. */
static inline int cards_find(const CardSlots *table, const uint8_t uid[4])
{
    uint16_t key[2];
    card_encode(key, uid);
    for (unsigned i = 0; i < CARD_COUNT; ++i) {
        if (table->active[i] && table->words[i][0] == key[0] &&
            table->words[i][1] == key[1]) return (int)i;
    }
    return -1;
}

/* A null UID is the explicit delete operation. */
static inline HAL_StatusTypeDef cards_store(CardSlots *table, unsigned slot, const uint8_t *uid)
{
    if (slot >= CARD_COUNT) return HAL_ERROR;
    uint16_t value[2] = {0, 0};
    if (uid) {
        card_encode(value, uid);
        if (!card_present(value)) return HAL_ERROR;
    }

    HAL_StatusTypeDef status = stmflash_write(RFID_FLASH_BASE + 4U * slot, value, 2);
    CardSlots actual;
    cards_load(&actual);
    /* The flash driver can rewrite the whole page. Do not admit unexpected
       changes or reactivate a failed slot on a later, unrelated write. */
    for (unsigned i = 0; i < CARD_COUNT; ++i) {
        const uint16_t *expected = i == slot ? value : table->words[i];
        if (actual.words[i][0] != expected[0] || actual.words[i][1] != expected[1]) {
            actual.active[i] = 0;
            status = HAL_ERROR;
        }
        if (i != slot && !table->active[i]) actual.active[i] = 0;
    }
    if (status != HAL_OK) actual.active[slot] = 0;
    *table = actual;
    return status;
}

#endif
