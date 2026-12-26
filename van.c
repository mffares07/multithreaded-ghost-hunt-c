/* Shared case board and device inventory at the entry. */
#include "defs.h"

/** Take an available device, preferring evidence the board still needs. */
static void take_device(struct Van* van, struct Hunter* hunter)
{
    int chosen = -1;
    for (int i = 0; i < EVIDENCE_TYPE_COUNT; i++) {
        int index = (hunter->device_cursor + i) % EVIDENCE_TYPE_COUNT;
        if (van->available[index] == 0) {
            continue;
        }
        if (chosen < 0) {
            chosen = index;
        }
        if ((van->board & evidence_from_index(index)) == 0) {
            chosen = index;
            break;
        }
    }
    if (chosen >= 0) {
        van->available[chosen]--;
        hunter->device = evidence_from_index(chosen);
        record_event(&hunter->recorder, REC_CHECKOUT, hunter->room->index, hunter->device);
        hunter->device_cursor = (chosen + 1) % EVIDENCE_TYPE_COUNT;
    }
}

/** Record the return before placing the device back in the van. */
static void return_device(struct Van* van, struct Hunter* hunter)
{
    if (hunter->device != EV_NONE) {
        record_event(&hunter->recorder, REC_RETURN, hunter->room->index, hunter->device);
        van->available[evidence_index(hunter->device)]++;
        hunter->device = EV_NONE;
    }
}

bool van_visit(struct Van* van, struct Hunter* hunter)
{
    EvidenceByte reported = hunter->pending_evidence;
    enum EvidenceType previous_device = hunter->device;
    if (van->lock_ready) {
        pthread_mutex_lock(&van->lock);
    }
    if (reported != 0) {
        van->board |= reported;
        record_event(&hunter->recorder, REC_REPORT, hunter->room->index, reported);
        hunter->pending_evidence = 0;
    }

    bool solved = evidence_identifies_ghost(van->board, NULL);
    bool exchange = !solved && (hunter->returning || hunter->device == EV_NONE);
    if (exchange) {
        return_device(van, hunter);
        take_device(van, hunter);
        hunter->returning = false;
        hunter->search_turns = 0;
    }
    if (van->lock_ready) {
        pthread_mutex_unlock(&van->lock);
    }
    if (hunter->show_actions && reported != 0) {
        printf("%s reports evidence at the van in %s.\n", hunter->name, hunter->room->name);
    }
    if (hunter->show_actions && exchange) {
        if (previous_device != EV_NONE) {
            printf("%s returns the %s device at the van.\n",
                   hunter->name, evidence_to_string(previous_device));
        }
        if (hunter->device != EV_NONE) {
            printf("%s checks out the %s device at the van.\n",
                   hunter->name, evidence_to_string(hunter->device));
        } else {
            printf("%s waits at the van for a device.\n", hunter->name);
        }
    }
    return solved;
}
