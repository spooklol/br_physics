/* Reading the game data br_import_apks wrote (see br_import.h): the bike list (bikes.txt) and the
 * levels (tracks/index.txt and one .brtrack per level).
 *
 *   char err[256];
 *   br_import_apks(apks, n, "data", NULL, err, sizeof err); // once, from the user's APK
 *   br_data_load_bikes("data", err, sizeof err);            // the game's bikes, in the game's order
 *   br_track track;
 *   br_data_load_level("data", 1, 0, &track, err, sizeof err);
 */
#ifndef BR_DATA_H
#define BR_DATA_H

#include "br_sim.h"

#ifdef __cplusplus
extern "C" {
#endif

/* One level of tracks/index.txt. */
typedef struct br_level_info {
  int32_t world;    /* the game's world number */
  int32_t level;    /* the level within it, counted from 0 */
  int32_t segments; /* line count */
  char file[64];    /* file name inside tracks/ */
} br_level_info;

/* Reads <dir>/bikes.txt and puts its bikes in use (br_bikes_set): bike number i is line i of the file.
 * Returns the number of bikes, or -1 with a message in `error` (the bikes in use are then unchanged). */
int32_t br_data_load_bikes(const char *dir, char *error, size_t error_size);

/* The bike number of the game's bike type (its own numbering: Regular 0, Ultra 14, Thunder Phantom 69,
 * ...), or -1 when the bikes in use have none. */
int32_t br_bike_find_type(int32_t game_type);

/* Lists <dir>/tracks/index.txt. *out is allocated (free it with free()). Returns the number of levels, or
 * -1 with a message in `error`. */
int32_t br_data_list_levels(const char *dir, br_level_info **out, char *error, size_t error_size);

/* Loads a .brtrack file. */
bool br_data_load_track_file(const char *path, br_track *track, char *error, size_t error_size);

/* Loads level `level` of world `world` from <dir>/tracks. */
bool br_data_load_level(const char *dir, int32_t world, int32_t level, br_track *track, char *error, size_t error_size);

/* The time in seconds the game shows for a finish on the n-th frame (the n-th br_frame call): its race
 * clock starts at the first frame, so that frame is 0 s and the finish n - 1 frames later. */
double br_race_time(int32_t frames);

#ifdef __cplusplus
}
#endif

#endif
