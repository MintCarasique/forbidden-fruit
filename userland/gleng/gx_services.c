/*
 * GLENGINE: the operating system layer under IMG's client services (srvclient) for iOS, in place of the DDK's
 * services4/srvclient/env/linux (osfunc_um.c, osfunc_mutex.c, pvr_bridge_u.c, pvr_mmap.c, pvr_apphint.c, pvr_debug.c).
 * The bridge to the kernel is /dev/gx (patch 0093). See docs/hw/gpu-gles.md.
 */
#include "img_defs.h"
#include "services.h"
#include "pvr_bridge.h"
#include "pvr_bridge_client.h"
#include "pvr_debug.h"
#include "pvrmmap.h"
#include "osfunc_client.h"
#include "graphics_buffer_interface_base.h"
#include "sgxapi.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <pthread.h>
#include <sys/time.h>
#include "gx.h"

/* ---------------------------------------------------------------- log and debug output */
int gx_fd(void)
{
	static int fd = -1;
	if (fd < 0) {
		int n = open("/dev/gx", O_RDWR);
		if (n >= 0) fcntl(n, F_SETFD, FD_CLOEXEC);
		if (n >= 0 && !__sync_bool_compare_and_swap(&fd, -1, n)) close(n);
	}
	return fd;
}

static void gx_vlog(const char *prefix, const char *fmt, va_list ap)
{
	char s[200];
	int n = snprintf(s, sizeof(s), "%s", prefix), e = errno;
	if (n < 0 || n >= (int) sizeof(s)) n = 0;
	n += vsnprintf(s + n, sizeof(s) - n, fmt, ap);
	if (gx_fd() >= 0) write(gx_fd(), s, n < (int) sizeof(s) ? n : (int) sizeof(s) - 1);
	errno = e;
}

void gx_log(const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	gx_vlog("", fmt, ap);
	va_end(ap);
}

IMG_EXPORT IMG_VOID PVRSRVDebugPrintf(IMG_UINT32 ui32DebugLevel, const IMG_CHAR *pszFileName, IMG_UINT32 ui32Line,
                                      const IMG_CHAR *pszFormat, ...)
{
	const IMG_CHAR *base = strrchr(pszFileName, '/');
	char prefix[80];
	va_list ap;
	if (!(ui32DebugLevel & (DBGPRIV_FATAL | DBGPRIV_ERROR | DBGPRIV_WARNING))) return;
	snprintf(prefix, sizeof(prefix), "%s %s:%u: ", ui32DebugLevel & DBGPRIV_WARNING ? "WRN" : "ERR",
	         base ? base + 1 : pszFileName, (unsigned) ui32Line);
	va_start(ap, pszFormat);
	gx_vlog(prefix, pszFormat, ap);
	va_end(ap);
}

IMG_EXPORT IMG_VOID PVRSRVTrace(const IMG_CHAR *pszFormat, ...)
{
	PVR_UNREFERENCED_PARAMETER(pszFormat);
}

IMG_EXPORT IMG_VOID PVRSRVDebugAssertFail(const IMG_CHAR *pszFile, IMG_UINT32 uLine)
{
	gx_log("ASSERT failed at %s:%u", pszFile, (unsigned) uLine);
}

IMG_INTERNAL IMG_VOID IMG_CALLCONV OSTermClient(IMG_CHAR *pszMsg, IMG_UINT32 ui32ErrCode)
{
	gx_log("the client cannot go on: %s (%u)", pszMsg, (unsigned) ui32ErrCode);
}

/* ---------------------------------------------------------------- bridge */
struct UserServicesHandle {
	IMG_HANDLE hKernelServices;
};

