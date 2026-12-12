/* Rides a level with the throttle held and prints the rider, then rides it again to check the two runs
 * are identical.
 *
 * usage: br_run <data_dir> <world> <level> [--bike <game type>] [--ticks <n>]
 *        br_run <track.brtrack> [--ticks <n>]
 *   <data_dir>  a folder written by br_import; its bikes are used (without one, the built-in table)
 *   --bike      the game's bike type number (Regular 0, Ultra 14, ...); default Regular
 *   --ticks     the most frames to ride (default 1800, 30 s) */
#include "br_physics/br_data.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int32_t ride(const br_track *t, int32_t bike_index, int ticks, br_bike *out, bool print) {
  br_bike bike;
  br_bike_spawn(&bike, t, bike_index);
  int32_t frames = 0;
  while (frames < ticks && !bike.crashed && !bike.finished) {
    const br_input in = {.throttle = true, .brake = false, .tilt = 0.0f, .ability = false};
    br_frame(&bike, t, &in);
    ++frames;
    if (print && (frames % 30 == 0 || bike.crashed || bike.finished)) {
      const br_mass *r = &bike.m[bike.rider];
      printf("frame %4d  rider %9.4f %9.4f  vel %8.4f %8.4f  rear %d front %d%s%s\n", frames, r->pos.x, r->pos.y, r->vel.x,
             r->vel.y, bike.rear_touch, bike.front_touch, bike.crashed ? "  CRASH" : "", bike.finished ? "  FINISH" : "");
    }
  }
  memcpy(out, &bike, sizeof(bike)); /* the whole struct, padding included, so memcmp is meaningful */
  return frames;
}

int main(int argc, char **argv) {
  const char *pos[3];
  int npos = 0, ticks = 1800, bike_type = 0;
  for (int i = 1; i < argc; ++i) {
    if (strcmp(argv[i], "--ticks") == 0 && i + 1 < argc) ticks = atoi(argv[++i]);
    else if (strcmp(argv[i], "--bike") == 0 && i + 1 < argc) bike_type = atoi(argv[++i]);
    else if (npos < 3) pos[npos++] = argv[i];
  }
  if (npos != 1 && npos != 3) {
    fprintf(stderr, "usage: %s <data_dir> <world> <level> [--bike <game type>] [--ticks <n>]\n"
                    "       %s <track.brtrack> [--ticks <n>]\n",
            argv[0], argv[0]);
    return 2;
  }
  char err[512] = "";
  br_track track;
  int32_t bike_index = 0;
  if (npos == 1) {
    if (!br_data_load_track_file(pos[0], &track, err, sizeof err)) {
      fprintf(stderr, "%s\n", err);
      return 1;
    }
  } else {
    if (br_data_load_bikes(pos[0], err, sizeof err) < 0) fprintf(stderr, "%s: using the built-in bikes\n", err);
    if (br_bikes_imported()) {
      bike_index = br_bike_find_type(bike_type);
      if (bike_index < 0) {
        fprintf(stderr, "no bike of type %d\n", bike_type);
        return 1;
      }
    } else if (bike_type != 0) {
      fprintf(stderr, "--bike needs the imported bikes\n");
      return 1;
    }
    if (!br_data_load_level(pos[0], atoi(pos[1]), atoi(pos[2]), &track, err, sizeof err)) {
      fprintf(stderr, "%s\n", err);
      return 1;
    }
  }
  printf("bike %s  lines %d  start %.3f %.3f  finish %.3f %.3f\n", br_bike_get(bike_index)->name, (int)track.seg_count,
         track.start.x, track.start.y, track.finish.x, track.finish.y);

  br_bike a, b;
  const int32_t frames = ride(&track, bike_index, ticks, &a, true);
  ride(&track, bike_index, ticks, &b, false);
  if (a.finished) printf("finished: %.3f s\n", br_race_time(frames));
  else if (a.crashed) printf("crashed on frame %d\n", (int)frames);
  printf("determinism: %s\n", memcmp(&a, &b, sizeof(a)) == 0 ? "identical" : "DIFFERENT");
  br_track_free(&track);
  return memcmp(&a, &b, sizeof(a)) == 0 ? 0 : 1;
}
