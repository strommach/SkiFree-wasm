/*
 * SkiFree (ski32.exe) — Decompiled & Ported to WebAssembly (C11)
 *
 * Reconstructed from ski32.exe using Chimera MCP reverse engineering.
 * Preserves original physics, motion profiles, sprite tables, courses
 * (Slalom, Freestyle, Tree Slalom), ski lifts, snowboarders, dogs,
 * burning trees, mushrooms, fast mode, and the 4 border Yetis.
 */

#include <stdint.h>
#include "assets.h"

#define WASM_EXPORT(name) __attribute__((export_name(name)))
#define WASM_IMPORT(mod, name) __attribute__((import_module(mod), import_name(name)))

WASM_IMPORT("env", "js_play_sound")
extern void js_play_sound(int32_t sound_id);

WASM_IMPORT("env", "js_on_course_finish")
extern void js_on_course_finish(int32_t course_id, int32_t value, int32_t is_time);

/* Sound IDs matching ski32.exe sub_4052d0 */
enum {
    SND_CRASH       = 1, /* 0x40c6c0 */
    SND_JUMP        = 2, /* 0x40c768 */
    SND_DOG_YELP    = 3, /* 0x40c5d0 */
    SND_LAND        = 4, /* 0x40c718 */
    SND_BOARD_JUMP  = 5, /* 0x40c750 */
    SND_NOVICE_HIT  = 6, /* 0x40c628 */
    SND_YETI_EAT    = 7, /* 0x40c6e0 */
    SND_DOG_PEE     = 8, /* 0x40c608 */
    SND_YETI_ROAR   = 9  /* 0x40c6f0 */
};

/* Actor types (0..17, 18 = none) */
enum {
    TYPE_SKIER        = 0,
    TYPE_NOVICE       = 1,
    TYPE_DOG          = 2,
    TYPE_SNOWBOARDER  = 3,
    TYPE_LIFT_CHAIR   = 4,
    TYPE_YETI_NORTH   = 5,
    TYPE_YETI_SOUTH   = 6,
    TYPE_YETI_WEST    = 7,
    TYPE_YETI_EAST    = 8,
    TYPE_FIRE_TREE    = 9,
    TYPE_WALKING_TREE = 10,
    TYPE_MOGUL        = 11,
    TYPE_SLALOM_FLAG  = 12,
    TYPE_TREE         = 13,
    TYPE_ROCK         = 14,
    TYPE_BUMP         = 15,
    TYPE_JUMP         = 16,
    TYPE_SIGN_OR_MISC = 17,
    TYPE_NONE         = 18
};

/* Actor flags */
enum {
    FLAG_DRAWN      = 0x01,
    FLAG_GHOST      = 0x02,
    FLAG_RECT_VALID = 0x04,
    FLAG_REMOVED    = 0x08,
    FLAG_ONSCREEN   = 0x10,
    FLAG_MOVED      = 0x20,
    FLAG_FLAT_SORT  = 0x40
};

typedef struct {
    int32_t left;
    int32_t top;
    int32_t right;
    int32_t bottom;
} Rect;

typedef struct PermObject PermObject;

typedef struct Actor {
    struct Actor *next;
    PermObject *perm;
    uint16_t sprite_idx;
    int32_t type;
    int32_t frame;
    Rect rect;
    int16_t x;
    int16_t y;
    int16_t z;
    int16_t prev_y;
    int16_t vx;
    int16_t vy;
    int16_t vz;
    uint32_t flags;
} Actor;

struct PermObject {
    Actor *actor;
    uint16_t sprite_idx;
    int32_t type;
    int32_t frame;
    int16_t x;
    int16_t y;
    int16_t z;
    int16_t vx;
    int16_t vy;
    int16_t vz;
    uint32_t timer;
};

typedef struct {
    PermObject *begin;
    PermObject *end;
    PermObject *cursor;
} PermList;

typedef struct {
    int16_t accel_y;
    int16_t max_vy;
    int16_t accel_x;
    int16_t vx_ratio;
    int16_t dir_x;
    int32_t frame_id;
} MotionProfile;

/* =========================================================================
 * Constant tables extracted verbatim from ski32.exe .rdata (0x40a1ac..0x40a560)
 * ========================================================================= */

static const uint16_t g_frame_to_bmp[64] = {
     1,  2,  3,  4,  5,  6,  7,  8,
     9, 10, 11, 12, 13, 14, 15, 16,
    17, 18, 19, 20, 21, 22, 28, 29,
    30, 31, 32, 33, 34, 35, 36, 37,
    38, 39, 40, 41, 42, 43, 44, 65,
    66, 67, 68, 69, 70, 71, 72, 73,
    74, 75, 76, 77, 78, 79, 80, 81,
    83, 84, 85, 84, 49, 87, 88, 89
};

static const int32_t g_type_to_frame[11] = {
    6, 22, 27, 31, 39, 42, 42, 42, 42, 56, 60
};

/* Skier left/right frame transitions (0x40a258) */
static const int32_t g_skier_steer[22][2] = {
    {  1,  4 }, {  2,  0 }, {  3,  1 }, {  7,  2 },
    {  0,  5 }, {  4,  6 }, {  5,  8 }, {  3,  2 },
    {  5,  6 }, {  9,  2 }, {  5, 10 }, {  3,  6 },
    {  3,  6 }, { 14, 15 }, { 16, 13 }, { 13, 16 },
    { 15, 14 }, { 14, 15 }, { 20, 21 }, { 20, 21 },
    { 16, 13 }, { 13, 16 }
};

/* Skier motion profiles 0..21 (0x40a308) */
static const MotionProfile g_skier_profiles[22] = {
    { 1, 16, 0, 0,  0,  0 },
    { 1, 12, 1, 1, -1,  1 },
    { 1,  6, 1, 4, -1,  2 },
    { 1,  0, 1, 8, -1,  3 },
    { 1, 12, 1, 1,  1,  4 },
    { 1,  6, 1, 4,  1,  5 },
    { 1,  0, 1, 8,  1,  6 },
    { 1,  0, 1, 8, -1,  7 },
    { 1,  0, 1, 8,  1,  8 },
    { 1,  0, 0, 0,  0,  9 },
    { 1,  0, 0, 0,  0, 10 },
    { 0,  0, 0, 0,  0, 11 },
    { 0,  0, 0, 0,  0, 12 },
    { 1, 24, 0, 0,  0, 13 },
    { 1, 22, 0, 0,  0, 14 },
    { 1, 22, 0, 0,  0, 15 },
    { 1, 20, 0, 0,  0, 16 },
    { 1, 24, 0, 0,  0, 17 },
    { 1, 20, 0, 0,  0, 18 },
    { 1, 20, 0, 0,  0, 19 },
    { 1, 22, 0, 0,  0, 20 },
    { 1, 22, 0, 0,  0, 21 }
};

/* Skier landing frame from air frames 13..21 (0x40a434 + frame*4) */
static const int32_t g_landing_frame[9] = {
    0, 3, 6, 11, 11, 11, 11, 11, 11
};

/* Novice skier motion profiles 0x16..0x1a (0x40a490) */
static const MotionProfile g_novice_profiles[5] = {
    { 1, 1, 0, 0,  0, 22 },
    { 1, 1, 1, 4, -1, 23 },
    { 1, 1, 1, 4,  1, 24 },
    { 0, 0, 0, 0,  0, 25 },
    { 0, 0, 0, 0,  0, 26 }
};

/* Snowboarder motion profiles 0x1f..0x26 (0x40a4e0) */
static const MotionProfile g_snowboarder_profiles[8] = {
    { 2, 18, 2, 1, -1, 31 },
    { 2, 18, 2, 1,  1, 32 },
    { 1, 22, 0, 0,  0, 33 },
    { 1,  4, 0, 0,  0, 34 },
    { 1,  4, 0, 0,  0, 35 },
    { 1,  4, 0, 0,  0, 36 },
    { 1,  4, 0, 0,  0, 37 },
    { 1,  4, 0, 0,  0, 38 }
};

/* =========================================================================
 * Framebuffer & Pools
 * ========================================================================= */

#define MAX_FB_WIDTH  1280
#define MAX_FB_HEIGHT 960
#define MAX_ACTORS    256
#define MAX_PERMS     256

static uint32_t g_fb[MAX_FB_WIDTH * MAX_FB_HEIGHT];
static Actor g_actor_pool[MAX_ACTORS];
static PermObject g_perm_pool[MAX_PERMS];
static Actor *g_draw_list[MAX_ACTORS];

/* =========================================================================
 * Global Game State (mirrors ski32.exe BSS 0x40c5d0..0x40c970)
 * ========================================================================= */

static uint32_t g_rand_seed = 1;

static int32_t g_fb_w = 640;
static int32_t g_fb_h = 480;
static Rect g_client_rect;      /* 0x40c6b0 */
static Rect g_cull_rect;        /* 0x40c680 */
static int32_t g_window_area;   /* 0x40c748 */
static int16_t g_origin_x;      /* 0x40c704 */
static int16_t g_origin_y;      /* 0x40c5fc */
static int16_t g_cam_x;         /* 0x40c640 */
static int16_t g_cam_y;         /* 0x40c5f2 */
static int16_t g_scroll_accum_x;/* 0x40c714 */
static int16_t g_scroll_accum_y;/* 0x40c5d8 */

static Actor *g_active_head;    /* 0x40c618 */
static Actor *g_free_head;      /* 0x40c744 */
static Actor *g_skier;          /* 0x40c72c */
static Actor *g_camera_actor;   /* 0x40c64c */
static int32_t g_total_area;    /* 0x40c6fc */

static uint16_t g_perm_count;   /* 0x40c702 */
static PermList g_slalom_list;      /* 0x40c630 */
static PermList g_tree_slalom_list; /* 0x40c5e0 */
static PermList g_freestyle_list;   /* 0x40c658 */
static PermList g_lift_poles_list;  /* 0x40c738 */
static PermList g_dynamic_list;     /* 0x40c720 */

