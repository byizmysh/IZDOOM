/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <assert.h>
#include <sys/stat.h>

// Include the port to assert engine state without adding a test ABI to the NRO.
#include "../native/game.c"

static void ticks(unsigned count, uint32_t held, int turn)
{
    while (count--) assert(game_tick(held, 0, turn) == GAME_RUNNING);
}

static GameStatus tap(uint32_t key)
{
    GameStatus status = game_tick(0, key, 0);
    if (status == GAME_RUNNING) ticks(1, 0, 0);
    return status;
}

static void select_menu(const menu_t *menu, unsigned item)
{
    assert(currentMenu == menu);
    for (unsigned attempt = 0; itemOn != item && attempt < (unsigned)menu->numitems; ++attempt)
        assert(tap(IZ_DOWN) == GAME_RUNNING);
    assert(itemOn == item);
    assert(tap(IZ_ACCEPT) == GAME_RUNNING);
}

static bool nonzero(const int16_t *samples, size_t count)
{
    for (size_t i = 0; i < count; ++i)
        if (samples[i]) return true;
    return false;
}

static void check_barrel_slide(mobj_t *player, int direction)
{
    const fixed_t start_x = player->x;
    const fixed_t start_y = player->y;
    const fixed_t half = direction * 10 * FRACUNIT;
    mobj_t *barrel = P_SpawnMobj(start_x + direction * 44 * FRACUNIT,
                                start_y + direction * 24 * FRACUNIT, ONFLOORZ, MT_BARREL);
    assert(P_CheckPosition(player, start_x + half, start_y + half));
    assert(!P_CheckPosition(player, start_x + 2 * half, start_y + 2 * half));
    assert(P_CheckPosition(player, start_x + half, start_y + 2 * half));

    player->momx = player->momy = 2 * half;
    P_XYMovement(player);
    assert(player->x == start_x + half);
    assert(player->y == start_y + 2 * half);
    assert(player->momx == 0);

    P_RemoveMobj(barrel);
    P_UnsetThingPosition(player);
    player->x = start_x;
    player->y = start_y;
    player->momx = player->momy = 0;
    P_SetThingPosition(player);
}

static void check_enemy_corpse(mobj_t *player)
{
    const fixed_t start_x = player->x;
    const fixed_t step = 8 * FRACUNIT;
    mobj_t *enemy = P_SpawnMobj(start_x + 42 * FRACUNIT, player->y, ONFLOORZ, MT_TROOP);
    assert(!P_CheckPosition(player, start_x + step, player->y));

    P_DamageMobj(enemy, NULL, NULL, enemy->health);
    assert((enemy->flags & (MF_CORPSE | MF_SOLID)) == (MF_CORPSE | MF_SOLID));
    demoplayback = true;
    assert(!P_CheckPosition(player, start_x + step, player->y));
    demoplayback = false;
    player->momx = step;
    P_XYMovement(player);
    assert(player->x == start_x + step && player->momx == FixedMul(step, FRICTION));

    for (unsigned tic = 0; tic < 40 && (enemy->flags & MF_SOLID); ++tic)
        P_MobjThinker(enemy);
    assert(!(enemy->flags & MF_SOLID));
    assert(P_CheckPosition(player, enemy->x, enemy->y));

    P_RemoveMobj(enemy);
    P_UnsetThingPosition(player);
    player->x = start_x;
    player->momx = player->momy = 0;
    P_SetThingPosition(player);
}

static void check_objects_in_start_room(mobj_t *player)
{
    const fixed_t spawn_y = player->y;
    // The center of the E1M1 start room has space on both sides of the player.
    P_UnsetThingPosition(player);
    player->y += 96 * FRACUNIT;
    P_SetThingPosition(player);
    check_barrel_slide(player, 1);
    check_barrel_slide(player, -1);
    check_enemy_corpse(player);
    P_UnsetThingPosition(player);
    player->y = spawn_y;
    P_SetThingPosition(player);
}

