/* Bike Race physics simulation. See br_sim.h and README.md. */
#include "br_sim.h"

#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

/* ---- bikes ------------------------------------------------------------------ */

/* One entry per bike whose physics differ. Bikes that only look different share an entry
 * (listed in `also`). Columns: top speed, power, brake, lean gain, front x, rear x, gravity y,
 * then unbreakable (no crash check), body collides (rider point touches the ground),
 * reverse (brake drives backwards), all-wheel (front wheel drives when the rear is airborne). */
#define BIKE(ID, NAME, TOP, POW, BRK, LEAN, FX, RX, GY, UNB, BODY, REV, AWD) \
  {.id = ID, .name = NAME, .top_speed = TOP, .power = POW, .brake = BRK, .lean_gain = LEAN, .wheel_torque = 2000.0f, \
   .front_x = FX, .rear_x = RX, .gravity = {0.0f, GY}, .level_mult = 1.0f, .unbreakable = UNB, .body_collides = BODY, \
   .reverse = REV, .all_wheel = AWD, .game_type = -1}

static const br_bike_params kBikes[] = {
    /* Regular; also Ninja, Cop, Retro, Bronze, Silver, Gold, Girl, Spam, Halloween, Thanksgiving, Easter,
     * the plain World Cup bikes, Super Bowl, the duel bikes, Valentines, Rainbow, Moon, Black Friday */
    BIKE("regular", "Regular", 44.0f, 16.0f, 12.0f, 1.0f, 0.17f, -0.2f, -4.0f, false, false, false, false),
    BIKE("super", "Super", 132.0f, 32.0f, 12.0f, 1.0f, 0.17f, -0.2f, -6.0f, true, true, false, false),
    BIKE("kids", "Kids", 44.0f, 16.0f, 12.0f, 1.0f, 0.17f, -0.2f, -3.0f, true, true, false, false),
    BIKE("ghost", "Ghost", 44.0f, 16.0f, 12.0f, 1.0f, 0.17f, -0.2f, -4.0f, true, false, false, false),
    BIKE("zombie", "Zombie", 44.0f, 16.0f, 12.0f, 1.0f, 0.17f, -0.2f, -4.0f, true, true, false, false),
    /* also July Fourth */
    BIKE("acrobatic", "Acrobatic", 44.0f, 16.0f, 12.0f, 1.5f, 0.17f, -0.2f, -4.0f, false, false, false, false),
    /* also Army */
    BIKE("beat", "Beat (long)", 44.0f, 16.0f, 12.0f, 1.0f, 0.25f, -0.285f, -4.0f, false, false, false, false),
    BIKE("ultra", "Ultra", 154.0f, 40.0f, 24.0f, 2.0f, 0.25f, -0.285f, -6.0f, true, false, false, false),
    BIKE("santa", "Santa (reverse)", 44.0f, 16.0f, 12.0f, 1.0f, 0.17f, -0.2f, -4.0f, false, false, true, false),
    BIKE("santa_hog", "Santa Hog", 44.0f, 16.0f, 12.0f, 1.5f, 0.25f, -0.285f, -4.0f, false, false, true, false),
    BIKE("wc_usa", "World Cup USA", 132.0f, 32.0f, 24.0f, 1.0f, 0.17f, -0.2f, -5.8f, false, false, false, false),
    BIKE("wc_england", "World Cup England", 96.8f, 25.6f, 19.2f, 1.0f, 0.17f, -0.2f, -5.0f, false, false, false, false),
    BIKE("wc_australia", "World Cup Australia", 52.800003f, 17.6f, 13.200001f, 1.0f, 0.17f, -0.2f, -4.2f, false, false, false, false),
    BIKE("wc_brazil", "World Cup Brazil", 57.199997f, 20.8f, 15.599999f, 1.0f, 0.17f, -0.2f, -4.5f, false, false, false, false),
    BIKE("wc_italy", "World Cup Italy", 61.6f, 19.2f, 14.400001f, 1.0f, 0.17f, -0.2f, -4.3f, false, false, false, false),
    /* brake 24 since 8.33.0 (before, 12 unless the remote brake-parity setting was on) */
    BIKE("doorbuster", "Doorbuster", 132.0f, 32.0f, 24.0f, 1.0f, 0.17f, -0.2f, -6.0f, false, false, false, false),
    BIKE("black_thunder", "Black Thunder", 154.0f, 40.0f, 24.0f, 2.0f, 0.17f, -0.2f, -6.0f, true, false, false, false),
};
#undef BIKE

/* Bikes imported from the user's APK, when there are any; otherwise the table above. */
static br_bike_params *g_bikes;
static int32_t g_bike_n;

static char *dup_str(const char *s) {
  const size_t n = strlen(s ? s : "") + 1;
  char *d = (char *)malloc(n);
  if (d) memcpy(d, s ? s : "", n);
  return d;
}

static void bikes_free(void) {
  for (int32_t i = 0; i < g_bike_n; ++i) {
    free((char *)g_bikes[i].id);
    free((char *)g_bikes[i].name);
  }
  free(g_bikes);
  g_bikes = NULL;
  g_bike_n = 0;
}

void br_bikes_set(const br_bike_params *bikes, int32_t count) {
  bikes_free();
  if (!bikes || count <= 0) return;
  g_bikes = (br_bike_params *)calloc((size_t)count, sizeof(*g_bikes));
  if (!g_bikes) return;
  for (int32_t i = 0; i < count; ++i) {
    g_bikes[i] = bikes[i];
    g_bikes[i].id = dup_str(bikes[i].id);
    g_bikes[i].name = dup_str(bikes[i].name);
  }
  g_bike_n = count;
}

bool br_bikes_imported(void) { return g_bike_n > 0; }

int32_t br_bike_count(void) { return g_bike_n > 0 ? g_bike_n : (int32_t)(sizeof(kBikes) / sizeof(kBikes[0])); }

/* ---- custom bikes -------------------------------------------------------------- */

typedef struct custom_slot {
  br_bike_params params; /* id and name point at the fields below */
  char id[32], name[96];
} custom_slot;

static custom_slot g_custom[BR_MAX_CUSTOM];
static int32_t g_custom_n;

static const br_bike_tuning kDefaultTune = {1.0f, 1.0f, 1.0f, 1600.0f, 40.0f, 4900.0f, 112.0f, 0.1f, 0.32f, 0.05f, 0.38f, 0.2f};

void br_bike_tuning_default(br_bike_tuning *out) { *out = kDefaultTune; }

static void custom_fix_strings(int32_t k) {
  g_custom[k].params.id = g_custom[k].id;
  g_custom[k].params.name = g_custom[k].name;
}

const char *br_ability_name(uint8_t ability) {
  switch (ability) {
  case BR_ABILITY_NONE: return "none";
  case BR_ABILITY_PHASE: return "phase";
  default: return "unknown";
  }
}

void br_custom_reset(void) {
  memset(g_custom, 0, sizeof(g_custom));
  /* The phase test bike: the Ghost bike's stats (it never crashes) with Regular's art, plus the phase
   * ability and the Acrobatic bike's lean (1.5). */
  g_custom[0].params = kBikes[0];
  for (size_t i = 0; i < sizeof(kBikes) / sizeof(kBikes[0]); ++i)
    if (strcmp(kBikes[i].id, "ghost") == 0) g_custom[0].params = kBikes[i];
  g_custom[0].params.ability = BR_ABILITY_PHASE;
  g_custom[0].params.lean_gain = 1.5f;
  g_custom[0].params.tune = kDefaultTune;
  snprintf(g_custom[0].id, sizeof(g_custom[0].id), "%s", "phase_test@custom");
  snprintf(g_custom[0].name, sizeof(g_custom[0].name), "%s", "Phase (test)");
  custom_fix_strings(0);
  g_custom_n = 1;
}

static void custom_ready(void) {
  if (g_custom_n == 0) br_custom_reset();
}

int32_t br_custom_count(void) {
  custom_ready();
  return g_custom_n;
}

br_bike_params *br_custom_get(int32_t k) {
  custom_ready();
  return k >= 0 && k < g_custom_n ? &g_custom[k].params : NULL;
}

int32_t br_custom_add(const br_bike_params *bike, const char *name) {
  custom_ready();
  if (!bike || g_custom_n >= BR_MAX_CUSTOM) return -1;
  const int32_t k = g_custom_n++;
  g_custom[k].params = *bike;
  snprintf(g_custom[k].id, sizeof(g_custom[k].id), "custom_%d@custom", k);
  snprintf(g_custom[k].name, sizeof(g_custom[k].name), "%s", name && *name ? name : "Custom bike");
  custom_fix_strings(k);
  return k;
}

void br_custom_set_name(int32_t k, const char *name) {
  custom_ready();
  if (k <= 0 || k >= g_custom_n) return;
  snprintf(g_custom[k].name, sizeof(g_custom[k].name), "%s", name && *name ? name : "Custom bike");
}

void br_custom_remove(int32_t k) {
  custom_ready();
  if (k <= 0 || k >= g_custom_n) return;
  memmove(&g_custom[k], &g_custom[k + 1], sizeof(g_custom[0]) * (size_t)(g_custom_n - k - 1));
  --g_custom_n;
  for (int32_t i = k; i < g_custom_n; ++i) custom_fix_strings(i);
}

