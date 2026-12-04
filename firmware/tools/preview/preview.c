/* SPDX-License-Identifier: MIT */
/* Renders the game screen headlessly at 800x480 and writes a BMP. render.sh turns it into a PNG. */
#include "chess_pos.h"
#include "lvgl.h"
#include "ui_game.h"
#include "ui_screens.h"
#include "theme_rt.h"
#include "reminder.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define W 800
#define H 480

static uint32_t fb[W * H];

static void flush(lv_display_t *d, const lv_area_t *a, uint8_t *px)
{
    int w = a->x2 - a->x1 + 1;
    for (int y = a->y1; y <= a->y2; y++)
        memcpy(&fb[y * W + a->x1], px + (size_t)(y - a->y1) * w * 4, (size_t)w * 4);
    lv_display_flush_ready(d);
}

static void write_bmp(const char *path)
{
    FILE *f = fopen(path, "wb");
    if (!f) { perror(path); return; }
    uint32_t size = 54 + W * H * 4;
    uint8_t h[54] = {'B', 'M'};
    memcpy(h + 2, &size, 4);
    uint32_t off = 54, dib = 40, w = W, hh = (uint32_t)(-H), planes_bpp = 1 | (32 << 16);
    memcpy(h + 10, &off, 4); memcpy(h + 14, &dib, 4); memcpy(h + 18, &w, 4);
    memcpy(h + 22, &hh, 4);  memcpy(h + 26, &planes_bpp, 4);
    fwrite(h, 1, 54, f);
    fwrite(fb, 4, W * H, f);
    fclose(f);
}

static void nop_move(const char *a, const char *b, char p) { (void)a; (void)b; (void)p; }

/* A sample position after 1.e4 e5 2.Nf3 Nc6 3.Bc4 Nf6 4.Ng5 d5 5.exd5 Nxd5 6.Nxf7 */
static void sample(eg_game_t *g)
{
    memset(g, 0, sizeof *g);
    strcpy(g->id, "sample");
    eg_parse_fen(g, "r1bqkb1r/ppp2Npp/2n5/3np3/2B5/8/PPPP1PPP/RNBQK2R b KQkq - 0 6");
    g->you_white = true;
    g->in_progress = true;
    strcpy(g->status, "IN_PROGRESS");
    g->your_turn = false;
    g->move_count = 11;
    strcpy(g->last_from, "g5");
    strcpy(g->last_to, "f7");
    strcpy(g->opponent, "magnus_fan");
    static const char *san[] = {"e4", "e5", "Nf3", "Nc6", "Bc4", "Nf6", "Ng5", "d5", "exd5", "Nxd5", "Nxf7"};
    g->moves_n = 11;
    for (int i = 0; i < 11; i++) strcpy(g->moves[i], san[i]);
}

static lv_obj_t *find_label(lv_obj_t *root, const char *text)
{
    if (lv_obj_check_type(root, &lv_label_class) && strcmp(lv_label_get_text(root), text) == 0) return root;
    uint32_t count = lv_obj_get_child_count(root);
    for (uint32_t index = 0; index < count; index++) {
        lv_obj_t *found = find_label(lv_obj_get_child(root, index), text);
        if (found) return found;
    }
    return NULL;
}

