#include "bsp.h"

/* --- Профайлер на базе VDP V-counter (0xC00008) --- */
#define VDP_VCOUNTER (*(volatile uint8_t *)0xC00008)

enum {
    PROF_CLEAR = 0,   /* Очистка экрана и порталов */
    PROF_BOUNDS,      /* Отсечение AABB (bounds_visible) */
    PROF_PROJECT,     /* Проекция сегментов (project_seg) */
    PROF_DRAW,        /* Отрисовка столбцов и стен (draw_hit) */
    PROF_TOTAL,       /* Общее время render_bsp */
    PROF_COUNT
};

uint16_t prof_lines[PROF_COUNT];

static inline uint8_t prof_start(void) {
    return VDP_VCOUNTER;
}

static inline uint16_t prof_diff(uint8_t start) {
    uint8_t end = VDP_VCOUNTER;
    return end >= start ? (uint16_t)(end - start) : (uint16_t)((262 - start) + end);
}
/* -------------------------------------------------- */

uint8_t frame_buffer[SCREEN_W * SCREEN_H];
extern const int16_t sin_table[1024], cos_table[1024];

/* Valid BSP maps render front-to-back with per-column portal clipping.
 * Unpartitioned demo geometry retains the depth-sorted reference path. */
typedef struct {
    int32_t left, right, inverse_left, inverse_step;
    uint16_t seg;
} Projected;
typedef struct { int16_t min_x, min_y, max_x, max_y; } Bounds;
/* Bounds/traversal storage and the flat-map projection list are never used
 * together. Sharing them leaves room for the stack in 64 KiB work RAM. */
static union {
    Projected flat[MAX_RENDER_SEGS];
    struct {
        Bounds bounds[MAX_RENDER_SEGS * 2];
        uint16_t stack[MAX_RENDER_SEGS + 1];
        uint8_t state[MAX_RENDER_SEGS], leaf_seen[MAX_RENDER_SEGS];
    } tree;
} work;
static uint8_t tree_checked, tree_valid, front_right;
static int16_t clip_top[SCREEN_W], clip_bottom[SCREEN_W];
static uint16_t hit_indices[MAX_RENDER_SEGS];
static int32_t hit_depth[MAX_RENDER_SEGS];
static uint16_t projected_count;

static int16_t clamp_y(int32_t y) {
    return y < 0 ? 0 : y > SCREEN_H ? SCREEN_H : (int16_t)y;
}

static int16_t height_y(int16_t height, int32_t eye, int32_t inverse) {
    int32_t scaled = ((int32_t)height - eye) * FOCAL_LEN_Y;
    /* Split the reciprocal to keep full int16 height ranges in 32 bits. */
    int32_t pixels = scaled * (inverse / 256) / 1024;
    pixels += scaled * (inverse % 256) / 262144L;
    return clamp_y(HALF_H - pixels);
}

static void span(int16_t x, int16_t top, int16_t bottom, uint32_t color) {
    if (bottom > top)
        draw_column_asm(frame_buffer + x * SCREEN_H + top, bottom - top, color);
}

/* Most map-relative coordinates fit a signed word. Keep that fact visible
 * to GCC so the 68000 uses MULS.W, not the three-multiply __mulsi3 helper. */
static inline void camera_space(int32_t x, int32_t y, int16_t s, int16_t c,
                                int32_t *z, int32_t *t) {
    if (x == (int16_t)x && y == (int16_t)y) {
        int16_t wx = x, wy = y;
        *z = ((int32_t)wx * c + (int32_t)wy * s) >> 14;
        *t = ((int32_t)wx * s - (int32_t)wy * c) >> 14;
    } else {
        *z = (x * c + y * s) >> 14;
        *t = (x * s - y * c) >> 14;
    }
}

