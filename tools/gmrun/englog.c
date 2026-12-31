/* EE client. Only startup and shutdown may wait for storage. */
#include <kernel.h>
#include <sifrpc.h>
#include <loadfile.h>
#include <string.h>
#include <unistd.h>
#include "ge/io.h"
#include "ge/log.h"
#include "englog.h"

extern unsigned char englog_irx[];
extern unsigned int size_englog_irx;

static SifRpcClientData_t client;
static englog_packet packet __attribute__((aligned(64)));
static int reply[16] __attribute__((aligned(64)));
static volatile int busy;
static int enabled, pending;
static unsigned last_flush, completed, errors, overflows;

static void complete(void *unused)
{
    (void)unused;
    busy = 0;
}

/* The interrupt handler only signals completion. Consume the DMA result
   through the uncached alias before reusing either transfer buffer. */
static void reap(void)
{
    if (!pending || busy) return;
    int result = *(volatile int *)UNCACHED_SEG(reply);
    pending = 0;
    if (result == packet.length) completed++;
    else {
        errors++;
        ge_log("englog: append returned %d for %d bytes", result, packet.length);
    }
}

static int submit(const char *data, int length)
{
    if (busy || pending || length > ENGLOG_CAPACITY) return -1;
    memcpy(packet.data, data, length);
    packet.length = length;
    int bytes = sizeof(packet) - sizeof(packet.data) + length;
    busy = 1;
    if (SifCallRpc(&client, ENGLOG_APPEND, SIF_RPC_M_NOWAIT, &packet, bytes,
                   reply, sizeof(reply), complete, NULL) < 0) {
        busy = 0;
        return -1; /* No request queued. Keep the active buffer for retry. */
    }
    pending = 1;
    return 0;
}

void englog_start(void)
{
    if (strcmp(ge_io_source(), "hdd")) return;
    const char *name = ge_log_name();
    int status = -1;
    /* gmrun_audio_init has already enabled load-module-buffer support. */
    int id = SifExecModuleBuffer(englog_irx, size_englog_irx, 0, NULL, &status);
    if (id >= 0 && status == 0) {
        for (int i = 0; i < 50; i++) {
            if (SifBindRpc(&client, ENGLOG_RPC, 0) >= 0 && client.server) break;
            usleep(10000);
        }
    }
    if (!client.server || strncmp(name, "logs/", 5) || strlen(name + 5) >= sizeof(packet.filename)) {
        ge_log("englog: unavailable id=%d status=%d, exit-only logging", id, status);
        ge_log_save();
        return;
    }
    strcpy(packet.filename, name + 5);
    ge_log("englog: async id=%d buffer=2x%d", id, ENGLOG_CAPACITY);
    /* Reserve the file and create logs/ with the usual startup write. */
    enabled = ge_log_drain(NULL) == 0;
    if (!enabled) ge_log("englog: startup write failed, exit-only logging");
    last_flush = ge_time_ms();
}

void englog_poll(unsigned now)
{
    if (!enabled || busy) return;
    reap();
    int n = ge_log_size();
    if (!n || (n < ENGLOG_CAPACITY * 3 / 4 && now - last_flush < 5000)) return;
    int full = ge_log_truncated();
    if (ge_log_drain(submit) == 0) {
        overflows += full;
        last_flush = now;
    }
}

static int wait_for_reply(void)
{
    for (int i = 0; busy && i < 5000; i++) usleep(1000);
    if (busy) return -1;
    reap();
    return 0;
}

int englog_finish(void)
{
    if (!enabled) {
        ge_log_save();
        return 0;
    }
    if (wait_for_reply() < 0) return -1;
    ge_log("englog: completed=%u errors=%u overflows=%u", completed, errors,
           overflows + ge_log_truncated());
    /* SIF may briefly have no free packet. Retry only on shutdown and
       only when nothing was submitted, never replay a partial append. */
    for (int i = 0; i < 50; i++) {
        if (ge_log_drain(submit) == 0) return wait_for_reply();
        usleep(1000);
    }
    return 0;
}
