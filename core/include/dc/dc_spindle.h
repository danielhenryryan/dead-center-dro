/* Spindle arithmetic: surface speed, target comparison, speed range choice. */
#ifndef DC_SPINDLE_H
#define DC_SPINDLE_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Surface speed in tenths of a foot per minute.
 * ft/min = pi x diameter (in) x RPM / 12. Diameter is in thousandths of an inch. */
uint32_t dc_sfm_x10(uint32_t rpm_x10, uint32_t dia_thou);

/* Spindle speed that gives `sfm` ft/min at this diameter, in whole RPM. */
uint32_t dc_rpm_for_sfm(uint32_t sfm, uint32_t dia_thou);

typedef enum { DC_TARGET_NONE = 0, DC_TARGET_BELOW, DC_TARGET_ON, DC_TARGET_ABOVE } dc_target_state_t;

/* On-target is +/-5 % of the target. Once on target the band widens to +/-6 %
 * so a reading sitting on the edge does not flicker in and out. */
#define DC_TARGET_BAND_PERMILLE 50
#define DC_TARGET_HOLD_PERMILLE 60

dc_target_state_t dc_target_state(dc_target_state_t previous, uint32_t rpm_x10, uint32_t target_rpm);

/* Whole-RPM value to show. It only moves once the measurement is clearly on a
 * new number, which stops the last digit flickering between two values. */
uint32_t dc_display_rpm(uint32_t shown_rpm, uint32_t rpm_x10);

typedef struct {
    const char *name;
    uint16_t min_rpm, max_rpm;
} dc_range_t;

typedef struct {
    const char *name;
    uint16_t min_rpm, max_rpm; /* whole machine */
    uint8_t range_count;
    dc_range_t range[4];
} dc_machine_t;

/* Clausing 1301. The three range spans were read from the dial and still need
 * checking on the machine; the names are placeholders. */
const dc_machine_t *dc_machine_clausing_1301(void);

/* Which range to use for a target speed, or -1 if the machine can't reach it.
 * The lower range wins (more torque) until the target is within 10 % of its top. */
int dc_range_for(const dc_machine_t *m, uint32_t target_rpm);

#ifdef __cplusplus
}
#endif
#endif