static int test_reminder(void)
{
    eg_game_cb_t cb = {.on_move = nop_move};
    lv_obj_t *screen = eg_game_create(lv_screen_active(), &cb);
    static eg_game_t game;
    sample(&game);
    game.your_turn = true;
    game.deadline = 1791320000 + 2 * 3600;
    eg_game_set(screen, &game);
    lv_obj_t *reminder = find_label(screen, "Your move: 2 h left");
    lv_obj_t *status = find_label(screen, "Your move");
    if (!reminder || !status || lv_obj_has_flag(reminder, LV_OBJ_FLAG_HIDDEN) ||
        !lv_obj_has_flag(status, LV_OBJ_FLAG_HIDDEN)) return 1;

    game.deadline++;
    eg_game_set(screen, &game);
    if (!lv_obj_has_flag(reminder, LV_OBJ_FLAG_HIDDEN) || lv_obj_has_flag(status, LV_OBJ_FLAG_HIDDEN)) return 1;

    game.deadline -= 2;
    eg_game_set(screen, &game);
    if (lv_obj_has_flag(reminder, LV_OBJ_FLAG_HIDDEN) ||
        strcmp(lv_label_get_text(reminder), "Your move: 1 h left") != 0) return 1;

    game.your_turn = false;
    eg_game_set(screen, &game);
    if (!lv_obj_has_flag(reminder, LV_OBJ_FLAG_HIDDEN) || lv_obj_has_flag(status, LV_OBJ_FLAG_HIDDEN)) return 1;

    game.your_turn = true;
    game.deadline = 0;
    eg_game_set(screen, &game);
    if (!lv_obj_has_flag(reminder, LV_OBJ_FLAG_HIDDEN)) return 1;

    game.deadline = 1791320000 + 60;
    game.in_progress = false;
    eg_game_set(screen, &game);
    if (!lv_obj_has_flag(reminder, LV_OBJ_FLAG_HIDDEN)) return 1;

    puts("deadline reminder checks passed");
    return 0;
}

static int test_remind(void)
{
    eg_warned_t w[3];
    int n = 0;
    const int64_t now = 1791320000, soon = now + 3600, later = now + 3 * 3600;
#define CHECK(cond) do { if (!(cond)) { printf("remind check failed: %s (line %d)\n", #cond, __LINE__); return 1; } } while (0)
    CHECK(!eg_remind_due(w, &n, 3, "a", false, false, soon, now));   /* opponent's turn */
    CHECK(!eg_remind_due(w, &n, 3, "a", true, true, soon, now));     /* computer game */
    CHECK(!eg_remind_due(w, &n, 3, "a", true, false, 0, now));       /* no deadline */
    CHECK(!eg_remind_due(w, &n, 3, "a", true, false, later, now));   /* more than 2 h left */
    CHECK(!eg_remind_due(w, &n, 3, "a", true, false, soon, 0));      /* clock unknown */
    CHECK(eg_remind_due(w, &n, 3, "a", true, false, now + EG_REMIND_SECS, now));   /* exactly 2 h */
    CHECK(!eg_remind_due(w, &n, 3, "a", true, false, now + EG_REMIND_SECS, now + 60));   /* next poll, same deadline */
    CHECK(eg_remind_due(w, &n, 3, "a", true, false, soon + 86400, now + 86400));   /* a later turn, same game */
    CHECK(!eg_remind_due(w, &n, 3, "a", true, false, soon + 86400, now + 86400 + 30));
    CHECK(eg_remind_due(w, &n, 3, "b", true, false, soon, now));
    CHECK(eg_remind_due(w, &n, 3, "c", true, false, soon, now));
    CHECK(!eg_remind_due(w, &n, 3, "d", true, false, soon, now));    /* table full */
    const char *live[] = {"c"};
    eg_remind_prune(w, &n, live, 1);                                 /* a and b finished */
    CHECK(n == 1);
    CHECK(!eg_remind_due(w, &n, 3, "c", true, false, soon, now));    /* kept: still once */
    CHECK(eg_remind_due(w, &n, 3, "d", true, false, soon, now));     /* room again */
#undef CHECK
    puts("move reminder checks passed");
    return 0;
}