const br_bike_params *br_bike_get(int32_t index) {
  if (index >= BR_CUSTOM_INDEX) {
    custom_ready();
    if (index - BR_CUSTOM_INDEX < g_custom_n) return &g_custom[index - BR_CUSTOM_INDEX].params;
    index = 0;
  }
  if (index < 0 || index >= br_bike_count()) index = 0;
  return g_bikes ? &g_bikes[index] : &kBikes[index];
}

/* ---- float vector helpers ----------------------------------------------------
 * Each helper performs exactly the float operations the behaviour description
 * lists, in that order. Keep them that way: reordering changes rounding. */

static br_vec v_add(br_vec a, br_vec b) { return (br_vec){a.x + b.x, a.y + b.y}; }
static br_vec v_sub(br_vec a, br_vec b) { return (br_vec){a.x - b.x, a.y - b.y}; }
static br_vec v_scale(br_vec a, float s) { return (br_vec){a.x * s, a.y * s}; }
static br_vec v_div(br_vec a, float s) { return (br_vec){a.x / s, a.y / s}; }
static float v_dot(br_vec a, br_vec b) { return (a.y * b.y) + (a.x * b.x); }
static float v_cross(br_vec a, br_vec b) { return (a.x * b.y) - (a.y * b.x); }

static float v_len_sq(br_vec a) {
  if (a.x == 0.0f && a.y == 0.0f) return 0.0f;
  return (a.y * a.y) + (a.x * a.x);
}

static float v_len(br_vec a) {
  if (a.x == 0.0f && a.y == 0.0f) return 0.0f;
  return sqrtf((a.y * a.y) + (a.x * a.x));
}

static br_vec v_normalized(br_vec a) {
  const float len = v_len(a);
  return len != 0.0f ? v_div(a, len) : a;
}

/* Component of v along dir. */
static br_vec v_project(br_vec v, br_vec dir) {
  const br_vec unit = v_normalized(dir);
  return v_scale(unit, v_dot(v, unit));
}

/* Signed area test: which side of the line a->b the point p lies on. */
static float orient(br_vec p, br_vec a, br_vec b) { return v_cross(v_sub(a, p), v_sub(b, a)); }

static bool segments_cross(br_vec a, br_vec b, br_vec c, br_vec d) {
  if (orient(a, b, d) * orient(a, b, c) <= 0.0f) return orient(c, d, b) * orient(c, d, a) <= 0.0f;
  return false;
}

static br_vec closest_point(br_vec p, br_vec a, br_vec b) {
  const br_vec edge = v_sub(b, a);
  const float past_end = v_dot(edge, v_sub(p, b));
  const br_vec from_a = v_sub(p, a);
  if (v_dot(edge, from_a) * past_end < 0.0f) return v_add(v_project(from_a, edge), a);
  return past_end > 0.0f ? b : a;
}

/* Android RectF.contains semantics on a segment's box grown by `margin`. */
static bool seg_box_contains(const br_seg *s, float margin, br_vec p) {
  float left, right, top, bottom;
  if (s->a.x < s->b.x) {
    left = s->a.x - margin;
    right = s->b.x + margin;
  } else {
    left = s->b.x - margin;
    right = s->a.x + margin;
  }
  if (s->a.y < s->b.y) {
    top = s->a.y - margin;
    bottom = s->b.y + margin;
  } else {
    top = s->b.y - margin;
    bottom = s->a.y + margin;
  }
  return left < right && top < bottom && p.x >= left && p.x < right && p.y >= top && p.y < bottom;
}

/* 90 degree rotation as the game performs it: cos/sin of the float constant
 * 1.5707964 evaluated in double and rounded, so cos is a tiny negative number
 * rather than zero. */
static float g_rot_cos, g_rot_sin;
static bool g_rot_ready;

static br_vec rotate_quarter(br_vec v) {
  if (!g_rot_ready) {
    g_rot_cos = (float)cos((double)1.5707964f);
    g_rot_sin = (float)sin((double)1.5707964f);
    g_rot_ready = true;
  }
  return (br_vec){(v.x * g_rot_cos) - (v.y * g_rot_sin), (v.y * g_rot_cos) + (v.x * g_rot_sin)};
}

/* ---- springs ----------------------------------------------------------------- */

typedef struct spring {
  float stiffness, damping, rest;
} spring;

/* Force the spring exerts on b (a feels the opposite). */
static br_vec spring_force(const spring *s, br_vec a_pos, br_vec a_vel, br_vec b_pos, br_vec b_vel) {
  const br_vec delta = v_sub(b_pos, a_pos);
  const float ratio = s->rest / v_len(delta);
  const br_vec stretch = v_sub(delta, v_scale(delta, ratio));
  const br_vec elastic = v_scale(stretch, -s->stiffness);
  const br_vec closing = v_project(v_sub(b_vel, a_vel), delta);
  return v_add(elastic, v_scale(closing, -s->damping));
}

static void spring_apply(const spring *s, br_mass *a, br_mass *b, float dt) {
  br_vec force = spring_force(s, a->pos, a->vel, b->pos, b->vel);
  b->vel = v_add(b->vel, v_scale(v_div(force, b->mass), dt));
  force = v_scale(force, -1.0f);
  a->vel = v_add(a->vel, v_scale(v_div(force, a->mass), dt));
}

/* The game's constants, or a tuned bike's own (kDefaultTune holds the game's, so the untuned path does
 * exactly the game's float operations). */
static const br_bike_tuning *tune_of(const br_bike_params *p) { return p->tuned ? &p->tune : &kDefaultTune; }

/* (double)0.32f is the game's 0.3199999928474426, so the default height gives the game's rest length. */
static float rest_to_rider(float wheel_x, float rider_height) {
  const double sum = ((double)wheel_x * (double)wheel_x) + ((double)rider_height * (double)rider_height);
  return (float)sqrt((double)(float)sum);
}

/* ---- body -------------------------------------------------------------------- */

typedef struct body_props {
  br_vec com, com_vel;
  float total_mass;
  float inertia;
  float momentum; /* angular */
  br_vec offset[BR_MASS_COUNT];
} body_props;

static void body_measure(const br_bike *bike, body_props *out) {
  br_vec com = {0.0f, 0.0f}, com_vel = {0.0f, 0.0f};
  float total = 0.0f;
  for (int i = 0; i < bike->body_count; ++i) {
    const br_mass *m = &bike->m[bike->body[i]];
    com = v_add(com, v_scale(m->pos, m->mass));
    com_vel = v_add(com_vel, v_scale(m->vel, m->mass));
    total += m->mass;
  }
  com = v_div(com, total);
  com_vel = v_div(com_vel, total);

  float inertia = 0.0f, momentum = 0.0f;
  for (int i = 0; i < bike->body_count; ++i) {
    const br_mass *m = &bike->m[bike->body[i]];
    const br_vec offset = v_sub(m->pos, com);
    out->offset[i] = offset;
    inertia = (v_dot(offset, offset) * m->mass) + inertia;
    momentum = (v_cross(m->pos, m->vel) * m->mass) + momentum;
  }
  momentum -= v_cross(com, com_vel) * total;

  out->com = com;
  out->com_vel = com_vel;
  out->total_mass = total;
  out->inertia = inertia;
  out->momentum = momentum;
}

/* Role lookup from the body list. With the rider gone the wheels move up. */
static void body_roles(br_bike *bike) {
  if (bike->body_count < 3) {
    bike->state = BR_STATE_CRASHED;
  } else {
    bike->rider = bike->body[0];
  }
  bike->front = bike->body[bike->body_count < 3 ? 0 : 1];
  bike->rear = bike->body[bike->body_count < 3 ? 1 : 2];
}

static void body_remove(br_bike *bike, int8_t mass) {
  int out = 0;
  for (int i = 0; i < bike->body_count; ++i)
    if (bike->body[i] != mass) bike->body[out++] = bike->body[i];
  bike->body_count = (int8_t)out;
}

static void set_state(br_bike *bike, br_state state, const br_bike_params *p) {
  bike->state = state;
  switch (state) {
  case BR_STATE_THROTTLE:
    bike->m[bike->rear].spin = -p->wheel_torque;
    break;
  case BR_STATE_BRAKE:
    if (p->reverse) {
      bike->m[bike->rear].spin = p->wheel_torque;
    } else {
      bike->m[bike->rear].spin = 0.0f;
      bike->m[bike->front].spin = 0.0f;
    }
    break;
  case BR_STATE_CRASHED:
    body_remove(bike, bike->rider);
    break;
  default:
    break;
  }
}

/* ---- track ------------------------------------------------------------------- */

static float read_f32_be(const uint8_t *p) {
  const uint32_t bits = ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
  float f;
  memcpy(&f, &bits, sizeof(f));
  return f;
}

static float seg_min_x(const br_seg *s) { return (s->b.x >= s->a.x ? s->a.x : s->b.x) - 0.76f; }
static float seg_max_x(const br_seg *s) { return (s->b.x < s->a.x ? s->a.x : s->b.x) + 0.76f; }

/* An edge value and where it first appeared, for finding the distinct edges in order. */
typedef struct edge_ref {
  float value;
  int32_t order;
} edge_ref;

static int compare_edge_ref(const void *pa, const void *pb) {
  const edge_ref *a = (const edge_ref *)pa, *b = (const edge_ref *)pb;
  if (a->value < b->value) return -1;
  if (a->value > b->value) return 1;
  return (a->order > b->order) - (a->order < b->order);
}

