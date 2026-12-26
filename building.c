/* Binary building and crew loading, printing, and resource ownership. */
#include <stdlib.h>
#include <string.h>

#include "defs.h"

enum {
    BUILDING_FILE_VERSION = 1,
    HEADER_BYTES = 16,
    ROOM_RECORD_BYTES = 28,
    CREW_INITIAL_CAPACITY = 4
};

struct BuildingHeader {
    char magic[4];
    uint8_t version;
    uint8_t entry;
    uint8_t room_count_le[2];
    uint8_t devices[EVIDENCE_TYPE_COUNT];
    uint8_t reserved[3];
};

struct RoomRecord {
    char name[ENTITY_NAME_SIZE];
    uint8_t connections_le[4];
};

_Static_assert(sizeof(struct BuildingHeader) == HEADER_BYTES, "Invalid building header layout");
_Static_assert(sizeof(struct RoomRecord) == ROOM_RECORD_BYTES, "Invalid room record layout");

/** Read a complete record and distinguish a short file from an I/O error. */
static int read_record(FILE* file, void* record, size_t size)
{
    if (fread(record, 1, size, file) == size) {
        return C_OK;
    }
    return ferror(file) ? C_ERR_IO : C_ERR_BAD_INPUT;
}

/** Decode the bytes of a little-endian room mask. */
static uint32_t decode_connections(const struct RoomRecord* record)
{
    uint32_t mask = 0;
    for (size_t i = 0; i < sizeof(record->connections_le); i++) {
        mask |= (uint32_t)record->connections_le[i] << (8 * i);
    }
    return mask;
}

/** Read the room names and turn connection bits into room pointers. */
static int load_rooms(struct Building* building, FILE* file)
{
    for (int i = 0; i < building->room_count; i++) {
        struct RoomRecord record;
        int status = read_record(file, &record, sizeof(record));
        if (status != C_OK) {
            return status;
        }
        if (memchr(record.name, '\0', sizeof(record.name)) == NULL) {
            return C_ERR_BAD_INPUT;
        }

        uint32_t mask = decode_connections(&record);
        if (building->room_count < BLDG_MAX_ROOMS &&
            (mask >> building->room_count) != 0) {
            return C_ERR_BAD_INPUT;
        }

        struct Room* room = &building->rooms[i];
        memcpy(room->name, record.name, sizeof(room->name));
        room->index = i;
        for (int j = 0; j < building->room_count; j++) {
            if ((mask & (UINT32_C(1) << j)) != 0) {
                room->connections[room->connection_count++] = &building->rooms[j];
            }
        }
    }
    return C_OK;
}

/** Validate the header and initialize the rooms and van. */
static int load_building_file(struct Building* building, FILE* file)
{
    struct BuildingHeader header;
    int status = read_record(file, &header, sizeof(header));
    if (status != C_OK) {
        return status;
    }

    int room_count = header.room_count_le[0] | (header.room_count_le[1] << 8);
    if (memcmp(header.magic, "BLDG", sizeof(header.magic)) != 0 ||
        header.version != BUILDING_FILE_VERSION ||
        room_count < 1 || room_count > BLDG_MAX_ROOMS || header.entry >= room_count) {
        return C_ERR_BAD_INPUT;
    }

    building->rooms = calloc((size_t)room_count, sizeof(*building->rooms));
    if (building->rooms == NULL) {
        return C_ERR_ALLOC;
    }
    building->room_count = room_count;
    building->entry = &building->rooms[header.entry];
    building->entry->van = &building->van;
    for (int i = 0; i < EVIDENCE_TYPE_COUNT; i++) {
        building->van.available[i] = header.devices[i];
    }
    return load_rooms(building, file);
}

int building_load(struct Building* building, const char* path)
{
    if (building == NULL || path == NULL) {
        return C_ERR_BAD_ARG;
    }
    *building = (struct Building){0};
    FILE* file = fopen(path, "rb");
    if (file == NULL) {
        return C_ERR_IO;
    }

    int status = load_building_file(building, file);
    fclose(file);
    if (status != C_OK) {
        building_cleanup(building);
    }
    return status;
}