static int project_seg(uint16_t index, const Player *p, int16_t s, int16_t c, Projected *out) {
    const Seg *seg = &segs[index];
    /* A same-sector boundary has no wall bands or plane transition. */
    if (seg->front_sector == seg->back_sector) return 0;
    uint16_t v1 = front_right ? seg->v2 : seg->v1;
    uint16_t v2 = front_right ? seg->v1 : seg->v2;
    int32_t ax = vertices[v1].x - (p->x >> 16);
    int32_t ay = vertices[v1].y - (p->y >> 16);
    int32_t bx = vertices[v2].x - (p->x >> 16);
    int32_t by = vertices[v2].y - (p->y >> 16);
    int32_t az, bz, at, bt;
    camera_space(ax, ay, s, c, &az, &at);
    camera_space(bx, by, s, c, &bz, &bt);
    if (az < 4 && bz < 4) return 0;
    if (az < 4) {
        at += (bt - at) * (4 - az) / (bz - az);
        az = 4;
    } else if (bz < 4) {
        bt += (at - bt) * (4 - bz) / (az - bz);
        bz = 4;
    }
    int32_t right = HALF_W + at * FOCAL_LEN_X / az;
    int32_t left = HALF_W + bt * FOCAL_LEN_X / bz;
    /* Front sector lies to the left of the directed segment. */
    if (right <= left || right <= 0 || left >= SCREEN_W) return 0;
    out->left = left;
    out->right = right;
    out->inverse_left = 262144L / bz;
    out->inverse_step = (262144L / az - out->inverse_left) / (right - left);
    out->seg = index;
    return 1;
}

static int prepare_tree(void);

/* Exact sign of a*b - c*d without overflowing signed 32-bit arithmetic.
 * Coordinate differences are at most 65535, so magnitudes fit uint32_t. */
static int product_ge(int32_t a, int32_t b, int32_t c, int32_t d) {
    uint32_t p = (uint32_t)(a < 0 ? -a : a) * (uint32_t)(b < 0 ? -b : b);
    uint32_t q = (uint32_t)(c < 0 ? -c : c) * (uint32_t)(d < 0 ? -d : d);
    int p_negative = p && ((a < 0) != (b < 0));
    int q_negative = q && ((c < 0) != (d < 0));
    if (p_negative != q_negative) return !p_negative;
    return p_negative ? p <= q : p >= q;
}

uint16_t level_sector_at(int16_t x, int16_t y) {
    if (prepare_tree()) {
        uint16_t child = node_count ? node_count - 1U : 0x8000U;
        while (!(child & 0x8000U)) {
            const BSPNode *n = &bsp_nodes[child];
            int32_t a = ((int32_t)x - n->x) * n->dy;
            int32_t b = ((int32_t)y - n->y) * n->dx;
            child = a > b ? n->right_child : n->left_child;
        }
        const Subsector *ss = &subsectors[child & 0x7FFFU];
        /* The BSP planes place us in the leaf's cell. Its physical edges
         * finish the convex containment test, preserving noclip outside maps. */
        for (uint16_t i = 0; i < ss->num_segs; ++i) {
            const Seg *seg = &segs[ss->first_seg + i];
            const Vertex *a = &vertices[front_right ? seg->v2 : seg->v1];
            const Vertex *b = &vertices[front_right ? seg->v1 : seg->v2];
            if (!product_ge((int32_t)b->x - a->x, (int32_t)y - a->y,
                            (int32_t)b->y - a->y, (int32_t)x - a->x)) return NO_SECTOR;
        }
        return segs[ss->first_seg].front_sector;
    }

    /* Even/odd polygon containment, including holes. Opposite directed sides
     * belong to different sectors and are counted only for their front. */
    for (uint16_t sector = 0; sector < sector_count; ++sector) {
        int inside = 0;
        for (uint16_t i = 0; i < seg_count; ++i) {
            if (segs[i].front_sector != sector) continue;
            const Vertex *a = &vertices[segs[i].v1], *b = &vertices[segs[i].v2];
            if ((a->y > y) != (b->y > y)) {
                int32_t cross_x = a->x + (int32_t)(b->x - a->x) * (y - a->y) / (b->y - a->y);
                if (x < cross_x) inside = !inside;
            }
        }
        if (inside) return sector;
    }
    return NO_SECTOR;
}

/* Imported older maps can use every palette slot. Keep cursor red and sky
 * blue out of ordinary materials without rewriting their geometry or colors. */
static uint32_t surface_color(uint32_t color) {
    static const uint32_t neutral[16] = {
        0x00000000, 0x01010101, 0x02020202, 0x03030303,
        0x04040404, 0x05050505, 0x06060606, 0x07070707,
        0x04040404, 0x01010101, 0x04040404, 0x03030303,
        0x03030303, 0x02020202, 0x05050505, 0x06060606
    };
    return neutral[color & 15];
}

/* Outline only real band boundaries, not edges introduced by portal/screen
 * clipping. Black pixels stay inside the wall, leaving planes/openings intact. */
