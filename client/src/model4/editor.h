/* editor.h -- the full-screen editor for a post's Markdown (doc.h). */
#ifndef EDITOR_H
#define EDITOR_H
#include <stdint.h>

/* The lowest position changed since editor() started, or since save() last reset it to DOC_ALL */
extern uint16_t ed_changed_from;

/* Edits doc under `title` until F1 saves (save() returns 1) or BREAK leaves. Returns 1 when saved.
 * save() may put a message on the status row; the editor keeps the text when it returns 0. */
uint8_t editor(const char *title, uint8_t (*save)(void));

#endif
