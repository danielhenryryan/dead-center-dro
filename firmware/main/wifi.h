/* Wi-Fi: carries out what dc_wifi asks for, on the board's second chip. */
#ifndef WIFI_H
#define WIFI_H

#include "dc/dc_wifi.h"

/* Starts the radio on a task of its own and returns at once. Without a working
 * radio the rest of Dead Center runs as it would with one. */
void wifi_start(void);

/* Call every frame, on LVGL's task: hands over a request, brings back answers. */
void wifi_frame(dc_wifi_t *w);

#endif