static void check_diagonal_slide(mobj_t *player)
{
    vertex_t anchor = {.x = player->x, .y = player->y + FRACUNIT};
    line_t diagonal = {.v1 = &anchor, .dx = FRACUNIT, .dy = FRACUNIT, .slopetype = ST_POSITIVE};
    slidemo = player;
    tmxmove = 8 * FRACUNIT;
    tmymove = 4 * FRACUNIT;
    P_HitSlideLine(&diagonal);
    assert(abs(tmxmove - 6 * FRACUNIT) < FRACUNIT / 32);
    assert(abs(tmymove - 6 * FRACUNIT) < FRACUNIT / 32);
}

static void check_impassable_wall(mobj_t *player)
{
    // The E1M1 walkway has an impassable railing between sectors of equal height.
    line_t railing = lines[299];
    assert((railing.flags & (ML_TWOSIDED | ML_BLOCKING)) == (ML_TWOSIDED | ML_BLOCKING));
    assert(railing.frontsector->floorheight == railing.backsector->floorheight);
    slidemo = player;
    bestslidefrac = FRACUNIT + 1;
    bestslideline = NULL;
    intercept_t hit = {.frac = FRACUNIT / 2, .isaline = true, .d.line = &railing};
    assert(!PTR_SlideTraverse(&hit));
    assert(bestslideline == &railing && bestslidefrac == hit.frac);
    railing.flags &= ~ML_BLOCKING;
    assert(PTR_SlideTraverse(&hit));
    bestslideline = NULL;
}

static void check_stick_commands(player_t *player)
{
    assert(game_tick_stick(0, 0, 2500, 4000, 4000) == GAME_RUNNING);
    assert(!player->cmd.forwardmove && !player->cmd.sidemove && !player->cmd.angleturn);
    assert(game_tick_stick(0, 0, 0, 16500, 0) == GAME_RUNNING);
    int half = player->cmd.forwardmove;
    assert(game_tick_stick(0, 0, 0, INT16_MAX, 0) == GAME_RUNNING);
    int full = player->cmd.forwardmove;
    assert(half > 0 && half < full && full == forwardmove[0] * 4 / 5);

    assert(game_tick_stick(0, 0, INT16_MIN, INT16_MIN, INT16_MAX) == GAME_RUNNING);
    int forward = player->cmd.forwardmove;
    int side = player->cmd.sidemove;
    assert(forward < 0 && side < 0 && player->cmd.angleturn < 0);
    assert(forward * forward + side * side <= full * full);

    assert(game_tick_stick(IZ_UP, 0, INT16_MAX, INT16_MIN, 0) == GAME_RUNNING);
    assert(player->cmd.forwardmove == forwardmove[0] && !player->cmd.sidemove);
    assert(game_tick_stick(IZ_RUN, 0, 0, INT16_MAX, 0) == GAME_RUNNING);
    assert(player->cmd.forwardmove == forwardmove[1] * 4 / 5);
    assert(game_tick(0, 0, 0) == GAME_RUNNING);
    assert(!player->cmd.forwardmove && !player->cmd.sidemove);
}

static void reset_test_position(mobj_t *actor, int x, int y, angle_t angle)
{
    P_UnsetThingPosition(actor);
    actor->x = x * FRACUNIT;
    actor->y = y * FRACUNIT;
    actor->angle = angle;
    actor->momx = actor->momy = actor->momz = 0;
    P_SetThingPosition(actor);
    actor->z = actor->floorz = actor->subsector->sector->floorheight;
    actor->ceilingz = actor->subsector->sector->ceilingheight;
}

