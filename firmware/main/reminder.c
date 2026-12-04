// SPDX-License-Identifier: MIT
#include "reminder.h"
#include <stdio.h>
#include <string.h>

bool eg_remind_due(eg_warned_t *w, int *n, int max, const char *id, bool your_turn, bool ai,
                   int64_t deadline, int64_t now)
{
    if (!your_turn || ai || !deadline || !now || deadline - now > EG_REMIND_SECS) return false;
    for (int k = 0; k < *n; k++) {
        if (strcmp(w[k].id, id) != 0) continue;
        if (w[k].deadline == deadline) return false;   /* already told about this move */
        w[k].deadline = deadline;                       /* a later turn in the same game */
        return true;
    }
    if (*n >= max) return false;
    snprintf(w[*n].id, sizeof w[*n].id, "%s", id);
    w[*n].deadline = deadline;
    (*n)++;
    return true;
}

void eg_remind_prune(eg_warned_t *w, int *n, const char *const *live_ids, int live_n)
{
    int keep = 0;
    for (int k = 0; k < *n; k++) {
        bool live = false;
        for (int i = 0; i < live_n && !live; i++) live = strcmp(w[k].id, live_ids[i]) == 0;
        if (live) w[keep++] = w[k];
    }
    *n = keep;
}