static inline void wall_span(int16_t x, int16_t top, int16_t bottom,
                             int16_t edge_top, int16_t edge_bottom,
                             uint32_t color) {
    if (bottom <= top) return;
    span(x, top, bottom, color);
    uint8_t *column = frame_buffer + x * SCREEN_H;
    if (top == edge_top && edge_top > 0) column[top] = 0;
    if (bottom == edge_bottom && edge_bottom < SCREEN_H) column[bottom - 1] = 0;
}

static void draw_hit(int16_t x, const Seg *wall, int32_t depth, int32_t eye,
                     int16_t *top_out, int16_t *bottom_out) {
    int16_t top = *top_out, bottom = *bottom_out;
    const Sector *front = &sectors[wall->front_sector];
    int16_t edge_ceiling = height_y(front->ceil_h, eye, depth);
    int16_t edge_floor = height_y(front->floor_h, eye, depth);
    int16_t ceiling = edge_ceiling, floor = edge_floor;
    if (ceiling > bottom) ceiling = bottom;
    if (ceiling < top) ceiling = top;
    if (floor < ceiling) floor = ceiling;
    if (floor > bottom) floor = bottom;
    /* Ordinary ceilings use the dedicated charcoal palette entry. */
    span(x, top, ceiling, front->ceil_color == SKY_COLOR ? 0x09090909 : 0x01010101);
    span(x, floor, bottom, surface_color(front->floor_color));
    top = ceiling;
    bottom = floor;
    if (wall->back_sector == NO_SECTOR) {
        wall_span(x, top, bottom, edge_ceiling, edge_floor, surface_color(wall->wall_color));
        *top_out = bottom;
        *bottom_out = bottom;
        return;
    }
    const Sector *back = &sectors[wall->back_sector];
    int16_t opening_floor = front->floor_h > back->floor_h ? front->floor_h : back->floor_h;
    int16_t opening_ceil = front->ceil_h < back->ceil_h ? front->ceil_h : back->ceil_h;
    if (opening_floor >= opening_ceil) {
        wall_span(x, top, bottom, edge_ceiling, edge_floor, surface_color(wall->wall_color));
        *top_out = bottom;
        *bottom_out = bottom;
        return;
    }
    int16_t edge_upper = height_y(opening_ceil, eye, depth);
    int16_t edge_lower = height_y(opening_floor, eye, depth);
    int16_t upper = edge_upper, lower = edge_lower;
    if (upper < top) upper = top;
    if (upper > bottom) upper = bottom;
    if (lower < upper) lower = upper;
    if (lower > bottom) lower = bottom;
    uint32_t wall_color = surface_color(wall->wall_color);
    wall_span(x, top, upper, edge_ceiling, edge_upper, wall_color);
    wall_span(x, lower, bottom, edge_lower, edge_floor, wall_color);
    top = upper;
    bottom = lower;
    *top_out = top;
    *bottom_out = bottom;
}

/* Max heap: nearest intersection first, with the original stable tie order.
 * Build in linear time and pop only until the column is occluded. */
static int hit_before(uint16_t a, uint16_t b) {
    return hit_depth[a] > hit_depth[b] ||
        (hit_depth[a] == hit_depth[b] && hit_indices[a] < hit_indices[b]);
}

static void sift_hit(uint16_t root, uint16_t count) {
    int32_t depth = hit_depth[root];
    uint16_t index = hit_indices[root];
    while (root * 2U + 1U < count) {
        uint16_t child = root * 2U + 1U;
        if (child + 1U < count && hit_before(child + 1U, child)) ++child;
        if (depth > hit_depth[child] ||
            (depth == hit_depth[child] && index < hit_indices[child])) break;
        hit_depth[root] = hit_depth[child];
        hit_indices[root] = hit_indices[child];
        root = child;
    }
    hit_depth[root] = depth;
    hit_indices[root] = index;
}

