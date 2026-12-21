/* Reading the game data br_import_apks wrote. See br_data.h, and docs/data-format.md for the files. */
#include "br_data.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void set_error(char *error, size_t size, const char *fmt, const char *arg) {
  if (error && size) snprintf(error, size, fmt, arg);
}

static uint8_t *read_all(const char *path, size_t *size) {
  FILE *f = fopen(path, "rb");
  if (!f) return NULL;
  uint8_t *buf = NULL;
  long n = -1;
  if (fseek(f, 0, SEEK_END) == 0) n = ftell(f);
  if (n >= 0 && fseek(f, 0, SEEK_SET) == 0) {
    buf = (uint8_t *)malloc(n > 0 ? (size_t)n + 1 : 1);
    if (buf && fread(buf, 1, (size_t)n, f) != (size_t)n) {
      free(buf);
      buf = NULL;
    }
  }
  fclose(f);
  if (buf) {
    buf[n] = 0; /* text readers get a terminated string */
    *size = (size_t)n;
  }
  return buf;
}

/* Cuts the next tab-separated field off *p, in place. */
static char *next_field(char **p) {
  char *s = *p;
  if (!s) return NULL;
  char *tab = strchr(s, '\t');
  if (tab) {
    *tab = 0;
    *p = tab + 1;
  } else {
    *p = NULL;
  }
  return s;
}

/* A float written as its bit pattern in hex (bikes.txt keeps exact values that way). */
static bool take_hex_float(char **p, float *out) {
  char *end;
  const unsigned long bits = strtoul(*p, &end, 16);
  if (end == *p) return false;
  const uint32_t u = (uint32_t)bits;
  memcpy(out, &u, sizeof(*out));
  *p = end;
  return true;
}

static bool take_int(char **p, int *out) {
  char *end;
  const long v = strtol(*p, &end, 10);
  if (end == *p) return false;
  *out = (int)v;
  *p = end;
  return true;
}

/* One bikes.txt line: type, id, name, then the stats (and the art layout, not needed here). */
static bool parse_bike_line(char *line, br_bike_params *b, char *id, size_t id_size, char *name, size_t name_size) {
  char *p = line;
  char *f_type = next_field(&p), *f_id = next_field(&p), *f_name = next_field(&p), *f_stats = next_field(&p);
  if (!f_type || !f_id || !f_name || !f_stats || !*f_id || !*f_name) return false;
  int type = 0, unb = 0, body = 0, rev = 0, awd = 0, extra = 0;
  float g[2];
  memset(b, 0, sizeof(*b));
  char *q = f_type;
  if (!take_int(&q, &type)) return false;
  q = f_stats;
  if (!(take_hex_float(&q, &b->top_speed) && take_hex_float(&q, &b->power) && take_hex_float(&q, &b->brake) &&
        take_hex_float(&q, &b->lean_gain) && take_hex_float(&q, &b->wheel_torque) && take_hex_float(&q, &b->front_x) &&
        take_hex_float(&q, &b->rear_x) && take_hex_float(&q, &g[0]) && take_hex_float(&q, &g[1]) && take_int(&q, &unb) &&
        take_int(&q, &body) && take_int(&q, &rev) && take_int(&q, &awd) && take_int(&q, &extra)))
    return false;
  b->gravity = (br_vec){g[0], g[1]};
  b->level_mult = 1.0f;
  b->unbreakable = unb != 0;
  b->body_collides = body != 0;
  b->reverse = rev != 0;
  b->all_wheel = awd != 0;
  b->extra_chances = extra;
  b->game_type = type;
  snprintf(id, id_size, "%s", f_id);
  snprintf(name, name_size, "%s", f_name);
  b->id = id;
  b->name = name;
  return true;
}

#define MAX_BIKES 512

