/* Room operations keep occupancy and evidence changes with their records. */
#include "defs.h"

/** Acquire the room mutex when the simulation is threaded. */
static void lock_room(struct Room* room)
{
    if (room->lock_ready) {
        pthread_mutex_lock(&room->lock);
    }
}

/** Release the room mutex when the simulation is threaded. */
static void unlock_room(struct Room* room)
{
    if (room->lock_ready) {
        pthread_mutex_unlock(&room->lock);
    }
}

void room_arrive(struct Room* room, struct Recorder* rec, enum RecordEvent event, int arg)
{
    lock_room(room);
    if (rec->kind == ENTITY_GHOST) {
        room->ghost_present = true;
    } else {
        room->hunter_count++;
    }
    record_event(rec, event, room->index, arg);
    unlock_room(room);
}

/** Remove an entity and record the change while holding the room lock. */
static void remove_occupant(struct Room* room, struct Recorder* rec, enum RecordEvent event, int arg)
{
    if (rec->kind == ENTITY_GHOST) {
        room->ghost_present = false;
    } else {
        room->hunter_count--;
    }
    record_event(rec, event, room->index, arg);
}

bool room_leave(struct Room* room, struct Recorder* rec)
{
    lock_room(room);
    bool allowed = rec->kind == ENTITY_HUNTER || room->hunter_count == 0;
    if (allowed) {
        remove_occupant(room, rec, REC_LEAVE, 0);
    }
    unlock_room(room);
    return allowed;
}

void room_exit(struct Room* room, struct Recorder* rec, int reason)
{
    lock_room(room);
    remove_occupant(room, rec, REC_EXIT, reason);
    unlock_room(room);
}

void room_haunt(struct Room* room, struct Recorder* rec, enum EvidenceType evidence)
{
    lock_room(room);
    room->evidence |= evidence;
    record_event(rec, REC_HAUNT, room->index, evidence);
    unlock_room(room);
}

EvidenceByte room_search(struct Room* room, struct Recorder* rec, enum EvidenceType device)
{
    lock_room(room);
    record_event(rec, REC_READ, room->index, device);
    EvidenceByte found = room->evidence & device;
    if (found != 0) {
        record_event(rec, REC_FOUND, room->index, found);
    }
    unlock_room(room);
    return found;
}

bool room_has_ghost(struct Room* room)
{
    lock_room(room);
    bool present = room->ghost_present;
    unlock_room(room);
    return present;
}

struct Room* room_choose_connection(const struct Room* room, uint32_t visited)
{
    if (room->connection_count == 0) {
        return NULL;
    }

    struct Room* choices[BLDG_MAX_ROOMS];
    int count = 0;
    for (int i = 0; i < room->connection_count; i++) {
        struct Room* neighbor = room->connections[i];
        if ((visited & (UINT32_C(1) << neighbor->index)) == 0) {
            choices[count++] = neighbor;
        }
    }
    if (count == 0) {
        return room->connections[tools_rand_int(0, room->connection_count)];
    }
    return choices[tools_rand_int(0, count)];
}
