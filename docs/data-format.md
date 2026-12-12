# Data format

`br_import_apks` writes a folder; `br_data.h` reads it back.

```
<dir>/
  bikes.txt          the bikes
  tracks/index.txt   the levels
  tracks/*.brtrack   one file per level
  tracks/*.visual    per-level art data (not needed for the physics)
  bike_assets/       bike, wheel and track art (not needed for the physics)
  thumbnail.png      the game's launcher icon
```

Only `bikes.txt`, `tracks/index.txt` and the `.brtrack` files matter for the physics.

## .brtrack

Big-endian 32-bit floats:

| Offset | Field |
|---|---|
| 0 | header size (36, the bytes after this field); the line count is (file size - 36) / 16 |
| 4 | an int |
| 8 | a float |
| 12 | three per-level values (medal times, unverified) |
| 24 | start point x, y |
| 32 | finish point x, y |
| 40 | per segment: x1, y1, x2, y2 |

A track may have no segments. The out-of-level check then uses the start and finish as the level's
extent.

## tracks/index.txt

One level per line, tab-separated: world, level (from 0), file name, segment count.

```
1	0	w1_l0.brtrack	73
```

## bikes.txt

`BRBIKES 1`, then one bike per line, tab-separated:

1. the game's bike type number (Regular 0, Ultra 14, Thunder Phantom 69, ...)
2. id (`ultra`; a bike added from another APK is `id@apk`)
3. the name the game shows
4. space-separated: top speed, power, brake, lean gain, wheel torque, front x, rear x, gravity x,
   gravity y (each float as its bit pattern in hex, so values are exact), then unbreakable, body
   collides, reverse, all-wheel drive, extra chances (integers), then the art layout: scale,
   offset x, offset y, crop width, crop height (hex floats)
5. body art file in `bike_assets/` (`-` for none)
6. wheel art file in `bike_assets/` (`-` for the shared wheel)

Bike number `i` in `br_bike_get` is line `i` after `br_data_load_bikes`.