int32_t br_data_load_bikes(const char *dir, char *error, size_t error_size) {
  char path[1024];
  snprintf(path, sizeof(path), "%s/bikes.txt", dir ? dir : ".");
  size_t size = 0;
  char *text = (char *)read_all(path, &size);
  if (!text) {
    set_error(error, error_size, "cannot read %s", path);
    return -1;
  }
  if (strncmp(text, "BRBIKES 1", 9) != 0) {
    free(text);
    set_error(error, error_size, "%s is not a bike list", path);
    return -1;
  }
  br_bike_params *bikes = (br_bike_params *)calloc(MAX_BIKES, sizeof(*bikes));
  char(*ids)[64] = calloc(MAX_BIKES, 64);
  char(*names)[128] = calloc(MAX_BIKES, 128);
  int32_t count = 0;
  if (bikes && ids && names) {
    char *line = strchr(text, '\n');
    while (line && count < MAX_BIKES) {
      ++line;
      char *next = strchr(line, '\n');
      if (next) *next = 0;
      char *cr = strchr(line, '\r');
      if (cr) *cr = 0;
      if (*line && parse_bike_line(line, &bikes[count], ids[count], sizeof(ids[0]), names[count], sizeof(names[0]))) ++count;
      line = next;
    }
  }
  if (count > 0) br_bikes_set(bikes, count); /* copies the ids and names */
  else set_error(error, error_size, "no bikes in %s", path);
  free(names);
  free(ids);
  free(bikes);
  free(text);
  return count > 0 ? count : -1;
}

int32_t br_bike_find_type(int32_t game_type) {
  for (int32_t i = 0; i < br_bike_count(); ++i)
    if (br_bike_get(i)->game_type == game_type) return i;
  return -1;
}

int32_t br_data_list_levels(const char *dir, br_level_info **out, char *error, size_t error_size) {
  *out = NULL;
  char path[1024];
  snprintf(path, sizeof(path), "%s/tracks/index.txt", dir ? dir : ".");
  size_t size = 0;
  char *text = (char *)read_all(path, &size);
  if (!text) {
    set_error(error, error_size, "cannot read %s", path);
    return -1;
  }
  int32_t count = 0, cap = 0;
  br_level_info *levels = NULL;
  for (char *line = text; line && *line;) {
    char *next = strchr(line, '\n');
    if (next) *next++ = 0;
    br_level_info info;
    memset(&info, 0, sizeof(info));
    if (sscanf(line, "%d\t%d\t%63s\t%d", &info.world, &info.level, info.file, &info.segments) >= 3) {
      if (count == cap) {
        cap = cap ? cap * 2 : 256;
        br_level_info *grown = (br_level_info *)realloc(levels, sizeof(*levels) * (size_t)cap);
        if (!grown) break;
        levels = grown;
      }
      levels[count++] = info;
    }
    line = next;
  }
  free(text);
  *out = levels;
  return count;
}

bool br_data_load_track_file(const char *path, br_track *track, char *error, size_t error_size) {
  size_t size = 0;
  uint8_t *data = read_all(path, &size);
  if (!data) {
    set_error(error, error_size, "cannot read %s", path);
    return false;
  }
  const bool ok = br_track_load(track, data, size);
  free(data);
  if (ok) br_track_prepare(track);
  else set_error(error, error_size, "%s is not a track", path);
  return ok;
}

bool br_data_load_level(const char *dir, int32_t world, int32_t level, br_track *track, char *error, size_t error_size) {
  br_level_info *levels = NULL;
  const int32_t n = br_data_list_levels(dir, &levels, error, error_size);
  if (n < 0) return false;
  bool ok = false;
  int32_t i = 0;
  while (i < n && !(levels[i].world == world && levels[i].level == level)) ++i;
  if (i < n) {
    char path[1200];
    snprintf(path, sizeof(path), "%s/tracks/%s", dir ? dir : ".", levels[i].file);
    ok = br_data_load_track_file(path, track, error, error_size);
  } else if (error && error_size) {
    snprintf(error, error_size, "no level %d of world %d", (int)level, (int)world);
  }
  free(levels);
  return ok;
}

double br_race_time(int32_t frames) { return (double)(frames > 0 ? frames - 1 : 0) / BR_TICKS_PER_SECOND; }