IMG_RESULT IMG_INTERNAL PVRSRVBridgeCall(IMG_HANDLE hServices, IMG_UINT32 ui32FunctionID, IMG_VOID *pvParamIn,
                                         IMG_UINT32 ui32InBufferSize, IMG_VOID *pvParamOut, IMG_UINT32 ui32OutBufferSize)
{
	struct gx_bridge b;
	b.id = ui32FunctionID;
	b.in = (unsigned int) pvParamIn;
	b.in_size = ui32InBufferSize;
	b.out = (unsigned int) pvParamOut;
	b.out_size = ui32OutBufferSize;
	b.services = (unsigned int) ((struct UserServicesHandle *) hServices)->hKernelServices;
	if (ioctl(gx_fd(), GXIOC_BRIDGE, &b) < 0) {
		gx_log("bridge call %u failed, errno %d", (unsigned) ui32FunctionID, errno);
		return -1;
	}
	return 0;
}

/* 0 = the display waits until the GPU has finished what was begun in this surface */
int gx_fence(const PVRSRV_CONNECTION *c, const PVRSRV_CLIENT_SYNC_INFO *sync, unsigned surface)
{
	struct gx_fence f;
	f.services = (unsigned int) ((struct UserServicesHandle *) c->hServices)->hKernelServices;
	f.sync = (unsigned int) sync->hKernelSyncInfo;
	f.surface = surface;
	return ioctl(gx_fd(), GXIOC_FENCE, &f) < 0 ? errno : 0;
}

PVRSRV_ERROR IMG_INTERNAL OpenServices(IMG_HANDLE *phServices, IMG_UINT32 ui32SrvFlags)
{
	PVRSRV_BRIDGE_IN_CONNECT_SERVICES sIn;
	PVRSRV_BRIDGE_OUT_CONNECT_SERVICES sOut;
	struct UserServicesHandle *h;
	if (gx_fd() < 0 || ioctl(gx_fd(), GXIOC_OPEN) < 0) return PVRSRV_ERROR_INIT_FAILURE;
	h = PVRSRVCallocUserModeMem(sizeof(*h));
	memset(&sIn, 0, sizeof(sIn));
	memset(&sOut, 0, sizeof(sOut));
	sIn.ui32Flags = ui32SrvFlags;
	if (!h || PVRSRVBridgeCall(h, PVRSRV_BRIDGE_CONNECT_SERVICES, &sIn, sizeof(sIn), &sOut, sizeof(sOut))) {
		PVRSRVFreeUserModeMem(h);
		ioctl(gx_fd(), GXIOC_CLOSE);
		return PVRSRV_ERROR_INIT_FAILURE;
	}
	h->hKernelServices = sOut.hKernelServices;
	*phServices = h;
	return PVRSRV_OK;
}

PVRSRV_ERROR IMG_INTERNAL CloseServices(IMG_HANDLE hServices)
{
	PVRSRV_BRIDGE_RETURN sOut;
	if (!hServices) return PVRSRV_ERROR_INVALID_PARAMS;
	memset(&sOut, 0, sizeof(sOut));
	PVRSRVBridgeCall(hServices, PVRSRV_BRIDGE_DISCONNECT_SERVICES, IMG_NULL, 0, &sOut, sizeof(sOut));
	ioctl(gx_fd(), GXIOC_CLOSE);
	PVRSRVFreeUserModeMem(hServices);
	return PVRSRV_OK;
}

/* ---------------------------------------------------------------- mapping device memory into this process */
IMG_INTERNAL PVRSRV_ERROR PVRPMapKMem(IMG_HANDLE hModule, IMG_VOID **ppvLinAddr, IMG_VOID *pvLinAddrKM,
                                      IMG_HANDLE *phMappingInfo, IMG_HANDLE hMHandle)
{
	struct gx_map m;
	PVR_UNREFERENCED_PARAMETER(pvLinAddrKM);
	memset(&m, 0, sizeof(m));
	m.services = (unsigned int) ((struct UserServicesHandle *) hModule)->hKernelServices;
	m.handle = (unsigned int) hMHandle;
	if (ioctl(gx_fd(), GXIOC_MAP, &m) < 0) {
		gx_log("mapping handle %p failed, errno %d", hMHandle, errno);
		*ppvLinAddr = IMG_NULL;
		*phMappingInfo = IMG_NULL;
		return PVRSRV_ERROR_BAD_MAPPING;
	}
	*ppvLinAddr = (IMG_VOID *) m.addr;
	*phMappingInfo = (IMG_HANDLE) m.addr; /* "there is a mapping" */
	return PVRSRV_OK;
}

