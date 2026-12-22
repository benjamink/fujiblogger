/* app.h -- FujiBlogger itself (app.c), run by each machine's main() once its screen and FujiNet
 * transport are ready. */
#ifndef APP_H
#define APP_H

/* The main menu until the user quits; returns the exit code */
int app_run(void);

#endif