/* First index in sorted[0..n) whose value is >= x (n if none). */
static int32_t first_at_least(const float *sorted, int32_t n, float x) {
  int32_t lo = 0, hi = n;
  while (lo < hi) {
    const int32_t mid = lo + (hi - lo) / 2;
    if (sorted[mid] >= x) hi = mid;
    else lo = mid + 1;
  }
  return lo;
}

/* Last index in sorted[0..n) whose value is <= x (-1 if none). */
static int32_t last_at_most(const float *sorted, int32_t n, float x) {
  int32_t lo = 0, hi = n;
  while (lo < hi) {
    const int32_t mid = lo + (hi - lo) / 2;
    if (sorted[mid] <= x) lo = mid + 1;
    else hi = mid;
  }
  return lo - 1;
}

/* More bucket entries than this (about 256 MB) is not a real level: refuse it rather than stall. */
#define BR_MAX_BUCKET_ENTRIES (64 * 1024 * 1024)

/* The game's lookup table, built exactly as it builds it: every distinct segment edge (min x - 0.76,
 * max x + 0.76) in the order first seen, all but the last sorted, and for each gap between two
 * neighbouring boundaries the segments (in track order) that span it. Done here in O(n log n)
 * instead of the game's O(n^2) loops; the result is the same, entry for entry. */
static bool build_buckets(br_track *t) {
  const int32_t n = t->seg_count;
  t->bounds = (float *)calloc((size_t)n * 2 + 1, sizeof(float));
  edge_ref *edges = (edge_ref *)malloc(sizeof(edge_ref) * ((size_t)n * 2 + 1));
  if (!t->bounds || !edges) {
    free(edges);
    return false;
  }
  for (int32_t i = 0; i < n; ++i) {
    edges[2 * i] = (edge_ref){seg_min_x(&t->segs[i]), 2 * i};
    edges[2 * i + 1] = (edge_ref){seg_max_x(&t->segs[i]), 2 * i + 1};
  }
  /* Distinct values (== equal, so -0 and 0 are one), each kept as its first appearance. */
  qsort(edges, (size_t)n * 2, sizeof(edge_ref), compare_edge_ref);
  int32_t distinct = 0;
  for (int32_t i = 0; i < n * 2; ++i)
    if (distinct == 0 || !(edges[i].value == edges[distinct - 1].value)) edges[distinct++] = edges[i];
  /* The game appends each new value, then sorts all but the last one appended (the distinct value
   * whose first appearance is latest), which stays at the end. */
  int32_t last = 0;
  for (int32_t i = 1; i < distinct; ++i)
    if (edges[i].order > edges[last].order) last = i;
  t->bound_count = 0;
  for (int32_t i = 0; i < distinct; ++i)
    if (i != last || distinct == 1) t->bounds[t->bound_count++] = edges[i].value;
  if (distinct > 1) t->bounds[t->bound_count++] = edges[last].value;
  free(edges);

  t->bucket_count = t->bound_count > 1 ? t->bound_count - 1 : 0;
  t->bucket_off = (int32_t *)calloc((size_t)t->bucket_count + 2, sizeof(int32_t));
  if (!t->bucket_off) return false;
  if (t->bucket_count == 0) return true;
  /* Bucket b holds segment s when min(s) <= bounds[b] and max(s) >= bounds[b + 1]. Every bucket but
   * the last reads two sorted boundaries, so a segment's buckets there are one run, found by binary
   * search; the last bucket ends at the unsorted boundary and is checked directly. */
  const int32_t sorted = t->bound_count - 1, last_bucket = t->bucket_count - 1;
  int64_t total = 0;
  for (int pass = 0; pass < 2; ++pass) {
    if (pass == 1) {
      int32_t at = 0;
      for (int32_t b = 0; b <= t->bucket_count; ++b) {
        const int32_t count = t->bucket_off[b];
        t->bucket_off[b] = at;
        at += count;
      }
    }
    for (int32_t s = 0; s < n; ++s) {
      const float mn = seg_min_x(&t->segs[s]), mx = seg_max_x(&t->segs[s]);
      const int32_t from = first_at_least(t->bounds, sorted, mn);
      int32_t to = last_at_most(t->bounds, sorted, mx) - 1; /* bucket b needs bounds[b + 1] <= mx */
      if (to > last_bucket - 1) to = last_bucket - 1;
      for (int32_t b = from; b <= to; ++b) {
        if (pass == 0) t->bucket_off[b]++;
        else t->bucket_idx[t->bucket_off[b]++] = s;
      }
      if (to >= from && pass == 0) total += to - from + 1;
      if (mn <= t->bounds[last_bucket] && mx >= t->bounds[last_bucket + 1]) {
        if (pass == 0) {
          t->bucket_off[last_bucket]++;
          ++total;
        } else {
          t->bucket_idx[t->bucket_off[last_bucket]++] = s;
        }
      }
      if (pass == 0 && total > BR_MAX_BUCKET_ENTRIES) return false;
    }
    if (pass == 0) {
      t->bucket_idx = (int32_t *)malloc(sizeof(int32_t) * (size_t)(total > 0 ? total : 1));
      if (!t->bucket_idx) return false;
    }
  }
  /* the fill moved each start to the next bucket's start: shift back */
  for (int32_t b = t->bucket_count; b > 0; --b) t->bucket_off[b] = t->bucket_off[b - 1];
  t->bucket_off[0] = 0;
  t->bucket_off[t->bucket_count] = (int32_t)total;
  return true;
}

/* The bucket for a point at x, or -1 for none. */
static int32_t bucket_find(const br_track *t, float x) {
  int32_t lo = 0, hi = t->bound_count - 1, found = -1;
  while (lo <= hi) {
    const int32_t mid = (lo + hi) / 2;
    const float here = t->bounds[mid];
    if (here <= x && x <= t->bounds[mid + 1]) {
      found = mid;
      break;
    }
    if (x < here) hi = mid - 1;
    else lo = mid + 1;
  }
  if (found < 0 || t->bucket_count == 0) return -1;
  if (found == t->bucket_count && found > 0) found = t->bucket_count - 1;
  if (found >= t->bucket_count) return -1;
  return found;
}

/* Segment indices to test for a point at x (possibly none). */
static void bucket_query(const br_track *t, float x, const int32_t **out, int32_t *count) {
  const int32_t b = bucket_find(t, x);
  *out = b < 0 ? NULL : t->bucket_idx + t->bucket_off[b];
  *count = b < 0 ? 0 : t->bucket_off[b + 1] - t->bucket_off[b];
}

/* How substep finds the lines near a mass: the x-bucket. A tool may put a faster lookup here that gives
 * the same lines in the same order, leaving out only lines whose box cannot contain the point
 * (the bruteforce plugin's bf_sim.c does), so the physics stays the same bit for bit. */
#ifndef BR_CONTACT_QUERY
#define BR_CONTACT_QUERY(track, pos, out, count) bucket_query((track), (pos).x, (out), (count))
#endif

bool br_track_load(br_track *track, const uint8_t *data, size_t size) {
  memset(track, 0, sizeof(*track));
  if (!data || size < 40) return false;
  const float header = read_f32_be(data);
  track->values[0] = read_f32_be(data + 12);
  track->values[1] = read_f32_be(data + 16);
  track->values[2] = read_f32_be(data + 20);
  track->start = (br_vec){read_f32_be(data + 24), read_f32_be(data + 28)};
  track->finish = (br_vec){read_f32_be(data + 32), read_f32_be(data + 36)};

  /* the header size the game reads first: a broken or hostile file must not reach the cast */
  if (!isfinite(header) || header < 0.0f || header > (float)size) return false;
  const int32_t count = (int32_t)(((float)size - header) / 16.0f);
  /* no lines at all is allowed (FrameTee's blank level, or every line deleted in the editor) */
  if (count < 0 || 40 + (size_t)count * 16 > size) return false;
  track->segs = (br_seg *)malloc(sizeof(br_seg) * (size_t)(count > 0 ? count : 1));
  if (!track->segs) return false;
  track->seg_count = count;
  for (int32_t i = 0; i < count; ++i) {
    const uint8_t *p = data + 40 + (size_t)i * 16;
    track->segs[i].a = (br_vec){read_f32_be(p), read_f32_be(p + 4)};
    track->segs[i].b = (br_vec){read_f32_be(p + 8), read_f32_be(p + 12)};
  }

  /* every number must be a real one: NaN or infinity would break the sort and the physics */
  bool finite = isfinite(track->start.x) && isfinite(track->start.y) && isfinite(track->finish.x) && isfinite(track->finish.y);
  for (int32_t i = 0; i < count && finite; ++i)
    finite = isfinite(track->segs[i].a.x) && isfinite(track->segs[i].a.y) && isfinite(track->segs[i].b.x) && isfinite(track->segs[i].b.y);
  if (!finite) {
    br_track_free(track);
    return false;
  }

  /* the extent the level's out-of-level check uses: its lines', or with none, the start and finish */
  if (count == 0) {
    track->min = (br_vec){fminf(track->start.x, track->finish.x), fminf(track->start.y, track->finish.y)};
    track->max = (br_vec){fmaxf(track->start.x, track->finish.x), fmaxf(track->start.y, track->finish.y)};
  } else {
    track->min = track->max = track->segs[0].a;
  }
  for (int32_t i = 0; i < count; ++i) {
    const br_vec pts[2] = {track->segs[i].a, track->segs[i].b};
    for (int k = 0; k < 2; ++k) {
      if (pts[k].x < track->min.x) track->min.x = pts[k].x;
      if (pts[k].y < track->min.y) track->min.y = pts[k].y;
      if (pts[k].x > track->max.x) track->max.x = pts[k].x;
      if (pts[k].y > track->max.y) track->max.y = pts[k].y;
    }
  }

  if (!build_buckets(track)) {
    br_track_free(track);
    return false;
  }
  return true;
}

