/* The quick-change gearbox chart: which lever positions give which feed or
 * thread.
 *
 * Copied from the chart plate on the Clausing 1300's gearbox. Three controls
 * set it: the sliding gear lever (A or B), the gear selector (C, D or E) and
 * the thread-feed selector lever (1 to 9). That is 54 settings, each giving
 * one thread pitch and one feed per revolution.
 *
 * Settings are numbered 0 to 53 from the coarsest (B-C-1: 4 threads per inch)
 * to the finest (A-E-9: 224 threads per inch). Values are kept as the plate
 * prints them, so the screen shows exactly what the lathe's own chart shows.
 */
#ifndef DC_GEARBOX_H
#define DC_GEARBOX_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DC_GEAR_COUNT 54

typedef struct {
    char sliding_gear;  /* 'A' or 'B'      */
    char gear_selector; /* 'C', 'D' or 'E' */
    uint8_t lever;      /* 1 to 9          */
    const char *tpi;    /* threads per inch, as printed: "11.5"       */
    const char *feed;   /* inches per revolution, as printed: ".0130" */
} dc_gear_t;

/* The setting at `index`; out-of-range indexes give the nearest end. */
dc_gear_t dc_gear(int index);

/* The same values as numbers. */
uint32_t dc_gear_tpi_x100(int index);       /* threads per inch x 100          */
uint32_t dc_gear_feed_millionths(int index); /* inches per revolution x 1,000,000 */

/* Cross feed is half the longitudinal feed (stated on the chart). */
uint32_t dc_gear_cross_feed_millionths(int index);

/* The setting that cuts this thread exactly, or -1 if the chart has none. */
int dc_gear_for_tpi_x100(uint32_t tpi_x100);

/* The setting whose feed is closest to the one asked for. */
int dc_gear_nearest_feed(uint32_t feed_millionths);

#ifdef __cplusplus
}
#endif
#endif
