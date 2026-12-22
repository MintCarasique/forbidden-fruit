/*
 * GLENGINE self-test (D-043 step 2): a user process reaches the GPU. It connects to the services, maps GPU memory,
 * looks at how that memory is mapped, lets the transfer queue fill a surface and checks every pixel with the CPU. It
 * runs once per boot, in the first process that loads the plugin. The same drawing job as the kernel's own
 * (GalaxySSGXTQ.c), now from the outside.
 */
#include "img_defs.h"
#include "services.h"
#include "servicesint.h"
#include "sgxapi.h"
#include "pvr_debug.h"
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include "gx.h"

#define W 64
#define H 64
#define POISON 0xDEADBEEFu

typedef struct {
	PVRSRV_CONNECTION *conn;
	PVRSRV_DEV_DATA dev;
	IMG_HANDLE memctx, tq;
	PVRSRV_CLIENT_MEM_INFO *surf;
} TEST;

static int test_open(TEST *t)
{
	PVRSRV_HEAP_INFO heap[PVRSRV_MAX_CLIENT_HEAPS];
	SGX_TRANSFERCONTEXTCREATE create;
	IMG_HANDLE general = IMG_NULL;
	IMG_UINT32 i, heaps = 0;
	const char *what = "connect";
	PVRSRV_ERROR e = PVRSRVConnect(&t->conn, 0);
	if (e != PVRSRV_OK) goto out;
	what = "find the device";
	for (i = 0; i < t->conn->sClientDevData.ui32NumDevices; i++)
		if (t->conn->sClientDevData.asDevID[i].eDeviceType == PVRSRV_DEVICE_TYPE_SGX) break;
	e = PVRSRV_ERROR_INIT_FAILURE;
	if (i == t->conn->sClientDevData.ui32NumDevices) goto out;
	what = "device data";
	e = PVRSRVAcquireDeviceData(t->conn, t->conn->sClientDevData.asDevID[i].ui32DeviceIndex, &t->dev, PVRSRV_DEVICE_TYPE_SGX);
	if (e != PVRSRV_OK) goto out;
	what = "memory context";
	e = PVRSRVCreateDeviceMemContext(&t->dev, &t->memctx, &heaps, heap);
	if (e != PVRSRV_OK) goto out;
	for (i = 0; i < heaps; i++)
		if (HEAP_IDX(heap[i].ui32HeapID) == SGX_GENERAL_HEAP_ID) general = heap[i].hDevMemHeap;
	what = "surface";
	e = PVRSRVAllocDeviceMem(&t->dev, general, PVRSRV_MEM_READ | PVRSRV_MEM_WRITE, W * H * 4, 4096, &t->surf);
	if (e != PVRSRV_OK) goto out;
	what = "transfer context";
	memset(&create, 0, sizeof(create));
	create.hDevMemContext = t->memctx;
	e = SGXCreateTransferContext(&t->dev, 0, &create, &t->tq);
	if (e != PVRSRV_OK) goto out;
	gx_log("test: connected, %u heaps, surface at %08x for the GPU, %p here", (unsigned) heaps,
	       (unsigned) t->surf->sDevVAddr.uiAddr, t->surf->pvLinAddr);
	return 0;
out:
	gx_log("test: %s failed, error %d", what, (int) e);
	return -1;
}

static void test_close(TEST *t)
{
	PVRSRV_ERROR a = PVRSRV_OK, b = PVRSRV_OK, c = PVRSRV_OK, d = PVRSRV_OK;
	if (t->tq) a = SGXDestroyTransferContext(t->tq, CLEANUP_WITH_POLL);
	if (t->surf) b = PVRSRVFreeDeviceMem(&t->dev, t->surf);
	if (t->memctx) c = PVRSRVDestroyDeviceMemContext(&t->dev, t->memctx);
	if (t->conn) d = PVRSRVDisconnect(t->conn);
	gx_log("test: closed (transfer context %d, surface %d, memory context %d, connection %d)", (int) a, (int) b, (int) c, (int) d);
}

/* is the memory there, and may it be used like memory (unaligned, NEON)? strongly ordered pages would fault */
static int test_memory(TEST *t)
{
	volatile IMG_UINT32 *p = t->surf->pvLinAddr;
	IMG_UINT32 i, bad = 0;
	struct gx_pte pte;
	IMG_BOOL normal;
	for (i = 0; i < W * H; i++) p[i] = i * 0x01010101u;
	for (i = 0; i < W * H; i++) if (p[i] != i * 0x01010101u) bad++;
	pte.addr = (unsigned int) p;
	pte.pte = 0;
	ioctl(gx_fd(), GXIOC_PTE, &pte);
	normal = (pte.pte & 0x1CC) == 0x100; /* small page: TEX 100, C 0, B 0 */
	if (normal) {
		volatile IMG_UINT8 *b = (volatile IMG_UINT8 *) p;
		*(volatile IMG_UINT32 __attribute__((aligned(1))) *) (b + 5) = 0x11223344;
		__asm__ volatile("ldr r0, [%0]\n str r0, [%0]" :: "r"(b + 5) : "r0", "memory");
		if (b[5] != 0x44 || b[8] != 0x11) bad++;
	}
	gx_log("test: memory %s, %u wrong words, page entry %08x = %s", bad ? "FAILED" : "ok", (unsigned) bad, pte.pte,
	       normal ? "normal uncached" : "NOT normal uncached memory");
	return bad || !normal;
}