int main(int argc, char **argv)
{
    const char *out = argc > 1 ? argv[1] : "game.bmp";
    eg_theme_init(getenv("EG_MODE") ? (eg_mode_t)atoi(getenv("EG_MODE")) : EG_MODE_DARK);
    lv_init();
    lv_display_t *d = lv_display_create(W, H);
    static uint8_t buf[W * H * 4];
    lv_display_set_buffers(d, buf, NULL, sizeof buf, LV_DISPLAY_RENDER_MODE_FULL);
    lv_display_set_flush_cb(d, flush);
    lv_display_set_color_format(d, LV_COLOR_FORMAT_ARGB8888);

    const char *which = argc > 2 ? argv[2] : "game";
    if (strcmp(which, "test-reminder") == 0) return test_reminder();
    if (strcmp(which, "test-remind") == 0) return test_remind();
    if (strcmp(which, "pair") == 0) {
        lv_obj_t *p = eg_pair_create(lv_screen_active());
        eg_pair_set_code(p, "K7XQ2M", "endgam.es/board/pair");
    } else if (strcmp(which, "wifi") == 0) {
        lv_obj_t *w = eg_wifi_create(lv_screen_active(), NULL, NULL, NULL);
        eg_ap_t aps[] = {{"Renas Wifi", -48, false}, {"NETGEAR-5G", -61, false}, {"xfinitywifi", -70, true}, {"Coffee Shop Guest Wifi", -82, false}};
        eg_wifi_set_networks(w, aps, 4);
        if (argc > 3) lv_dropdown_open(lv_obj_get_child(w, 1));
    } else if (strcmp(which, "idle") == 0 || strcmp(which, "home") == 0 || strncmp(which, "sets", 4) == 0) {
        static eg_home_t h = {.name = "deltajuliet", .elo = 1240, .n_games = 3, .active_set = "s1", .n_sets = 3,
            .n_incoming = 1, .incoming = {{"c1", "queenbee", 1820}},
            .games = {{"g1", "Stockfish", true, "intermediate", 'w', true, 14, 0},
                      {"g2", "magnus_fan", false, "", 'b', false, 22, 1791320000 + 3 * 86400 + 600},
                      {"g3", "Stockfish", true, "expert", 'b', false, 3}},
            .sets = {{"default", "Default"}, {"s1", "Vaporwave Rena"}, {"s2", "Jon Bo"}}};
        for (int i = 0; i < 3; i++) { strcpy(h.sets[i].preview_k, "wk"); strcpy(h.sets[i].preview_n, "wn"); }
        strcpy(h.sets[2].preview_k, "x"); strcpy(h.sets[2].preview_n, "x");   /* a set whose images are gone */
        h.sets[2].missing = true;
        if (strcmp(which, "sets-empty") == 0) { h.n_sets = 1; strcpy(h.active_set, "default"); }
        if (strncmp(which, "sets", 4) == 0) {
            lv_obj_t *ss = eg_sets_create(lv_screen_active(), NULL, NULL);
            eg_sets_set(ss, &h);
            if (strcmp(which, "sets-edit") == 0) {
                lv_obj_t *list = lv_obj_get_child(ss, 3);      /* title, hint, make pill, list */
                lv_obj_t *tile = lv_obj_get_child(list, 2);     /* Default, heading, first of yours */
                lv_obj_send_event(lv_obj_get_child(tile, -1), LV_EVENT_CLICKED, NULL);
            }
        }
        else { eg_home_cb_t cb = {0}; eg_home_set(eg_home_create(lv_screen_active(), &cb), &h); }
    } else if (strcmp(which, "quick") == 0) {
        eg_qm_set(eg_qm_create(lv_screen_active(), NULL, NULL, NULL), "Looking for an opponent... 0:42", true);
    } else if (strcmp(which, "quick-none") == 0) {
        eg_qm_set(eg_qm_create(lv_screen_active(), NULL, NULL, NULL), "No one else is looking right now. Try again, or play the computer.", false);
    } else if (strcmp(which, "quick-pick") == 0) {
        eg_qm_create(lv_screen_active(), NULL, NULL, NULL);
    } else if (strcmp(which, "find") == 0 || strcmp(which, "find-confirm") == 0) {
        static const eg_user_t u[] = {{"u1", "magnus_fan", 1655}, {"u2", "magnolia", 1203}, {"u3", "magpie", 980}};
        eg_find_cb_t fcb = {0};
        lv_obj_t *f = eg_find_create(lv_screen_active(), &fcb);
        eg_find_set_results(f, u, 3, NULL);
        if (strcmp(which, "find-confirm") == 0) eg_find_confirm(f, 0);
    } else if (strncmp(which, "boot", 4) == 0) {
        eg_boot_set_status(eg_boot_create(lv_screen_active()), "Connecting to Wi-Fi...");
        int frames = which[4] ? atoi(which + 4) : 0;
        for (int i = 0; i < frames; i++) { lv_tick_inc(40); lv_timer_handler(); }
    } else if (strcmp(which, "make") == 0) {
        eg_make_create(lv_screen_active(), NULL);
    } else if (strcmp(which, "rank") == 0) {
        static eg_rank_t r = {.n = 6, .you_rank = 4, .you_elo = 1240, .rows = {
            {1, "queenbee", 1820, false}, {2, "magnus_fan", 1655, false}, {3, "knightowl", 1490, false},
            {4, "deltajuliet", 1240, true}, {5, "pawnstar", 1180, false}, {6, "rookie", 1010, false}}};
        eg_rank_set(eg_rank_create(lv_screen_active()), &r, NULL);
    } else if (strcmp(which, "you") == 0) {
        static eg_home_t h = {.name = "deltajuliet", .pfp = "x", .elo = 1240, .wins = 20, .losses = 18, .draws = 4, .win_rate = 48};
        eg_you_set(eg_you_create(lv_screen_active(), NULL, "0.15.0"), &h);
        if (argc > 3) eg_test_pattern();
    } else if (strcmp(which, "ai") == 0) {
        eg_ai_setup_create(lv_screen_active(), NULL, NULL);
    } else if (strcmp(which, "challenge") == 0) {
        eg_challenge_set(eg_challenge_create(lv_screen_active(), NULL), "https://endgam.es/?challenge=7f3c2a1e-9b8d-4c6f-a5e2-1d0b9c8a7f6e", "Waiting for them to join...");
    } else {
        eg_game_cb_t cb = {.on_move = nop_move};
        lv_obj_t *scr = eg_game_create(lv_screen_active(), &cb);
        static eg_game_t g;
        sample(&g);
        g.opp_ai = true; strcpy(g.opp_difficulty, "intermediate"); strcpy(g.opponent, "Stockfish");
        if (strcmp(which, "game-day") == 0 || strcmp(which, "game-day-low") == 0) {
            g.opp_ai = false; strcpy(g.opponent, "magnus_fan"); strcpy(g.opp_pfp, "x");
            strcpy(g.time_control, "1d"); g.your_turn = true;
            g.deadline = 1791320000 + (strcmp(which, "game-day-low") == 0 ? 47 * 60 : 23 * 3600 + 120);
        }
        if (strncmp(which, "game-timed", 10) == 0) {
            g.opp_ai = false; strcpy(g.opponent, "magnus_fan"); strcpy(g.opp_pfp, "x");
            g.timed = true; strcpy(g.time_control, "5+0"); g.your_turn = true;
            g.you_ms = strcmp(which, "game-timed-low") == 0 ? 18400 : 241500; g.opp_ms = 187000; g.running = 'y';
        }
        eg_game_set(scr, &g);
        eg_game_set_you(scr, "deltajuliet", "x");
        if (strcmp(which, "game-won") == 0 || strcmp(which, "game-lost") == 0) {
            g.in_progress = false;
            strcpy(g.status, strcmp(which, "game-won") == 0 ? "WHITE_WON" : "BLACK_WON");
            eg_game_set(scr, &g);
            eg_game_show_result(scr);
            for (int i = 0; i < 20; i++) { lv_tick_inc(40); lv_timer_handler(); }
        }
    }

    for (int i = 0; i < 5; i++) { lv_tick_inc(50); lv_timer_handler(); }
    write_bmp(out);
    printf("wrote %s\n", out);
    return 0;
}
