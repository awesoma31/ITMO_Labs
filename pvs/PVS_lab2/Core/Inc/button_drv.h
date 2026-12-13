#ifndef BUTTON_DRV_H
#define BUTTON_DRV_H

#include <stdbool.h>

typedef enum
{
    BTN_EVENT_NONE = 0,
    BTN_EVENT_PRESSED,
    BTN_EVENT_RELEASED
} btn_event_t;

void        button_init(void);
void        button_task(void);
btn_event_t button_get_event(void);
bool        button_is_pressed(void);

#endif /* BUTTON_DRV_H */
