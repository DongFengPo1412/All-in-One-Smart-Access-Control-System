#ifndef ACCESS_EVENTS_H
#define ACCESS_EVENTS_H

#include <stdint.h>

#define ACCESS_SLOT_COUNT 4u
#define FACE_EVENT_TTL_MS 1000u

typedef struct {
    uint32_t received_ms;
    uint8_t listening;
    uint8_t pending;
} FaceEvent;

extern volatile FaceEvent face_event;

/* Main loop only. Disable admission before clearing any old notification. */
static inline void face_listen(volatile FaceEvent *event, uint8_t enabled)
{
    event->listening = 0;
    event->pending = 0;
    event->listening = enabled;
}

/* USART2 interrupt only. Retain the most recent notification on the home page. */
static inline void face_notify(volatile FaceEvent *event, uint32_t now)
{
    if (event->listening) {
        event->received_ms = now;
        event->pending = 1;
    }
}

/* Call with interrupts masked to keep the flag and timestamp consistent. */
static inline uint8_t face_take(volatile FaceEvent *event, uint32_t now)
{
    if (!event->pending) return 0;
    event->pending = 0;
    return event->listening && now - event->received_ms < FACE_EVENT_TTL_MS;
}

/* Require a separate confirmation on the selected slot, even when the
 * sensor cannot report whether a template is already stored there. */
typedef struct {
    uint8_t slot;
    uint8_t confirmed;
} Enrollment;

static inline void enrollment_key(Enrollment *entry, uint8_t key)
{
    if (key == 1) {
        entry->slot = (entry->slot + 1u) % ACCESS_SLOT_COUNT;
        entry->confirmed = 0;
    } else if (key == 2) {
        entry->confirmed = 1;
    } else if (key == 3 || key == 4) {
        entry->slot = entry->confirmed = 0;
    }
}

static inline char *store_status(uint8_t ack)
{
    if (ack == 0) return "   success";
    return ack == 0xff ? "Check slot: ACK?" : "  Store failed";
}

static inline char *delete_status(uint8_t ack)
{
    if (ack == 0) return "   success";
    return ack == 0xff ? "  No valid ACK" : "  Delete failed";
}

#endif