static int test_fill(TEST *t, int x0, int y0, int x1, int y1, IMG_UINT32 colour)
{
	SGX_QUEUETRANSFER q;
	volatile PVRSRV_SYNC_DATA *s = t->surf->psClientSyncInfo->psSyncData;
	IMG_UINT32 t0, t1;
	PVRSRV_ERROR e;
	memset(&q, 0, sizeof(q));
	q.eType = SGXTQ_FILL;
	q.ui32Flags = SGX_TRANSFER_DISPATCH_DISABLE_SW;
	q.Details.sFill.ui32Colour = colour;
	q.ui32NumDest = 1;
	SGX_TQSURFACE_SET_ADDR(q.asDests[0], t->surf, 0);
	q.asDests[0].ui32Width = W;
	q.asDests[0].ui32Height = H;
	q.asDests[0].i32StrideInBytes = W * 4;
	q.asDests[0].eFormat = PVRSRV_PIXEL_FORMAT_ARGB8888;
	q.asDests[0].eMemLayout = SGXTQ_MEMLAYOUT_OUT_LINEAR;
	q.asDests[0].psSyncInfo = t->surf->psClientSyncInfo;
	SGX_QUEUETRANSFER_NUM_DST_RECTS(q) = 1;
	SGX_QUEUETRANSFER_DST_RECT(q, 0).x0 = x0;
	SGX_QUEUETRANSFER_DST_RECT(q, 0).y0 = y0;
	SGX_QUEUETRANSFER_DST_RECT(q, 0).x1 = x1;
	SGX_QUEUETRANSFER_DST_RECT(q, 0).y1 = y1;
	t0 = PVRSRVClockus();
	e = SGXQueueTransfer(t->tq, &q);
	t1 = PVRSRVClockus();
	if (e != PVRSRV_OK) {
		gx_log("test: SGXQueueTransfer failed, error %d", (int) e);
		return -1;
	}
	while (s->ui32WriteOpsComplete != s->ui32WriteOpsPending) {
		if (PVRSRVClockus() - t1 > 2000000) {
			gx_log("test: fill not finished after 2 s, write ops %u of %u", (unsigned) s->ui32WriteOpsComplete,
			       (unsigned) s->ui32WriteOpsPending);
			return -1;
		}
		usleep(100);
	}
	gx_log("test: fill (%d,%d)-(%d,%d) %08x queued in %u us, finished within %u us", x0, y0, x1, y1, (unsigned) colour,
	       (unsigned) (t1 - t0), (unsigned) (PVRSRVClockus() - t1));
	return 0;
}

static int test_draw(TEST *t)
{
	const IMG_UINT32 A = 0xFF336699u, B = 0x80C0FFEEu;
	volatile IMG_UINT32 *p = t->surf->pvLinAddr;
	IMG_UINT32 i, bad = 0, untouched = 0;
	for (i = 0; i < W * H; i++) p[i] = POISON;
	if (test_fill(t, 0, 0, W, H, A) || test_fill(t, 5, 9, 43, 50, B)) return -1;
	for (i = 0; i < W * H; i++) {
		IMG_UINT32 x = i % W, y = i / W, want = (x >= 5 && x < 43 && y >= 9 && y < 50) ? B : A;
		if (p[i] == POISON) untouched++;
		if (p[i] != want) bad++;
	}
	gx_log("test: GPU fills from a user process %s: %u of %u pixels right, %u untouched", bad ? "FAILED" : "PASSED",
	       (unsigned) (W * H - bad), W * H, (unsigned) untouched);
	return bad != 0;
}

int gx_self_test(int level)
{
	TEST t;
	int bad;
	memset(&t, 0, sizeof(t));
	bad = test_open(&t) || test_memory(&t);
	if (!bad) bad = test_draw(&t);
	test_close(&t);
	if (level & 2) {    /* a process that dies with everything open: the kernel cleans up (it logs what it freed) */
		int pid = fork();
		if (!pid) {
			memset(&t, 0, sizeof(t));
			test_open(&t);
			_exit(0);
		}
		gx_log("test: child %d ends without closing anything", pid);
	}
	return bad;
}