void building_print(const struct Building* building)
{
    printf("Building: %d rooms, entry: %s\n", building->room_count, building->entry->name);
    for (int i = 0; i < building->room_count; i++) {
        const struct Room* room = &building->rooms[i];
        printf("[%d] %s ->", i, room->name);
        for (int j = 0; j < room->connection_count; j++) {
            printf("%s%s", j == 0 ? " " : ", ", room->connections[j]->name);
        }
        putchar('\n');
    }
}

/** Double the capacity of the array while leaving the hunters in place. */
static int grow_crew(struct Building* building)
{
    if (building->hunter_capacity > SIZE_MAX / 2 / sizeof(*building->hunters)) {
        return C_ERR_ALLOC;
    }
    size_t capacity = building->hunter_capacity == 0
        ? CREW_INITIAL_CAPACITY : building->hunter_capacity * 2;
    struct Hunter** hunters = malloc(capacity * sizeof(*hunters));
    if (hunters == NULL) {
        return C_ERR_ALLOC;
    }
    for (size_t i = 0; i < building->hunter_count; i++) {
        hunters[i] = building->hunters[i];
    }
    free(building->hunters);
    building->hunters = hunters;
    building->hunter_capacity = capacity;
    return C_OK;
}

/** Allocate and append a hunter with the supplied name. */
static int append_hunter(struct Building* building, const char name[ENTITY_NAME_SIZE])
{
    if (building->hunter_count == building->hunter_capacity) {
        int status = grow_crew(building);
        if (status != C_OK) {
            return status;
        }
    }
    struct Hunter* hunter = calloc(1, sizeof(*hunter));
    if (hunter == NULL) {
        return C_ERR_ALLOC;
    }
    memcpy(hunter->name, name, sizeof(hunter->name));
    building->hunters[building->hunter_count++] = hunter;
    return C_OK;
}

int building_load_crew(struct Building* building, const char* path)
{
    FILE* file = fopen(path, "rb");
    if (file == NULL) {
        return C_ERR_IO;
    }

    char name[ENTITY_NAME_SIZE];
    int status = C_OK;
    size_t bytes;
    while ((bytes = fread(name, 1, sizeof(name), file)) == sizeof(name)) {
        if (memchr(name, '\0', sizeof(name)) == NULL) {
            status = C_ERR_BAD_INPUT;
            break;
        }
        status = append_hunter(building, name);
        if (status != C_OK) {
            break;
        }
    }
    if (status == C_OK) {
        if (ferror(file)) {
            status = C_ERR_IO;
        } else if (bytes != 0) {
            status = C_ERR_BAD_INPUT;
        }
    }
    fclose(file);
    return status;
}

int building_enable_locks(struct Building* building)
{
    for (int i = 0; i < building->room_count; i++) {
        struct Room* room = &building->rooms[i];
        if (pthread_mutex_init(&room->lock, NULL) != 0) {
            return C_ERR_ALLOC;
        }
        room->lock_ready = true;
    }
    if (pthread_mutex_init(&building->van.lock, NULL) != 0) {
        return C_ERR_ALLOC;
    }
    building->van.lock_ready = true;
    return C_OK;
}

void building_cleanup(struct Building* building)
{
    for (size_t i = 0; i < building->hunter_count; i++) {
        struct Hunter* hunter = building->hunters[i];
        recorder_close(&hunter->recorder);
        hunter_clear_trail(hunter);
        free(hunter);
    }
    free(building->hunters);

    for (int i = 0; i < building->room_count; i++) {
        struct Room* room = &building->rooms[i];
        if (room->lock_ready) {
            pthread_mutex_destroy(&room->lock);
        }
    }
    if (building->van.lock_ready) {
        pthread_mutex_destroy(&building->van.lock);
    }
    free(building->rooms);
    *building = (struct Building){0};
}