static void check_run_modifier(player_t *player)
{
    mobj_t *actor = player->mo;
    for (int automatic = 0; automatic <= 1; ++automatic) {
        always_run = automatic;
        reset_test_position(actor, 1056, -3520, 0);
        assert(game_tick(IZ_RUN, IZ_RUN, 0) == GAME_RUNNING);
        assert(!player->cmd.forwardmove && !player->cmd.sidemove && !player->cmd.angleturn);
        assert(!actor->momx && !actor->momy);

        for (int analog = 0; analog <= 1; ++analog) {
            reset_test_position(actor, 1056, -3520, 0);
            int walk = analog ? 20 : 25;
            int run = analog ? 40 : 50;
            int y = analog ? INT16_MAX : 0;
            uint32_t movement = analog ? 0 : IZ_UP;
            assert(game_tick_stick(movement, IZ_RUN, 0, y, 0) == GAME_RUNNING);
            assert(player->cmd.forwardmove == (automatic ? run : walk));
            assert(!player->cmd.sidemove);

            assert(game_tick_stick(movement | IZ_RUN, IZ_RUN, 0, y, 0) == GAME_RUNNING);
            assert(player->cmd.forwardmove == (automatic ? walk : run));
            assert(!player->cmd.sidemove);

            assert(game_tick_stick(movement, 0, 0, y, 0) == GAME_RUNNING);
            assert(player->cmd.forwardmove == (automatic ? run : walk));
            assert(!player->cmd.sidemove);
        }
    }
    always_run = 0;
}

static void check_backward_motion(player_t *player)
{
    mobj_t *actor = player->mo;
    for (unsigned direction = 0; direction < 8; ++direction) {
        angle_t angle = ANG45 * direction;
        unsigned fine = angle >> ANGLETOFINESHIFT;
        for (int running = 0; running <= 1; ++running) {
            uint32_t modifier = running ? IZ_RUN : 0;
            fixed_t limit = FRACUNIT * (running + 1);
            for (int analog = 0; analog <= 1; ++analog) {
                reset_test_position(actor, 1056, -3520, angle);
                fixed_t x = actor->x, y = actor->y;
                GameStatus result = analog ? game_tick_stick(modifier, 0, 0, INT16_MIN, 0)
                    : game_tick(IZ_DOWN | modifier, 0, 0);
                assert(result == GAME_RUNNING);
                assert(player->cmd.forwardmove == (analog ? -20 : -25) * (running + 1));
                fixed_t dx = actor->x - x, dy = actor->y - y;
                assert(FixedMul(dx, finecosine[fine]) + FixedMul(dy, finesine[fine]) < 0);
                assert((int64_t)dx * dx + (int64_t)dy * dy < (int64_t)limit * limit);
            }
        }
    }

    reset_test_position(actor, 1056, -3520, 0);
    ticks(4, IZ_UP, 0);
    fixed_t previous = actor->momx;
    for (unsigned i = 0; i < 10; ++i) {
        assert(game_tick(IZ_DOWN, 0, 0) == GAME_RUNNING);
        assert(actor->momx < previous);
        previous = actor->momx;
    }
    assert(actor->momx < 0);
}

static void check_angled_map_walls(mobj_t *actor)
{
    // The E1M1 entrance has a pair of solid walls angled in opposite directions.
    for (int direction = -1; direction <= 1; direction += 2) {
        reset_test_position(actor, 1056 + direction * 121, -3600, 0);
        fixed_t x = actor->x, y = actor->y;
        fixed_t travel = 22 * FRACUNIT;
        assert(P_CheckPosition(actor, x, y));
        assert(!P_CheckPosition(actor, x + direction * travel, y));
        actor->momx = direction * travel;
        P_XYMovement(actor);
        fixed_t dx = actor->x - x, dy = actor->y - y;
        assert(dy != 0 && P_CheckPosition(actor, actor->x, actor->y));
        assert((int64_t)dx * dx + (int64_t)dy * dy <= (int64_t)travel * travel);
    }
}

static void toggle_aspect_in_main_menu(void)
{
    assert(tap(IZ_MENU) == GAME_RUNNING);
    select_menu(&MainDef, display_aspect);
    assert(currentMenu == &MainDef && itemOn == display_aspect);
    assert(tap(IZ_MENU) == GAME_RUNNING && !menuactive);
}

static bool frame_has_wide_sides(void)
{
    enum { SIDE_WIDTH = (IZ_GAME_WIDE_WIDTH - IZ_GAME_WIDTH) / 2 };
    const uint8_t *frame = game_frame();
    for (unsigned y = 0; y < IZ_GAME_HEIGHT; ++y) {
        for (unsigned x = 0; x < SIDE_WIDTH; ++x) {
            const uint8_t *left = frame + (y * IZ_GAME_WIDE_WIDTH + x) * 4;
            const uint8_t *right = frame + (y * IZ_GAME_WIDE_WIDTH + IZ_GAME_WIDE_WIDTH - 1 - x) * 4;
            if (left[0] || left[1] || left[2] || right[0] || right[1] || right[2])
                return true;
        }
    }
    return false;
}

