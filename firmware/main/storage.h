/* Where the settings record is kept on the board: one entry in the chip's own
 * key-value flash storage (NVS). What the record means, and whether it is fit
 * to use, is decided in core/. */
#ifndef STORAGE_H
#define STORAGE_H

#include "dc/dc_settings.h"

/* Opens the storage. NULL if it cannot be used: the unit then runs, but
 * remembers nothing. */
const dc_store_t *storage_open(void);

#endif
