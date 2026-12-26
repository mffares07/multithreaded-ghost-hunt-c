/* Ghost placement and turns. */
#include "defs.h"

enum {
    GHOST_ACTION_CHOICES = 10,
    GHOST_HAUNT_CHOICES = 5,
    GHOST_MOVE_LIMIT = 9
};

int ghost_place(struct Ghost* ghost, const struct Building* building)
{
    int status = recorder_open(&ghost->recorder, ENTITY_GHOST, 0);
    if (status != C_OK) {
        return status;
    }

    int index = building->entry->index;
    if (building->room_count > 1) {
        index = tools_rand_int(0, building->room_count - 1);
        if (index >= building->entry->index) {
            index++;
        }
    }
    ghost->room = &building->rooms[index];
    ghost->type = ghost_random();
    ghost->turns_left = TURN_BUDGET;
    room_arrive(ghost->room, &ghost->recorder, REC_INIT, ghost->type);
    if (ghost->show_actions) {
        printf("The ghost appears in %s.\n", ghost->room->name);
    }
    return C_OK;
}

/** Choose uniformly from the evidence types this ghost can leave. */
static enum EvidenceType choose_evidence(enum GhostType type)
{
    enum EvidenceType choices[EVIDENCE_TYPE_COUNT];
    int count = 0;
    for (int i = 0; i < EVIDENCE_TYPE_COUNT; i++) {
        enum EvidenceType evidence = evidence_from_index(i);
        if ((type & evidence) != 0) {
            choices[count++] = evidence;
        }
    }
    return choices[tools_rand_int(0, count)];
}

/** Try to move once, keeping the old room if a hunter blocks the move. */
static void move_ghost(struct Ghost* ghost)
{
    struct Room* destination = room_choose_connection(ghost->room, 0);
    if (destination != NULL && room_leave(ghost->room, &ghost->recorder)) {
        room_arrive(destination, &ghost->recorder, REC_ENTER, 0);
        if (ghost->show_actions) {
            printf("The ghost moves from %s to %s.\n", ghost->room->name, destination->name);
        }
        ghost->room = destination;
    }
}

void ghost_turn(struct Ghost* ghost)
{
    if (ghost->turns_left == 0) {
        room_exit(ghost->room, &ghost->recorder, 0);
        if (ghost->show_actions) {
            printf("The ghost leaves %s at dawn.\n", ghost->room->name);
        }
        ghost->room = NULL;
        return;
    }
    ghost->turns_left--;

    int action = tools_rand_int(0, GHOST_ACTION_CHOICES);
    if (action < GHOST_HAUNT_CHOICES) {
        enum EvidenceType evidence = choose_evidence(ghost->type);
        room_haunt(ghost->room, &ghost->recorder, evidence);
        if (ghost->show_actions) {
            printf("The ghost leaves %s evidence in %s.\n",
                   evidence_to_string(evidence), ghost->room->name);
        }
    } else if (action < GHOST_MOVE_LIMIT) {
        move_ghost(ghost);
    }
    record_end_turn(&ghost->recorder);
}