static void check_wide_pixel(const uint8_t *frame, int x, int y, const uint8_t *source)
{
    int index = y * IZ_GAME_WIDE_WIDTH + x;
    uint32_t color;
    memcpy(&color, frame + 4 * index, sizeof(color));
    const uint8_t *shade = menuactive ? colormaps + MENU_SHADE * 256 : NULL;
    assert(color == frame_color(shade ? shade[source[index]] : source[index]));
}

static void check_wide_viewport(void)
{
    const uint8_t *frame = game_frame();
    int middle = viewwindowy + viewheight / 2;
    for (int x = 0; x < IZ_GAME_WIDE_WIDTH; ++x) {
        int right = IZ_GAME_WIDE_WIDTH - viewwindowx;
        const uint8_t *source = x >= viewwindowx && x < right ? iz_wide_view : iz_wide_back;
        check_wide_pixel(frame, x, middle, source);
    }
    if (viewwindowy > 0) {
        for (int x = 0; x < IZ_GAME_WIDE_WIDTH; ++x)
            check_wide_pixel(frame, x, viewwindowy - 1, iz_wide_back);
    }
    int y = IZ_GAME_HEIGHT - SBARHEIGHT + 8;
    const uint8_t *lower = viewheight < IZ_GAME_HEIGHT ? iz_wide_back : iz_wide_view;
    check_wide_pixel(frame, 0, y, lower);
    check_wide_pixel(frame, IZ_GAME_WIDE_WIDTH - 1, y, lower);
}

static void check_crosshair(void)
{
    ticks(1, 0, 0);
    int width = game_frame_width();
    int center = (viewwindowy + viewheight / 2) * width + width / 2;
    const uint8_t *indexed = iz_widescreen ? iz_wide_frame : screens[0];
    assert(indexed[center - 3] == 4 && indexed[center + 3] == 4);
    assert(indexed[center - 3 * width] == 4 && indexed[center + 3 * width] == 4);
}

static void check_wide_wipe(int map)
{
    uint8_t previous[IZ_GAME_WIDE_WIDTH * IZ_GAME_HEIGHT];
    memcpy(previous, iz_wide_frame, sizeof(previous));
    G_DeferedInitNew(sk_easy, 1, map);
    ticks(1, 0, 0);
    assert(is_wiping_screen && gamemap == map);
    assert(memcmp(iz_wide_frame, previous, sizeof(previous)) == 0);
    bool partial_left = false, partial_right = false;
    for (int step = 0; step < 60 && is_wiping_screen; ++step) {
        ticks(1, 0, 0);
        unsigned matched_left = 0, matched_right = 0;
        const unsigned side_size = IZ_GAME_SIDE_WIDTH * IZ_GAME_HEIGHT;
        for (int row = 0; row < IZ_GAME_HEIGHT; ++row) {
            for (int x = 0; x < IZ_GAME_SIDE_WIDTH; ++x) {
                int left = row * IZ_GAME_WIDE_WIDTH + x;
                int right = (row + 1) * IZ_GAME_WIDE_WIDTH - 1 - x;
                matched_left += iz_wide_frame[left] == previous[left];
                matched_right += iz_wide_frame[right] == previous[right];
            }
        }
        partial_left |= matched_left > 0 && matched_left < side_size;
        partial_right |= matched_right > 0 && matched_right < side_size;
    }
    assert(partial_left && partial_right && !is_wiping_screen);
}

