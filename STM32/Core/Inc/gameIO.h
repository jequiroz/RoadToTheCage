#ifndef GAME_IO_H
#define GAME_IO_H

#include <stdint.h>

/* These functions are implemented in the boilerplate's main.c. */
void gameIOWrite(const char *text);
void gameIOWriteNumber(int value);
int gameIOReadChoice(int maxChoice);
unsigned int gameIOSeed(void);

/* Call once for each received USART2 byte from the existing RX callback. */
void gameIOReceiveByte(uint8_t byte);

#endif
