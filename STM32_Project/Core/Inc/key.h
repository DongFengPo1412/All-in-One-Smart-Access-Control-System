#ifndef __KEY_H__
#define __KEY_H__

#include "main.h"

void Key_Init(void);
uint8_t Key_Scan(void);

typedef struct {
    uint32_t changed_at;
    uint8_t sampled;
    uint8_t stable;
} MenuKey;

uint8_t Key_PollMenu(MenuKey *key);
	
#endif
