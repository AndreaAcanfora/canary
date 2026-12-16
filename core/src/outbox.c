#include "canary/outbox.h"

#include <stdio.h>

void outbox_put(outbox_slot *s, ohp_signal sig, const char *body, uint32_t now_s)
{
    if (!s->pending || s->sig != sig) {
        s->failed = 0;
        s->next_try_s = now_s;
    }
    s->pending = true;
    s->sig = sig;
    s->seq++;
    snprintf(s->body, sizeof s->body, "%s", body);
}

bool outbox_due(const outbox_slot *s, uint32_t now_s)
{
    // Signed difference: correct when the seconds counter wraps around.
    return s->pending && (int32_t)(now_s - s->next_try_s) >= 0;
}

void outbox_result(outbox_slot *s, const outbox_slot *sent, int http_status, int retry_after_s, uint32_t interval_s,
                   uint32_t now_s)
{
    ohp_outcome outcome = ohp_classify(http_status);
    if (outcome == OHP_DONE) {
        s->delivered = true;
    }
    if (outcome != OHP_RETRY) {
        if (s->seq == sent->seq) {
            s->pending = false;
        }
        s->failed = 0;
        s->next_try_s = now_s;
        return;
    }
    if (s->sig != sent->sig) {
        return; // the state changed meanwhile: report it without waiting
    }
    s->failed++;
    uint32_t delay = ohp_retry_delay_ms(s->failed, http_status, retry_after_s) / 1000u;
    bool asked = http_status == 429 && retry_after_s >= 0 && retry_after_s <= OUTBOX_MAX_DELAY_S;
    if (!asked) {
        uint32_t limit = interval_s < OUTBOX_MAX_DELAY_S ? interval_s : OUTBOX_MAX_DELAY_S;
        delay = delay < limit ? delay : limit;
    }
    s->next_try_s = now_s + delay;
}