IMG_INTERNAL IMG_BOOL PVRUnMapKMem(IMG_HANDLE hModule, IMG_HANDLE hMappingInfo, IMG_HANDLE hMHandle)
{
	struct gx_map m;
	if (!hMappingInfo) return IMG_TRUE;
	memset(&m, 0, sizeof(m));
	m.services = (unsigned int) ((struct UserServicesHandle *) hModule)->hKernelServices;
	m.handle = (unsigned int) hMHandle;
	if (ioctl(gx_fd(), GXIOC_UNMAP, &m) < 0) {
		gx_log("unmapping handle %p failed, errno %d", hMHandle, errno);
		return IMG_FALSE;
	}
	return IMG_TRUE;
}

/* GPU memory is mapped uncached: what is left to do is to empty the write buffer. */
IMG_INTERNAL PVRSRV_ERROR OSFlushCPUCacheRange(IMG_VOID *pvRangeAddrStart, IMG_VOID *pvRangeAddrEnd)
{
	PVR_UNREFERENCED_PARAMETER(pvRangeAddrStart);
	PVR_UNREFERENCED_PARAMETER(pvRangeAddrEnd);
	__asm__ volatile("dsb sy" ::: "memory");
	return PVRSRV_OK;
}

/* ---------------------------------------------------------------- event objects */
PVRSRV_ERROR IMG_CALLCONV OSEventObjectWait(const PVRSRV_CONNECTION *psConnection, IMG_HANDLE hOSEvent)
{
	PVRSRV_BRIDGE_RETURN sOut;
	PVRSRV_BRIDGE_IN_EVENT_OBJECT_WAIT sIn;
	if (!psConnection || !psConnection->hServices) return PVRSRV_ERROR_INVALID_PARAMS;
	memset(&sOut, 0, sizeof(sOut));
	memset(&sIn, 0, sizeof(sIn));
	sIn.hOSEventKM = hOSEvent;
	if (PVRSRVBridgeCall(psConnection->hServices, PVRSRV_BRIDGE_EVENT_OBJECT_WAIT, &sIn, sizeof(sIn), &sOut, sizeof(sOut)))
		return PVRSRV_ERROR_BRIDGE_CALL_FAILED;
	return sOut.eError;
}

PVRSRV_ERROR OSEventObjectOpen(IMG_CONST PVRSRV_CONNECTION *psConnection, PVRSRV_EVENTOBJECT *psEventObject,
                               IMG_HANDLE *phOSEvent)
{
	PVRSRV_BRIDGE_OUT_EVENT_OBJECT_OPEN sOut;
	PVRSRV_BRIDGE_IN_EVENT_OBJECT_OPEN sIn;
	if (!psConnection || !psConnection->hServices) return PVRSRV_ERROR_INVALID_PARAMS;
	memset(&sOut, 0, sizeof(sOut));
	memset(&sIn, 0, sizeof(sIn));
	sIn.sEventObject = *psEventObject;
	if (PVRSRVBridgeCall(psConnection->hServices, PVRSRV_BRIDGE_EVENT_OBJECT_OPEN, &sIn, sizeof(sIn), &sOut, sizeof(sOut)))
		return PVRSRV_ERROR_BRIDGE_CALL_FAILED;
	if (sOut.eError == PVRSRV_OK) *phOSEvent = sOut.hOSEvent;
	return sOut.eError;
}

PVRSRV_ERROR OSEventObjectClose(IMG_CONST PVRSRV_CONNECTION *psConnection, PVRSRV_EVENTOBJECT *psEventObject,
                                IMG_HANDLE hOSEvent)
{
	PVRSRV_BRIDGE_RETURN sOut;
	PVRSRV_BRIDGE_IN_EVENT_OBJECT_CLOSE sIn;
	if (!psConnection || !psConnection->hServices) return PVRSRV_ERROR_INVALID_PARAMS;
	memset(&sOut, 0, sizeof(sOut));
	memset(&sIn, 0, sizeof(sIn));
	sIn.hOSEventKM = hOSEvent;
	sIn.sEventObject = *psEventObject;
	if (PVRSRVBridgeCall(psConnection->hServices, PVRSRV_BRIDGE_EVENT_OBJECT_CLOSE, &sIn, sizeof(sIn), &sOut, sizeof(sOut)))
		return PVRSRV_ERROR_BRIDGE_CALL_FAILED;
	return sOut.eError;
}