static void check_aspect_ratio(void)
{
    assert(game_frame_width() == IZ_GAME_WIDTH);
    int classic_width = viewwidth;
    angle_t classic_clip = clipangle;
    angle_t reference = xtoviewangle[centerx + 32];
    fixed_t focal = projection, weapon_scale = pspritescale;
    crosshair = 1;
    check_crosshair();
    crosshair = 0;
    toggle_aspect_in_main_menu();
    assert(game_frame_width() == IZ_GAME_WIDE_WIDTH && viewwidth > classic_width);
    assert(clipangle > classic_clip && xtoviewangle[centerx + 32] == reference);
    assert(projection == focal && pspritescale == weapon_scale && frame_has_wide_sides());
    assert(tap(IZ_MAP) == GAME_RUNNING && automapactive && f_w == IZ_GAME_WIDE_WIDTH);
    fixed_t map_scale = scale_mtof;
    toggle_aspect_in_main_menu();
    assert(automapactive && f_w == IZ_GAME_WIDTH && scale_mtof == map_scale);
    toggle_aspect_in_main_menu();
    assert(automapactive && f_w == IZ_GAME_WIDE_WIDTH && scale_mtof == map_scale);
    assert(tap(IZ_MAP) == GAME_RUNNING && !automapactive && frame_has_wide_sides());
    for (int detail = 0; detail <= 1; ++detail) {
        for (int blocks = 3; blocks <= 11; ++blocks) {
            R_SetViewSize(blocks, detail);
            ticks(2, 0, 0);
            check_wide_viewport();
            crosshair = 1;
            check_crosshair();
            crosshair = 0;
            ticks(1, 0, 0);
        }
    }
    R_SetViewSize(screenblocks, detailLevel);
    ticks(2, 0, 0);
    assert(tap(IZ_MENU) == GAME_RUNNING && menuactive);
    check_wide_pixel(game_frame(), viewwindowx, viewwindowy + 3, iz_wide_view);
    select_menu(&MainDef, options);
    assert(currentMenu == &OptionsDef && OptionsDef.numitems == opt_end);
    assert(tap(IZ_BACK) == GAME_RUNNING && currentMenu == &MainDef);
    select_menu(&MainDef, readthis);
    assert(inhelpscreens && !frame_has_wide_sides());
    assert(tap(IZ_MENU) == GAME_RUNNING && !menuactive);
    check_wide_viewport();
    toggle_aspect_in_main_menu();
    assert(game_frame_width() == IZ_GAME_WIDTH && viewwidth == classic_width && clipangle == classic_clip);
    toggle_aspect_in_main_menu();
    assert(game_frame_width() == IZ_GAME_WIDE_WIDTH);
    puts("Display: all viewport sizes, centered crosshair, wide automap and main-menu toggle passed.");
}