static void render_flat(const Player *p) {
    projected_count = 0;
    /* Level data must satisfy seg_count <= MAX_RENDER_SEGS. Fail visibly
     * rather than writing past scratch RAM if an invalid level is linked. */
    if (seg_count > MAX_RENDER_SEGS) {
        for (int16_t x = 0; x < SCREEN_W; ++x) span(x, 0, SCREEN_H, 0x06060606);
        return;
    }
    uint8_t t = prof_start();
    int16_t s = sin_table[p->angle & 1023], c = cos_table[p->angle & 1023];
    for (uint16_t i = 0; i < seg_count; ++i)
        if (project_seg(i, p, s, c, &work.flat[projected_count])) ++projected_count;
    prof_lines[PROF_PROJECT] += prof_diff(t);

    for (int16_t x = 0; x < SCREEN_W; ++x) {
        t = prof_start();
        span(x, 0, HALF_H, 0x01010101);
        span(x, HALF_H, SCREEN_H, 0x02020202);
        prof_lines[PROF_CLEAR] += prof_diff(t);

        uint16_t count = 0;
        for (uint16_t i = 0; i < projected_count; ++i) {
            const Projected *q = &work.flat[i];
            if (x < q->left || x >= q->right) continue;
            int32_t depth = q->inverse_left + q->inverse_step * (x - q->left);
            hit_indices[count] = i;
            hit_depth[count++] = depth;
        }
        for (uint16_t i = count / 2; i > 0; --i) sift_hit(i - 1, count);
        int16_t top = 0, bottom = SCREEN_H;
        while (count && top < bottom) {
            const Seg *wall = &segs[work.flat[hit_indices[0]].seg];
            int32_t depth = hit_depth[0], eye = p->z >> 16;
            --count;
            if (count) {
                hit_indices[0] = hit_indices[count];
                hit_depth[0] = hit_depth[count];
                sift_hit(0, count);
            }
            t = prof_start();
            draw_hit(x, wall, depth, eye, &top, &bottom);
            prof_lines[PROF_DRAW] += prof_diff(t);
        }
    }
}

static uint16_t bound_index(uint16_t child) {
    return (child & 0x8000U) ? node_count + (child & 0x7FFFU) : child;
}

static Bounds merged_bounds(Bounds a, Bounds b) {
    if (b.min_x < a.min_x) a.min_x = b.min_x;
    if (b.min_y < a.min_y) a.min_y = b.min_y;
    if (b.max_x > a.max_x) a.max_x = b.max_x;
    if (b.max_y > a.max_y) a.max_y = b.max_y;
    return a;
}

/* Validate once and cache conservative subtree bounds. No recursion and no
 * assumption that node indices are topologically ordered. Invalid/incomplete
 * trees use the reference renderer instead of dropping unreferenced walls. */
static int prepare_tree(void) {
    if (tree_checked) return tree_valid;
    tree_checked = 1;
    if (!subsector_count || subsector_count > MAX_RENDER_SEGS ||
        node_count > MAX_RENDER_SEGS || seg_count > MAX_RENDER_SEGS ||
        (!node_count && subsector_count != 1)) return 0;
    uint16_t left_votes = 0, right_votes = 0;
    for (uint16_t i = 0; i < seg_count; ++i) hit_indices[i] = 0;
    for (uint16_t i = 0; i < subsector_count; ++i) {
        const Subsector *ss = &subsectors[i];
        if (!ss->num_segs || ss->first_seg >= seg_count ||
            ss->num_segs > seg_count - ss->first_seg) return 0;
        Bounds b = {32767, 32767, -32768, -32768};
        int32_t center_x = 0, center_y = 0;
        for (uint16_t j = 0; j < ss->num_segs; ++j) {
            uint16_t index = ss->first_seg + j;
            const Seg *seg = &segs[index];
            if (hit_indices[index]++ || seg->v1 >= vertex_count ||
                seg->v2 >= vertex_count || seg->front_sector >= sector_count ||
                (seg->back_sector != NO_SECTOR && seg->back_sector >= sector_count)) return 0;
            const Vertex *v = &vertices[seg->v1];
            center_x += v->x;
            center_y += v->y;
            Bounds a = {v->x, v->y, v->x, v->y};
            b = merged_bounds(b, a);
            v = &vertices[seg->v2];
            a = (Bounds){v->x, v->y, v->x, v->y};
            b = merged_bounds(b, a);
        }
        /* Convex leaves supply a geometric interior point. Vote once per
         * edge so thin/rounded split leaves cannot choose the map convention
         * alone. Native WADs are right-front; engine-authored maps may be left. */
        center_x /= ss->num_segs;
        center_y /= ss->num_segs;
        for (uint16_t j = 0; j < ss->num_segs; ++j) {
            const Seg *seg = &segs[ss->first_seg + j];
            const Vertex *a = &vertices[seg->v1], *b = &vertices[seg->v2];
            int32_t dx = (int32_t)b->x - a->x, dy = (int32_t)b->y - a->y;
            int32_t px = center_x - a->x, py = center_y - a->y;
            int left = product_ge(dx, py, dy, px);
            int right = product_ge(dy, px, dx, py);
            if (left && !right) ++left_votes;
            if (right && !left) ++right_votes;
        }
        work.tree.bounds[node_count + i] = b;
        work.tree.leaf_seen[i] = 0;
    }
    for (uint16_t i = 0; i < seg_count; ++i)
        if (hit_indices[i] != 1) return 0;
    for (uint16_t i = 0; i < node_count; ++i) work.tree.state[i] = 0;
    if (node_count) {
        uint16_t count = 1;
        work.tree.stack[0] = node_count - 1;
        while (count) {
            uint16_t index = work.tree.stack[count - 1];
            uint8_t phase = work.tree.state[index];
            const BSPNode *n = &bsp_nodes[index];
            if (phase < 2) {
                work.tree.state[index] = phase + 1;
                uint16_t child = phase ? n->left_child : n->right_child;
                if (child & 0x8000U) {
                    uint16_t leaf = child & 0x7FFFU;
                    if (leaf >= subsector_count || work.tree.leaf_seen[leaf]++) return 0;
                } else {
                    if (child >= node_count || work.tree.state[child] ||
                        count >= MAX_RENDER_SEGS) return 0;
                    work.tree.stack[count++] = child;
                }
            } else {
                work.tree.bounds[index] = merged_bounds(
                    work.tree.bounds[bound_index(n->right_child)],
                    work.tree.bounds[bound_index(n->left_child)]);
                work.tree.state[index] = 3;
                --count;
            }
        }
        for (uint16_t i = 0; i < node_count; ++i)
            if (work.tree.state[i] != 3) return 0;
        for (uint16_t i = 0; i < subsector_count; ++i)
            if (work.tree.leaf_seen[i] != 1) return 0;
    }
    front_right = right_votes > left_votes;
    tree_valid = 1;
    return 1;
}

