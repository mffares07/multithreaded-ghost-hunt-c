/* Parse the command line, run the drill, and print its results. */
#include <stdlib.h>
#include <string.h>

#include "defs.h"

/** Run rounds in which the ghost acts first and hunters act in crew order. */
static void run_sequential(struct Building* building, struct Ghost* ghost)
{
    bool active = true;
    while (active) {
        if (ghost->room != NULL) {
            ghost_turn(ghost);
        }

        active = ghost->room != NULL;
        for (size_t i = 0; i < building->hunter_count; i++) {
            struct Hunter* hunter = building->hunters[i];
            if (hunter->room != NULL) {
                hunter_turn(hunter);
                active = active || hunter->room != NULL;
            }
        }
    }
}

/** Take turns on the ghost's own thread until it exits. */
static void* run_ghost(void* arg)
{
    struct Ghost* ghost = arg;
    while (ghost->room != NULL) {
        ghost_turn(ghost);
    }
    return NULL;
}

/** Take turns on one hunter's own thread until it exits. */
static void* run_hunter(void* arg)
{
    struct Hunter* hunter = arg;
    while (hunter->room != NULL) {
        hunter_turn(hunter);
    }
    return NULL;
}

/** Start and join one thread for every entity in the drill. */
static int run_threaded(struct Building* building, struct Ghost* ghost)
{
    size_t count = building->hunter_count;
    pthread_t* hunters = count == 0 ? NULL : calloc(count, sizeof(*hunters));
    if (count != 0 && hunters == NULL) {
        return C_ERR_ALLOC;
    }

    pthread_t ghost_thread;
    if (pthread_create(&ghost_thread, NULL, run_ghost, ghost) != 0) {
        free(hunters);
        return C_ERR_ALLOC;
    }

    size_t started = 0;
    while (started < count &&
           pthread_create(&hunters[started], NULL, run_hunter, building->hunters[started]) == 0) {
        started++;
    }

    pthread_join(ghost_thread, NULL);
    for (size_t i = 0; i < started; i++) {
        pthread_join(hunters[i], NULL);
    }
    free(hunters);
    return started == count ? C_OK : C_ERR_ALLOC;
}

/** Print the case result and how each hunter left. */
static void print_results(const struct Building* building, const struct Ghost* ghost)
{
    puts("Drill results");
    for (size_t i = 0; i < building->hunter_count; i++) {
        const struct Hunter* hunter = building->hunters[i];
        printf("%s: %s\n", hunter->name, exit_reason_to_string(hunter->exit_reason));
    }

    enum GhostType identified;
    if (evidence_identifies_ghost(building->van.board, &identified)) {
        printf("Case board: %s\n", ghost_to_string(identified));
    } else {
        puts("Case board: unidentified");
    }
    printf("Actual ghost: %s\n", ghost_to_string(ghost->type));
}

/** Set up the recorders and positions, run the drill, and print the outcome. */
static int run_drill(struct Building* building, const struct Config* config, bool show_actions)
{
    struct Ghost ghost = {.show_actions = show_actions};
    int status = config->threaded ? building_enable_locks(building) : C_OK;
    if (status == C_OK) {
        status = ghost_place(&ghost, building);
    }
    for (size_t i = 0; status == C_OK && i < building->hunter_count; i++) {
        struct Hunter* hunter = building->hunters[i];
        hunter->show_actions = show_actions;
        status = hunter_place(hunter, building->entry, (int)i, config->fear_max);
    }

    if (status == C_OK) {
        if (config->threaded) {
            status = run_threaded(building, &ghost);
        } else {
            run_sequential(building, &ghost);
        }
    }
    for (size_t i = 0; status == C_OK && i < building->hunter_count; i++) {
        status = building->hunters[i]->status;
    }
    if (status == C_OK) {
        print_results(building, &ghost);
    }
    recorder_close(&ghost.recorder);
    return status;
}

int main(int argc, char* argv[])
{
    bool show_actions = false;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--show") == 0) {
            show_actions = true;
            break;
        }
    }
    if (show_actions) {
        setvbuf(stdout, NULL, _IOLBF, 0);
    }

    struct Config config;
    if (tools_parse_args(argc, argv, &config) != C_OK) {
        return EXIT_FAILURE;
    }

    struct Building building;
    int status = building_load(&building, config.building);
    if (status != C_OK) {
        fprintf(stderr, "%s: %s\n", config.building, c_strerror(status));
        return EXIT_FAILURE;
    }

    status = building_load_crew(&building, config.crew);
    if (status != C_OK) {
        fprintf(stderr, "%s: %s\n", config.crew, c_strerror(status));
    } else {
        status = run_drill(&building, &config, show_actions);
        if (status != C_OK) {
            fprintf(stderr, "Drill failed: %s\n", c_strerror(status));
        }
    }

    building_cleanup(&building);
    return status == C_OK ? EXIT_SUCCESS : EXIT_FAILURE;
}
