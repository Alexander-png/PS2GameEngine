#include "irx_imports.h"
#include "../englog.h"

IRX_ID("englog", 1, 0);

static SifRpcDataQueue_t queue;
static SifRpcServerData_t server;
static englog_packet request __attribute__((aligned(64)));
static int reply[16] __attribute__((aligned(64)));

static int append(englog_packet *p, int size)
{
    char path[96] = "pfs0:/current/logs/";
    int prefix = sizeof("pfs0:/current/logs/") - 1;
    int header = sizeof(*p) - sizeof(p->data);
    if (size < header || p->length <= 0 || p->length > ENGLOG_CAPACITY ||
        size < header + p->length) return -1;

    int i;
    for (i = 0; i < (int)sizeof(p->filename) && p->filename[i]; i++) {
        char c = p->filename[i];
        if (c == '/' || c == ':' || c == '\\') return -1;
        path[prefix + i] = c;
    }
    if (!i || i == (int)sizeof(p->filename)) return -1;
    path[prefix + i] = 0;

    /* Only append to a file reserved by the EE. Close after each chunk so
       the upload tool can recover completed writes after a reset. */
    int fd = iomanX_open(path, O_WRONLY | O_APPEND, 0);
    if (fd < 0) return fd;
    int written = 0;
    while (written < p->length) {
        int n = iomanX_write(fd, p->data + written, p->length - written);
        if (n <= 0) break;
        written += n;
    }
    int rc = iomanX_close(fd);
    return rc < 0 ? rc : written;
}

static void *dispatch(int cmd, void *data, int size)
{
    reply[0] = cmd == ENGLOG_APPEND ? append(data, size) : -1;
    return reply;
}

static void run(void *arg)
{
    (void)arg;
    sceSifInitRpc(0);
    sceSifSetRpcQueue(&queue, GetThreadId());
    sceSifRegisterRpc(&server, ENGLOG_RPC, dispatch, &request, NULL, NULL, &queue);
    sceSifRpcLoop(&queue);
}

int _start(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    /* Lower priority than engsnd's RPC (30) and streaming (36) threads. */
    iop_thread_t t = {.attr = TH_C, .thread = run, .priority = 48, .stacksize = 0x2000};
    int id = CreateThread(&t);
    if (id <= 0) return 1;
    if (StartThread(id, NULL) < 0) {
        DeleteThread(id);
        return 1;
    }
    return 0;
}
