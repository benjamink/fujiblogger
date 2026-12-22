/* splash.h -- FujiBlogger's start-up screen: the logo in the machine's block graphics. */
#ifndef SPLASH_H
#define SPLASH_H
#include <stdint.h>

/* The logo, one per machine (splash/gen_text.py): runs of row, column, colour role, characters, 0;
 * then FFh */
extern const uint8_t splash_art[];

/* Shows the logo and the version until a key is pressed, or for about 3 seconds */
void splash(void);

#endif
