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
PVRSRV_ERROR IMG_CALLCONV PVRSRVCreateMutex(PVRSRV_MUTEX_HANDLE *phMutex)
{
	pthread_mutex_t *m = malloc(sizeof(*m));
	if (!m) return PVRSRV_ERROR_OUT_OF_MEMORY;
	pthread_mutex_init(m, NULL);
	*phMutex = (PVRSRV_MUTEX_HANDLE) m;
	return PVRSRV_OK;
}

PVRSRV_ERROR IMG_CALLCONV PVRSRVDestroyMutex(PVRSRV_MUTEX_HANDLE hMutex)
{
	pthread_mutex_destroy((pthread_mutex_t *) hMutex);
	free((void *) hMutex);
	return PVRSRV_OK;
}

IMG_VOID IMG_CALLCONV PVRSRVLockMutex(PVRSRV_MUTEX_HANDLE hMutex) { pthread_mutex_lock((pthread_mutex_t *) hMutex); }
IMG_VOID IMG_CALLCONV PVRSRVUnlockMutex(PVRSRV_MUTEX_HANDLE hMutex) { pthread_mutex_unlock((pthread_mutex_t *) hMutex); }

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