static void quick_free(struct br_quick *q);

void br_track_free(br_track *track) {
  quick_free(track->quick);
  free(track->segs);
  free(track->bounds);
  free(track->bucket_off);
  free(track->bucket_idx);
  memset(track, 0, sizeof(*track));
}

/* ---- spawn ------------------------------------------------------------------- */

float br_tilt_from_degrees(float degrees) {
  const double radians = (double)degrees * (3.141592653589793 / 180.0);
  float tilt = (float)sin(radians);
  if (tilt > 0.5f) tilt = 0.5f;
  else if (tilt < -0.5f) tilt = -0.5f;
  return tilt;
}

static bool g_hanging_fix = false; /* the game's own default, when the remote setting is not fetched */

void br_set_hanging_fix(bool on) { g_hanging_fix = on; }
bool br_hanging_fix(void) { return g_hanging_fix; }

void br_bike_spawn(br_bike *bike, const br_track *track, int32_t bike_index) {
  const br_bike_params *p = br_bike_get(bike_index);
  memset(bike, 0, sizeof(*bike));
  bike->bike_index = bike_index;
  const br_vec s = track ? track->start : (br_vec){0.0f, 0.0f};
  const br_bike_tuning *t = tune_of(p);
  const float wheel_y = p->tuned ? t->wheel_radius : 0.1f, rider_y = p->tuned ? t->wheel_radius + t->rider_height : 0.42f;
  bike->m[BR_RIDER].pos = v_add((br_vec){0.0f, rider_y}, s);
  bike->m[BR_FRONT].pos = v_add((br_vec){p->front_x, wheel_y}, s);
  bike->m[BR_REAR].pos = v_add((br_vec){p->rear_x, wheel_y}, s);
  bike->m[BR_RIDER].mass = t->rider_mass;
  bike->m[BR_FRONT].mass = t->front_mass;
  bike->m[BR_REAR].mass = t->rear_mass;
  bike->body[0] = BR_RIDER;
  bike->body[1] = BR_FRONT;
  bike->body[2] = BR_REAR;
  bike->body_count = 3;
  bike->rider = BR_RIDER;
  bike->front = BR_FRONT;
  bike->rear = BR_REAR;
  bike->state = BR_STATE_COAST;
}

/* ---- wheel / ground contact ---------------------------------------------------- */

/* Pushes mass `w` out of segment `s` and applies drive or brake along it.
 * Returns the ground-spring force magnitude, 0 when not touching. */
static float contact(br_mass *w, const br_seg *s, float dt, const br_bike_params *p, bool drive, bool brake, bool reverse) {
  const br_bike_tuning *t = tune_of(p);
  const float reach = p->tuned ? t->wheel_radius * t->wheel_radius : 0.010000001f;
  const br_vec touch = closest_point(w->pos, s->a, s->b);
  if (v_len_sq(v_sub(w->pos, touch)) >= reach) return 0.0f;

  const br_vec normal = {s->a.y - s->b.y, s->b.x - s->a.x};
  const spring ground = {t->ground_stiffness, t->ground_damping, t->wheel_radius};
  const br_vec ground_force = spring_force(&ground, w->pos, w->vel, touch, (br_vec){0.0f, 0.0f});
  const float strength = v_len(ground_force);
  const br_vec push = v_scale(v_project(ground_force, normal), -1.0f);
  w->vel = v_add(w->vel, v_scale(v_div(push, w->mass), dt));

  const br_vec along = v_sub(s->b, s->a);
  const float along_len = v_len(along);
  if (drive || reverse) {
    const float speed = v_dot(along, w->vel);
    float accel = fabsf((speed * p->power) / along_len) < p->top_speed ? p->power / along_len
                                                                         : p->top_speed / fabsf(v_dot(along, w->vel));
    if (orient(s->a, s->b, w->pos) < 0.0f) accel *= -1.0f;
    if (reverse) accel *= -1.0f;
    w->vel = v_add(w->vel, v_scale(along, accel * dt));
  } else if (brake) {
    const float against = v_dot(along, w->vel) <= 0.0f ? 1.0f : -1.0f;
    w->vel = v_add(w->vel, v_scale(along, ((p->brake / along_len) * dt) * against));
  }

  /* Visual wheel spin from the contact. */
  const br_vec r = v_sub(w->pos, touch);
  const float rate = ((w->vel.y * r.x) - (w->vel.x * r.y)) / ((r.y * r.y) + (r.x * r.x));
  w->spin = (float)((double)rate * 57.29577951308232);
  return strength;
}

/* fmodf(x, 360.0f), bit for bit: fmod is exact, so for |x| < 360 it is x, and for 360 <= |x| < 720 it is
 * x -/+ 360 (exact by Sterbenz); only other values (and -360, whose fmod is -0) take the slow library call. */
static float wrap_360(float x) {
  if (x > -360.0f && x < 360.0f) return x;
  if (x >= 360.0f && x < 720.0f) return x - 360.0f;
  if (x < -360.0f && x > -720.0f) return x + 360.0f;
  return fmodf(x, 360.0f);
}

/* ---- stepping ---------------------------------------------------------------- */

static void substep(br_bike *bike, const br_track *track, const br_input *in, float dt, const br_bike_params *p) {
  /* 1. gravity */
  for (int i = 0; i < bike->body_count; ++i) {
    br_mass *m = &bike->m[bike->body[i]];
    m->vel = v_add(m->vel, v_scale(p->gravity, dt));
  }

  /* 2. frame springs */
  body_roles(bike);
  if (bike->state != BR_STATE_CRASHED) {
    const br_bike_tuning *t = tune_of(p);
    const spring rider_rear = {t->frame_stiffness, t->frame_damping, rest_to_rider(p->rear_x, t->rider_height)};
    const spring rider_front = {t->frame_stiffness, t->frame_damping, rest_to_rider(p->front_x, t->rider_height)};
    const spring wheelbase = {t->frame_stiffness, t->frame_damping, p->front_x - p->rear_x};
    spring_apply(&rider_rear, &bike->m[bike->rider], &bike->m[bike->rear], dt);
    spring_apply(&rider_front, &bike->m[bike->rider], &bike->m[bike->front], dt);
    spring_apply(&wheelbase, &bike->m[bike->rear], &bike->m[bike->front], dt);
  }
  body_roles(bike);

  /* 3. drive state */
  if (bike->body_count < 3) set_state(bike, BR_STATE_CRASHED, p);
  else if (in->brake) set_state(bike, BR_STATE_BRAKE, p);
  else if (in->throttle) set_state(bike, BR_STATE_THROTTLE, p);
  else set_state(bike, BR_STATE_COAST, p);

  /* 4. contacts */
  bike->rear_touch = false;
  bike->front_touch = false;
  const int8_t rear = bike->body[bike->body_count - 1];
  const int8_t front = bike->body[bike->body_count - 2];
  const bool braking = bike->state == BR_STATE_BRAKE;

  const br_bike_tuning *t = tune_of(p);
  /* The phase ability: while the ability input is on, the bike is a full ghost: nothing touches a line. */
  const bool wheels_solid = !(p->ability == BR_ABILITY_PHASE && in->ability);
  const int32_t *idx;
  int32_t n;
  BR_CONTACT_QUERY(track, bike->m[rear].pos, &idx, &n);
  if (!wheels_solid) n = 0;
  for (int32_t i = 0; i < n; ++i) {
    const br_seg *s = &track->segs[idx[i]];
    if (!seg_box_contains(s, t->wheel_margin, bike->m[rear].pos)) continue;
    const float f = contact(&bike->m[rear], s, dt, p, bike->state == BR_STATE_THROTTLE, braking && !p->reverse, braking && p->reverse);
    if (f > 0.0f) bike->rear_touch = true;
  }

  BR_CONTACT_QUERY(track, bike->m[front].pos, &idx, &n);
  if (!wheels_solid) n = 0;
  for (int32_t i = 0; i < n; ++i) {
    const br_seg *s = &track->segs[idx[i]];
    if (!seg_box_contains(s, t->wheel_margin, bike->m[front].pos)) continue;
    const bool drive = bike->state == BR_STATE_THROTTLE && !bike->rear_touch && p->all_wheel;
    const bool rev = braking && p->reverse && !bike->rear_touch && p->all_wheel;
    const float f = contact(&bike->m[front], s, dt, p, drive, braking && !p->reverse, rev);
    if (f > 0.0f) bike->front_touch = true;
  }

  if (bike->body_count == 3 && p->body_collides && wheels_solid) {
    const int8_t rider = bike->body[0];
    BR_CONTACT_QUERY(track, bike->m[rider].pos, &idx, &n);
    for (int32_t i = 0; i < n; ++i) {
      const br_seg *s = &track->segs[idx[i]];
      if (seg_box_contains(s, t->head_margin, bike->m[rider].pos)) contact(&bike->m[rider], s, dt, p, false, true, false);
    }
  }

  /* 5. integrate */
  body_roles(bike);
  for (int i = 0; i < bike->body_count; ++i) {
    br_mass *m = &bike->m[bike->body[i]];
    m->pos = v_add(m->pos, v_scale(m->vel, dt));
    m->angle = wrap_360((m->spin * dt) + m->angle);
  }

  /* 6. lean towards the tilt target */
  body_props props; /* measured below, where the lean needs it (nothing between reads it) */
  body_roles(bike);

  /* The ghost hanging fix (8.33.0): a line through the rider-front and rider-rear frame lines for
   * 0.4 s swaps the wheels and mirrors the rider through their midpoint. Lines come from the plain
   * x-bucket lookup at the first body mass, as the game's. A phasing bike touches no line. */
  if (g_hanging_fix && p->unbreakable && !p->body_collides) {
    bool hanging = false;
    if (bike->state != BR_STATE_CRASHED && bike->body_count == 3 && wheels_solid) {
      bucket_query(track, bike->m[bike->body[0]].pos.x, &idx, &n);
      const br_vec rider = bike->m[bike->rider].pos;
      for (int32_t i = 0; i < n && !hanging; ++i) {
        const br_seg *s = &track->segs[idx[i]];
        hanging = segments_cross(s->a, s->b, rider, bike->m[bike->front].pos) &&
                  segments_cross(s->a, s->b, rider, bike->m[bike->rear].pos);
      }
    }
    bike->hang_time = hanging ? bike->hang_time + dt : 0.0f;
    if (bike->hang_time >= 0.4f) {
      br_vec *fr = &bike->m[bike->front].pos, *re = &bike->m[bike->rear].pos, *ri = &bike->m[bike->rider].pos;
      const float mx = (fr->x + re->x) * 0.5f, my = (fr->y + re->y) * 0.5f;
      const br_vec old_front = *fr;
      *fr = *re;
      *re = old_front;
      ri->x = (mx * 2.0f) - ri->x;
      ri->y = (my * 2.0f) - ri->y;
      bike->hang_time = 0.0f;
    }
  }
  if (bike->state != BR_STATE_CRASHED) {
    const float target = p->lean_gain * in->tilt;
    body_measure(bike, &props);
    const float torque = (((target - props.momentum) * 15.0f) * dt) / props.inertia;
    if (!bike->front_touch || torque >= 0.0f) {
      for (int i = 0; i < bike->body_count; ++i) {
        br_mass *m = &bike->m[bike->body[i]];
        m->vel = v_add(m->vel, v_scale(rotate_quarter(props.offset[i]), torque));
      }
    }
  }
  body_roles(bike);
}

