#include "saturnllr/machine.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

/* MK-81800 V1.000 race state. This file is linked only into the QA runner. */
enum {
    RACERS = 0xb3d8, RACER_SIZE = 0x1d0, TIMER = 0x52, PLACEMENT = 0x5c,
    LAP = 0x5e, OPPONENTS = 4, APPROACH = 48, POSE_BYTES = 0x68,
    SONIC_TOKENS = 0xbd5e,
};

static unsigned read_word(const uint8_t *p)
{
    return (unsigned)p[0] << 8 | p[1];
}

static void force_first_place(uint8_t *player)
{
    player[PLACEMENT] = 0;
    player[PLACEMENT + 1] = 1;
    player[LAP] = 0;
    player[LAP + 1] = 3;
}

static void copy_pose(uint8_t *player, const uint8_t *pose)
{
    memcpy(player, pose, 0x18);               /* Position and heading. */
    memcpy(player + 0x20, pose + 0x20, 0x30); /* Previous pose and momentum. */
    memcpy(player + 0x60, pose + 0x60, 8);   /* Course segment. */
}

static bool tag_opponents(const uint8_t *player, uint64_t frame)
{
    static uint64_t last_tag_attempt;
    static unsigned opponent = 1;
    if (opponent > OPPONENTS)
        return frame - last_tag_attempt >= 420;
    if (read_word(player + TIMER) >= 300 && frame - last_tag_attempt >= 90) {
        const uint8_t *target = player + RACER_SIZE * opponent;
        copy_pose((uint8_t *)player, target);
        printf("QA moved alongside tag target %u at frame=%" PRIu64 "\n", opponent, frame);
        ++opponent;
        last_tag_attempt = frame;
    }
    return false;
}

static bool force_rival_results(SaturnMachine *machine, uint8_t *ram, uint64_t frame)
{
    static uint64_t qualifying_race, rival_race;
    uint16_t backgrounds;
    saturn_machine_peek_vdp2_register(machine, 0x020, &backgrounds);
    const bool on_track = (backgrounds & 0x10) != 0;
    uint8_t *player = ram + RACERS;
    const unsigned timer = read_word(player + TIMER);

    if (!qualifying_race && on_track && timer >= 180 && timer < 240 && read_word(player + LAP) == 0) {
        qualifying_race = frame;
        printf("QA forced five tokens and a qualifying result at frame=%" PRIu64 "\n", frame);
    } else if (qualifying_race && !rival_race && frame - qualifying_race >= 120 &&
               on_track && timer >= 60 && timer < 120 && read_word(player + LAP) == 0) {
        rival_race = frame;
        printf("QA forced the rival result at frame=%" PRIu64 "\n", frame);
    }
    const bool force_qualifier = qualifying_race && frame - qualifying_race < 12;
    const bool force_rival = rival_race && frame - rival_race < 12;
    if (force_qualifier && on_track) {
        ram[SONIC_TOKENS] = 0;
        ram[SONIC_TOKENS + 1] = 5;
    }
    if ((force_qualifier || force_rival) && on_track)
        force_first_place(player);
    if (qualifying_race && !rival_race && frame - qualifying_race > 180) {
        const bool confirm = !on_track && (frame - qualifying_race) % 120 < 10;
        saturn_machine_set_digital_pad(machine, 1, true, confirm ? SATURN_PAD_A : 0);
    }
    return rival_race && frame - rival_race >= 900;
}

static bool visit_ending(SaturnMachine *machine, uint8_t *player, uint64_t frame)
{
    static uint64_t finish;
    uint16_t backgrounds;
    saturn_machine_peek_vdp2_register(machine, 0x020, &backgrounds);
    const unsigned timer = read_word(player + TIMER);
    if (!finish && (backgrounds & 0x10) && timer >= 180 && timer < 240) {
        finish = frame;
        printf("QA forced the result preceding the ending at frame=%" PRIu64 "\n", frame);
    }
    if (!finish)
        return false;
    const uint64_t elapsed = frame - finish;
    if (elapsed < 12 && (backgrounds & 0x10))
        force_first_place(player);
    uint16_t buttons = 0;
    if ((elapsed >= 750 && elapsed < 762) || (elapsed >= 812 && elapsed < 824))
        buttons = SATURN_PAD_RIGHT;
    if (elapsed >= 900 && elapsed < 912)
        buttons = SATURN_PAD_A;
    if (elapsed >= 750)
        saturn_machine_set_digital_pad(machine, 1, true, buttons);
    return elapsed >= 2900;
}