static PermObject *g_slalom_first_gate;      /* 0x40c94c */
static PermObject *g_tree_slalom_first_gate; /* 0x40c950 */
static PermObject *g_next_gate;              /* 0x40c6f8 */

static int32_t g_in_slalom;      /* 0x40c95c */
static int32_t g_in_freestyle;   /* 0x40c954 */
static int32_t g_in_tree_slalom; /* 0x40c958 */
static int32_t g_done_slalom;    /* 0x40c964 */
static int32_t g_done_freestyle; /* 0x40c968 */
static int32_t g_done_tree_slalom;/* 0x40c960 */

static uint32_t g_now_ms;        /* 0x40c698 */
static uint32_t g_prev_ms;       /* 0x40c708 */
static uint32_t g_dt_ms;         /* 0x40c5f4 */
static uint32_t g_course_start_ms;/* 0x40c948 */
static int32_t  g_course_time_ms; /* 0x40c944 */
static uint32_t g_pause_start_ms; /* 0x40c600 */
static int32_t  g_style_points;   /* 0x40c6a8 */
static int32_t  g_fast_mode;      /* 0x40c670 */
static int32_t  g_paused;         /* 0x40c650 */
static int32_t  g_speed_ms;

static int32_t g_mouse_seen;     /* 0x40c760 */
static int16_t g_last_mouse_x;   /* 0x40c700 */
static int16_t g_last_mouse_y;   /* 0x40c70c */

/* =========================================================================
 * RNG & Math Helpers (matching MSVC CRT & ski32.exe)
 * ========================================================================= */

static void msvc_srand(uint32_t s) {
    g_rand_seed = s;
}

static int32_t msvc_rand(void) {
    g_rand_seed = g_rand_seed * 214013u + 2531011u;
    return (int32_t)((g_rand_seed >> 16) & 0x7fffu);
}

/* sub_4020b0 */
static int16_t rand_range(int16_t max_val) {
    if (max_val <= 0) return 0;
    return (int16_t)(msvc_rand() % max_val);
}

static int32_t iabs32(int32_t v) {
    return v < 0 ? -v : v;
}

/* sub_402e30: linear interpolation of value at target y */
static int32_t lerp_at(int32_t cur_val, int32_t prev_val, int32_t cur_y, int32_t prev_y, int32_t target_y) {
    if (cur_y == prev_y) return cur_val;
    return cur_val - ((cur_val - prev_val) * (cur_y - target_y)) / (cur_y - prev_y);
}

/* sub_401290 */
static int32_t rects_intersect(const Rect *a, const Rect *b) {
    return (a->right > b->left) && (a->left < b->right) &&
           (a->bottom > b->top) && (a->top < b->bottom);
}

/* sub_402310: flat ground sprites (mogul/snow patch 0x1b, dog pee 0x52) */
static int32_t is_flat_ground_sprite(uint16_t bmp_id) {
    return (bmp_id == 0x1b || bmp_id == 0x52) ? 1 : 0;
}

/* sub_403420 */
static void add_style_points(int32_t pts) {
    if (g_in_freestyle) {
        g_style_points += pts;
    }
}

static int32_t sprite_area(uint16_t bmp_id) {
    if (bmp_id == 0 || bmp_id > NUM_BITMAPS) return 0;
    return (int32_t)g_bitmaps[bmp_id].width * (int32_t)g_bitmaps[bmp_id].height;
}

/* sub_4014b0 */
static void calc_screen_rect(Rect *out, uint16_t bmp_id, int16_t x, int16_t y, int16_t z) {
    int32_t w = (bmp_id <= NUM_BITMAPS) ? g_bitmaps[bmp_id].width : 0;
    int32_t h = (bmp_id <= NUM_BITMAPS) ? g_bitmaps[bmp_id].height : 0;
    int16_t left = (int16_t)(x + g_origin_x - g_cam_x - (w / 2));
    int16_t top  = (int16_t)(y + g_origin_y - g_cam_y - z - h);
    out->left   = (int32_t)left;
    out->top    = (int32_t)top;
    out->right  = (int32_t)left + w;
    out->bottom = (int32_t)top + h;
}

/* sub_401410 */
static Rect *actor_get_rect(Actor *a) {
    if (!(a->flags & FLAG_RECT_VALID)) {
        calc_screen_rect(&a->rect, a->sprite_idx, a->x, a->y, a->z);
        a->flags |= FLAG_RECT_VALID;
    }
    return &a->rect;
}

/* =========================================================================
 * Actor Pool & Lifecycle (sub_404a00, sub_402330, sub_401350, sub_401390)
 * ========================================================================= */

static void init_actor_pool(void) {
    g_active_head = 0;
    g_free_head = &g_actor_pool[0];
    for (int i = 0; i < MAX_ACTORS - 1; i++) {
        g_actor_pool[i].next = &g_actor_pool[i + 1];
    }
    g_actor_pool[MAX_ACTORS - 1].next = 0;
}

/* sub_402330 */
static Actor *alloc_actor(void) {
    Actor *a = g_free_head;
    if (!a) return 0;
    g_free_head = a->next;
    a->next = g_active_head;
    g_active_head = a;
    a->perm = 0;
    a->sprite_idx = 0;
    a->type = 0;
    a->frame = -1;
    a->rect.left = a->rect.top = a->rect.right = a->rect.bottom = 0;
    a->x = a->y = a->z = a->prev_y = 0;
    a->vx = a->vy = a->vz = 0;
    a->flags = 0;
    return a;
}

/* sub_401350 */
static void mark_actor_removed(Actor *a) {
    if (!a) return;
    a->flags |= FLAG_REMOVED;
}

/* sub_401390 */
static void sweep_removed_actors(void) {
    Actor **pp = &g_active_head;
    while (*pp) {
        Actor *a = *pp;
        if (a->flags & FLAG_REMOVED) {
            if (a->perm && a->perm->actor == a) {
                a->perm->actor = 0;
            }
            if (a == g_skier) g_skier = 0;
            if (a == g_camera_actor) g_camera_actor = 0;
            *pp = a->next;
            a->next = g_free_head;
            g_free_head = a;
        } else {
            pp = &a->next;
        }
    }
}

/* sub_402180 */
static Actor *actor_set_bitmap(Actor *a, uint16_t bmp_id) {
    if (!a) return 0;
    if (a->sprite_idx != bmp_id) {
        g_total_area -= sprite_area(a->sprite_idx);
        a->sprite_idx = bmp_id;
        g_total_area += sprite_area(bmp_id);
        a->flags = (a->flags & ~(FLAG_RECT_VALID | FLAG_FLAT_SORT)) | FLAG_MOVED;
        if (is_flat_ground_sprite(bmp_id)) {
            a->flags |= FLAG_FLAT_SORT;
        }
    }
    return a;
}

/* sub_402120 */
static Actor *actor_set_frame(Actor *a, int32_t frame) {
    if (!a || frame < 0 || frame >= 64) return a;
    if (a->frame != frame) {
        actor_set_bitmap(a, g_frame_to_bmp[frame]);
        a->frame = frame;
    }
    return a;
}

/* sub_4020d0 */
static Actor *spawn_actor_frame(int32_t type, int32_t frame) {
    Actor *a = alloc_actor();
    if (!a) return 0;
    a->type = type;
    return actor_set_frame(a, frame);
}

/* sub_4026a0 */
static Actor *spawn_actor_bitmap(int32_t type, uint16_t bmp_id) {
    Actor *a = alloc_actor();
    if (!a) return 0;
    a->type = type;
    return actor_set_bitmap(a, bmp_id);
}

/* sub_402470 */
static void update_camera_pos(int16_t new_x, int16_t new_y) {
    int16_t dx = (int16_t)(new_x - g_cam_x);
    int16_t dy = (int16_t)(new_y - g_cam_y);
    for (Actor *a = g_active_head; a; a = a->next) {
        if (a != g_camera_actor && (a->flags & FLAG_RECT_VALID)) {
            a->rect.left   -= dx;
            a->rect.right  -= dx;
            a->rect.top    -= dy;
            a->rect.bottom -= dy;
        }
    }
    g_cam_x = new_x;
    g_cam_y = new_y;
}

/* sub_402390 */
static Actor *actor_set_pos(Actor *a, int16_t x, int16_t y, int16_t z) {
    if (!a) return 0;
    int32_t xy_changed = (a->x != x || a->y != y);
    int32_t z_changed  = (a->z != z);
    int32_t is_cam = (a == g_camera_actor);

    if (is_cam && xy_changed) {
        update_camera_pos(x, y);
    }
    if (xy_changed || z_changed) {
        int32_t keep_valid = ((a->flags & FLAG_RECT_VALID) && is_cam && !z_changed);
        a->x = x;
        a->y = y;
        a->z = z;
        a->flags = (a->flags & ~FLAG_RECT_VALID) | FLAG_MOVED;
        if (keep_valid) {
            a->flags |= FLAG_RECT_VALID;
        }
    }
    return a;
}

/* sub_402be0 */
static Actor *actor_advance_pos(Actor *a) {
    if (!a) return 0;
    int16_t nx = (int16_t)(a->x + a->vx);
    int16_t ny = (int16_t)(a->y + a->vy);
    int16_t nz = (int16_t)(a->z + a->vz);
    if (g_fast_mode) {
        nx = (int16_t)(nx + a->vx);
        ny = (int16_t)(ny + a->vy);
        nz = (int16_t)(nz + a->vz);
    }
    if (nz > 0) {
        a->vz--;
        return actor_set_pos(a, nx, ny, nz);
    } else {
        a->vz = 0;
        return actor_set_pos(a, nx, ny, 0);
    }
}