static void crash_check(br_bike *bike, const br_track *track, const br_bike_params *p) {
  if (bike->ability_on && p->ability == BR_ABILITY_PHASE) return; /* a phasing bike is a full ghost: it cannot crash */
  const br_bike_tuning *t = tune_of(p);
  const float crash_sq = p->tuned ? t->crash_radius * t->crash_radius : 0.0025000002f;
  for (int32_t i = 0; i < track->seg_count; ++i) {
    if (bike->state == BR_STATE_CRASHED || p->unbreakable) return;
    const br_seg *s = &track->segs[i];
    const br_vec rider = bike->m[bike->rider].pos;
    if (!seg_box_contains(s, t->head_margin, rider)) continue;
    bool hit = segments_cross(s->a, s->b, rider, bike->m[bike->front].pos) ||
               segments_cross(rider, bike->m[bike->rear].pos, s->a, s->b);
    if (!hit) hit = v_len_sq(v_sub(closest_point(rider, s->a, s->b), rider)) <= crash_sq;
    if (hit) {
      set_state(bike, BR_STATE_CRASHED, p);
      bike->crashed = true;
    }
  }
}

/* The end of a frame, after the crash check, as the game does it: the finish counts even on the frame
 * the bike crashes (the game checks it after the crash check; a rider that crashed earlier is out of
 * the bike and no longer moves with it), and a rider who has left the level (more than 1 to the left
 * or right of the track's extent, or 0.5 below its lowest point) ends the run as a failure. */
static void frame_end(br_bike *bike, const br_track *track, const br_bike_params *p, bool was_crashed) {
  if (was_crashed || bike->finished) return;
  const br_vec rider = bike->m[bike->rider].pos;
  if (rider.x > track->finish.x && rider.y > track->finish.y) {
    bike->finished = true;
    return;
  }
  if (!bike->crashed && (rider.x < track->min.x - 1.0f || rider.x > track->max.x + 1.0f || rider.y < track->min.y - 0.5f)) {
    set_state(bike, BR_STATE_CRASHED, p);
    bike->crashed = true;
  }
}

/* ---- the quick way through br_frame ------------------------------------------------
 *
 * It gives the result of the code above bit for bit, every field of the bike included. Nothing is approximated:
 * each number comes from the same float operations in the same order. What it saves is
 *   - work whose result cannot change: a line's length, direction and normal are computed once per track, the
 *     spring lengths once per frame, and the masses (all exactly 1) are never multiplied or divided by;
 *   - waiting: the three frame springs' lengths depend on positions only, so they are computed side by side
 *     (SSE2) while the velocities, which really depend on each other, go one after the other;
 *   - looking at lines that cannot matter: a small map of the track tells which lines reach a spot.
 *
 * Whatever is not plain is left to the code above: quick_frame changes nothing and returns false, and
 * br_frame steps the frame the long way. That is so for tuned custom bikes, the hanging fix, a bike that has
 * crashed, and any frame that meets a zero length or a number that is not finite. A change to the physics above
 * has to be made here too. */
#if defined(__SSE2__) || defined(_M_X64)
#define BR_QUICK 1
#include <emmintrin.h>
#else
#define BR_QUICK 0
#endif

#if BR_QUICK

#if defined(_MSC_VER) && !defined(__clang__)
#define QUICK_INLINE static __forceinline
#define QUICK_RARE(x) (x)
#else
#define QUICK_INLINE static inline __attribute__((always_inline))
#define QUICK_RARE(x) __builtin_expect(!!(x), 0)
#endif

/* ---- the track, prepared ------------------------------------------------------ */

/* A line and what contact() and closest_point() compute from it alone. */
typedef struct quick_line {
  float box[4];         /* seg_box_contains' box with the wheel margin: left, top, right, bottom */
  float ax, ay, bx, by; /* the ends */
  float ex, ey;         /* b - a */
  float dx, dy;         /* v_normalized(b - a) */
  float nx, ny;         /* v_normalized of the normal */
  float length;         /* v_len(b - a) */
} quick_line;

/* A grid over the track; square c holds the lines item[start[c]] .. item[start[c + 1] - 1], in track order. */
typedef struct quick_map {
  float x0, y0, per_unit; /* the corner, and squares per unit */
  float fw, fh;           /* the size in squares, as floats */
  int32_t w, h;
  int32_t *start;
  int32_t *item;
} quick_map;

struct br_quick {
  quick_line *line;
  float (*head_box)[4]; /* per line, the box with the head margin (0.38) */
  quick_map touch;      /* lines a wheel or the rider in the square may touch */
  quick_map hit;        /* lines a rider in the square may crash into */
  /* The x range where the game's own lookup misses lines (its last bucket boundary is left unsorted): there
   * the lines come from the bucket itself. Empty (lo > hi) on most tracks. */
  float odd_lo, odd_hi;
};

#define QUICK_REACH 0.1      /* a mass touches a line closer than this */
#define QUICK_HIT_REACH 1.6  /* the crash test looks at most at a rider-wheel frame line (under 1 long) */
#define QUICK_MAX_SQUARES (4 * 1024 * 1024)
#define QUICK_MAX_ITEMS (24 * 1024 * 1024)

static void quick_map_free(quick_map *m) {
  free(m->start);
  free(m->item);
  memset(m, 0, sizeof(*m));
}

/* The rows of column c in which line s comes within `reach` of the square (a little generous, never short).
 * With `boxed`, only rows its head box reaches as well. */
static bool quick_rows(const quick_map *m, const br_seg *s, double reach, double slack, bool boxed, int32_t c, int32_t *r0, int32_t *r1) {
  const double size = 1.0 / (double)m->per_unit;
  const double left = (double)m->x0 + c * size - reach, right = (double)m->x0 + (c + 1) * size + reach;
  double ax = s->a.x, ay = s->a.y, bx = s->b.x, by = s->b.y;
  if (ax > bx) {
    double t = ax;
    ax = bx, bx = t;
    t = ay;
    ay = by, by = t;
  }
  if (bx < left || ax > right) return false;
  /* the part of the line over [left, right] */
  double ya = ay, yb = by;
  if (bx > ax) {
    const double slope = (by - ay) / (bx - ax);
    if (ax < left) ya = ay + (left - ax) * slope;
    if (bx > right) yb = ay + (right - ax) * slope;
  }
  double top = (ya < yb ? ya : yb) - reach, bottom = (ya < yb ? yb : ya) + reach;
  if (boxed) {
    const double margin = 0.38 + slack;
    const double lo = (ay < by ? ay : by) - margin, hi = (ay < by ? by : ay) + margin;
    if (top < lo) top = lo;
    if (bottom > hi) bottom = hi;
  }
  double a = floor((top - slack - (double)m->y0) * (double)m->per_unit), b = floor((bottom + slack - (double)m->y0) * (double)m->per_unit);
  if (a < 0) a = 0;
  if (b > m->h - 1) b = m->h - 1;
  if (a > b) return false;
  *r0 = (int32_t)a;
  *r1 = (int32_t)b;
  return true;
}