bool saturn_title_qa_finished(SaturnMachine *machine, const char *scenario)
{
    static uint8_t poses[APPROACH][OPPONENTS][POSE_BYTES];
    static uint8_t finish_path[APPROACH + 1][12];
    static unsigned last_lap[OPPONENTS];
    static unsigned history, finish_cursor;
    static bool assisted;
    static uint64_t finished_at, last_relocation;

    const uint64_t frame = saturn_machine_frame_count(machine);
    if (finished_at)
        return frame - finished_at >= 720;
    if (frame < 4100)
        return false;

    size_t bytes;
    const uint8_t *ram = saturn_machine_high_ram(machine, &bytes);
    if (!ram || bytes < RACERS + (OPPONENTS + 1) * RACER_SIZE)
        return false;
    const uint8_t *player = ram + RACERS;
    if (strcmp(scenario, "tag") == 0)
        return tag_opponents(player, frame);
    if (strcmp(scenario, "rival") == 0)
        return force_rival_results(machine, (uint8_t *)ram, frame);
    if (strcmp(scenario, "ending") == 0)
        return visit_ending(machine, (uint8_t *)player, frame);
    const unsigned lap = read_word(player + LAP);
    const unsigned timer = read_word(player + TIMER);
    if (assisted && lap == 3) {
        printf("QA guest finish frame=%" PRIu64 " placement=%u\n", frame, read_word(player + PLACEMENT));
        finished_at = frame;
    }
    if (assisted) {
        if (!finished_at && finish_cursor <= APPROACH) {
            /* Replay the observed approach. The game still decides whether
               each successive position crosses the line. */
            memcpy((uint8_t *)player, finish_path[finish_cursor++], sizeof(finish_path[0]));
        }
        saturn_machine_set_digital_pad(machine, 1, true, finished_at ? 0 : SATURN_PAD_B);
        return false;
    }
    if (timer < 120 || lap > 1)
        return false;

    const unsigned slot = history % APPROACH;
    const bool follow = history >= APPROACH && timer >= 360 && frame - last_relocation >= 360 && lap == 0;
    for (unsigned i = 0; i < OPPONENTS; ++i) {
        const uint8_t *racer = player + RACER_SIZE * (i + 1);
        const unsigned current_lap = read_word(racer + LAP);
        if (history >= APPROACH && last_lap[i] == 0 && current_lap == 1 && !assisted) {
            uint8_t *destination = (uint8_t *)player;
            copy_pose(destination, poses[slot][i]);
            for (unsigned n = 0; n < APPROACH; ++n)
                memcpy(finish_path[n], poses[(slot + n) % APPROACH][i], sizeof(finish_path[n]));
            memcpy(finish_path[APPROACH], racer, sizeof(finish_path[0]));
            finish_cursor = 1;
            destination[LAP] = 0;
            destination[LAP + 1] = 2;
            assisted = true;
            saturn_machine_set_digital_pad(machine, 1, true, SATURN_PAD_B);
            printf("QA moved to the final approach at frame=%" PRIu64 " using racer=%u\n", frame, i + 1);
        } else if (follow && i == 0 && current_lap == 0 &&
                   memcmp(player, poses[slot][0], 12) != 0) {
            copy_pose((uint8_t *)player, poses[slot][0]);
            last_relocation = frame;
            printf("QA moved along the course at frame=%" PRIu64 " using racer 1\n", frame);
        }
        memcpy(poses[slot][i], racer, POSE_BYTES);
        last_lap[i] = current_lap;
    }
    ++history;
    return false;
}
