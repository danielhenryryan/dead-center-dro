#include "dc/dc_machine.h"

#include <stddef.h>
#include <string.h>

unsigned dc_machine_count(void)
{
    return dc_machine_table_count;
}

const dc_machine_t *dc_machine_at(unsigned index)
{
    return index < dc_machine_table_count ? &dc_machine_table[index] : NULL;
}

const dc_machine_t *dc_machine_find(const char *id)
{
    if (!id) return NULL;
    for (unsigned i = 0; i < dc_machine_table_count; i++) {
        if (strcmp(dc_machine_table[i].id, id) == 0) return &dc_machine_table[i];
    }
    return NULL;
}