/* ---------------------------------------------------------------- memory, time, process */
IMG_EXPORT IMG_PVOID IMG_CALLCONV PVRSRVAllocUserModeMem(IMG_SIZE_T uSize) { return malloc(uSize); }
IMG_EXPORT IMG_PVOID IMG_CALLCONV PVRSRVCallocUserModeMem(IMG_SIZE_T uSize) { return calloc(1, uSize); }
IMG_EXPORT IMG_PVOID IMG_CALLCONV PVRSRVReallocUserModeMem(IMG_PVOID pvBase, IMG_SIZE_T uNewSize) { return realloc(pvBase, uNewSize); }
IMG_EXPORT IMG_VOID IMG_CALLCONV PVRSRVFreeUserModeMem(IMG_PVOID pvMem) { free(pvMem); }
IMG_EXPORT IMG_VOID PVRSRVMemCopy(IMG_VOID *pvDst, const IMG_VOID *pvSrc, IMG_SIZE_T uSize) { memcpy(pvDst, pvSrc, uSize); }
IMG_EXPORT IMG_VOID PVRSRVMemSet(IMG_VOID *pvDest, IMG_UINT8 ui8Value, IMG_SIZE_T uSize) { memset(pvDest, ui8Value, uSize); }

/*
 * iOS loads a texture for every layer that comes into view, and drops it soon after: a page of the home screen has some 40 of
 * them. Each cost new device memory (contiguous pages searched, cleared through an uncached mapping, mapped into the kernel, the
 * GPU and this process; all of it undone later) and one or two new malloc blocks (a page fault for each 4 KiB). So what the GL
 * driver gives back is kept for the next texture. Only build-gleng.sh's group "gles2" comes here. galaxys_gl bit 256: off.
 */
int gx_pool = 1, gx_direct = 1;
unsigned gx_pool_bytes = 12u << 20;	/* device memory kept at most, and half as much malloc memory; less in applications */
unsigned gx_frame, gx_lag = 1;
struct gx_stats gx_stats;
static pthread_mutex_t pool_lock = PTHREAD_MUTEX_INITIALIZER;
extern size_t malloc_size(const void *);

#define DEV_SLOTS 160
#define DEV_LARGEST (3u << 20)
static struct dev_slot {
	PVRSRV_CLIENT_MEM_INFO *mem;
	const PVRSRV_DEV_DATA *dev;
	IMG_HANDLE heap;
	IMG_UINT32 attribs, align, size;
	unsigned frame;
} dev_kept[DEV_SLOTS], dev_used[1024];	/* used: what a block was asked for with; one that is not listed is not kept */
static unsigned dev_bytes;

static void dev_release(struct dev_slot *s)	/* pool_lock held */
{
	dev_bytes -= s->size;
	PVRSRVFreeDeviceMem(s->dev, s->mem);
	s->mem = 0;
}

static int dev_oldest(void)
{
	int i, best = -1;
	for (i = 0; i < DEV_SLOTS; i++) if (dev_kept[i].mem && (best < 0 || (int) (dev_kept[i].frame - dev_kept[best].frame) < 0)) best = i;
	return best;
}

static int dev_idle(const PVRSRV_CLIENT_MEM_INFO *m)
{
	PVRSRV_SYNC_DATA *d = m->psClientSyncInfo ? m->psClientSyncInfo->psSyncData : 0;
	return !d || (d->ui32WriteOpsPending == d->ui32WriteOpsComplete && d->ui32ReadOpsPending == d->ui32ReadOpsComplete);
}