/* Reject only if all four bounding-box corners are outside the same frustum
 * plane, or every column in its conservative screen range is already closed.
 * Bounds crossing the near plane retain the whole horizontal screen range. */
static int bounds_visible(const Bounds *b, const Player *p, int16_t s, int16_t c) {
    uint16_t behind = 0, outside_left = 0, outside_right = 0;
    int32_t left = SCREEN_W, right = 0;
    for (uint16_t i = 0; i < 4; ++i) {
        int32_t dx = (i & 1 ? b->max_x : b->min_x) - (p->x >> 16);
        int32_t dy = (i & 2 ? b->max_y : b->min_y) - (p->y >> 16);
        int32_t z, t;
        camera_space(dx, dy, s, c, &z, &t);
        if (z < 4) ++behind;
        if (t < -z) ++outside_left;
        if (t > z) ++outside_right;
        if (z >= 4) {
            int32_t screen_x = HALF_W + t * FOCAL_LEN_X / z;
            if (screen_x < left) left = screen_x;
            if (screen_x > right) right = screen_x;
        }
    }
    if (behind == 4 || outside_left == 4 || outside_right == 4) return 0;
    if (behind) { left = 0; right = SCREEN_W - 1; }
    /* Expand one column for integer projection rounding. */
    if (left > 0) --left;
    if (right < SCREEN_W - 1) ++right;
    if (left < 0) left = 0;
    if (right >= SCREEN_W) right = SCREEN_W - 1;
    for (int16_t x = left; x <= right; ++x)
        if (clip_top[x] < clip_bottom[x]) return 1;
    return 0;
}

#ifdef BSP_VIS_TEST
uint16_t bsp_test_leaves, bsp_test_projected, bsp_test_rejected;
#endif

