/* Checks that need no game files: a track built in memory, a bike list written here, and runs that
 * must repeat exactly. */
#include "br_physics/br_data.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

#define CHECK(cond)                                                    \
  do {                                                                 \
    if (!(cond)) {                                                     \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond); \
      ++failures;                                                      \
    }                                                                  \
  } while (0)

static void put_f32_be(uint8_t *p, float v) {
  uint32_t u;
  memcpy(&u, &v, 4);
  p[0] = (uint8_t)(u >> 24), p[1] = (uint8_t)(u >> 16), p[2] = (uint8_t)(u >> 8), p[3] = (uint8_t)u;
}

/* A .brtrack: header, start, finish, then the lines. */
static size_t make_track(uint8_t *out, br_vec start, br_vec finish, const br_seg *segs, int n) {
  memset(out, 0, 40);
  put_f32_be(out, 36.0f);
  put_f32_be(out + 24, start.x), put_f32_be(out + 28, start.y);
  put_f32_be(out + 32, finish.x), put_f32_be(out + 36, finish.y);
  for (int i = 0; i < n; ++i) {
    put_f32_be(out + 40 + 16 * i, segs[i].a.x), put_f32_be(out + 44 + 16 * i, segs[i].a.y);
    put_f32_be(out + 48 + 16 * i, segs[i].b.x), put_f32_be(out + 52 + 16 * i, segs[i].b.y);
  }
  return 40 + 16 * (size_t)n;
}

/* Rides with the throttle held; the frame count. */
static int32_t ride(const br_track *t, int32_t bike_index, int max, br_bike *out) {
  br_bike_spawn(out, t, bike_index);
  int32_t frames = 0;
  while (frames < max && !out->crashed && !out->finished) {
    const br_input in = {.throttle = true};
    br_frame(out, t, &in);
    ++frames;
  }
  return frames;
}

static void test_flat_track(void) {
  const br_seg floor[] = {{{-5.0f, -0.4f}, {10.0f, -0.4f}}, {{10.0f, -0.4f}, {40.0f, -0.4f}}};
  uint8_t data[40 + 16 * 2];
  const size_t size = make_track(data, (br_vec){0.0f, 0.0f}, (br_vec){20.0f, -5.0f}, floor, 2);
  br_track t;
  CHECK(br_track_load(&t, data, size));
  CHECK(t.seg_count == 2);
  for (int32_t i = 0; i < br_bike_count(); ++i) {
    br_bike a, b;
    const int32_t fa = ride(&t, i, 3600, &a);
    const int32_t fb = ride(&t, i, 3600, &b);
    CHECK(fa == fb);
    CHECK(memcmp(&a, &b, sizeof(a)) == 0);
    CHECK(isfinite(a.m[a.rider].pos.x) && isfinite(a.m[a.rider].pos.y));
  }
  br_bike bike;
  const int32_t frames = ride(&t, 0, 3600, &bike);
  CHECK(bike.finished && !bike.crashed);
  CHECK(frames > 1 && br_race_time(frames) == (double)(frames - 1) / 60.0);
  br_track_free(&t);
}

static void test_empty_track(void) {
  uint8_t data[40];
  const size_t size = make_track(data, (br_vec){0.0f, 0.0f}, (br_vec){290.0f, -5.0f}, NULL, 0);
  br_track t;
  CHECK(br_track_load(&t, data, size));
  br_bike bike;
  ride(&t, 0, 600, &bike);
  CHECK(bike.crashed); /* falls out of the level */
  br_track_free(&t);
}

static void test_bad_tracks(void) {
  uint8_t data[56];
  br_track t;
  CHECK(!br_track_load(&t, data, 10));
  memset(data, 0xff, sizeof(data)); /* NaN header size */
  CHECK(!br_track_load(&t, data, sizeof(data)));
}

/* A repeatable stream of inputs, held a few frames each. */
static br_input next_input(uint32_t *seed, br_input in) {
  *seed = *seed * 1664525u + 1013904223u;
  const uint32_t r = *seed >> 8;
  if (r % 12 == 0) {
    in.throttle = (r >> 4) % 4 != 0;
    in.brake = (r >> 6) % 6 == 0;
    in.ability = (r >> 9) % 2 == 0;
    in.tilt = (float)((int32_t)((r >> 11) % 201) - 100) / 200.0f;
  }
  return in;
}

