/* Hunter placement, searching, and the linked trail back to the van. */
#include <stdlib.h>

#include "defs.h"

enum { SEARCH_TURN_LIMIT = 14 };

/** Save the room a hunter is about to leave. */
static int push_room(struct Hunter* hunter)
{
    struct TrailNode* node = malloc(sizeof(*node));
    if (node == NULL) {
        return C_ERR_ALLOC;
    }
    node->room = hunter->room;
    node->next = hunter->trail;
    hunter->trail = node;
    return C_OK;
}

/** Remove the newest trail node and return its room. */
static struct Room* pop_room(struct Hunter* hunter)
{
    struct TrailNode* node = hunter->trail;
    struct Room* room = node->room;
    hunter->trail = node->next;
    free(node);
    return room;
}

void hunter_clear_trail(struct Hunter* hunter)
{
    while (hunter->trail != NULL) {
        pop_room(hunter);
    }
}

int hunter_place(struct Hunter* hunter, struct Room* entry, int index, int fear_max)
{
    int status = recorder_open(&hunter->recorder, ENTITY_HUNTER, index);
    if (status != C_OK) {
        return status;
    }
    hunter->room = entry;
    hunter->turns_left = TURN_BUDGET;
    hunter->fear_max = fear_max;
    hunter->device_cursor = index % EVIDENCE_TYPE_COUNT;
    hunter->visited = UINT32_C(1) << entry->index;
    room_arrive(entry, &hunter->recorder, REC_INIT, 0);
    if (hunter->show_actions) {
        printf("%s starts in %s.\n", hunter->name, entry->name);
    }
    return C_OK;
}

/** Take a single step, retracing the trail if the hunt is returning. */
static int move_hunter(struct Hunter* hunter)
{
    struct Room* destination;
    if (hunter->returning) {
        if (hunter->trail == NULL) {
            return C_OK;
        }
        destination = pop_room(hunter);
    } else {
        destination = room_choose_connection(hunter->room, hunter->visited);
        if (destination == NULL) {
            return C_OK;
        }
        int status = push_room(hunter);
        if (status != C_OK) {
            return status;
        }
    }

    room_leave(hunter->room, &hunter->recorder);
    room_arrive(destination, &hunter->recorder, REC_ENTER, hunter->returning);
    if (hunter->show_actions) {
        printf("%s moves from %s to %s.\n", hunter->name, hunter->room->name, destination->name);
    }
    hunter->room = destination;
    uint32_t room_bit = UINT32_C(1) << destination->index;
    if (destination->van != NULL) {
        hunter_clear_trail(hunter);
        hunter->visited = room_bit;
    } else {
        hunter->visited |= room_bit;
    }
    return C_OK;
}

/** Record the hunter leaving and release its trail. */
static void exit_hunter(struct Hunter* hunter, enum ExitReason reason)
{
    room_exit(hunter->room, &hunter->recorder, reason);
    if (hunter->show_actions) {
        printf("%s exits from %s (%s).\n", hunter->name, hunter->room->name,
               exit_reason_to_string(reason));
    }
    hunter->exit_reason = reason;
    hunter->room = NULL;
    hunter_clear_trail(hunter);
}

void hunter_turn(struct Hunter* hunter)
{
    if (room_has_ghost(hunter->room)) {
        hunter->fear++;
    }
    if (hunter->fear >= hunter->fear_max) {
        exit_hunter(hunter, EXIT_AFRAID);
        return;
    }
    if (hunter->turns_left == 0) {
        exit_hunter(hunter, EXIT_DAWN);
        return;
    }
    hunter->turns_left--;

    struct Van* van = hunter->room->van;
    if (van != NULL && van_visit(van, hunter)) {
        exit_hunter(hunter, EXIT_EVIDENCE);
        return;
    }
    if (hunter->device != EV_NONE) {
        EvidenceByte found = room_search(hunter->room, &hunter->recorder, hunter->device);
        if (hunter->show_actions) {
            printf("%s checks %s for %s and %s.\n", hunter->name, hunter->room->name,
                   evidence_to_string(hunter->device), found ? "finds evidence" : "finds nothing");
        }
        hunter->pending_evidence |= found;
        hunter->search_turns++;
        if (found != 0 || (van == NULL && hunter->search_turns >= SEARCH_TURN_LIMIT)) {
            hunter->returning = true;
        }
        hunter->status = move_hunter(hunter);
        if (hunter->status != C_OK) {
            exit_hunter(hunter, EXIT_DAWN);
            return;
        }
    }
    record_end_turn(&hunter->recorder);
}