PVRSRV_ERROR IMG_CALLCONV gx_alloc_device_mem(const PVRSRV_DEV_DATA *dev, IMG_HANDLE heap, IMG_UINT32 attribs, IMG_SIZE_T size,
											  IMG_SIZE_T align, PVRSRV_CLIENT_MEM_INFO **mem)
{
	IMG_UINT32 t0 = PVRSRVClockus(), want = (size + 4095) & ~4095u;
	struct dev_slot *best = 0;
	PVRSRV_ERROR e = PVRSRV_OK;
	int i;
	pthread_mutex_lock(&pool_lock);
	for (i = 0; gx_pool && i < DEV_SLOTS; i++) {
		struct dev_slot *s = &dev_kept[i];
		if (!s->mem || s->dev != dev || s->heap != heap || s->attribs != attribs || s->align != align || gx_frame - s->frame < gx_lag) continue;
		if (s->size < want || s->size > want + want / 4 || (best && best->size <= s->size) || !dev_idle(s->mem)) continue;
		best = s;
	}
	if (best) {
		*mem = best->mem;
		want = best->size;
		dev_bytes -= best->size;
		best->mem = 0;
		gx_stats.again++;
	} else {
		e = PVRSRVAllocDeviceMem(dev, heap, attribs, size, align, mem);
		while (e != PVRSRV_OK && (i = dev_oldest()) >= 0) {
			dev_release(&dev_kept[i]);
			e = PVRSRVAllocDeviceMem(dev, heap, attribs, size, align, mem);
		}
		gx_stats.mem++;
		gx_stats.mem_kib += want >> 10;
	}
	if (e == PVRSRV_OK && want <= DEV_LARGEST) for (i = 0; i < (int) (sizeof(dev_used) / sizeof(dev_used[0])); i++) if (!dev_used[i].mem) {
		dev_used[i] = (struct dev_slot) { *mem, dev, heap, attribs, align, want, 0 };
		break;
	}
	gx_stats.mem_us += PVRSRVClockus() - t0;
	pthread_mutex_unlock(&pool_lock);
	return e;
}

PVRSRV_ERROR IMG_CALLCONV gx_free_device_mem(const PVRSRV_DEV_DATA *dev, PVRSRV_CLIENT_MEM_INFO *mem)
{
	IMG_UINT32 t0 = PVRSRVClockus();
	PVRSRV_ERROR e = PVRSRV_OK;
	struct dev_slot s = { 0 };
	int i, k = -1;
	if (!mem) return PVRSRVFreeDeviceMem(dev, mem);
	pthread_mutex_lock(&pool_lock);
	for (i = 0; i < (int) (sizeof(dev_used) / sizeof(dev_used[0])); i++) if (dev_used[i].mem == mem) {
		s = dev_used[i];
		dev_used[i].mem = 0;
		break;
	}
	if (gx_pool && s.mem) {
		while ((dev_bytes + s.size > gx_pool_bytes) && (i = dev_oldest()) >= 0) dev_release(&dev_kept[i]);
		for (i = 0; i < DEV_SLOTS && k < 0; i++) if (!dev_kept[i].mem) k = i;
		if (k < 0) dev_release(&dev_kept[k = dev_oldest()]);
		s.frame = gx_frame;
		dev_kept[k] = s;
		dev_bytes += s.size;
	} else {
		e = PVRSRVFreeDeviceMem(dev, mem);
	}
	gx_stats.freed++;
	gx_stats.free_us += PVRSRVClockus() - t0;
	pthread_mutex_unlock(&pool_lock);
	return e;
}

#define RAM_SLOTS 24
#define RAM_SMALLEST (16u << 10)
#define RAM_LARGEST (3u << 20)
static struct { void *p; unsigned size; } ram_kept[RAM_SLOTS];
static unsigned ram_bytes, ram_next;

