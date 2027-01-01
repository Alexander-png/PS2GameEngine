#include <kernel.h>
#include <loadfile.h>
#include <sbv_patches.h>
#include <debug.h>
#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>

extern unsigned char driver[], reset[];
extern unsigned int size_driver, size_reset;

static void report(int row, const char *name, int id, int result)
{
    char line[80];
    int n = snprintf(line, sizeof line, "%s id=%d result=%08x\n", name, id, (unsigned)result);
    scr_setXY(16, row);
    scr_printf("%s", line);
    // Only the final readback is authoritative. Some host drivers ignore append.
    int fd = open("host:AUDIO.TXT", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd >= 0) {
        write(fd, line, n);
        close(fd);
    }
}

int main(void)
{
    init_scr();
    scr_setbgcolor(0x302010);
    scr_clear();
    report(10, "Audio reset", 0, 0);
    sbv_patch_enable_lmb();
    int r = -1;
    int id = SifExecModuleBuffer(driver, size_driver, 0, NULL, &r);
    report(13, "FreeSD", id, r);
    r = -1;
    id = SifExecModuleBuffer(reset, size_reset, 0, NULL, &r);
    report(16, "SPU2", id, r);
    scr_setXY(16, 19);
    scr_printf("%s", r == 0x5001 ? "Both cores muted" : "Mute unverified");
    SleepThread();
    return 0;
}
