#ifndef PROTO_LINK_H
#define PROTO_LINK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define PROTO_LINE_MAX 64u

typedef enum
{
    PROTO_FRAME_OK = 0,
    PROTO_FRAME_UNCHECKED,
    PROTO_FRAME_BAD_CHECKSUM,
    PROTO_FRAME_EMPTY
} proto_frame_status_t;

typedef void (*proto_handler_t)(char *body);

void proto_init(proto_handler_t handler);
void proto_task(void);
bool proto_send(const char *body);

uint8_t              proto_checksum(const char *text, size_t len);
proto_frame_status_t proto_unframe(char *line, char **body);

#endif