static bool quick_map_build(quick_map *m, const br_track *t, double square, double reach, double slack, bool boxed) {
  memset(m, 0, sizeof(*m));
  const double across = boxed ? 0.38 + slack : reach; /* how far from a line's ends, in x, the map must show it */
  for (; square <= 64.0; square *= 2.0) {
    const double pad = reach + slack + square;
    const double w = floor(((double)t->max.x - t->min.x + 2.0 * pad) / square) + 1.0;
    const double h = floor(((double)t->max.y - t->min.y + 2.0 * pad) / square) + 1.0;
    if (w * h > QUICK_MAX_SQUARES) continue;
    m->x0 = (float)(t->min.x - pad);
    m->y0 = (float)(t->min.y - pad);
    m->per_unit = (float)(1.0 / square); /* exact: a power of two */
    m->w = (int32_t)w;
    m->h = (int32_t)h;
    m->fw = (float)m->w;
    m->fh = (float)m->h;
    const size_t squares = (size_t)m->w * (size_t)m->h;
    m->start = (int32_t *)calloc(squares + 2, sizeof(int32_t));
    if (!m->start) break;
    bool fits = true;
    /* Count each square's lines two places on, add up, then fill: the fill moves every start into place. */
    for (int pass = 0; pass < 2 && fits; ++pass) {
      int64_t total = 0;
      for (int32_t i = 0; i < t->seg_count && fits; ++i) {
        const br_seg *s = &t->segs[i];
        const double lo = (s->a.x < s->b.x ? s->a.x : s->b.x) - across - slack, hi = (s->a.x < s->b.x ? s->b.x : s->a.x) + across + slack;
        int32_t c0 = (int32_t)floor((lo - (double)m->x0) / square), c1 = (int32_t)floor((hi - (double)m->x0) / square);
        if (c0 < 0) c0 = 0;
        if (c1 > m->w - 1) c1 = m->w - 1;
        for (int32_t c = c0; c <= c1; ++c) {
          int32_t r0, r1;
          if (!quick_rows(m, s, reach, slack, boxed, c, &r0, &r1)) continue;
          total += r1 - r0 + 1;
          for (int32_t r = r0; r <= r1; ++r) {
            const size_t at = (size_t)r * (size_t)m->w + (size_t)c;
            if (pass == 0) m->start[at + 2]++;
            else m->item[m->start[at + 1]++] = i;
          }
        }
        if (total > QUICK_MAX_ITEMS) fits = false;
      }
      if (pass == 0 && fits) {
        for (size_t k = 2; k < squares + 2; ++k) m->start[k] += m->start[k - 1];
        m->item = (int32_t *)malloc(sizeof(int32_t) * (size_t)(total > 0 ? total : 1));
        if (!m->item) {
          quick_map_free(m);
          return false;
        }
      }
    }
    if (fits) return true;
    quick_map_free(m); /* too many entries: larger squares */
  }
  quick_map_free(m);
  return false;
}

static void quick_free(struct br_quick *q) {
  if (!q) return;
  quick_map_free(&q->touch);
  quick_map_free(&q->hit);
  free(q->line);
  free(q->head_box);
  free(q);
}

static void quick_box(const br_seg *s, float margin, float out[4]) {
  /* seg_box_contains, the same operations */
  out[0] = s->a.x < s->b.x ? s->a.x - margin : s->b.x - margin;
  out[1] = s->a.y < s->b.y ? s->a.y - margin : s->b.y - margin;
  out[2] = s->a.x < s->b.x ? s->b.x + margin : s->a.x + margin;
  out[3] = s->a.y < s->b.y ? s->b.y + margin : s->a.y + margin;
}

/* NULL when the track is out of the ordinary or memory ran out: every frame is then stepped the long way. */
static struct br_quick *quick_build(const br_track *t) {
  const double extent = fmax(fmax(fabs((double)t->min.x), fabs((double)t->max.x)), fmax(fabs((double)t->min.y), fabs((double)t->max.y)));
  if (t->seg_count <= 0 || t->bound_count < 2 || !(extent < 50000.0)) return NULL;
  const br_vec quarter = rotate_quarter((br_vec){0.0f, 1.0f}); /* also readies its constants */
  if (quarter.x != -1.0f || g_rot_sin != 1.0f) return NULL;    /* quick_frame leaves out * 1 */
  struct br_quick *q = (struct br_quick *)calloc(1, sizeof(*q));
  if (!q) return NULL;
  q->line = (quick_line *)malloc(sizeof(quick_line) * (size_t)t->seg_count);
  q->head_box = (float(*)[4])malloc(sizeof(float[4]) * (size_t)t->seg_count);
  if (!q->line || !q->head_box) goto fail;
  for (int32_t i = 0; i < t->seg_count; ++i) {
    const br_seg *s = &t->segs[i];
    quick_line *l = &q->line[i];
    const br_vec along = v_sub(s->b, s->a), dir = v_normalized(along);
    const br_vec normal = v_normalized((br_vec){s->a.y - s->b.y, s->b.x - s->a.x});
    const float length = v_len(along);
    /* A line without a length gives v_normalized's zeros and a division by zero on contact, as in contact():
     * the frame comes out not finite and quick_frame hands it over. */
    *l = (quick_line){.ax = s->a.x, .ay = s->a.y, .bx = s->b.x, .by = s->b.y, .ex = along.x, .ey = along.y,
                      .dx = dir.x, .dy = dir.y, .nx = normal.x, .ny = normal.y, .length = length};
    quick_box(s, 0.2f, l->box);
    quick_box(s, 0.38f, q->head_box[i]);
  }
  /* Float rounding moves a point by far less than this on a track of this size. */
  const double slack = 0.01 + extent * 4e-6;
  if (!quick_map_build(&q->touch, t, 0.25, QUICK_REACH, slack, false) || !quick_map_build(&q->hit, t, 0.5, QUICK_HIT_REACH, slack, true))
    goto fail;

  /* Between sorted boundaries a point's bucket has every line whose 0.76 margin covers it, so every line the map
   * shows. The one boundary left unsorted cuts a gap between its two neighbours: there lines are missing. */
  q->odd_lo = INFINITY;
  q->odd_hi = -INFINITY;
  const float stray = t->bounds[t->bound_count - 1];
  if (t->bound_count > 1 && stray < t->bounds[t->bound_count - 2]) {
    q->odd_lo = -INFINITY;
    for (int32_t i = 0; i < t->bound_count - 1; ++i) {
      if (t->bounds[i] <= stray) q->odd_lo = t->bounds[i];
      else {
        q->odd_hi = t->bounds[i];
        break;
      }
    }
  }
  return q;
fail:
  quick_free(q);
  return NULL;
}

/* The lines of the square a point is in. */
QUICK_INLINE const int32_t *quick_look(const quick_map *m, float x, float y, int32_t *n) {
  const float c = (x - m->x0) * m->per_unit, r = (y - m->y0) * m->per_unit;
  if (QUICK_RARE(!(c >= 0.0f && c < m->fw && r >= 0.0f && r < m->fh))) {
    *n = 0; /* off the map: nothing reaches here */
    return m->item;
  }
  const int32_t *at = m->start + (size_t)(int32_t)r * (size_t)m->w + (size_t)(int32_t)c;
  *n = at[1] - at[0];
  return m->item + at[0];
}

/* As quick_look on the touch map, but where the game's lookup is odd, the game's own lines. */
QUICK_INLINE const int32_t *quick_near(const struct br_quick *q, const quick_map *m, const br_track *t, float x, float y, int32_t *n) {
  if (QUICK_RARE(x >= q->odd_lo && x <= q->odd_hi)) {
    const int32_t *lines;
    bucket_query(t, x, &lines, n);
    return lines;
  }
  return quick_look(m, x, y, n);
}

/* ---- one mass against one line -------------------------------------------------- */

enum { PUSH_NONE, PUSH_DRIVE, PUSH_BACK, PUSH_BRAKE }; /* what the contact does along the line */

typedef struct quick_wheel {
  float x, y, vx, vy, spin;
  bool down;
} quick_wheel;

