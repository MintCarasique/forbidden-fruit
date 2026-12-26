// See gl-lock-test.sh.
#include <pthread.h>
#include <semaphore.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <atomic>
#include <thread>
#include <vector>

typedef int PVRSRV_ERROR;
typedef void *PVRSRV_MUTEX_HANDLE, *IMG_HANDLE, *IMG_PVOID;
typedef void IMG_VOID;
#define IMG_CALLCONV
enum { PVRSRV_OK, PVRSRV_ERROR_OUT_OF_MEMORY };
struct PVRSRV_CLIENT_SYNC_INFO { int x; };
struct PVRSRV_DEV_DATA { int x; };
struct SGX_KICKTA { PVRSRV_CLIENT_SYNC_INFO **ppsRenderSurfSyncInfo; };
struct SGX_KICKTA_OUTPUT { int x; };
struct SGX_QUEUETRANSFER { unsigned ui32NumDest; struct { PVRSRV_CLIENT_SYNC_INFO *psSyncInfo; } asDests[4]; };
static PVRSRV_ERROR SGXKickTA(PVRSRV_DEV_DATA *, SGX_KICKTA *, SGX_KICKTA_OUTPUT *, IMG_PVOID, IMG_PVOID) { return PVRSRV_OK; }
static PVRSRV_ERROR SGXQueueTransfer(IMG_HANDLE, SGX_QUEUETRANSFER *) { return PVRSRV_OK; }
static struct { unsigned kicks; } gx_stats;
#define GX_DRAWN 24
#define extern			/* the functions of Mach are the ones below */
static sem_t sems[64];
static std::atomic<unsigned> made(0), gone(0), waits(0);
unsigned task_self_trap(void) { return 1; }
int semaphore_create(unsigned, unsigned *s, int, int value) { *s = made++; return sem_init(&sems[*s], 0, value); }
int semaphore_destroy(unsigned, unsigned s) { gone++; return sem_destroy(&sems[s]); }
int semaphore_wait(unsigned s)
{
	if (++waits % 5 == 0) return 14;	/* a signal came */
	while (sem_wait(&sems[s])) { }
	return 0;
}
int semaphore_signal(unsigned s) { return sem_post(&sems[s]); }
#include "part.h"
#undef extern

static int bad;
#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); bad++; } } while (0)

int main(void)
{
	/* the lock: a plain counter, eight threads */
	PVRSRV_MUTEX_HANDLE m;
	CHECK(PVRSRVCreateMutex(&m) == PVRSRV_OK);
	long count = 0;
	int inside = 0;
	std::vector<std::thread> t;
	for (int i = 0; i < 8; i++) t.push_back(std::thread([&] {
		for (int k = 0; k < 20000; k++) {
			PVRSRVLockMutex(m);
			if (inside++) bad++;
			count++;
			inside--;
			PVRSRVUnlockMutex(m);
		}
	}));
	for (auto &x : t) x.join();
	CHECK(count == 160000);
	CHECK(((GX_LOCK *) m)->holders == 0);
	unsigned waited = waits;
	PVRSRVLockMutex(m);
	PVRSRVUnlockMutex(m);
	CHECK(waits == waited);			/* a free one asks nobody */
	PVRSRVDestroyMutex(m);
	CHECK(made == 1 && gone == 1);

	/* the list */
	static PVRSRV_CLIENT_SYNC_INFO s[40];
	const void *to[GX_DRAWN];
	unsigned stamp[GX_DRAWN], old;
	int all;
	auto draw = [&](int which, int i) {
		PVRSRV_CLIENT_SYNC_INFO *p = &s[i];
		SGX_KICKTA k = { &p };
		(which ? gx_kick_ta1 : gx_kick_ta)(0, &k, 0, 0, 0);
	};
	draw(0, 1);
	draw(0, 2);
	draw(0, 1);
	CHECK(gx_drawn(0, to, stamp, &all) == 2 && to[0] == &s[1] && to[1] == &s[2] && !all);
	CHECK(gx_drawn(1, to, stamp, &all) == 0);	/* each driver has its own */
	gx_drawn(0, to, stamp, &all);
	old = stamp[0];
	draw(0, 1);					/* drawn to again while somebody waited for the first time */
	gx_drawn_done(0, &s[1], old);
	CHECK(gx_drawn(0, to, stamp, &all) == 2);
	gx_drawn_done(0, &s[1], stamp[0]);
	CHECK(gx_drawn(0, to, stamp, &all) == 1 && to[0] == &s[2]);
	gx_drawn_done(0, &s[3], stamp[0]);		/* was never there */
	gx_drawn_done(0, &s[2], stamp[0]);
	CHECK(gx_drawn(0, to, stamp, &all) == 0);
	SGX_QUEUETRANSFER q = { 2, { { &s[5] }, { 0 } } };
	gx_queue_transfer1(0, &q);
	CHECK(gx_drawn(1, to, stamp, &all) == 1 && to[0] == &s[5] && !all);
	for (int i = 0; i < 40; i++) draw(0, i);	/* too many: said once, then a new count */
	CHECK(gx_drawn(0, to, stamp, &all) == GX_DRAWN && all);
	CHECK(gx_drawn(0, to, stamp, &all) == GX_DRAWN && !all);
	for (int i = 0; i < GX_DRAWN; i++) gx_drawn_done(0, to[i], stamp[i]);
	CHECK(gx_drawn(0, to, stamp, &all) == 0);

	/* one draws, one deals with it: nothing that was drawn last may be missing at the end */
	std::atomic<int> last[4];
	int seen[4] = { 0, 0, 0, 0 };
	std::atomic<bool> stop(false);
	for (auto &x : last) x = 0;
	auto look = [&] {
		const void *a[GX_DRAWN];
		unsigned b[GX_DRAWN];
		int lost, n = gx_drawn(1, a, b, &lost);
		for (int i = 0; i < n; i++) {
			int k = (const PVRSRV_CLIENT_SYNC_INFO *) a[i] - s;
			if (k < 4) seen[k] = last[k];
			gx_drawn_done(1, a[i], b[i]);
		}
	};
	std::thread painter([&] {
		for (int i = 1; i <= 100000; i++) {
			last[i & 3] = i;
			draw(1, i & 3);
		}
		stop = true;
	});
	while (!stop) look();
	painter.join();
	look();
	for (int i = 0; i < 4; i++) CHECK(seen[i] == last[i]);
	CHECK(gx_drawn(1, to, stamp, &all) == 0);
	printf("gl-lock-test: %s (%u waits)\n", bad ? "FAILED" : "ok", (unsigned) waits);
	return bad != 0;
}
