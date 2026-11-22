#include "saturnllr/machine.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

/* MK-81800 V1.000 race state. This file is linked only into the QA runner. */
enum {
    RACERS = 0xb3d8, RACER_SIZE = 0x1d0, TIMER = 0x52, PLACEMENT = 0x5c,
    LAP = 0x5e, OPPONENTS = 4, APPROACH = 48, POSE_BYTES = 0x68,
    SONIC_TOKENS = 0xbd5e, SELECTED_RACER = 0xb1a0,
};

static unsigned read_word(const uint8_t *p)
{
    return (unsigned)p[0] << 8 | p[1];
}

static void start_final_lap(uint8_t *player)
{
    player[LAP] = 0;
    player[LAP + 1] = 2;
}

static void copy_pose(uint8_t *player, const uint8_t *pose)
{
    memcpy(player, pose, 0x18);               /* Position and heading. */
    memcpy(player + 0x20, pose + 0x20, 0x30); /* Previous pose and momentum. */
    memcpy(player + 0x60, pose + 0x60, 8);   /* Course segment. */
}

static bool tag_opponents(uint8_t *player, uint64_t frame)
{
    static uint64_t last_tag_attempt;
    static unsigned opponent = 1;
    if (opponent > OPPONENTS)
        return frame - last_tag_attempt >= 420;
    if (read_word(player + TIMER) >= 300 && frame - last_tag_attempt >= 90) {
        const uint8_t *target = player + RACER_SIZE * opponent;
        copy_pose(player, target);
        printf("QA moved alongside tag target %u at frame=%" PRIu64 "\n", opponent, frame);
        ++opponent;
        last_tag_attempt = frame;
    }
    return false;
}

static void leave_radiant_results(SaturnMachine *machine, uint64_t elapsed)
{
    uint16_t buttons = 0;
    if ((elapsed >= 750 && elapsed < 762) || (elapsed >= 812 && elapsed < 824))
        buttons = SATURN_PAD_RIGHT;
    if (elapsed >= 900 && elapsed < 912)
        buttons = SATURN_PAD_A;
    if (elapsed >= 750)
        saturn_machine_set_digital_pad(machine, 1, true, buttons);
}

bool saturn_title_qa_finished(SaturnMachine *machine, const char *scenario)
{
    static uint8_t poses[APPROACH][OPPONENTS][POSE_BYTES];
    static uint8_t finish_path[APPROACH + 1][12];
    static uint8_t finish_pose[POSE_BYTES];
    static unsigned last_lap[OPPONENTS];
    static unsigned history, finish_cursor;
    static bool assisted, rival_round;
    static uint64_t finished_at, last_relocation;

    const uint64_t frame = saturn_machine_frame_count(machine);
    const bool super_sonic = strcmp(scenario, "super-sonic") == 0;
    if (frame < 4100 && !(super_sonic && frame == 4050))
        return false;

    size_t bytes;
    uint8_t *ram = (uint8_t *)saturn_machine_high_ram(machine, &bytes);
    if (!ram || bytes < SONIC_TOKENS + 2)
        return false;
    if (super_sonic) {
        if (frame == 4050) {
            /* The driver menu has closed and course confirmation is next. */
            ram[SELECTED_RACER + 3] = 9;
            printf("QA selected Super Sonic before course confirmation at frame=%" PRIu64 "\n", frame);
        }
        return false;
    }
    uint8_t *player = ram + RACERS;
    if (strcmp(scenario, "tag") == 0)
        return tag_opponents(player, frame);
    const bool rival = strcmp(scenario, "rival") == 0;
    const bool ending = strcmp(scenario, "ending") == 0;
    const unsigned lap = read_word(player + LAP);
    const unsigned timer = read_word(player + TIMER);
    if (finished_at) {
        const uint64_t elapsed = frame - finished_at;
        if (ending) {
            leave_radiant_results(machine, elapsed);
            return false;
        }
        if (!rival || rival_round)
            return elapsed >= 720;
        uint16_t backgrounds;
        saturn_machine_peek_vdp2_register(machine, 0x020, &backgrounds);
        if (elapsed >= 180 && (backgrounds & 0x10) && timer >= 60 && timer < 120 && lap == 0) {
            copy_pose(player, finish_pose);
            start_final_lap(player);
            finish_cursor = 1;
            rival_round = true;
            finished_at = 0;
            saturn_machine_set_digital_pad(machine, 1, true, SATURN_PAD_B);
            printf("QA moved to the rival finish approach at frame=%" PRIu64 "\n", frame);
        }
        return false;
    }
    if (rival && !rival_round && assisted) {
        ram[SONIC_TOKENS] = 0;
        ram[SONIC_TOKENS + 1] = 5;
    }
    if (assisted && lap == 3) {
        printf("QA guest %sfinish frame=%" PRIu64 " placement=%u\n", rival_round ? "rival " : "",
               frame, read_word(player + PLACEMENT));
        finished_at = frame;
    }
    if (assisted) {
        if (!finished_at && finish_cursor <= APPROACH) {
            /* Replay the observed approach. The game still decides whether
               each successive position crosses the line. */
            memcpy(player, finish_path[finish_cursor++], sizeof(finish_path[0]));
        }
        saturn_machine_set_digital_pad(machine, 1, true, finished_at ? 0 : SATURN_PAD_B);
        return false;
    }
    if (timer < 120 || lap > 1)
        return false;

    const unsigned slot = history % APPROACH;
    const bool follow = !ending && history >= APPROACH && timer >= 360 &&
                        frame - last_relocation >= 360 && lap == 0;
    for (unsigned i = 0; i < OPPONENTS; ++i) {
        const uint8_t *racer = player + RACER_SIZE * (i + 1);
        const unsigned current_lap = read_word(racer + LAP);
        if (history >= APPROACH && last_lap[i] == 0 && current_lap == 1 && !assisted) {
            memcpy(finish_pose, poses[slot][i], sizeof(finish_pose));
            copy_pose(player, finish_pose);
            for (unsigned n = 0; n < APPROACH; ++n)
                memcpy(finish_path[n], poses[(slot + n) % APPROACH][i], sizeof(finish_path[n]));
            memcpy(finish_path[APPROACH], racer, sizeof(finish_path[0]));
            finish_cursor = 1;
            start_final_lap(player);
            assisted = true;
            saturn_machine_set_digital_pad(machine, 1, true, SATURN_PAD_B);
            printf("QA moved to the final approach at frame=%" PRIu64 " using racer=%u\n", frame, i + 1);
        } else if (follow && i == 0 && current_lap == 0 &&
                   memcmp(player, poses[slot][0], 12) != 0) {
            copy_pose(player, poses[slot][0]);
            last_relocation = frame;
            printf("QA moved along the course at frame=%" PRIu64 " using racer 1\n", frame);
        }
        memcpy(poses[slot][i], racer, POSE_BYTES);
        last_lap[i] = current_lap;
    }
    ++history;
    return false;
}
