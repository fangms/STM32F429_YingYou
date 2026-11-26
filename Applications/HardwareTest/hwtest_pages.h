#ifndef HWTEST_PAGES_H
#define HWTEST_PAGES_H
#include "board_test.h"
unsigned HWTestPages_ItemCount(unsigned page);
bool HWTestPages_Draw(const BoardTest *test, volatile uint16_t *pixels, size_t capacity, uint32_t tick);
#endif