/* sub_403430: ApplyMotionProfile */
static Actor *apply_motion_profile(Actor *a, const MotionProfile *p) {
    int16_t vx = a->vx;
    int16_t vy = a->vy;
    int32_t dir = p->dir_x;
    if (dir == 0) {
        if (vx < 0) dir = -1;
        else if (vx > 0) dir = 1;
        else dir = 0;
    }

    int16_t signed_vx = (int16_t)(dir * vx);
    int32_t pos_vy = (vy > 0) ? (int32_t)vy : 0;
    int16_t target_vx = (int16_t)((pos_vy * (int32_t)p->vx_ratio) / 2);

    int32_t new_mag_vx;
    if (signed_vx > target_vx) {
        int32_t dec = (int32_t)signed_vx - 2;
        new_mag_vx = (target_vx > dec) ? (int32_t)target_vx : dec;
    } else {
        int32_t inc = (int32_t)signed_vx + (int32_t)p->accel_x;
        new_mag_vx = (target_vx < inc) ? (int32_t)target_vx : inc;
    }

    int32_t new_vy;
    if (vy > p->max_vy) {
        int32_t dec = (int32_t)vy - 2;
        new_vy = (p->max_vy > dec) ? (int32_t)p->max_vy : dec;
    } else {
        int32_t inc = (int32_t)vy + (int32_t)p->accel_y;
        new_vy = (p->max_vy < inc) ? (int32_t)p->max_vy : inc;
    }

    a->vy = (int16_t)new_vy;
    a->vx = (int16_t)(dir * new_mag_vx);
    return a;
}

/* =========================================================================
 * Course Timing & High Scores (sub_402c60, sub_403180, sub_403250, sub_402e80)
 * ========================================================================= */

/* sub_403130 */
static void perm_set_bitmap(PermObject *p, uint16_t bmp_id) {
    if (!p) return;
    p->sprite_idx = bmp_id;
    if (p->actor) {
        actor_set_bitmap(p->actor, bmp_id);
    }
}

/* sub_402e80 */
static void on_course_complete_stop_skier(void) {
    if (!g_skier) return;
    int32_t f = g_skier->frame;
    if (f != 11 && f != 17) {
        f = (g_skier->z <= 0) ? 3 : 14;
    }
    actor_set_frame(g_skier, f);
}

/* sub_402c60 */
static void update_slalom_course(Actor *skier, int16_t prev_x, int16_t prev_y) {
    if (skier != g_skier) return;
    int16_t x = skier->x;
    int16_t y = skier->y;

    if (g_in_slalom) {
        g_course_time_ms = (int32_t)(g_now_ms - g_course_start_ms);
        if (y > 0x21c0) {
            int32_t finish_t = lerp_at((int32_t)g_now_ms, (int32_t)g_prev_ms, y, prev_y, 0x21c0);
            g_in_slalom = 0;
            g_done_slalom = 1;
            g_course_time_ms = finish_t - (int32_t)g_course_start_ms;
            on_course_complete_stop_skier();
            js_on_course_finish(0, g_course_time_ms, 1);
            return;
        }
        if (y <= 0x280) {
            g_in_slalom = 0;
            return;
        }
        if (g_next_gate && y > g_next_gate->y) {
            int16_t cross_x = (int16_t)lerp_at(x, prev_x, y, prev_y, g_next_gate->y);
            uint16_t flag_bmp = 0x19; /* passed flag */
            if ((g_next_gate->sprite_idx == 0x17 && cross_x > g_next_gate->x) ||
                (g_next_gate->sprite_idx == 0x18 && cross_x < g_next_gate->x)) {
                g_course_start_ms -= 5000u; /* +5s penalty */
                flag_bmp = 0x1a; /* missed flag */
            }
            perm_set_bitmap(g_next_gate, flag_bmp);
            g_next_gate++;
        }
    } else if (prev_y <= 0x280 && y > 0x280) {
        int16_t cross_x = (int16_t)lerp_at(x, prev_x, y, prev_y, 0x280);
        if (cross_x >= -576 && cross_x <= -320) {
            g_in_slalom = 1;
            int32_t start_t = lerp_at((int32_t)g_now_ms, (int32_t)g_prev_ms, y, prev_y, 0x280);
            g_course_start_ms = (uint32_t)start_t;
            g_course_time_ms = (int32_t)(g_now_ms - g_course_start_ms);
            g_next_gate = g_slalom_first_gate;
        }
    }
}

/* sub_403180 */
static void update_freestyle_course(Actor *skier, int16_t prev_x, int16_t prev_y) {
    if (skier != g_skier) return;
    int16_t x = skier->x;
    int16_t y = skier->y;

    if (g_in_freestyle) {
        if (y > 0x4100) {
            g_in_freestyle = 0;
            g_done_freestyle = 1;
            on_course_complete_stop_skier();
            js_on_course_finish(1, g_style_points, 0);
            return;
        }
        if (y <= 0x280) {
            g_in_freestyle = 0;
        }
    } else if (prev_y <= 0x280 && y > 0x280) {
        int16_t cross_x = (int16_t)lerp_at(x, prev_x, y, prev_y, 0x280);
        if (cross_x >= -160 && cross_x <= 160) {
            g_in_freestyle = 1;
        }
    }
}

/* sub_403250 */
static void update_tree_slalom_course(Actor *skier, int16_t prev_x, int16_t prev_y) {
    if (skier != g_skier) return;
    int16_t x = skier->x;
    int16_t y = skier->y;

    if (g_in_tree_slalom) {
        g_course_time_ms = (int32_t)(g_now_ms - g_course_start_ms);
        if (y > 0x4100) {
            int32_t finish_t = lerp_at((int32_t)g_now_ms, (int32_t)g_prev_ms, y, prev_y, 0x4100);
            g_in_tree_slalom = 0;
            g_done_tree_slalom = 1;
            g_course_time_ms = finish_t - (int32_t)g_course_start_ms;
            on_course_complete_stop_skier();
            js_on_course_finish(2, g_course_time_ms, 1);
            return;
        }
        if (y <= 0x280) {
            g_in_tree_slalom = 0;
            return;
        }
        if (g_next_gate && y > g_next_gate->y) {
            int16_t cross_x = (int16_t)lerp_at(x, prev_x, y, prev_y, g_next_gate->y);
            uint16_t flag_bmp = 0x19;
            if ((g_next_gate->sprite_idx == 0x17 && cross_x > g_next_gate->x) ||
                (g_next_gate->sprite_idx == 0x18 && cross_x < g_next_gate->x)) {
                g_course_start_ms -= 5000u;
                flag_bmp = 0x1a;
            }
            perm_set_bitmap(g_next_gate, flag_bmp);
            g_next_gate++;
        }
    } else if (prev_y <= 0x280 && y > 0x280) {
        int16_t cross_x = (int16_t)lerp_at(x, prev_x, y, prev_y, 0x280);
        if (cross_x >= 320 && cross_x <= 512) {
            g_in_tree_slalom = 1;
            int32_t start_t = lerp_at((int32_t)g_now_ms, (int32_t)g_prev_ms, y, prev_y, 0x280);
            g_course_start_ms = (uint32_t)start_t;
            g_course_time_ms = (int32_t)(g_now_ms - g_course_start_ms);
            g_next_gate = g_tree_slalom_first_gate;
        }
    }
}

/* =========================================================================
 * Random Spawning (sub_4024f0, sub_4025c0, sub_4026f0..sub_402850)
 * ========================================================================= */

/* sub_4024f0 */
static void pick_edge_spawn_pos(int32_t side, int16_t *out_x, int16_t *out_y) {
    int16_t base_x = (int16_t)(g_cam_x - g_origin_x);
    int16_t base_y = (int16_t)(g_cam_y - g_origin_y);
    int16_t w = (int16_t)(g_client_rect.right - g_client_rect.left);
    int16_t h = (int16_t)(g_client_rect.bottom - g_client_rect.top);

    switch (side) {
    case 0: /* left */
        *out_x = (int16_t)(base_x + g_client_rect.left - 60);
        *out_y = (int16_t)(base_y + g_client_rect.top + rand_range(h));
        break;
    case 1: /* right */
        *out_x = (int16_t)(base_x + g_client_rect.right + 60);
        *out_y = (int16_t)(base_y + g_client_rect.top + rand_range(h));
        break;
    case 2: /* top */
        *out_x = (int16_t)(base_x + g_client_rect.left + rand_range(w));
        *out_y = (int16_t)(base_y + g_client_rect.top - 60);
        break;
    case 3: /* bottom */
    default:
        *out_x = (int16_t)(base_x + g_client_rect.left + rand_range(w));
        *out_y = (int16_t)(base_y + g_client_rect.bottom + 60);
        break;
    }
}

/* sub_4026f0 */
static int32_t pick_free_ski_type(void) {
    if (g_total_area > g_window_area / 32) return TYPE_NONE;
    uint16_t r = (uint16_t)rand_range(1000);
    if (r < 50)  return TYPE_WALKING_TREE;
    if (r < 500) return TYPE_TREE;
    if (r < 700) return TYPE_BUMP;
    if (r < 750) return TYPE_MOGUL;
    if (r < 950) return TYPE_ROCK;
    if (r < 970) return TYPE_JUMP;
    if (r < 990) return TYPE_NOVICE;
    return TYPE_DOG;
}

/* sub_402770 */
static int32_t pick_slalom_zone_type(void) {
    return (g_total_area <= g_window_area / 64) ? TYPE_MOGUL : TYPE_NONE;
}

/* sub_4027a0 */
static int32_t pick_tree_slalom_zone_type(void) {
    if (g_total_area > g_window_area / 16) return TYPE_NONE;
    return (rand_range(64) == 0) ? TYPE_DOG : TYPE_TREE;
}

/* sub_4027e0 */
static int32_t pick_freestyle_zone_type(void) {
    if (g_total_area > g_window_area / 32) return TYPE_NONE;
    uint16_t r = (uint16_t)rand_range(100);
    if (r < 2)  return TYPE_WALKING_TREE;
    if (r < 20) return TYPE_TREE;
    if (r < 50) return TYPE_BUMP;
    if (r < 60) return TYPE_MOGUL;
    if (r < 80) return TYPE_ROCK;
    return TYPE_JUMP;
}