/* contact(), for untuned bikes. False when it would divide by zero. */
QUICK_INLINE bool quick_contact(quick_wheel *w, const quick_line *l, const float box[4], int push, const br_bike_params *p, float dt) {
  const float radius = 0.1f, reach = 0.010000001f;
  const __m128 at = _mm_setr_ps(w->x, w->y, w->x, w->y);
  if (_mm_movemask_ps(_mm_cmpge_ps(at, _mm_loadu_ps(box))) != 3) return true; /* past left and top, not right or bottom */

  /* closest point */
  const float bx = w->x - l->bx, by = w->y - l->by, fx = w->x - l->ax, fy = w->y - l->ay;
  const float past = (l->ey * by) + (l->ex * bx), from = (l->ey * fy) + (l->ex * fx);
  float tx, ty;
  if (from * past < 0.0f) {
    const float s = (fy * l->dy) + (fx * l->dx);
    tx = (l->dx * s) + l->ax;
    ty = (l->dy * s) + l->ay;
  } else if (past > 0.0f) {
    tx = l->bx, ty = l->by;
  } else {
    tx = l->ax, ty = l->ay;
  }
  const float rx = w->x - tx, ry = w->y - ty, gap2 = (ry * ry) + (rx * rx);
  if (gap2 >= reach) return true;
  if (QUICK_RARE(!(gap2 > 0.0f))) return false;

  /* the ground spring, against the line's normal */
  const float gap = sqrtf(gap2), ox = tx - w->x, oy = ty - w->y;
  const float ratio = radius / gap, ux = ox / gap, uy = oy / gap;
  const float closing = ((0.0f - w->vy) * uy) + ((0.0f - w->vx) * ux);
  const float px = ((ox - (ox * ratio)) * -4900.0f) + ((ux * closing) * -112.0f);
  const float py = ((oy - (oy * ratio)) * -4900.0f) + ((uy * closing) * -112.0f);
  const float press2 = (py * py) + (px * px);
  if (press2 > 0.0f) w->down = true;
  const float press = (py * l->ny) + (px * l->nx);
  float vx = w->vx - ((l->nx * press) * dt), vy = w->vy - ((l->ny * press) * dt);

  if (push == PUSH_DRIVE || push == PUSH_BACK) {
    const float speed = (l->ey * vy) + (l->ex * vx);
    float accel = fabsf((speed * p->power) / l->length) < p->top_speed ? p->power / l->length : p->top_speed / fabsf(speed);
    if ((l->ex * by) - (l->ey * bx) < 0.0f) accel = -accel;
    if (push == PUSH_BACK) accel = -accel;
    const float kick = accel * dt;
    vx = vx + (l->ex * kick);
    vy = vy + (l->ey * kick);
  } else if (push == PUSH_BRAKE) {
    const float hold = (p->brake / l->length) * dt, against = (l->ey * vy) + (l->ex * vx) <= 0.0f ? hold : -hold;
    vx = vx + (l->ex * against);
    vy = vy + (l->ey * against);
  }
  w->vx = vx;
  w->vy = vy;
  w->spin = (float)((double)(((vy * rx) - (vx * ry)) / gap2) * 57.29577951308232);
  return true;
}

/* ---- the frame ------------------------------------------------------------------ */

#define LANES(a, b, c, d) _mm_setr_ps((a), (b), (c), (d))

QUICK_INLINE float lane(__m128 v, const int k) {
  switch (k) {
  case 0: return _mm_cvtss_f32(v);
  case 1: return _mm_cvtss_f32(_mm_shuffle_ps(v, v, _MM_SHUFFLE(1, 1, 1, 1)));
  case 2: return _mm_cvtss_f32(_mm_movehl_ps(v, v));
  default: return _mm_cvtss_f32(_mm_shuffle_ps(v, v, _MM_SHUFFLE(3, 3, 3, 3)));
  }
}

/* crash_check, over the lines of the hit map. */
static bool quick_crashes(const struct br_quick *q, const br_track *t, const br_bike *bike) {
  const br_vec r = bike->m[BR_RIDER].pos, front = bike->m[BR_FRONT].pos, rear = bike->m[BR_REAR].pos;
  int32_t n;
  const int32_t *list = quick_look(&q->hit, r.x, r.y, &n);
  if (n == 0) return false;
  const __m128 at = LANES(r.x, r.y, r.x, r.y);
  for (int32_t k = 0; k < n; ++k) {
    if (_mm_movemask_ps(_mm_cmpge_ps(at, _mm_loadu_ps(q->head_box[list[k]]))) != 3) continue;
    const br_seg *s = &t->segs[list[k]];
    if (segments_cross(s->a, s->b, r, front) || segments_cross(r, rear, s->a, s->b)) return true;
    if (v_len_sq(v_sub(closest_point(r, s->a, s->b), r)) <= 0.0025000002f) return true;
  }
  return false;
}

/* br_frame for an untuned bike. False: nothing done, step it the long way.
 * In the vectors, lane 0 is the rider, 1 the front wheel and 2 the rear wheel; lane 3 is not used. */
