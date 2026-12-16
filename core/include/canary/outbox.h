// Delivery queue of a probe: one slot holding the latest signal until the
// server has recorded it.
//
// A newer signal replaces an older one that could not be sent yet: after an
// outage only the current state matters. Attempts are spread out with the
// backoff of ohp_retry_delay_ms, without sleeping, so a server that does not
// answer never holds back the other probes.
//
// Nothing here locks: a caller that sends from another task protects the
// slots itself, and sends from a copy taken under its lock.
#ifndef CANARY_OUTBOX_H
#define CANARY_OUTBOX_H

#include <stdbool.h>
#include <stdint.h>

#include "canary/ohp.h"
#include "canary/probe.h"

#ifdef __cplusplus
extern "C" {
#endif

#define OUTBOX_BODY_MAX (PROBE_BODY_MAX + 96)
#define OUTBOX_MAX_DELAY_S 60

typedef struct {
    bool pending;
    bool delivered; // the server has recorded at least one signal
    ohp_signal sig;
    char body[OUTBOX_BODY_MAX];
    uint32_t seq; // tells a signal from the one that replaced it
    int failed;   // failed attempts in a row
    uint32_t next_try_s;
} outbox_slot;

// Queues a signal. It is due at once, unless it only refreshes a pending
// signal of the same kind: then the backoff in progress goes on.
void outbox_put(outbox_slot *s, ohp_signal sig, const char *body, uint32_t now_s);

// True when an attempt to send the slot is due.
bool outbox_due(const outbox_slot *s, uint32_t now_s);

// Records the outcome of an attempt. sent is the copy of the slot that was
// sent; s may hold a newer signal by now. The wait between attempts never
// exceeds interval_s, the heartbeat period, except to honour Retry-After.
void outbox_result(outbox_slot *s, const outbox_slot *sent, int http_status, int retry_after_s, uint32_t interval_s,
                   uint32_t now_s);

#ifdef __cplusplus
}
#endif

#endif