/* sub_402850 */
static uint16_t pick_obstacle_bitmap(int32_t type) {
    switch (type) {
    case TYPE_MOGUL: return 0x1b; /* BMP 27 */
    case TYPE_TREE: {
        int16_t r = rand_range(8);
        if (r == 0) return 0x32; /* dead/bare tree BMP 50 */
        if (r == 1) return 0x33; /* tall tree BMP 51 */
        return 0x31;             /* small tree BMP 49 */
    }
    case TYPE_ROCK:
        return (rand_range(4) == 0) ? 0x2e : 0x2d; /* stump (46) or rock (45) */
    case TYPE_BUMP:
        return (rand_range(3) == 0) ? 0x30 : 0x2f; /* big bump (48) or small bump (47) */
    case TYPE_JUMP:
        return 0x34; /* rainbow jump ramp BMP 52 */
    default:
        return 0;
    }
}

/* sub_4025c0 */
static Actor *spawn_random_actor(int32_t side) {
    int16_t x, y;
    pick_edge_spawn_pos(side, &x, &y);

    int32_t type;
    if (x >= -576 && x <= -320 && y >= 0x280 && y <= 0x21c0) {
        type = pick_slalom_zone_type();
    } else if (x >= 320 && x <= 512 && y >= 0x280 && y <= 0x4100) {
        type = pick_tree_slalom_zone_type();
    } else if (x >= -160 && x <= 160 && y >= 0x280 && y <= 0x4100) {
        type = pick_freestyle_zone_type();
    } else {
        type = pick_free_ski_type();
    }

    if (type == TYPE_NONE) return 0;

    Actor *a;
    if (type < TYPE_MOGUL) {
        a = spawn_actor_frame(type, g_type_to_frame[type]);
    } else {
        a = spawn_actor_bitmap(type, pick_obstacle_bitmap(type));
    }
    if (!a) return 0;
    return actor_set_pos(a, x, y, 0);
}

/* =========================================================================
 * Actor AI Updates (sub_4028e0: skier, novice, dog, snowboarder, fire, tree)
 * ========================================================================= */

static void update_skier(Actor *a) {
    int16_t prev_x = a->x;
    int16_t prev_y = a->y;
    int32_t f = a->frame;

    if (f == 11) {
        /* Crashing slide to a stop */
        if (a->vx == 0 && a->vy == 0) {
            f = 12; /* sitting down recovered */
        }
        if (a->vx < 0) a->vx++;
        else if (a->vx > 0) a->vx--;
        if (a->vy < 0) a->vy++;
        else if (a->vy > 0) a->vy--;
    } else {
        actor_advance_pos(a);
        if (f >= 0 && f < 22) {
            apply_motion_profile(a, &g_skier_profiles[f]);
        }
        /* Post-profile frame transitions */
        if (f == 7 || f == 9) {
            f = 3;
        } else if (f == 8 || f == 10) {
            f = 6;
        } else if (f >= 13 && f <= 21) {
            if (a->z == 0) {
                f = g_landing_frame[f - 13];
                if (f == 11 || f == 17) {
                    /* Note: landing frames 16..21 map to 11 (crash) */
                    /* Wait: in ski32.exe 0x402ad0 checks cmp edi, 0x11; let's check both */
                }
                if (f == 11) {
                    add_style_points(-64);
                    js_play_sound(SND_CRASH);
                } else {
                    js_play_sound(SND_LAND);
                }
            }
        }
    }

    actor_set_frame(a, f);

    /* Per-tick style points in Freestyle */
    switch (f) {
    case 7: case 8: case 9: case 10:
        add_style_points(-1);
        break;
    case 16:
        add_style_points(2);
        break;
    case 18: case 19:
        add_style_points(4);
        break;
    case 20: case 21:
        add_style_points(8);
        break;
    default:
        break;
    }

    update_slalom_course(a, prev_x, prev_y);
    update_freestyle_course(a, prev_x, prev_y);
    update_tree_slalom_course(a, prev_x, prev_y);
}

static void update_novice(Actor *a) {
    int32_t f = a->frame;
    if (f >= 25) return; /* already crashed */
    actor_advance_pos(a);
    if (f >= 22 && f < 27) {
        apply_motion_profile(a, &g_novice_profiles[f - 22]);
    }
    if (rand_range(12) == 0) {
        int16_t r = rand_range(3);
        if (r == 0) f = 22;
        else if (r == 1) f = 23;
        else f = 24;
    }
    actor_set_frame(a, f);
}

static void update_dog(Actor *a) {
    int32_t f = a->frame;
    switch (f) {
    case 27: /* running frame 1 */
        f = 28;
        a->vy = (int16_t)(rand_range(3) - 1);
        break;
    case 28: /* running frame 2 */
        f = 27;
        a->vx = 4;
        break;
    case 29: /* yelping/stopped */
        a->vx = 0;
        a->vy = 0;
        if (rand_range(32) == 0) {
            f = 27;
        } else {
            f = 30;
        }
        break;
    case 30: /* sitting / maybe peeing */
        if (rand_range(100) == 0) {
            Actor *pee = spawn_actor_bitmap(TYPE_SIGN_OR_MISC, 0x52);
            if (pee) {
                actor_set_pos(pee, (int16_t)(a->x - 4), (int16_t)(a->y - 2), a->z);
            }
            js_play_sound(SND_DOG_PEE);
            f = 27;
        } else {
            f = 29;
        }
        break;
    default:
        break;
    }
    actor_advance_pos(a);
    actor_set_frame(a, f);
}

static void update_snowboarder(Actor *a) {
    int32_t f = a->frame;
    actor_advance_pos(a);
    if (f >= 31 && f < 39) {
        apply_motion_profile(a, &g_snowboarder_profiles[f - 31]);
    }
    if (f == 31) {
        if (rand_range(10) == 0) f = 32;
    } else if (f == 32) {
        if (rand_range(10) == 0) f = 31;
    } else if (f == 33) {
        if (a->z == 0) f = 32;
    } else if (f >= 34 && f < 39) {
        f++;
        if (f == 39) f = 32;
    }
    actor_set_frame(a, f);
}

static void update_fire_tree(Actor *a) {
    int32_t f = a->frame + 1;
    if (f >= 60) f = 56;
    actor_set_frame(a, f);
}

static void update_walking_tree(Actor *a) {
    int32_t f = a->frame;
    switch (f) {
    case 60: /* standing tree */
        if (rand_range(100) == 0) {
            a->vx = (int16_t)(rand_range(2) * 2 - 1); /* -1 or +1 */
            f = 61;
        }
        break;
    case 61: /* walking center */
        if (rand_range(10) == 0) {
            a->vx = 0;
            f = 60;
        } else {
            f = (a->vx < 0) ? 62 : 63;
        }
        break;
    case 62: /* step left */
    case 63: /* step right */
        f = 61;
        break;
    default:
        break;
    }
    actor_advance_pos(a);
    actor_set_frame(a, f);
}

/* sub_4028e0 */
static void update_actor(Actor *a) {
    if (!a || a->type >= TYPE_MOGUL || a->perm != 0) return;
    switch (a->type) {
    case TYPE_SKIER:        update_skier(a); break;
    case TYPE_NOVICE:       update_novice(a); break;
    case TYPE_DOG:          update_dog(a); break;
    case TYPE_SNOWBOARDER:  update_snowboarder(a); break;
    case TYPE_FIRE_TREE:    update_fire_tree(a); break;
    case TYPE_WALKING_TREE: update_walking_tree(a); break;
    default: break;
    }
}

/* =========================================================================
 * PermObject System: Ski Lift Chairs & 4 Yetis (sub_4040a0..sub_4046e0)
 * ========================================================================= */

static void perm_list_init(PermList *list) {
    list->begin = 0;
    list->end = 0;
    list->cursor = 0;
}

/* sub_405120 */
static PermObject *perm_list_add(PermList *list, const PermObject *tmpl) {
    if (g_perm_count >= MAX_PERMS) return 0;
    PermObject *p = &g_perm_pool[g_perm_count++];
    if (!list->begin) {
        list->begin = list->end = list->cursor = p;
    }
    *p = *tmpl;
    p->actor = 0;
    list->end = p + 1;
    return p;
}

/* sub_404130 */
static void perm_ensure_spawned(PermObject *p) {
    if (!p || p->actor) return;
    uint16_t bmp_id = p->sprite_idx ? p->sprite_idx : g_frame_to_bmp[p->frame];
    Rect r;
    calc_screen_rect(&r, bmp_id, p->x, p->y, p->z);
    if (!rects_intersect(&r, &g_cull_rect)) return;

    Actor *a;
    if (p->sprite_idx != 0) {
        a = spawn_actor_bitmap(p->type, p->sprite_idx);
    } else {
        a = spawn_actor_frame(p->type, p->frame);
    }
    if (!a) return;
    actor_set_pos(a, p->x, p->y, p->z);
    p->actor = a;
    a->perm = p;
}

/* sub_404290 */
static void update_lift_chair_perm(PermObject *p) {
    if (p->y <= -1024) {
        p->frame = 41; /* empty chair going down */
        p->vy = 2;
        p->x = -144;
        return;
    }
    if (p->y >= 0x5c00) {
        p->frame = 39; /* occupied chair going up */
        p->vy = -2;
        p->x = -112;
        return;
    }
    if (p->actor && p->frame == 39 && rand_range(1000) == 0) {
        /* Snowboarder jumps off the ski lift! */
        Actor *sb = spawn_actor_frame(TYPE_SNOWBOARDER, 33);
        if (sb) {
            actor_set_pos(sb, p->x, p->y, p->z);
        }
        p->frame = 40; /* empty chair going up */
    }
}