static bool quick_frame(br_bike *bike, const br_track *track, const br_input *input) {
  const br_bike_params *p = br_bike_get(bike->bike_index);
  const struct br_quick *q = track->quick;
  const quick_map *const near_map = &q->touch;
  if (p->ability != BR_ABILITY_NONE && p->ability != BR_ABILITY_PHASE) return false;
  if (p->tuned) return false;
  if (bike->state == BR_STATE_CRASHED || bike->crashed || bike->body_count != 3) return false;
  if (bike->body[0] != BR_RIDER || bike->body[1] != BR_FRONT || bike->body[2] != BR_REAR) return false;
  br_mass *const m = bike->m;
  if (m[0].mass != 1.0f || m[1].mass != 1.0f || m[2].mass != 1.0f) return false;
  if (g_hanging_fix && p->unbreakable && !p->body_collides) return false;

  const double frame = 1.0 / 60.0, slices = frame / 0.003000000026077032 + 1.0;
  const int substeps = (int)((double)p->level_mult * slices);
  const float dt = (float)(frame / (double)(int)slices);
  if (substeps < 1) return false;

  const float tilt = input->tilt > 0.5f ? 0.5f : input->tilt < -0.5f ? -0.5f : input->tilt;
  const float target = p->lean_gain * tilt;
  const bool held = input->ability && p->ability != BR_ABILITY_NONE;
  const bool ghost = held && p->ability == BR_ABILITY_PHASE;
  const bool wheel_drive = p->all_wheel, solid_rider = p->body_collides;

  /* the drive state and what each wheel does on the ground */
  br_state state;
  int rear_push, front_push; /* the front's while the rear is off the ground */
  if (input->brake) {
    state = BR_STATE_BRAKE;
    rear_push = p->reverse ? PUSH_BACK : PUSH_BRAKE;
    front_push = p->reverse ? (wheel_drive ? PUSH_BACK : PUSH_NONE) : PUSH_BRAKE;
  } else if (input->throttle) {
    state = BR_STATE_THROTTLE;
    rear_push = PUSH_DRIVE;
    front_push = wheel_drive ? PUSH_DRIVE : PUSH_NONE;
  } else {
    state = BR_STATE_COAST;
    rear_push = front_push = PUSH_NONE;
  }
  const int front_follow = front_push == PUSH_BRAKE ? PUSH_BRAKE : PUSH_NONE; /* the front's while the rear is down */

  const __m128 dts = _mm_set1_ps(dt);
  const __m128 fall_x = _mm_set1_ps(p->gravity.x * dt), fall_y = _mm_set1_ps(p->gravity.y * dt);
  /* the springs, in the order they act: rider-rear, rider-front, rear-front */
  const double up2 = (double)0.32f * (double)0.32f;
  const __m128d wheel_at = _mm_setr_pd((double)p->rear_x, (double)p->front_x);
  const __m128 rest2 = _mm_cvtpd_ps(_mm_add_pd(_mm_mul_pd(wheel_at, wheel_at), _mm_set1_pd(up2)));
  const __m128 rest = _mm_movelh_ps(_mm_cvtpd_ps(_mm_sqrt_pd(_mm_cvtps_pd(rest2))), _mm_set_ss(p->front_x - p->rear_x));
  const __m128 stiff = _mm_set1_ps(-1600.0f);

  __m128 x, y, vx, vy;
  {
    __m128 a = _mm_loadu_ps(&m[0].pos.x), b = _mm_loadu_ps(&m[1].pos.x), c = _mm_loadu_ps(&m[2].pos.x), d = _mm_setzero_ps();
    _MM_TRANSPOSE4_PS(a, b, c, d);
    x = a, y = b, vx = c, vy = d;
  }
  __m128 angle = LANES(m[0].angle, m[1].angle, m[2].angle, 0.0f);
  quick_wheel rider = {.spin = m[0].spin}, front = {.spin = m[1].spin}, rear = {.spin = m[2].spin};
  int zero = 0;

  for (int i = 0; i < substeps; ++i) {
    /* 1. gravity */
    vx = _mm_add_ps(vx, fall_x);
    vy = _mm_add_ps(vy, fall_y);
    rider.vx = lane(vx, 0), rider.vy = lane(vy, 0);
    front.vx = lane(vx, 1), front.vy = lane(vy, 1);
    rear.vx = lane(vx, 2), rear.vy = lane(vy, 2);

    /* 2. frame springs: what depends on positions, all three at once */
    const __m128 ox = _mm_sub_ps(_mm_shuffle_ps(x, x, _MM_SHUFFLE(0, 1, 1, 2)), _mm_shuffle_ps(x, x, _MM_SHUFFLE(0, 2, 0, 0)));
    const __m128 oy = _mm_sub_ps(_mm_shuffle_ps(y, y, _MM_SHUFFLE(0, 1, 1, 2)), _mm_shuffle_ps(y, y, _MM_SHUFFLE(0, 2, 0, 0)));
    const __m128 len = _mm_sqrt_ps(_mm_add_ps(_mm_mul_ps(oy, oy), _mm_mul_ps(ox, ox)));
    zero |= _mm_movemask_ps(_mm_cmpeq_ps(len, _mm_setzero_ps())) & 7;
    const __m128 ratio = _mm_div_ps(rest, len), ux = _mm_div_ps(ox, len), uy = _mm_div_ps(oy, len);
    const __m128 ex = _mm_mul_ps(_mm_sub_ps(ox, _mm_mul_ps(ox, ratio)), stiff);
    const __m128 ey = _mm_mul_ps(_mm_sub_ps(oy, _mm_mul_ps(oy, ratio)), stiff);
    /* then the velocities, one spring after the other */
#define SPRING(k, from, to, damping)                                                                        \
  do {                                                                                                      \
    const float sx = lane(ux, k), sy = lane(uy, k);                                                         \
    const float closing = (((to).vy - (from).vy) * sy) + (((to).vx - (from).vx) * sx);                      \
    const float jx = (lane(ex, k) + ((sx * closing) * (damping))) * dt, jy = (lane(ey, k) + ((sy * closing) * (damping))) * dt; \
    (to).vx += jx, (to).vy += jy, (from).vx -= jx, (from).vy -= jy;                                         \
  } while (0)
    SPRING(0, rider, rear, -40.0f);
    SPRING(1, rider, front, -40.0f);
    SPRING(2, rear, front, -40.0f);
#undef SPRING

    /* 3. the drive state spins the wheels */
    if (state == BR_STATE_THROTTLE) rear.spin = -p->wheel_torque;
    else if (state == BR_STATE_BRAKE) {
      if (p->reverse) rear.spin = p->wheel_torque;
      else rear.spin = front.spin = 0.0f;
    }

    /* 4. contacts */
    rear.down = front.down = false;
    if (!ghost) {
      int32_t n;
      rear.x = lane(x, 2), rear.y = lane(y, 2);
      const int32_t *lines = quick_near(q, near_map, track, rear.x, rear.y, &n);
      for (int32_t k = 0; k < n; ++k) {
        const quick_line *l = &q->line[lines[k]];
        if (QUICK_RARE(!quick_contact(&rear, l, l->box, rear_push, p, dt))) return false;
      }
      front.x = lane(x, 1), front.y = lane(y, 1);
      lines = quick_near(q, near_map, track, front.x, front.y, &n);
      for (int32_t k = 0; k < n; ++k) {
        const quick_line *l = &q->line[lines[k]];
        if (QUICK_RARE(!quick_contact(&front, l, l->box, rear.down ? front_follow : front_push, p, dt))) return false;
      }
      if (solid_rider) {
        rider.x = lane(x, 0), rider.y = lane(y, 0);
        lines = quick_near(q, near_map, track, rider.x, rider.y, &n);
        for (int32_t k = 0; k < n; ++k)
          if (QUICK_RARE(!quick_contact(&rider, &q->line[lines[k]], q->head_box[lines[k]], PUSH_BRAKE, p, dt))) return false;
      }
    }

    /* 5. move */
    vx = LANES(rider.vx, front.vx, rear.vx, 0.0f);
    vy = LANES(rider.vy, front.vy, rear.vy, 0.0f);
    x = _mm_add_ps(x, _mm_mul_ps(vx, dts));
    y = _mm_add_ps(y, _mm_mul_ps(vy, dts));
    angle = _mm_add_ps(_mm_mul_ps(LANES(rider.spin, front.spin, rear.spin, 0.0f), dts), angle);
    const __m128 size = _mm_andnot_ps(_mm_set1_ps(-0.0f), angle);
    if (QUICK_RARE(_mm_movemask_ps(_mm_cmplt_ps(size, _mm_set1_ps(360.0f))) != 15))
      angle = LANES(wrap_360(lane(angle, 0)), wrap_360(lane(angle, 1)), wrap_360(lane(angle, 2)), 0.0f);


    /* 6. lean: the centre of mass, the momentum round it, and the turn towards the tilt */
    const __m128 sums = LANES(((0.0f + lane(x, 0)) + lane(x, 1)) + lane(x, 2), ((0.0f + lane(y, 0)) + lane(y, 1)) + lane(y, 2),
                              ((0.0f + rider.vx) + front.vx) + rear.vx, ((0.0f + rider.vy) + front.vy) + rear.vy);
    const __m128 centre = _mm_div_ps(sums, _mm_set1_ps(3.0f));
    const __m128 cx = _mm_sub_ps(x, _mm_shuffle_ps(centre, centre, _MM_SHUFFLE(0, 0, 0, 0)));
    const __m128 cy = _mm_sub_ps(y, _mm_shuffle_ps(centre, centre, _MM_SHUFFLE(1, 1, 1, 1)));
    const __m128 spread = _mm_add_ps(_mm_mul_ps(cy, cy), _mm_mul_ps(cx, cx));
    const __m128 turn = _mm_sub_ps(_mm_mul_ps(x, vy), _mm_mul_ps(y, vx));
    const float inertia = lane(spread, 2) + (lane(spread, 1) + lane(spread, 0));
    const float around = (lane(centre, 0) * lane(centre, 3)) - (lane(centre, 1) * lane(centre, 2));
    const float momentum = (lane(turn, 2) + (lane(turn, 1) + (lane(turn, 0) + 0.0f))) - (around * 3.0f);
    const float torque = (((target - momentum) * 15.0f) * dt) / inertia;
    if (!front.down || torque >= 0.0f) {
      const __m128 by = _mm_set1_ps(torque), tiny = _mm_set1_ps(g_rot_cos); /* cos of the game's 90 degrees; its sin is 1 */
      vx = _mm_add_ps(vx, _mm_mul_ps(_mm_sub_ps(_mm_mul_ps(cx, tiny), cy), by));
      vy = _mm_add_ps(vy, _mm_mul_ps(_mm_add_ps(_mm_mul_ps(cy, tiny), cx), by));
    }
  }

  /* anything infinite or not a number: v - v is 0 only for a finite v, and one that is not stays so */
  {
    const __m128 a = _mm_add_ps(_mm_sub_ps(x, x), _mm_sub_ps(y, y)), b = _mm_add_ps(_mm_sub_ps(vx, vx), _mm_sub_ps(vy, vy));
    const __m128 fine = _mm_cmpeq_ps(_mm_add_ps(_mm_add_ps(a, b), _mm_sub_ps(angle, angle)), _mm_setzero_ps());
    if (QUICK_RARE(zero || (_mm_movemask_ps(fine) & 7) != 7)) return false;
  }

  __m128 a = x, b = y, c = vx, d = vy;
  _MM_TRANSPOSE4_PS(a, b, c, d);
  const br_vec at_rider = {_mm_cvtss_f32(a), lane(a, 1)}, at_front = {_mm_cvtss_f32(b), lane(b, 1)}, at_rear = {_mm_cvtss_f32(c), lane(c, 1)};
  const br_vec to_front = v_sub(at_front, at_rider), to_rear = v_sub(at_rear, at_rider);
  if (QUICK_RARE(!(v_len_sq(to_front) < 1.0f && v_len_sq(to_rear) < 1.0f))) return false; /* stretched past what the hit map covers */

  _mm_storeu_ps(&m[0].pos.x, a);
  _mm_storeu_ps(&m[1].pos.x, b);
  _mm_storeu_ps(&m[2].pos.x, c);
  m[0].angle = lane(angle, 0), m[1].angle = lane(angle, 1), m[2].angle = lane(angle, 2);
  m[0].spin = rider.spin, m[1].spin = front.spin, m[2].spin = rear.spin;
  bike->rider = BR_RIDER, bike->front = BR_FRONT, bike->rear = BR_REAR;
  bike->state = state;
  bike->rear_touch = rear.down;
  bike->front_touch = front.down;
  bike->ability_on = held;

  if (!p->unbreakable && !ghost && quick_crashes(q, track, bike)) {
    set_state(bike, BR_STATE_CRASHED, p);
    bike->crashed = true;
  }
  frame_end(bike, track, p, false);
  return true;
}

#undef LANES

#else /* no SSE2: always the long way */

static struct br_quick *quick_build(const br_track *t) {
  (void)t;
  return NULL;
}
static void quick_free(struct br_quick *q) { (void)q; }
static bool quick_frame(br_bike *bike, const br_track *track, const br_input *input) {
  (void)bike, (void)track, (void)input;
  return false;
}

#endif

void br_track_prepare(br_track *track) {
  if (track && !track->quick) track->quick = quick_build(track);
}

void br_frame(br_bike *bike, const br_track *track, const br_input *input) {
  if (!bike || !track) return;
  if (track->quick && quick_frame(bike, track, input)) return;
  const br_bike_params *p = br_bike_get(bike->bike_index);

  /* The game splits each rendered frame into substeps of at most ~3 ms. A fixed
   * 60 fps frame gives 6 substeps of 1/360 s at upgrade level 0. */
  const double frame = 1.0 / 60.0;
  const double slices = frame / 0.003000000026077032 + 1.0;
  const int substeps = (int)((double)p->level_mult * slices);
  const float dt = (float)(frame / (double)(int)slices);

  br_input in = *input;
  if (in.tilt > 0.5f) in.tilt = 0.5f;
  else if (in.tilt < -0.5f) in.tilt = -0.5f;

  const bool was_crashed = bike->crashed;
  in.ability = in.ability && p->ability != BR_ABILITY_NONE;
  bike->ability_on = in.ability;
  for (int i = 0; i < substeps; ++i) substep(bike, track, &in, dt, p);

  crash_check(bike, track, p);
  frame_end(bike, track, p, was_crashed);
}
