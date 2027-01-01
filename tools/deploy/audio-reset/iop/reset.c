#include <types.h>
#include <irx.h>
#include <loadcore.h>
#include <libsd.h>
IRX_ID("resetspu", 1, 0);
int _start(int argc, char **argv)
{
    /* Keep the low bits for loadcore. 0x5001 means init and both readbacks passed. */
    int c, status = 0x5000;
    (void)argc;
    (void)argv;
    if (sceSdInit(0) < 0) status |= 4;
    for (c = 0; c < 2; ++c) {
        sceSdSetSwitch(c | SD_SWITCH_KOFF, 0xffffff);
        sceSdSetParam(c | SD_PARAM_MVOLL, 0);
        sceSdSetParam(c | SD_PARAM_MVOLR, 0);
        sceSdSetParam(c | SD_PARAM_MMIX, 0);
        if (sceSdGetParam(c | SD_PARAM_MVOLL) || sceSdGetParam(c | SD_PARAM_MVOLR)
            || sceSdGetParam(c | SD_PARAM_MMIX)) status |= 8 << c;
    }
    return status | MODULE_NO_RESIDENT_END;
}