/* sub_404350 */
static void update_yeti_perm(PermObject *p) {
    if (p->z > 0) {
        p->vz--;
    } else {
        p->vz = 0;
        p->z = 0;
    }
    if (p->z != 0) return;

    int32_t f = p->frame;
    /* Eating skier animation frames 0x32..0x37 (50..55) */
    if (f >= 50 && f < 56) {
        uint32_t elapsed = g_now_ms - p->timer;
        switch (f) {
        case 50: p->frame = 51; return;
        case 51: p->frame = (elapsed >= 500u) ? 52 : 50; return;
        case 52: if (elapsed > 700u) p->frame = 53; return;
        case 53: if (elapsed > 1000u) p->frame = 54; return;
        case 54: p->frame = 55; return;
        case 55: p->frame = (elapsed >= 3000u) ? 42 : 54; return;
        }
    }

    int16_t vx = 0, vy = 0;
    int32_t patrolling_back = 0;

    if (p->type == TYPE_YETI_NORTH && p->y > -2000) {
        vy = -10; patrolling_back = 1;
    } else if (p->type == TYPE_YETI_SOUTH && p->y < 32000) {
        vy = 26; patrolling_back = 1;
    } else if (p->type == TYPE_YETI_WEST && p->x > -16000) {
        vx = -16; patrolling_back = 1;
    } else if (p->type == TYPE_YETI_EAST && p->x < 16000) {
        vx = 16; patrolling_back = 1;
    }

    if (!patrolling_back && g_skier) {
        int16_t sx = g_skier->x;
        int16_t sy = g_skier->y;
        int32_t chase = 0;
        if (p->type == TYPE_YETI_NORTH && sy < -2000) chase = 1;
        else if (p->type == TYPE_YETI_SOUTH && sy > 32000) chase = 1;
        else if (p->type == TYPE_YETI_WEST && sx < -16000) chase = 1;
        else if (p->type == TYPE_YETI_EAST && sx > 16000) chase = 1;

        if (chase) {
            int32_t dx = (int32_t)sx - (int32_t)p->x;
            int32_t dy = (int32_t)sy - (int32_t)p->y;
            int32_t w = g_client_rect.right - g_client_rect.left;
            int32_t h = g_client_rect.bottom - g_client_rect.top;

            /* Teleport Yeti closer if more than one screen away */
            if (dx > w) p->x = (int16_t)(sx - w);
            else if (dx < -w) p->x = (int16_t)(sx + w);

            if (dy > h) p->y = (int16_t)(sy - h);
            else if (dy < -h) p->y = (int16_t)(sy + h);

            if (dx >= 16) vx = 16;
            else if (dx <= -16) vx = -16;
            else vx = (int16_t)dx;

            if (dy >= 26) vy = 26;
            else if (dy <= -10) vy = -10;
            else vy = (int16_t)dy;

            js_play_sound(SND_YETI_ROAR);
        }
    }

    if (iabs32(vx) > iabs32(vy)) {
        p->vz = 1;
    } else if (vy != 0) {
        p->vz = 1;
    }

    p->vx = vx;
    p->vy = vy;

    if (vy < 0) {
        p->frame = (f == 48) ? 49 : 48; /* running up */
    } else if (vx < 0) {
        p->frame = (f == 44) ? 45 : 44; /* running left */
    } else if (vx > 0 || vy > 0) {
        p->frame = (f == 46) ? 47 : 46; /* running right/down */
    } else {
        if (rand_range(10) == 0) {
            p->frame = 43; /* jumping celebration */
            p->vz = 4;
        } else {
            p->frame = 42; /* idle standing */
        }
    }
}

/* sub_4041c0 */
static void update_dynamic_perm(PermObject *p) {
    p->x = (int16_t)(p->x + p->vx);
    p->y = (int16_t)(p->y + p->vy);
    p->z = (int16_t)(p->z + p->vz);

    if (p->type == TYPE_LIFT_CHAIR) {
        update_lift_chair_perm(p);
    } else if (p->type >= TYPE_YETI_NORTH && p->type <= TYPE_YETI_EAST) {
        update_yeti_perm(p);
    }

    if (p->actor) {
        actor_set_pos(p->actor, p->x, p->y, p->z);
        actor_set_frame(p->actor, p->frame);
    }
}

/* sub_4040a0 */
static void update_dynamic_perm_list(PermList *list) {
    int16_t min_dy = (int16_t)(g_cull_rect.top - g_origin_y - 60);
    int16_t max_dy = (int16_t)(g_cull_rect.bottom - g_origin_y + 60);
    for (PermObject *p = list->begin; p < list->end; p++) {
        update_dynamic_perm(p);
        int16_t rel_y = (int16_t)(p->y - g_cam_y);
        if (rel_y >= min_dy && rel_y < max_dy) {
            perm_ensure_spawned(p);
        }
    }
}

/* sub_4046e0 */
static void update_static_perm_list(PermList *list) {
    if (!list->begin || list->begin == list->end) return;
    int16_t min_dy = (int16_t)(g_cull_rect.top - g_origin_y - 60);
    int16_t max_dy = (int16_t)(g_cull_rect.bottom - g_origin_y + 60);

    PermObject *p = list->cursor;
    while (p < list->end && (int16_t)(p->y - g_cam_y) < min_dy) p++;
    while (p > list->begin && (int16_t)(p->y - g_cam_y) >= min_dy) p--;
    list->cursor = p;

    while (p < list->end && (int16_t)(p->y - g_cam_y) < max_dy) {
        perm_ensure_spawned(p);
        p++;
    }
}

/* =========================================================================
 * Collisions (sub_403a00)
 * ========================================================================= */

static void handle_collision(Actor *a, Actor *b) {
    if (!a || !b || a->type >= TYPE_MOGUL) return;

    int16_t y1 = a->y, prev_y1 = a->prev_y;
    int16_t y2 = b->y, prev_y2 = b->prev_y;
    int32_t crossed_y = (((y1 >= y2 && prev_y1 <= prev_y2) ||
                          (y1 <= y2 && prev_y1 >= prev_y2)) &&
                         !(y1 == y2 && prev_y1 == prev_y2));

    int32_t f = a->frame;
    int16_t z1 = a->z;
    int16_t top1 = (int16_t)(z1 + g_bitmaps[a->sprite_idx].height);
    int16_t z2 = b->z;
    int16_t top2 = (int16_t)(z2 + g_bitmaps[b->sprite_idx].height);

    switch (a->type) {
    case TYPE_WALKING_TREE:
        a->vx = 0;
        actor_set_frame(a, 60);
        return;

    case TYPE_YETI_NORTH:
    case TYPE_YETI_SOUTH:
    case TYPE_YETI_WEST:
    case TYPE_YETI_EAST:
        if (b == g_skier) {
            js_play_sound(SND_YETI_EAT);
            mark_actor_removed(b);
            if (a->perm) {
                a->perm->frame = 50;
                a->perm->vx = 0;
                a->perm->vy = 0;
                a->perm->timer = g_now_ms;
            }
            a->vx = 0;
            a->vy = 0;
            actor_set_frame(a, 50);
        }
        return;

    case TYPE_NOVICE:
        if (f < 25) {
            if (b->type == TYPE_SKIER) add_style_points(20);
            js_play_sound(SND_NOVICE_HIT);
            actor_set_frame(a, (b->z > 0) ? 26 : 25);
        }
        return;

    case TYPE_DOG:
        if (f < 29 && (b->vx != 0 || b->vy != 0)) {
            if (b->type == TYPE_SKIER) add_style_points(3);
            js_play_sound(SND_DOG_YELP);
            actor_set_frame(a, 29);
        }
        return;

    case TYPE_SNOWBOARDER:
        switch (b->type) {
        case TYPE_SKIER:
            add_style_points(20);
            /* fallthrough */
        case TYPE_NOVICE:
        case TYPE_SNOWBOARDER:
        case TYPE_TREE:
        case TYPE_ROCK:
            if (z1 < top2 && f != 34) {
                actor_set_frame(a, 34);
            }
            return;
        case TYPE_BUMP:
        case TYPE_JUMP:
            if (z1 < top2) {
                a->vz = (int16_t)(a->vy / 2);
                js_play_sound(SND_BOARD_JUMP);
                actor_set_frame(a, 33);
            }
            return;
        default:
            return;
        }

    case TYPE_SKIER:
        if (f == 17) return; /* already crashing in air */
        switch (b->type) {
        case TYPE_DOG:
        case TYPE_SLALOM_FLAG:
        case TYPE_SIGN_OR_MISC:
            if (crossed_y) {
                a->vy = (int16_t)(a->vy / 2);
            }
            if (b->sprite_idx == 0x52) { /* yellow snow */
                add_style_points(-16);
            }
            break;

        case TYPE_MOGUL:
            if (f == 0) {
                f = 13;
                a->vz = 1;
                if (a->vy > 4) {
                    a->vy = (int16_t)(a->vy / 2);
                }
            }
            break;

        case TYPE_BUMP:
            if (z1 <= 0) {
                a->vz = 4;
                f = 13;
                add_style_points(1);
                js_play_sound(SND_JUMP);
            } else if (z1 < top2) {
                a->vz = (int16_t)(a->vy / 2);
                add_style_points(1);
                js_play_sound(SND_JUMP);
            }
            break;

        case TYPE_JUMP:
            if (crossed_y && z1 < (top2 / 2) && a->vy > 0) {
                a->vz = a->vy;
                f = 13;
                add_style_points(1);
                js_play_sound(SND_JUMP);
            }
            break;

        case TYPE_ROCK:
            if (z1 > 0) {
                if (z1 <= top2) {
                    if (crossed_y) {
                        a->vz = (int16_t)(a->vy / 2);
                        add_style_points(1);
                        js_play_sound(SND_JUMP);
                    }
                } else if (b->sprite_idx == 0x56) {
                    /* Jumped over a mushroom! */
                    mark_actor_removed(b);
                    add_style_points(100);
                }
                break;
            }
            /* fallthrough to solid obstacle crash when z1 <= 0 */
        case TYPE_NOVICE:
        case TYPE_SNOWBOARDER:
        case TYPE_LIFT_CHAIR:
        case TYPE_FIRE_TREE:
        case TYPE_WALKING_TREE:
        case TYPE_TREE:
            if (z1 > top2 || z2 > top1) {
                /* Cleared over it! */
                if (b->type == TYPE_FIRE_TREE) {
                    add_style_points(1000);
                    b->type = TYPE_TREE;
                    actor_set_bitmap(b, 0x32);
                } else {
                    add_style_points(6);
                }
                break;
            }
            if (!crossed_y) break;

            /* Trees: only crash if horizontally close to trunk */
            if (b->type == TYPE_TREE) {
                int16_t w1 = g_bitmaps[a->sprite_idx].width;
                int16_t w2 = g_bitmaps[b->sprite_idx].width;
                int32_t max_w = (w1 > w2) ? w1 : w2;
                if (iabs32((int32_t)a->x - (int32_t)b->x) > max_w / 2) {
                    a->vy = (int16_t)(a->vy / 2);
                    break;
                }
            }

            if (z1 == 0 && a->vz == 0) {
                f = 11; /* ground crash */
            } else {
                f = 17; /* air crash */
                if (b->sprite_idx == 0x32) {
                    /* Dead tree catches fire! */
                    b->type = TYPE_FIRE_TREE;
                    actor_set_frame(b, 56);
                    add_style_points(16);
                    actor_set_frame(a, f);
                    return;
                }
            }

            if (a->vy < 0 && b->sprite_idx == 0x2e) {
                /* Hitting stump uphill turns it into a mushroom! */
                actor_set_bitmap(b, 0x56);
                actor_set_frame(a, f);
                return;
            }

            add_style_points(-32);
            js_play_sound(SND_CRASH);
            break;

        default:
            break;
        }
        actor_set_frame(a, f);
        return;

    default:
        return;
    }
}

