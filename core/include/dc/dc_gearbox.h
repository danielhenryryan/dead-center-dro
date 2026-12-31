/* The feed and thread chart: which lever positions give which feed or thread.
 *
 * The chart itself belongs to the machine (dc_machine.h) and is copied from
 * the plate on its gearbox. Settings are numbered from 0, the coarsest, in the
 * order the profile lists them. A machine with no chart has no settings.
 */
#ifndef DC_GEARBOX_H
#define DC_GEARBOX_H

#include "dc/dc_machine.h"

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* How many settings the machine's chart has; 0 if it has no chart. */
int dc_gear_count(const dc_machine_t *m);

/* The setting at `index`; out-of-range indexes give the nearest end. NULL if
 * the machine has no chart. */
const dc_gear_t *dc_gear(const dc_machine_t *m, int index);

/* The same values as numbers. 0 if the machine has no chart. */
uint32_t dc_gear_tpi_x100(const dc_machine_t *m, int index);        /* threads per inch x 100 */
uint32_t dc_gear_feed_millionths(const dc_machine_t *m, int index); /* inches per revolution x 1,000,000 */

/* Cross feed, where the chart states it as a fraction of the feed; else 0. */
uint32_t dc_gear_cross_feed_millionths(const dc_machine_t *m, int index);

/* The setting that cuts this thread exactly, or -1 if the chart has none. */
int dc_gear_for_tpi_x100(const dc_machine_t *m, uint32_t tpi_x100);

/* The setting whose feed is closest to the one asked for, or -1 with no chart. */
int dc_gear_nearest_feed(const dc_machine_t *m, uint32_t feed_millionths);

#ifdef __cplusplus
}
#endif
#endif
