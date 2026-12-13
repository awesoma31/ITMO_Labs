#ifndef TRAFFIC_LIGHT_H
#define TRAFFIC_LIGHT_H

#include <stdbool.h>
#include <stdint.h>

#define TL_TIMEOUT_MIN_S 1u
#define TL_TIMEOUT_MAX_S 600u

typedef enum
{
    TL_MODE_BUTTON_ENABLED = 1,
    TL_MODE_BUTTON_IGNORED = 2
} tl_mode_t;

void traffic_light_init(void);
void traffic_light_task(void);

void      traffic_light_set_mode(tl_mode_t mode);
tl_mode_t traffic_light_get_mode(void);

bool     traffic_light_set_timeout(uint32_t seconds);
uint32_t traffic_light_get_timeout(void);

const char *traffic_light_phase_name(void);

#endif /* TRAFFIC_LIGHT_H */