/* =========================================================================
 * Mountain & Course Layout (sub_4051e0 & sub_404b50)
 * ========================================================================= */

/* sub_4051e0: Initial title signs around starting area */
static void setup_start_signs(void) {
    /* BMP 53 (0x35): SkiFree title, BMP 54 (0x36): credits/controls left,
       BMP 55 (0x37), BMP 56 (0x38): right signs */
    int16_t left_x = (int16_t)(-40 - (g_bitmaps[53].width / 2));
    int16_t y0 = g_cam_y;
    Actor *a;

    a = spawn_actor_bitmap(TYPE_SIGN_OR_MISC, 53);
    if (a) actor_set_pos(a, left_x, y0, 0);

    a = spawn_actor_bitmap(TYPE_SIGN_OR_MISC, 54);
    if (a) actor_set_pos(a, left_x, (int16_t)(y0 + g_bitmaps[54].height + 4), 0);

    int16_t right_x = g_bitmaps[55].width > g_bitmaps[56].width
                      ? g_bitmaps[55].width : g_bitmaps[56].width;
    int16_t y1 = g_bitmaps[55].height;
    a = spawn_actor_bitmap(TYPE_SIGN_OR_MISC, 55);
    if (a) actor_set_pos(a, right_x, y1, 0);

    a = spawn_actor_bitmap(TYPE_SIGN_OR_MISC, 56);
    if (a) actor_set_pos(a, right_x, (int16_t)(y1 + g_bitmaps[56].height + 4), 0);
}

/* sub_404b50 */
static void setup_courses_and_perms(void) {
    PermObject t;
    g_perm_count = 0;

    /* ---- 1. Slalom Course (left: x in [-576, -320], y in [640, 8640]) ---- */
    perm_list_init(&g_slalom_list);
    t.actor = 0; t.type = TYPE_SIGN_OR_MISC; t.frame = 0;
    t.z = t.vx = t.vy = t.vz = 0; t.timer = 0;

    t.sprite_idx = 0x3d; /* Slalom sign BMP 61 */
    t.x = (int16_t)(g_client_rect.left - g_origin_x + g_cam_x + 60);
    if (t.x < -320) t.x = -320;
    t.y = (int16_t)(g_client_rect.bottom - g_origin_y + g_cam_y - 60);
    if (t.y > 0x280) t.y = 0x208;
    perm_list_add(&g_slalom_list, &t);

    t.sprite_idx = 0x39; t.x = -576; t.y = 0x280; /* Start Left */
    perm_list_add(&g_slalom_list, &t);
    t.sprite_idx = 0x3a; t.x = -320; t.y = 0x280; /* Start Right */
    perm_list_add(&g_slalom_list, &t);

    t.type = TYPE_SLALOM_FLAG;
    g_slalom_first_gate = 0;
    int32_t side = 1;
    for (int16_t gy = 0x3c0; gy < 0x21c0; gy = (int16_t)(gy + 0x140)) {
        t.sprite_idx = side ? 0x17 : 0x18;
        t.x = side ? -496 : -400;
        t.y = gy;
        PermObject *added = perm_list_add(&g_slalom_list, &t);
        if (!g_slalom_first_gate) g_slalom_first_gate = added;
        side = !side;
    }

    t.type = TYPE_SIGN_OR_MISC;
    t.sprite_idx = 0x3b; t.x = -576; t.y = 0x21c0; /* Finish Left */
    perm_list_add(&g_slalom_list, &t);
    t.sprite_idx = 0x3c; t.x = -320; t.y = 0x21c0; /* Finish Right */
    perm_list_add(&g_slalom_list, &t);

    /* ---- 2. Tree Slalom Course (right: x in [320, 512], y in [640, 16640]) ---- */
    perm_list_init(&g_tree_slalom_list);
    t.type = TYPE_SIGN_OR_MISC;
    t.sprite_idx = 0x3e; /* Tree Slalom sign BMP 62 */
    t.x = (int16_t)(g_client_rect.right - g_origin_x + g_cam_x - 60);
    if (t.x > 320) t.x = 320;
    t.y = (int16_t)(g_client_rect.bottom - g_origin_y + g_cam_y - 60);
    if (t.y > 0x280) t.y = 0x208;
    perm_list_add(&g_tree_slalom_list, &t);

    t.sprite_idx = 0x39; t.x = 320; t.y = 0x280;
    perm_list_add(&g_tree_slalom_list, &t);
    t.sprite_idx = 0x3a; t.x = 512; t.y = 0x280;
    perm_list_add(&g_tree_slalom_list, &t);

    g_tree_slalom_first_gate = 0;
    side = 1;
    for (int16_t gy = 0x410; gy < 0x4100; gy = (int16_t)(gy + 0x190)) {
        t.type = TYPE_SLALOM_FLAG;
        t.sprite_idx = side ? 0x17 : 0x18;
        t.x = side ? 0x190 : 0x1b0;
        t.y = gy;
        PermObject *added = perm_list_add(&g_tree_slalom_list, &t);
        if (!g_tree_slalom_first_gate) g_tree_slalom_first_gate = added;
        side = !side;
        /* Match original RNG consumption in sub_404df8 */
        (void)pick_obstacle_bitmap(TYPE_TREE);
        (void)rand_range(0x20);
        (void)rand_range(0x190);
    }

    t.type = TYPE_SIGN_OR_MISC;
    t.sprite_idx = 0x3b; t.x = 320; t.y = 0x4100;
    perm_list_add(&g_tree_slalom_list, &t);
    t.sprite_idx = 0x3c; t.x = 512; t.y = 0x4100;
    perm_list_add(&g_tree_slalom_list, &t);

    /* ---- 3. Freestyle Course (center: x in [-160, 160], y in [640, 16640]) ---- */
    perm_list_init(&g_freestyle_list);
    t.type = TYPE_SIGN_OR_MISC;
    t.sprite_idx = 0x3f; /* Freestyle sign BMP 63 */
    t.x = 0;
    t.y = (int16_t)(g_client_rect.bottom - g_origin_y + g_cam_y - 60);
    if (t.y > 0x280) t.y = 0x208;
    perm_list_add(&g_freestyle_list, &t);

    t.sprite_idx = 0x39; t.x = -160; t.y = 0x280;
    perm_list_add(&g_freestyle_list, &t);
    t.sprite_idx = 0x3a; t.x = 160; t.y = 0x280;
    perm_list_add(&g_freestyle_list, &t);
    t.sprite_idx = 0x3b; t.x = -160; t.y = 0x4100;
    perm_list_add(&g_freestyle_list, &t);
    t.sprite_idx = 0x3c; t.x = 160; t.y = 0x4100;
    perm_list_add(&g_freestyle_list, &t);

    g_done_freestyle = 0;
    g_in_freestyle = 0;

    /* ---- 4. Ski Lift Poles (x = -128, y = -1024..23552 step 2048) ---- */
    perm_list_init(&g_lift_poles_list);
    for (int32_t py = -1024; py <= 0x5c00; py += 2048) {
        t.type = TYPE_TREE;
        t.sprite_idx = 0x40; /* Ski lift pole BMP 64 */
        t.x = -128;
        t.y = (int16_t)py;
        t.z = t.vx = t.vy = t.vz = 0;
        perm_list_add(&g_lift_poles_list, &t);
    }

    /* ---- 5. Dynamic Perms: Ski Lift Chairs + 4 Border Yetis ---- */
    perm_list_init(&g_dynamic_list);
    for (int32_t cy = -1024; cy <= 0x5c00; cy += 2048) {
        t.type = TYPE_LIFT_CHAIR;
        t.sprite_idx = 0;
        t.z = 32;
        t.vx = 0; t.vz = 0;
        t.y = (int16_t)cy;
        if (cy > -1024) {
            t.frame = 39; /* occupied up */
            t.x = -112;
            t.vy = -2;
            perm_list_add(&g_dynamic_list, &t);
        }
        if (cy < 0x5c00) {
            t.frame = 41; /* empty down */
            t.x = -144;
            t.vy = 2;
            perm_list_add(&g_dynamic_list, &t);
        }
    }

    /* 4 Border Yetis! */
    t.sprite_idx = 0;
    t.frame = 42;
    t.z = t.vx = t.vy = t.vz = 0;
    t.timer = 0;

    t.type = TYPE_YETI_WEST;  t.x = -16060; t.y = 0;     perm_list_add(&g_dynamic_list, &t);
    t.type = TYPE_YETI_EAST;  t.x =  16060; t.y = 0;     perm_list_add(&g_dynamic_list, &t);
    t.type = TYPE_YETI_NORTH; t.x = 0;      t.y = -2060; perm_list_add(&g_dynamic_list, &t);
    t.type = TYPE_YETI_SOUTH; t.x = 0;      t.y = 32060; perm_list_add(&g_dynamic_list, &t);
}

