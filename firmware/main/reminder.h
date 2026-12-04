// SPDX-License-Identifier: MIT
/* Two-hour move reminder: which games are due a banner. Pure logic, no ESP or LVGL, so the
 * desktop preview can test it. One banner per move deadline: a later turn in the same game
 * gets its own, and the same deadline never repeats across home polls. */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define EG_REMIND_SECS (2 * 3600)

typedef struct { char id[40]; int64_t deadline; } eg_warned_t;

/* true when this game should get a banner now; records it in w so it fires once per deadline */
bool eg_remind_due(eg_warned_t *w, int *n, int max, const char *id, bool your_turn, bool ai,
                   int64_t deadline, int64_t now);

/* forget games that are no longer in the home list, so the table never fills up */
void eg_remind_prune(eg_warned_t *w, int *n, const char *const *live_ids, int live_n);
