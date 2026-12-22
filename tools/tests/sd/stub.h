/* Just enough of IOKit to run GalaxySSDHCI.cpp without a kernel (tools/tests/sd-test.sh). */
#ifndef SD_TEST_STUB_H
#define SD_TEST_STUB_H
#include <stdint.h>
#include <stddef.h>
#include <stdarg.h>
#define class struct                    /* the test looks at private members */
typedef uint8_t UInt8; typedef uint32_t UInt32; typedef uint64_t UInt64; typedef int IOReturn; typedef uint32_t IOByteCount;
typedef int boolean_t; typedef uint32_t vm_offset_t, ppnum_t; typedef uint64_t addr64_t; typedef void *pmap_t, *event_t;
typedef int wait_result_t; typedef unsigned long vm_size_t; typedef uint32_t IOOptionBits, IOPhysicalAddress;
enum { FALSE, TRUE };
enum { kIOReturnSuccess = 0, kIOReturnBadArgument = 0x2c2, kIOReturnIOError = 0x2ca, kIOReturnUnsupported = 0x2c7, kIOReturnTimeout = 0x2d6,
       kIOReturnBusy = 0x2d5, kIOReturnNoMedia = 0x2e4, kIOReturnNotWritable = 0x2cb, kIOReturnNotReady = 0x2d8, kIOReturnUnderrun = 0x2e7,
       kIOReturnDMAError = 0x2d4 };
enum IODirection { kIODirectionNone, kIODirectionIn, kIODirectionOut, kIODirectionInOut };
enum { kIOMapInhibitCache = 1 };
enum { THREAD_UNINT, THREAD_TIMED_OUT, THREAD_AWAKENED };
#define THREAD_CONTINUE_NULL 0
#define NSEC_PER_MSEC 1000000U
#define PAGE_SIZE 4096U
#define PAGE_SHIFT 12
#define OSDeclareDefaultStructors(c)
#define OSDefineMetaClassAndStructors(c, s)
#define OSDynamicCast(t, o) ((t *) (o))
#define OSSynchronizeIO() __asm__ volatile("dsb" ::: "memory")
extern "C" {
int say(const char *f, ...); void *memcpy(void *, const void *, size_t); void *memset(void *, int, size_t); int memcmp(const void *, const void *, size_t);
int strncmp(const char *, const char *, size_t); void bzero(void *, size_t);
void IODelay(unsigned us); void IOSleep(unsigned ms); uint64_t mach_absolute_time(void); void absolutetime_to_nanoseconds(uint64_t a, uint64_t *ns);
boolean_t PE_parse_boot_argn(const char *n, void *v, int size);
wait_result_t assert_wait_timeout(event_t e, int how, uint32_t n, uint32_t scale); wait_result_t thread_block(void *c); void thread_wakeup(event_t e);
void *alloc(size_t n, size_t align); ppnum_t pmap_find_phys(pmap_t p, addr64_t va); extern pmap_t kernel_pmap;
}
#define IOLog say
struct IOLock { int held; };
static inline IOLock *IOLockAlloc() { return (IOLock *) alloc(sizeof(IOLock), 8); }
static inline void IOLockFree(IOLock *) {}
void IOLockLock(IOLock *l); void IOLockUnlock(IOLock *l); bool IOLockTryLock(IOLock *l);
static inline void *IOMalloc(size_t n) { return alloc(n, 8); }
static inline void IOFree(void *, size_t) {}
static inline void *IOMallocAligned(size_t n, size_t a) { return alloc(n, a); }
static inline void IOFreeAligned(void *, size_t) {}
static inline void *IOMallocContiguous(size_t n, size_t a, IOPhysicalAddress *) { return alloc(n, a); }
static inline void IOFreeContiguous(void *, size_t) {}
struct OSObject { virtual void free() {} void release() {} void retain() {} virtual bool init() { return true; } };
struct OSDictionary : OSObject {}; struct OSString : OSObject {};
struct OSArray : OSObject {};
static inline OSObject *OSUnserializeXML(const char *) { static OSArray a; return &a; }
struct IOCatalogue { bool addDrivers(OSArray *, bool) { return true; } }; extern IOCatalogue *gIOCatalogue;
struct IOMemoryMap : OSObject { uint32_t va; uint32_t getVirtualAddress() { return va; } };
struct IOMemoryDescriptor : OSObject {
    uint8_t *data; uint32_t length, pa; IODirection dir; IOMemoryMap view;
    static IOMemoryDescriptor *withPhysicalAddress(uint32_t pa, uint32_t length, IODirection d); IOMemoryMap *map(int);
    uint32_t getLength() { return length; } IODirection getDirection() { return dir; }
    IOByteCount readBytes(IOByteCount o, void *to, IOByteCount n) { memcpy(to, data + o, n); return n; }
    IOByteCount writeBytes(IOByteCount o, const void *from, IOByteCount n) { memcpy(data + o, from, n); return n; }
};
struct IOService : OSObject { virtual bool init(OSDictionary * = 0) { return true; } virtual bool start(IOService *) { return true; }
    bool attach(IOService *) { return true; } void registerService() {} };
struct IOStorageAttributes {};
struct IOStorageCompletion { void *target; void (*action)(IOReturn r, uint64_t n); };
struct IOStorage { static void complete(IOStorageCompletion *c, IOReturn r, uint64_t n) { c->action(r, n); } };
struct IOBlockStorageDevice : IOService {};
struct IOTimerEventSource : OSObject { typedef void (*Action)(OSObject *, IOTimerEventSource *);
    static IOTimerEventSource *timerEventSource(OSObject *, Action) { static IOTimerEventSource t; return &t; } void setTimeoutMS(unsigned) {} };
struct IOWorkLoop : OSObject { static IOWorkLoop *workLoop() { static IOWorkLoop w; return &w; } IOReturn addEventSource(IOTimerEventSource *) { return 0; } };
#endif
