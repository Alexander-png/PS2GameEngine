/* Undertale 1.0u3 profiling build only. Seed the game's own checkpoint
 * reader once. Further writes, including scripted restarts, stay in RAM. */
static void flowey_select(ge_pack_t *pack)
{
    ge_gfx_set_view(320, 240);
    ge_gfx_frame_begin(0x80000000u);
    gml_draw_debug(18, 60, "OMEGA FLOWEY PROFILE");
    gml_draw_debug(18, 92, "L1  FULL BATTLE");
    gml_draw_debug(18, 110, "R1  BEFORE YELLOW SOUL");
    gml_draw_debug(18, 136, "REPLAYS SAVE IN RAM");
    gml_draw_debug(18, 160, "WAIT 5S  NORMAL SAVE");
    ge_gfx_frame_end();
    ge_pack_frame_end(pack);

    unsigned start = ge_time_ms();
    while (ge_time_ms() - start < 5000) {
        unsigned choice = ge_input_poll() & (GE_BTN_L1 | GE_BTN_R1);
        if (choice == GE_BTN_L1 || choice == GE_BTN_R1) {
            int phase = choice == GE_BTN_L1 ? 1 : 6;
            char ini[64];
            int len = snprintf(ini, sizeof ini, "[FFFFF]\r\nF=\"1\"\r\nP=\"%d\"\r\n", phase);
            replay_only = 1;
            fs_write("undertale.ini", ini, len);
            ge_log("Flowey replay phase %d, RAM saves only", phase);
            return;
        }
        graph_wait_vsync();
    }
    ge_log("Flowey profile: normal saves");
}
