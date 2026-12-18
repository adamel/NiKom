#ifndef NIKOM_PLATFORM_UI_H
#define NIKOM_PLATFORM_UI_H

#include "NiKomCompat.h"

#ifdef NIKOM_AMIGA

#include <intuition/intuition.h>
#include <proto/intuition.h>

#else /* !NIKOM_AMIGA */

#include <stddef.h>

struct Screen;
struct NewWindow;
struct Window {
  int placeholder;
};

#define CloseWindow(win) ((void)(win))
#define SetWindowTitles(win, wt, st) \
  do { (void)(win); (void)(wt); (void)(st); } while (0)
#define DisplayBeep(scr) ((void)(scr))

#endif /* NIKOM_AMIGA */

#endif /* NIKOM_PLATFORM_UI_H */
