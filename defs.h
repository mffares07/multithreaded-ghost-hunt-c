#ifndef DEFS_H
#define DEFS_H

#include <pthread.h>

#include "common.h"
#include "tools.h"

enum {
    ENTITY_NAME_SIZE = 24,
    TURN_BUDGET = 200
};

struct Van {
    int available[EVIDENCE_TYPE_COUNT];
    EvidenceByte board;
    pthread_mutex_t lock;
    bool lock_ready;
};

struct Room {
    char name[ENTITY_NAME_SIZE];
    int index;
    struct Room* connections[BLDG_MAX_ROOMS];
    int connection_count;
    struct Van* van;
    size_t hunter_count;
    bool ghost_present;
    EvidenceByte evidence;
    pthread_mutex_t lock;
    bool lock_ready;
};

struct TrailNode {
    struct Room* room;
    struct TrailNode* next;
};

struct Hunter {
    char name[ENTITY_NAME_SIZE];
    struct Room* room;
    struct TrailNode* trail;
    struct Recorder recorder;
    enum EvidenceType device;
    EvidenceByte pending_evidence;
    enum ExitReason exit_reason;
    int device_cursor;
    int fear;
    int fear_max;
    int turns_left;
    int search_turns;
    int status;
    bool returning;
    bool show_actions;
    uint32_t visited;
};

struct Ghost {
    struct Room* room;
    struct Recorder recorder;
    enum GhostType type;
    int turns_left;
    bool show_actions;
};

struct Building {
    struct Room* rooms;
    int room_count;
    struct Room* entry;
    struct Van van;
    struct Hunter** hunters;
    size_t hunter_count;
    size_t hunter_capacity;
};

/** Load and connect the rooms from a binary building file. */
int building_load(struct Building* building, const char* path);
/** Print the rooms and their connections in file order. */
void building_print(const struct Building* building);
/** Close and free all resources owned by the building. */
void building_cleanup(struct Building* building);
/** Load the hunters from a binary crew file. */
int building_load_crew(struct Building* building, const char* path);
/** Initialize the room and van mutexes for threaded mode. */
int building_enable_locks(struct Building* building);

/** Place an entity in a room and record its arrival or initialization. */
void room_arrive(struct Room* room, struct Recorder* rec, enum RecordEvent event, int arg);
/** Try to leave for a move and record it if the room allows it. */
bool room_leave(struct Room* room, struct Recorder* rec);
/** Remove an entity from the room and record its final exit. */
void room_exit(struct Room* room, struct Recorder* rec, int reason);
/** Add an evidence bit and record the haunting. */
void room_haunt(struct Room* room, struct Recorder* rec, enum EvidenceType evidence);
/** Record a device reading and return any matching evidence. */
EvidenceByte room_search(struct Room* room, struct Recorder* rec, enum EvidenceType device);
/** Check whether the ghost is currently in the room. */
bool room_has_ghost(struct Room* room);
/** Choose a random connection, preferring rooms absent from the supplied mask. */
struct Room* room_choose_connection(const struct Room* room, uint32_t visited);

/** Report pending evidence and handle the hunter's device exchange at the van. */
bool van_visit(struct Van* van, struct Hunter* hunter);

/** Place a hunter at the entry and start its recording. */
int hunter_place(struct Hunter* hunter, struct Room* entry, int index, int fear_max);
/** Take one hunter turn, including a turn boundary or a final exit. */
void hunter_turn(struct Hunter* hunter);
/** Free every remaining node in a hunter's trail. */
void hunter_clear_trail(struct Hunter* hunter);

/** Place the ghost and open its recording. */
int ghost_place(struct Ghost* ghost, const struct Building* building);
/** Take one ghost turn, or record its exit at dawn. */
void ghost_turn(struct Ghost* ghost);

#endif