int main(int argc, char **argv)
{
    assert(argc == 3 || (argc == 4 && !strcmp(argv[3], "reload")));
    setbuf(stdout, NULL);
    assert(game_start(argv[1], argv[2]) == GAME_RUNNING);
    ticks(36, 0, 0);
    const uint8_t *frame = game_frame();
    bool has_color = false;
    for (unsigned i = 0; i < IZ_GAME_WIDTH * IZ_GAME_HEIGHT * 4; i += 4)
        has_color |= (frame[i] | frame[i + 1] | frame[i + 2]) != 0;
    assert(has_color);
    assert(tap(IZ_ACCEPT) == GAME_RUNNING);
    assert(menuactive);
    if (argc == 4) {
        assert(snd_MusicVolume == 7);
        assert(game_frame_width() == IZ_GAME_WIDE_WIDTH);
        select_menu(&MainDef, loadgame);
        select_menu(&LoadDef, 0);
        ticks(40, 0, 0);
        assert(gamestate == GS_LEVEL && gamemap == 1 && !menuactive);
        game_close();
        puts("Native smoke: save, music volume and aspect ratio survived relaunch.");
        return 0;
    }

    select_menu(&MainDef, newgame);
    select_menu(&EpiDef, 0);
    select_menu(&NewDef, 1);
    ticks(40, 0, 0);
    assert(gamestate == GS_LEVEL && !menuactive && gamemap == 1);

    player_t *player = &players[consoleplayer];
    check_impassable_wall(player->mo);
    check_objects_in_start_room(player->mo);
    check_diagonal_slide(player->mo);
    fixed_t x = player->mo->x, y = player->mo->y;
    angle_t angle = player->mo->angle;
    ticks(12, IZ_UP, 0);
    assert(player->mo->x != x || player->mo->y != y);
    ticks(4, 0, 55);
    assert(player->mo->angle != angle);
    assert(tap(IZ_MAP) == GAME_RUNNING && automapactive);
    assert(tap(IZ_MAP) == GAME_RUNNING && !automapactive);
    assert(tap(IZ_PREVIOUS_WEAPON) == GAME_RUNNING);
    assert(player->pendingweapon == wp_fist || player->readyweapon == wp_fist);
    ticks(30, 0, 0);
    assert(tap(IZ_NEXT_WEAPON) == GAME_RUNNING);
    ticks(30, 0, 0);
    assert(player->readyweapon == wp_pistol);

    int16_t samples[960 * 2];
    game_mix(samples, 960);
    assert(music.track == mus_e1m1 && music.position != 0);
    unsigned audible_blocks = 0;
    // 12 minutes of 48 kHz sound through the same mixer called by AudioOut.
    for (unsigned block = 0; block < 12 * 60 * 50; ++block) {
        game_mix(samples, 960);
        audible_blocks += nonzero(samples, sizeof(samples) / sizeof(*samples));
    }
    assert(audible_blocks > 12 * 60 * 45);
    snd_MusicVolume = 0;
    int ammo = player->ammo[am_clip];
    ticks(8, IZ_FIRE, 0);
    assert(player->ammo[am_clip] < ammo);
    bool sound = false;
    for (unsigned block = 0; block < 20; ++block) {
        game_mix(samples, 960);
        sound |= nonzero(samples, sizeof(samples) / sizeof(*samples));
    }
    assert(sound);
    snd_MusicVolume = 8;

    assert(tap(IZ_MENU) == GAME_RUNNING);
    select_menu(&MainDef, savegame);
    select_menu(&SaveDef, 0);
    assert(saveStringEnter && !strcmp(savegamestrings[0], "E1M1"));
    assert(tap(IZ_ACCEPT) == GAME_RUNNING);
    ticks(4, 0, 0);
    char path[544];
    snprintf(path, sizeof(path), "%s/doomsav0.dsg", argv[2]);
    struct stat save;
    assert(stat(path, &save) == 0 && save.st_size > 1024);
    x = player->mo->x;
    y = player->mo->y;
    ticks(12, IZ_UP, 0);
    assert(player->mo->x != x || player->mo->y != y);
    assert(tap(IZ_MENU) == GAME_RUNNING);
    select_menu(&MainDef, loadgame);
    select_menu(&LoadDef, 0);
    ticks(40, 0, 0);
    assert(gamestate == GS_LEVEL && gamemap == 1);
    assert(player->mo->x == x && player->mo->y == y);
    check_stick_commands(player);
    check_run_modifier(player);
    check_backward_motion(player);
    check_angled_map_walls(player->mo);
    check_aspect_ratio();

    check_wide_wipe(2);
    for (int map = 2; map <= 9; ++map) {
        if (gamemap != map)
            G_DeferedInitNew(sk_easy, 1, map);
        ticks(60, 0, 0);
        assert(gamestate == GS_LEVEL && gamemap == map && !is_wiping_screen);
        assert(game_frame_width() == IZ_GAME_WIDE_WIDTH && frame_has_wide_sides());
        game_mix(samples, 960);
        assert(music.track == (unsigned)(mus_e1m1 + map - 1) && music.frames != 0);
    }

    snd_MusicVolume = 7;
    assert(tap(IZ_MENU) == GAME_RUNNING);
    select_menu(&MainDef, quitdoom);
    assert(tap(IZ_BACK) == GAME_RUNNING && !messageToPrint);
    assert(tap(IZ_MENU) == GAME_RUNNING);
    select_menu(&MainDef, quitdoom);
    assert(tap(IZ_ACCEPT) == GAME_EXIT);

    game_close();
    puts("Native smoke: both aspect ratios, all nine maps, movement, menus, automap, weapons, audio, saves and quit passed.");
    return 0;
}