/* Every bike, the phase test bike too, stepped the quick way and the long way: the same bytes each frame. */
static void test_quick_path(void) {
  const br_seg lines[] = {{{-5.0f, -0.1f}, {6.0f, -0.1f}}, {{6.0f, -0.1f}, {9.0f, 0.9f}}, {{9.0f, 0.9f}, {12.0f, 0.2f}},
                          {{13.0f, 0.0f}, {22.0f, 0.4f}}, {{22.0f, 0.4f}, {60.0f, -1.0f}}, {{14.0f, 2.2f}, {20.0f, 2.4f}}};
  uint8_t data[40 + 16 * 6];
  const size_t size = make_track(data, (br_vec){0.0f, 0.0f}, (br_vec){55.0f, -20.0f}, lines, 6);
  br_track slow, quick;
  CHECK(br_track_load(&slow, data, size));
  CHECK(br_track_load(&quick, data, size));
  br_track_prepare(&quick);
  for (int32_t i = 0; i < br_bike_count() + br_custom_count(); ++i) {
    const int32_t index = i < br_bike_count() ? i : BR_CUSTOM_INDEX + i - br_bike_count();
    for (uint32_t run = 1; run <= 20; ++run) {
      uint32_t seed = run * 7919u;
      br_input in = {.throttle = true};
      br_bike a, b;
      br_bike_spawn(&a, &slow, index);
      br_bike_spawn(&b, &quick, index);
      bool same = true;
      for (int f = 0; f < 900 && same && !a.crashed && !a.finished; ++f) {
        in = next_input(&seed, in);
        br_frame(&a, &slow, &in);
        br_frame(&b, &quick, &in);
        same = memcmp(&a, &b, sizeof(a)) == 0;
      }
      CHECK(same);
    }
  }
  br_track_free(&slow);
  br_track_free(&quick);
}

static void test_bike_list(const char *dir) {
  char path[1024];
  snprintf(path, sizeof(path), "%s/bikes.txt", dir);
  FILE *f = fopen(path, "w");
  CHECK(f != NULL);
  if (!f) return;
  /* Regular and Ultra, as an import writes them (bit patterns of the floats) */
  fprintf(f, "BRBIKES 1\n"
             "0\tregular\tRegular Bike\t 42300000 41800000 41400000 3f800000 44fa0000 3e2e147b be4ccccd 00000000 c0800000 0 0 0 0 0 "
             "3f09e60f 00000000 bc23d70a 3f4a0000 3f2a0000\tm00.webp\t-\n"
             "14\tultra\tUltra Bike\t 431a0000 42200000 41c00000 40000000 44fa0000 3e800000 be91eb85 00000000 c0c00000 1 0 0 0 0 "
             "3f09e60f 00000000 bc23d70a 3f4a0000 3f2a0000\tm01.webp\t-\n");
  fclose(f);
  char err[256] = "";
  CHECK(br_data_load_bikes(dir, err, sizeof(err)) == 2);
  CHECK(br_bikes_imported() && br_bike_count() == 2);
  const int32_t ultra = br_bike_find_type(14);
  CHECK(ultra == 1);
  if (ultra == 1) {
    const br_bike_params *b = br_bike_get(ultra);
    CHECK(strcmp(b->name, "Ultra Bike") == 0);
    CHECK(b->top_speed == 154.0f && b->power == 40.0f && b->brake == 24.0f && b->lean_gain == 2.0f);
    CHECK(b->front_x == 0.25f && b->gravity.y == -6.0f && b->unbreakable && !b->body_collides);
  }
  CHECK(br_bike_find_type(69) == -1);
  remove(path);
  br_bikes_set(NULL, 0);
  CHECK(!br_bikes_imported());
}

int main(int argc, char **argv) {
  test_flat_track();
  test_empty_track();
  test_bad_tracks();
  test_quick_path();
  test_bike_list(argc > 1 ? argv[1] : ".");
  if (failures) {
    fprintf(stderr, "%d check(s) failed\n", failures);
    return 1;
  }
  printf("all checks passed\n");
  return 0;
}
