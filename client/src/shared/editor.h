/* editor.h -- the full-screen editor for a post's Markdown (doc.h). */
#ifndef EDITOR_H
#define EDITOR_H
#include <stdint.h>

/* The lowest position changed since editor() started, or since save() last reset it to DOC_ALL */
extern uint16_t ed_changed_from;

/* The first screen line shown: set it before editor(), which starts there and leaves it where it ended. */
extern uint16_t ed_top;

/* How editor() ended: ED_LEFT with doc as it was, ED_DISCARDED with changes in doc that were not saved,
 * ED_GONE when command() ended it */
enum { ED_LEFT = 0, ED_SAVED = 1, ED_DISCARDED = 2, ED_GONE = 3 };

/* Edits doc under `title` until K_SAVE saves (save() returns 1) or K_BACK leaves. save() may put a
 * message on the status row; the editor keeps the text when it returns 0. command(key), 0 for none, does
 * K_PUB and K_KILL with a message on the status row, and returns 1 to end the editor. start_changed:
 * something was already changed (the title, say), so K_BACK asks before leaving. */
uint8_t editor(const char *title, uint8_t (*save)(void), uint8_t (*command)(int key), uint8_t start_changed);

#endif