void *gx_malloc(size_t n)
{
	int i, best = -1;
	void *p = 0;
	if (n < RAM_SMALLEST || n > RAM_LARGEST || !gx_pool) return malloc(n);
	pthread_mutex_lock(&pool_lock);
	for (i = 0; i < RAM_SLOTS; i++)
		if (ram_kept[i].p && ram_kept[i].size >= n && ram_kept[i].size <= n * 2 && (best < 0 || ram_kept[i].size < ram_kept[best].size)) best = i;
	if (best >= 0) {
		p = ram_kept[best].p;
		ram_bytes -= ram_kept[best].size;
		ram_kept[best].p = 0;
	}
	pthread_mutex_unlock(&pool_lock);
	return p ? p : malloc(n);
}

void gx_free(void *p)
{
	unsigned size = p && gx_pool ? malloc_size(p) : 0, i;
	void *old[RAM_SLOTS];
	int n = 0;
	if (size < RAM_SMALLEST || size > RAM_LARGEST) { free(p); return; }
	pthread_mutex_lock(&pool_lock);
	for (i = 0; i < RAM_SLOTS && ram_kept[i].p; i++) { }
	if (i == RAM_SLOTS) i = ram_next++ % RAM_SLOTS;
	if (ram_kept[i].p) { ram_bytes -= ram_kept[i].size; old[n++] = ram_kept[i].p; }
	ram_kept[i].p = p;
	ram_kept[i].size = size;
	ram_bytes += size;
	for (unsigned k = i + 1; ram_bytes > gx_pool_bytes / 2 && k < i + RAM_SLOTS; k++) if (ram_kept[k % RAM_SLOTS].p) {
		ram_bytes -= ram_kept[k % RAM_SLOTS].size;
		old[n++] = ram_kept[k % RAM_SLOTS].p;
		ram_kept[k % RAM_SLOTS].p = 0;
	}
	pthread_mutex_unlock(&pool_lock);
	while (n) free(old[--n]);
}

IMG_EXPORT IMG_UINT32 PVRSRVClockus(IMG_VOID)
{
	struct timeval tv;
	gettimeofday(&tv, NULL);
	return (IMG_UINT32) tv.tv_sec * 1000000u + (IMG_UINT32) tv.tv_usec;
}

IMG_EXPORT IMG_VOID PVRSRVWaitus(IMG_UINT32 ui32Timeus) { usleep(ui32Timeus); }
IMG_EXPORT IMG_VOID PVRSRVReleaseThreadQuanta(IMG_VOID) { usleep(1); }
IMG_EXPORT IMG_UINT32 PVRSRVGetCurrentProcessID(IMG_VOID) { return (IMG_UINT32) getpid(); }

/* the kernel is not asked: priorities other than "medium" are for the window server only, later */
IMG_INTERNAL IMG_BOOL IMG_CALLCONV OSIsProcessPrivileged(IMG_VOID) { return IMG_FALSE; }

/* ---------------------------------------------------------------- mutexes */
/*
 * The driver takes one whenever something is bound, looked up by name or drawn, and it is nearly always free. pthread_mutex_lock and
 * _unlock are among the first in the profile of backboardd (phone run 0207). Here a free one costs an addition; whoever finds it taken
 * waits for a semaphore. One processor: no barriers, which would first wait for all the vertices in the write buffer.
 */
typedef struct { int holders; unsigned wake; } GX_LOCK;
extern unsigned task_self_trap(void);
extern int semaphore_create(unsigned task, unsigned *semaphore, int policy, int value), semaphore_destroy(unsigned task, unsigned semaphore);
extern int semaphore_wait(unsigned semaphore), semaphore_signal(unsigned semaphore);

static inline int lock_add(int *at, int n)	/* the new value */
{
	int v, failed;
	__asm__ volatile("1: ldrex %0, [%3]\n adds %0, %0, %4\n strex %1, %0, [%3]\n cmp %1, #0\n bne 1b"
					 : "=&r" (v), "=&r" (failed), "+m" (*at) : "r" (at), "r" (n) : "cc", "memory");
	return v;
}

static unsigned lock_task(void)
{
	static unsigned task;
	if (!task) task = task_self_trap();
	return task;
}