/* =========================================================================
 * Main World Update (sub_401e50)
 * ========================================================================= */

static void update_world(void) {
    g_scroll_accum_x = (int16_t)(g_scroll_accum_x - g_cam_x);
    g_scroll_accum_y = (int16_t)(g_scroll_accum_y - g_cam_y);

    /* Save previous Y for collision crossing checks */
    for (Actor *a = g_active_head; a; a = a->next) {
        a->prev_y = a->y;
    }

    /* Update dynamic non-perm actors and cull offscreen actors */
    for (Actor *a = g_active_head; a; a = a->next) {
        if (a->flags & FLAG_REMOVED) continue;
        a->flags &= ~FLAG_MOVED;
        if (a->perm == 0 && a->type < TYPE_MOGUL) {
            update_actor(a);
        }
        if (a != g_skier) {
            Rect *r = actor_get_rect(a);
            if (!rects_intersect(r, &g_cull_rect)) {
                g_total_area -= sprite_area(a->sprite_idx);
                mark_actor_removed(a);
            }
        }
    }

    /* Update perm lists (courses, ski lifts, 4 Yetis) */
    update_static_perm_list(&g_slalom_list);
    update_static_perm_list(&g_tree_slalom_list);
    update_static_perm_list(&g_freestyle_list);
    update_static_perm_list(&g_lift_poles_list);
    update_dynamic_perm_list(&g_dynamic_list);

    sweep_removed_actors();

    /* Pairwise collision detection */
    for (Actor *a = g_active_head; a; a = a->next) {
        if (a->flags & FLAG_REMOVED) continue;
        Rect *ra = actor_get_rect(a);
        int32_t a_moved = (a->flags & FLAG_MOVED) ? 1 : 0;

        for (Actor *b = g_active_head; b && b != a; b = b->next) {
            if (b->flags & FLAG_REMOVED) continue;
            if (!a_moved && !(b->flags & FLAG_MOVED)) continue;
            Rect *rb = actor_get_rect(b);
            if (rects_intersect(ra, rb)) {
                handle_collision(a, b);
                if (!(a->flags & FLAG_REMOVED) && !(b->flags & FLAG_REMOVED)) {
                    handle_collision(b, a);
                }
            }
        }
    }

    sweep_removed_actors();

    /* Spawn new random obstacles as camera scrolls */
    g_scroll_accum_y = (int16_t)(g_scroll_accum_y + g_cam_y);
    g_scroll_accum_x = (int16_t)(g_scroll_accum_x + g_cam_x);

    while (g_scroll_accum_y > 60) {
        spawn_random_actor(3);
        g_scroll_accum_y = (int16_t)(g_scroll_accum_y - 60);
    }
    while (g_scroll_accum_y < -60) {
        spawn_random_actor(2);
        g_scroll_accum_y = (int16_t)(g_scroll_accum_y + 60);
    }
    while (g_scroll_accum_x > 60) {
        spawn_random_actor(1);
        g_scroll_accum_x = (int16_t)(g_scroll_accum_x - 60);
    }
    while (g_scroll_accum_x < -60) {
        spawn_random_actor(0);
        g_scroll_accum_x = (int16_t)(g_scroll_accum_x + 60);
    }

    /* Random rogue snowboarder from top (1/666 chance per tick!) */
    if (rand_range(666) == 0) {
        Actor *sb = spawn_actor_frame(TYPE_SNOWBOARDER, 31);
        if (sb) {
            int16_t sx, sy;
            pick_edge_spawn_pos(2, &sx, &sy);
            actor_set_pos(sb, sx, sy, 0);
        }
    }
}

/* =========================================================================
 * Software Renderer into RGBA Framebuffer (exact painter's algorithm)
 * ========================================================================= */

static int32_t actor_sort_key(const Actor *a) {
    int32_t h = (a->flags & FLAG_FLAT_SORT) ? g_bitmaps[a->sprite_idx].height : 0;
    return (int32_t)a->y - h;
}

static void blit_sprite(uint16_t bmp_id, int32_t dst_x, int32_t dst_y) {
    if (bmp_id == 0 || bmp_id > NUM_BITMAPS) return;
    const SpriteBitmap *sp = &g_bitmaps[bmp_id];
    int32_t sw = sp->width;
    int32_t sh = sp->height;
    const uint8_t *src = &g_bitmap_pixels[sp->offset];

    int32_t x0 = dst_x < 0 ? -dst_x : 0;
    int32_t y0 = dst_y < 0 ? -dst_y : 0;
    int32_t x1 = (dst_x + sw > g_fb_w) ? (g_fb_w - dst_x) : sw;
    int32_t y1 = (dst_y + sh > g_fb_h) ? (g_fb_h - dst_y) : sh;
    if (x0 >= x1 || y0 >= y1) return;

    for (int32_t sy = y0; sy < y1; sy++) {
        uint32_t *dst_row = &g_fb[(dst_y + sy) * g_fb_w + dst_x];
        const uint8_t *src_row = &src[sy * sw];
        for (int32_t sx = x0; sx < x1; sx++) {
            uint8_t cidx = src_row[sx];
            if (cidx != 0) {
                dst_row[sx] = g_palette[cidx];
            }
        }
    }
}

WASM_EXPORT("ski_render")
void ski_render(void) {
    /* Clear snow background to pure white (0xFFFFFFFF) */
    uint32_t total_px = (uint32_t)(g_fb_w * g_fb_h);
    for (uint32_t i = 0; i < total_px; i++) {
        g_fb[i] = 0xFFFFFFFFu;
    }

    /* Collect visible actors */
    int32_t count = 0;
    for (Actor *a = g_active_head; a; a = a->next) {
        if (a->flags & FLAG_REMOVED) continue;
        Rect *r = actor_get_rect(a);
        if (rects_intersect(r, &g_client_rect)) {
            if (count < MAX_ACTORS) {
                g_draw_list[count++] = a;
            }
        }
    }

    /* Insertion sort by sort_key ascending (stable painter's algorithm) */
    for (int32_t i = 1; i < count; i++) {
        Actor *cur = g_draw_list[i];
        int32_t cur_k = actor_sort_key(cur);
        int32_t j = i - 1;
        while (j >= 0 && actor_sort_key(g_draw_list[j]) > cur_k) {
            g_draw_list[j + 1] = g_draw_list[j];
            j--;
        }
        g_draw_list[j + 1] = cur;
    }

    /* Blit sorted sprites */
    for (int32_t i = 0; i < count; i++) {
        Actor *a = g_draw_list[i];
        Rect *r = actor_get_rect(a);
        blit_sprite(a->sprite_idx, r->left, r->top);
    }
}

/* =========================================================================
 * Input Handling (OnKeyDown 0x406170, OnChar 0x406780, Mouse 0x406550/0x4066d0)
 * ========================================================================= */

/* sub_4065e0 */
static int32_t mouse_ground_frame(int16_t dx, int16_t dy) {
    if (dy <= 0) {
        return (dx < 0) ? 3 : 6;
    }
    if (dx == 0) return 0;
    int16_t slope = (int16_t)(((int32_t)dy * 4) / (int32_t)dx);
    if (slope <= -12) return 0;
    if (slope <= -6)  return 1;
    if (slope <= -3)  return 2;
    if (slope <= -1)  return 3;
    if (slope >= 12)  return 0;
    if (slope >= 6)   return 4;
    if (slope >= 3)   return 5;
    if (slope >= 1)   return 6;
    return (dx < 0) ? 3 : 6;
}

/* sub_406670 */
static int32_t mouse_air_frame(int16_t dx, int16_t dy) {
    if (dx < 0) {
        if (dy < 0) {
            return (dy < dx) ? 16 : 14;
        } else {
            return (-dy >= dx) ? 14 : 13;
        }
    } else {
        if (dy < 0) {
            return (-dy > dx) ? 16 : 15;
        } else {
            return (dy <= dx) ? 14 : 13;
        }
    }
}

static void reset_game_internal(uint32_t seed) {
    msvc_srand(seed);
    init_actor_pool();
    g_camera_actor = 0;
    g_skier = 0;
    g_total_area = 0;
    g_perm_count = 0;
    g_fast_mode = 0;
    g_cam_x = 0;
    g_cam_y = 0;
    g_scroll_accum_x = 0;
    g_scroll_accum_y = 0;
    g_style_points = 0;
    g_done_slalom = 0;
    g_in_slalom = 0;
    g_done_tree_slalom = 0;
    g_in_tree_slalom = 0;
    g_done_freestyle = 0;
    g_in_freestyle = 0;
    g_course_time_ms = 0;
    g_speed_ms = 0;
    g_paused = 0;

    g_skier = spawn_actor_frame(TYPE_SKIER, 3);
    if (g_skier) {
        actor_set_pos(g_skier, 0, 0, 0);
        g_camera_actor = g_skier;
    }
    setup_start_signs();
    setup_courses_and_perms();
    /* Spawn initial onscreen perm objects immediately */
    update_static_perm_list(&g_slalom_list);
    update_static_perm_list(&g_tree_slalom_list);
    update_static_perm_list(&g_freestyle_list);
    update_static_perm_list(&g_lift_poles_list);
    update_dynamic_perm_list(&g_dynamic_list);
}

WASM_EXPORT("ski_resize")
void ski_resize(int32_t width, int32_t height) {
    if (width < 320) width = 320;
    if (height < 300) height = 300;
    if (width > MAX_FB_WIDTH) width = MAX_FB_WIDTH;
    if (height > MAX_FB_HEIGHT) height = MAX_FB_HEIGHT;

    g_fb_w = width;
    g_fb_h = height;
    g_mouse_seen = 0;

    g_client_rect.left = 0;
    g_client_rect.top = 0;
    g_client_rect.right = width;
    g_client_rect.bottom = height;

    g_origin_x = (int16_t)(width / 2);
    g_origin_y = (int16_t)(height / 3);

    for (Actor *a = g_active_head; a; a = a->next) {
        a->flags &= ~FLAG_RECT_VALID;
    }

    g_cull_rect.left   = -120;
    g_cull_rect.top    = -120;
    g_cull_rect.right  = width + 120;
    g_cull_rect.bottom = height + 120;
    g_window_area = (width + 240) * (height + 240);
}

