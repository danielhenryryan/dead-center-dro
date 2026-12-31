/* What Dead Center knows about one machine.
 *
 * Nothing about a particular machine is written into the logic or the screens.
 * Its name, its speed ranges and the marks on its range selector, its feed and
 * thread chart, and the names of its levers all come from a machine profile:
 * one file per machine in machines/, turned into the table behind these
 * functions by tools/machines.py. To add a machine, add a file there. See
 * docs/MACHINES.md.
 */
#ifndef DC_MACHINE_H
#define DC_MACHINE_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DC_RANGES_MAX         4
#define DC_MARK_RECTS_MAX     4
#define DC_MARK_GRID          42 /* a range mark is drawn on a 42 by 42 grid */
#define DC_CHART_CONTROLS_MAX 3

typedef enum { DC_KIND_LATHE = 0, DC_KIND_MILL, DC_KIND_DRILL_PRESS, DC_KIND_OTHER } dc_kind_t;

/* One rectangle of a range mark. line 0 fills it; otherwise it is an outline
 * that thick. */
typedef struct {
    uint8_t x, y, w, h, line;
} dc_mark_rect_t;

/* One speed range: its name as the manual gives it, the speeds it covers, and
 * the symbol stamped beside it on the machine (if it has one). */
typedef struct {
    const char *name;
    uint16_t min_rpm, max_rpm;
    uint8_t mark_count;
    dc_mark_rect_t mark[DC_MARK_RECTS_MAX];
} dc_range_t;

/* One line of the feed and thread chart. Values are kept as the plate prints
 * them, so the screen shows exactly what the machine's own chart shows. */
typedef struct {
    const char *at[DC_CHART_CONTROLS_MAX]; /* where each control goes, as marked */
    const char *tpi;                       /* threads per inch: "11.5"            */
    const char *feed;                      /* inches per revolution: ".0130"      */
} dc_gear_t;

typedef struct {
    uint8_t control_count;                      /* 0: this machine has no chart */
    const char *control[DC_CHART_CONTROLS_MAX]; /* the levers' names, in the manual's order */
    uint8_t gear_count;
    const dc_gear_t *gear;                      /* coarsest first */
    uint8_t start;                              /* the setting the chart opens on */
    uint8_t cross_num, cross_den;               /* cross feed as a fraction of the feed; 0 if not stated */
    const char *cross_label;                    /* "Cross feed is half" */
    const char *note;                           /* one instruction about the levers, or NULL */
    const char *thread_note;                    /* one instruction for threading, or NULL */
} dc_chart_t;

typedef struct {
    const char *id;    /* "clausing-1301" */
    const char *name;  /* "Clausing 1301" */
    const char *title; /* the name in capitals, for the start-up screen */
    uint32_t key;      /* ties stored settings to this machine */
    dc_kind_t kind;
    bool example;      /* made up, to show how a profile is written */

    /* Plain shop words the instructions use. */
    const char *word_machine;   /* "lathe" */
    const char *word_hand_turn; /* "chuck": what to turn by hand to check the pickup */
    const char *word_work;      /* "work": what the diameter belongs to */

    uint8_t pickup_magnets;     /* magnets on the standard collar */

    uint16_t min_rpm, max_rpm;  /* the whole machine */
    uint16_t start_target_rpm;  /* target a new unit starts with */
    const char *selector;       /* "range selector": the control that picks a range */
    uint8_t range_count;
    dc_range_t range[DC_RANGES_MAX]; /* slowest first */

    dc_chart_t chart;
} dc_machine_t;

/* Every machine built in, in order of id. There is always at least one. */
unsigned dc_machine_count(void);
const dc_machine_t *dc_machine_at(unsigned index);   /* NULL past the end */
const dc_machine_t *dc_machine_find(const char *id); /* NULL if there is none */

/* The table itself, written by tools/machines.py (core/src/dc_machines_data.c).
 * Use the functions above. */
extern const dc_machine_t dc_machine_table[];
extern const unsigned dc_machine_table_count;

#ifdef __cplusplus
}
#endif
#endif