static void render_tree(const Player *p) {
    uint8_t t = prof_start();
    int16_t s = sin_table[p->angle & 1023], c = cos_table[p->angle & 1023];
    for (int16_t x = 0; x < SCREEN_W; ++x) {
        span(x, 0, HALF_H, 0x01010101);
        span(x, HALF_H, SCREEN_H, 0x02020202);
        clip_top[x] = 0;
        clip_bottom[x] = SCREEN_H;
    }
    prof_lines[PROF_CLEAR] += prof_diff(t);

    uint16_t count = 1, open_columns = SCREEN_W;
    work.tree.stack[0] = node_count ? node_count - 1U : 0x8000U;
    while (count) {
        uint16_t child = work.tree.stack[--count];

        t = prof_start();
        int vis = bounds_visible(&work.tree.bounds[bound_index(child)], p, s, c);
        prof_lines[PROF_BOUNDS] += prof_diff(t);

        if (!vis) {
#ifdef BSP_VIS_TEST
            ++bsp_test_rejected;
#endif
            continue;
        }
        if (!(child & 0x8000U)) {
            const BSPNode *n = &bsp_nodes[child];
            /* Compare products rather than subtracting: their difference can
             * overflow int32 even though each product is representable. */
            int32_t a = ((p->x >> 16) - n->x) * n->dy;
            int32_t b = ((p->y >> 16) - n->y) * n->dx;
            uint16_t near_child = a > b ? n->right_child : n->left_child;
            uint16_t far_child = a > b ? n->left_child : n->right_child;
            work.tree.stack[count++] = far_child;
            work.tree.stack[count++] = near_child;
            continue;
        }
        const Subsector *ss = &subsectors[child & 0x7FFFU];
#ifdef BSP_VIS_TEST
        ++bsp_test_leaves;
#endif
        for (uint16_t i = 0; i < ss->num_segs; ++i) {
            Projected q;
#ifdef BSP_VIS_TEST
            ++bsp_test_projected;
#endif
            t = prof_start();
            int proj = project_seg(ss->first_seg + i, p, s, c, &q);
            prof_lines[PROF_PROJECT] += prof_diff(t);

            if (!proj) continue;

            t = prof_start();
            int16_t left = q.left < 0 ? 0 : q.left;
            int16_t right = q.right > SCREEN_W ? SCREEN_W : q.right;
            int32_t depth = q.inverse_left + q.inverse_step * (left - q.left);
            for (int16_t x = left; x < right; ++x, depth += q.inverse_step) {
                if (clip_top[x] >= clip_bottom[x]) continue;
                draw_hit(x, &segs[q.seg], depth, p->z >> 16,
                         &clip_top[x], &clip_bottom[x]);
                if (clip_top[x] >= clip_bottom[x] && !--open_columns) {
#ifdef BSP_VIS_TEST
                    bsp_test_rejected += count;
#endif
                    prof_lines[PROF_DRAW] += prof_diff(t);
                    return;
                }
            }
            prof_lines[PROF_DRAW] += prof_diff(t);
        }
    }
}

void render_bsp(const Player *p) {
    for (uint8_t i = 0; i < PROF_COUNT; ++i) prof_lines[i] = 0;
    uint8_t t_total = prof_start();

#ifdef BSP_VIS_TEST
    bsp_test_leaves = bsp_test_projected = bsp_test_rejected = 0;
#endif
#ifndef BSP_FORCE_FLAT
    if (prepare_tree()) {
        render_tree(p);
        prof_lines[PROF_TOTAL] = prof_diff(t_total);
        return;
    }
#endif
    render_flat(p);
    prof_lines[PROF_TOTAL] = prof_diff(t_total);
}

/* --- Быстрый вывод цифр на Plane A во время VBlank --- */
#define VDP_DATA (*(volatile uint16_t *)0xC00000)
#define VDP_CTRL (*(volatile uint16_t *)0xC00004)
#define PLANE_A_ADDR    0xC000

/* Укажите индекс первого тайла со шрифтом цифр '0'..'9' в VRAM */
#define DIGIT_TILE_BASE 1

static void draw_num3(uint16_t x, uint16_t y, uint16_t val) {
    if (val > 999) val = 999;
    uint16_t h = 0, t = 0;
    while (val >= 100) { val -= 100; h++; }
    while (val >= 10)  { val -= 10;  t++; }

    uint16_t addr = PLANE_A_ADDR + ((y * 64 + x) << 1);
    uint32_t cmd = 0x40000000 | ((uint32_t)(addr & 0x3FFF) << 16) | (addr >> 14);

    VDP_CTRL = 0x8F02;
    VDP_CTRL = (uint16_t)(cmd >> 16);
    VDP_CTRL = (uint16_t)(cmd & 0xFFFF);

    VDP_DATA = 0x8000 | (DIGIT_TILE_BASE + h);
    VDP_DATA = 0x8000 | (DIGIT_TILE_BASE + t);
    VDP_DATA = 0x8000 | (DIGIT_TILE_BASE + val);
}

void draw_profiler_hud(void) {
    draw_num3(1, 1, prof_lines[PROF_CLEAR]);   /* Строки на очистку буфера */
    draw_num3(1, 2, prof_lines[PROF_BOUNDS]);  /* Строки на проверку AABB */
    draw_num3(1, 3, prof_lines[PROF_PROJECT]); // Строки на проекцию сегментов
    draw_num3(1, 4, prof_lines[PROF_DRAW]);    /* Строки на отрисовку стен/пола */
    draw_num3(1, 5, prof_lines[PROF_TOTAL]);   /* Итого строк на кадр */
}