PVRSRV_ERROR IMG_CALLCONV PVRSRVCreateMutex(PVRSRV_MUTEX_HANDLE *phMutex)
{
	GX_LOCK *m = malloc(sizeof(*m));
	if (!m) return PVRSRV_ERROR_OUT_OF_MEMORY;
	m->holders = 0;
	if (semaphore_create(lock_task(), &m->wake, 0, 0)) {
		free(m);
		return PVRSRV_ERROR_OUT_OF_MEMORY;
	}
	*phMutex = (PVRSRV_MUTEX_HANDLE) m;
	return PVRSRV_OK;
}

PVRSRV_ERROR IMG_CALLCONV PVRSRVDestroyMutex(PVRSRV_MUTEX_HANDLE hMutex)
{
	semaphore_destroy(lock_task(), ((GX_LOCK *) hMutex)->wake);
	free((void *) hMutex);
	return PVRSRV_OK;
}

IMG_VOID IMG_CALLCONV PVRSRVLockMutex(PVRSRV_MUTEX_HANDLE hMutex)
{
	GX_LOCK *m = (GX_LOCK *) hMutex;
	if (lock_add(&m->holders, 1) == 1) return;
	while (semaphore_wait(m->wake) == 14 /* KERN_ABORTED: a signal */) { }
}

IMG_VOID IMG_CALLCONV PVRSRVUnlockMutex(PVRSRV_MUTEX_HANDLE hMutex)
{
	GX_LOCK *m = (GX_LOCK *) hMutex;
	if (lock_add(&m->holders, -1) > 0) semaphore_signal(m->wake);
}

/* ---------------------------------------------------------------- what the GPU was told to draw into */
/*
 * The GL driver's renders and transfers come through here (build-gleng.sh). A flush has to know which surfaces of iOS were drawn to; it
 * used to ask the uncached record of each one that the process knows, and that was the first in the profile. Whoever has dealt with a target
 * takes it off the list; gx_eagl.c.
 */
static pthread_mutex_t drawn_lock = PTHREAD_MUTEX_INITIALIZER;
static struct { const PVRSRV_CLIENT_SYNC_INFO *to[GX_DRAWN]; unsigned stamp[GX_DRAWN], stamps; int n, lost; } drawn[2];

static void drawn_add(int which, const PVRSRV_CLIENT_SYNC_INFO *s)
{
	int i;
	if (!s) return;
	pthread_mutex_lock(&drawn_lock);
	for (i = 0; i < drawn[which].n && drawn[which].to[i] != s; i++) ;
	if (i == GX_DRAWN) drawn[which].lost = 1;
	else {
		drawn[which].to[i] = s;
		drawn[which].stamp[i] = ++drawn[which].stamps;
		if (i == drawn[which].n) drawn[which].n++;
	}
	pthread_mutex_unlock(&drawn_lock);
}

int gx_drawn(int which, const void **to, unsigned *stamp, int *all)	/* *all: there were too many, look at every surface */
{
	int n;
	pthread_mutex_lock(&drawn_lock);
	n = drawn[which].n;
	memcpy(to, drawn[which].to, n * sizeof(*to));
	memcpy(stamp, drawn[which].stamp, n * sizeof(*stamp));
	*all = drawn[which].lost;
	drawn[which].lost = 0;
	pthread_mutex_unlock(&drawn_lock);
	return n;
}

void gx_drawn_done(int which, const void *s, unsigned stamp)
{
	int i;
	pthread_mutex_lock(&drawn_lock);
	for (i = 0; i < drawn[which].n && drawn[which].to[i] != s; i++) ;
	if (i < drawn[which].n && drawn[which].stamp[i] == stamp) {
		int last = --drawn[which].n;
		drawn[which].to[i] = drawn[which].to[last];
		drawn[which].stamp[i] = drawn[which].stamp[last];
	}
	pthread_mutex_unlock(&drawn_lock);
}