WASM_EXPORT("ski_init")
void ski_init(int32_t width, int32_t height, uint32_t seed) {
    g_now_ms = seed;
    g_prev_ms = seed;
    g_dt_ms = 40;
    ski_resize(width, height);
    reset_game_internal(seed);
}

WASM_EXPORT("ski_reset")
void ski_reset(uint32_t seed) {
    g_now_ms = seed;
    g_prev_ms = seed;
    reset_game_internal(seed);
}

WASM_EXPORT("ski_toggle_pause")
void ski_toggle_pause(void) {
    if (!g_paused) {
        g_paused = 1;
        g_pause_start_ms = g_now_ms;
    } else {
        g_paused = 0;
        if (g_in_slalom || g_in_tree_slalom) {
            g_course_start_ms += (g_now_ms - g_pause_start_ms);
        }
    }
}

WASM_EXPORT("ski_toggle_fast")
void ski_toggle_fast(void) {
    g_fast_mode = !g_fast_mode;
}

WASM_EXPORT("ski_tick")
void ski_tick(uint32_t now_ms) {
    if (g_paused) {
        g_now_ms = now_ms;
        return;
    }
    g_prev_ms = g_now_ms;
    g_dt_ms = (now_ms > g_now_ms) ? (now_ms - g_now_ms) : 40u;
    g_now_ms = now_ms;

    update_world();

    if (g_skier && g_dt_ms > 0) {
        g_speed_ms = ((int32_t)g_skier->vy * 1000) / ((int32_t)g_dt_ms * 16);
    } else {
        g_speed_ms = 0;
    }
}

/* OnMouseMove (0x406550) */
WASM_EXPORT("ski_on_mousemove")
void ski_on_mousemove(int32_t mx, int32_t my) {
    if (g_paused) return;
    if (g_mouse_seen && (mx != g_last_mouse_x || my != g_last_mouse_y)) {
        if (g_skier && g_skier->frame != 11 && g_skier->frame != 17) {
            int16_t dx = (int16_t)(mx - g_origin_x);
            int16_t dy = (int16_t)(my - g_origin_y);
            int32_t f = (g_skier->z == 0) ? mouse_ground_frame(dx, dy) : mouse_air_frame(dx, dy);
            actor_set_frame(g_skier, f);
        }
    }
    g_last_mouse_x = (int16_t)mx;
    g_last_mouse_y = (int16_t)my;
    g_mouse_seen = 1;
}

/* OnMouseClick (0x4066d0) */
WASM_EXPORT("ski_on_mouseclick")
void ski_on_mouseclick(void) {
    if (g_paused) return;
    if (!g_skier) {
        reset_game_internal(g_now_ms + 1u);
        return;
    }
    int32_t f = g_skier->frame;
    if (f == 11) return;
    if (g_skier->z == 0) {
        g_skier->vz = 4;
        f = 13;
    } else if (f != 17) {
        switch (f) {
        case 13: f = 18; break;
        case 14: f = 20; break;
        case 15: f = 21; break;
        case 18: f = 19; break;
        case 19: f = 13; break;
        default: break;
        }
    }
    actor_set_frame(g_skier, f);
}

/* OnKeyDown (0x406170) using standard Windows VK codes */
WASM_EXPORT("ski_on_keydown")
void ski_on_keydown(int32_t vk) {
    /* Special keys: Enter (0x0d), F2 (0x71), F3 (0x72) */
    if (vk == 0x72) { /* F3: Pause */
        ski_toggle_pause();
        return;
    }
    if (vk == 0x71) { /* F2: New Game */
        reset_game_internal(g_now_ms + 1u);
        return;
    }
    if (vk == 0x0d) { /* Enter: restart if eaten */
        if (!g_skier) reset_game_internal(g_now_ms + 1u);
        return;
    }
    if (g_paused) return;

    /* Convenient Spacebar alias for hop/trick/restart */
    if (vk == 0x20) {
        ski_on_mouseclick();
        return;
    }

    if (!g_skier) return;
    int32_t f = g_skier->frame;
    int16_t z = g_skier->z;
    if (f == 11 || f == 17) return;

    switch (vk) {
    case 0x25: /* VK_LEFT */
    case 0x64: /* VK_NUMPAD4 */
        if (f >= 0 && f < 22) {
            f = g_skier_steer[f][0];
            if (f == 7) {
                int32_t nvx = (int32_t)g_skier->vx - 8;
                if (nvx < -8) nvx = -8;
                g_skier->vx = (int16_t)nvx;
            }
        }
        break;

    case 0x27: /* VK_RIGHT */
    case 0x66: /* VK_NUMPAD6 */
        if (f >= 0 && f < 22) {
            f = g_skier_steer[f][1];
            if (f == 8) {
                int32_t nvx = (int32_t)g_skier->vx + 8;
                if (nvx > 8) nvx = 8;
                g_skier->vx = (int16_t)nvx;
            }
        }
        break;

    case 0x28: /* VK_DOWN */
    case 0x62: /* VK_NUMPAD2 */
        if (z == 0) {
            f = 0;
        } else {
            switch (f) {
            case 13: f = 19; break;
            case 18: f = 13; break;
            case 19: f = 18; break;
            case 20: f = 14; break;
            case 21: f = 15; break;
            default: break;
            }
        }
        break;

    case 0x26: /* VK_UP */
    case 0x68: /* VK_NUMPAD8 */
        switch (f) {
        case 3: case 7: case 12:
            if (g_skier->vy == 0) { f = 9; g_skier->vy = -4; }
            break;
        case 6: case 8:
            if (g_skier->vy == 0) { f = 10; g_skier->vy = -4; }
            break;
        case 13: f = 18; break;
        case 14: f = 20; break;
        case 15: f = 21; break;
        case 18: f = 19; break;
        case 19: f = 13; break;
        default: break;
        }
        break;

    case 0x24: /* VK_HOME */
    case 0x67: /* VK_NUMPAD7 */
        if (z == 0) f = 3;
        break;

    case 0x21: /* VK_PRIOR (PgUp) */
    case 0x69: /* VK_NUMPAD9 */
        if (z == 0) f = 6;
        break;

    case 0x23: /* VK_END */
    case 0x61: /* VK_NUMPAD1 */
        if (z == 0) f = 1;
        break;

    case 0x22: /* VK_NEXT (PgDn) */
    case 0x63: /* VK_NUMPAD3 */
        if (z == 0) f = 4;
        break;

    case 0x2d: /* VK_INSERT */
    case 0x60: /* VK_NUMPAD0 */
        if (z == 0) {
            g_skier->vz = 2;
            f = 13;
            if (g_skier->vy > 4) {
                g_skier->vy = (int16_t)(g_skier->vy - 4);
            }
        }
        break;

    default:
        break;
    }

    actor_set_frame(g_skier, f);
}

/* OnChar (0x406780) */
WASM_EXPORT("ski_on_char")
void ski_on_char(int32_t ch) {
    if (g_paused) return;
    switch (ch) {
    case 'f':
    case 'F':
        g_fast_mode = !g_fast_mode;
        break;
    case 't':
        ski_tick(g_now_ms + 40u);
        break;
    case 'x':
        if (g_skier) actor_set_pos(g_skier, (int16_t)(g_skier->x + 2), g_skier->y, g_skier->z);
        break;
    case 'X':
        if (g_skier) actor_set_pos(g_skier, (int16_t)(g_skier->x - 2), g_skier->y, g_skier->z);
        break;
    case 'y':
        if (g_skier) actor_set_pos(g_skier, g_skier->x, (int16_t)(g_skier->y + 2), g_skier->z);
        break;
    case 'Y':
        if (g_skier) actor_set_pos(g_skier, g_skier->x, (int16_t)(g_skier->y - 2), g_skier->z);
        break;
    default:
        break;
    }
}

/* =========================================================================
 * Status & Memory Exports
 * ========================================================================= */

WASM_EXPORT("ski_get_framebuffer")
uint32_t *ski_get_framebuffer(void) { return g_fb; }

WASM_EXPORT("ski_get_width")
int32_t ski_get_width(void) { return g_fb_w; }

WASM_EXPORT("ski_get_height")
int32_t ski_get_height(void) { return g_fb_h; }

WASM_EXPORT("ski_get_time_ms")
int32_t ski_get_time_ms(void) { return g_course_time_ms; }

WASM_EXPORT("ski_get_dist_m")
int32_t ski_get_dist_m(void) {
    if (!g_skier) return 0;
    int16_t d = g_skier->y;
    if (g_in_slalom) d = (int16_t)(0x21c0 - d);
    else if (g_in_freestyle || g_in_tree_slalom) d = (int16_t)(0x4100 - d);
    return (int32_t)d / 16;
}

WASM_EXPORT("ski_get_speed_ms")
int32_t ski_get_speed_ms(void) { return g_speed_ms; }

WASM_EXPORT("ski_get_style")
int32_t ski_get_style(void) { return g_style_points; }

WASM_EXPORT("ski_get_course_mode")
int32_t ski_get_course_mode(void) {
    if (g_in_slalom) return 1;
    if (g_in_freestyle) return 2;
    if (g_in_tree_slalom) return 3;
    return 0;
}

WASM_EXPORT("ski_is_paused")
int32_t ski_is_paused(void) { return g_paused; }

WASM_EXPORT("ski_is_fast_mode")
int32_t ski_is_fast_mode(void) { return g_fast_mode; }

WASM_EXPORT("ski_is_alive")
int32_t ski_is_alive(void) { return g_skier ? 1 : 0; }

WASM_EXPORT("ski_get_skier_x")
int32_t ski_get_skier_x(void) { return g_skier ? (int32_t)g_skier->x : (int32_t)g_cam_x; }

WASM_EXPORT("ski_get_skier_y")
int32_t ski_get_skier_y(void) { return g_skier ? (int32_t)g_skier->y : (int32_t)g_cam_y; }