#define KICKS(which, kick_ta, queue_transfer) \
PVRSRV_ERROR IMG_CALLCONV kick_ta(PVRSRV_DEV_DATA *dev, SGX_KICKTA *kick, SGX_KICKTA_OUTPUT *out, IMG_PVOID pdump, IMG_PVOID output) \
{ \
	PVRSRV_ERROR e = SGXKickTA(dev, kick, out, pdump, output); \
	if (kick->ppsRenderSurfSyncInfo) drawn_add(which, kick->ppsRenderSurfSyncInfo[0]); \
	gx_stats.kicks++; \
	return e; \
} \
PVRSRV_ERROR IMG_CALLCONV queue_transfer(IMG_HANDLE context, SGX_QUEUETRANSFER *q) \
{ \
	PVRSRV_ERROR e = SGXQueueTransfer(context, q); \
	unsigned i; \
	for (i = 0; i < q->ui32NumDest; i++) drawn_add(which, q->asDests[i].psSyncInfo); \
	return e; \
}
KICKS(0, gx_kick_ta, gx_queue_transfer)
KICKS(1, gx_kick_ta1, gx_queue_transfer1)

/* ---------------------------------------------------------------- application hints: the driver's defaults but for two */
int gx_cpu_upload = 1;

IMG_EXPORT IMG_VOID PVRSRVCreateAppHintState(IMG_MODULE_ID eModuleID, const IMG_CHAR *pszAppName, IMG_VOID **ppvState)
{
	PVR_UNREFERENCED_PARAMETER(eModuleID);
	PVR_UNREFERENCED_PARAMETER(pszAppName);
	*ppvState = IMG_NULL;
}

IMG_EXPORT IMG_VOID PVRSRVFreeAppHintState(IMG_MODULE_ID eModuleID, IMG_VOID *pvHintState)
{
	PVR_UNREFERENCED_PARAMETER(eModuleID);
	PVR_UNREFERENCED_PARAMETER(pvHintState);
}

IMG_EXPORT IMG_BOOL PVRSRVGetAppHint(IMG_VOID *pvHintState, const IMG_CHAR *pszHintName, IMG_DATA_TYPE eDataType,
                                     const IMG_VOID *pvDefault, IMG_VOID *pvReturn)
{
	PVR_UNREFERENCED_PARAMETER(pvHintState);
	/* glFlush and glFinish start the render, as iOS expects; the driver would only process the geometry and wait for a swap */
	if (eDataType == IMG_UINT_TYPE && !strcmp(pszHintName, "FlushBehaviour")) {
		*(IMG_UINT32 *) pvReturn = 2; /* GLES2_HINT_KICK_3D, the same number in the ES 1.1 driver */
		return IMG_TRUE;
	}
	/* the GPU copies a texture through a ring of 128 KiB, 16 or 32 rows at a time: galaxys_gl bit 64 goes back to that */
	if (eDataType == IMG_UINT_TYPE && !strcmp(pszHintName, "DisableHWTQTextureUpload")) {
		*(IMG_UINT32 *) pvReturn = gx_cpu_upload;
		return IMG_TRUE;
	}
	if (eDataType == IMG_STRING_TYPE) strcpy(pvReturn, pvDefault);
	else *(IMG_UINT32 *) pvReturn = *(const IMG_UINT32 *) pvDefault;
	return IMG_FALSE;
}

/* ---------------------------------------------------------------- the client library's buffer tracker (Android): not used */
IMG_INT32 MemoryResourceInitService(IMG_CONST PVRSRV_CONNECTION *psConnection)
{
	PVR_UNREFERENCED_PARAMETER(psConnection);
	return 0;
}

IMG_INT32 MemoryResourceCloseService(IMG_CONST PVRSRV_CONNECTION *psConnection)
{
	PVR_UNREFERENCED_PARAMETER(psConnection);
	return 0;
}

IMG_BOOL MemoryResourceCheckGuardAreaAndInvalidateObject(PVRSRV_CLIENT_MEM_INFO *ppsMemInfo)
{
	PVR_UNREFERENCED_PARAMETER(ppsMemInfo);
	return IMG_TRUE;
}

/* The compiler switches to the "C" locale while it reads numbers; iOS processes start in it. */
IMG_EXPORT IMG_CHAR *PVRSRVSetLocale(const IMG_CHAR *pszLocale)
{
	PVR_UNREFERENCED_PARAMETER(pszLocale);
	return IMG_NULL;
}
