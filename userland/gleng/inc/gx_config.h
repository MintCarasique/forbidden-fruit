/* GLENGINE (D-043): configuration of the DDK user side. Core and features as in the kernel part (patch 0084, galaxys_sgx_um_config.h). */
#define LINUX 1
#define PVR_BUILD_DIR "s5pv210_galaxys_xnu"
#define PVR_BUILD_TYPE "debug"
#define PVRSRV_MODNAME "gx"
#define GALAXYS_XNU 1
#define GALAXYS_GLENG 1
#define SGXCORE 540
#define SGX540
#define SUPPORT_SGX540
#define SUPPORT_SGX
#define SGX_CORE_REV 120
#define TRANSFER_QUEUE
#define PVR_SECURE_HANDLES
#define USE_PTHREADS
#define FFGEN_UNIFLEX
#define RELEASE
#define SUPPORT_PERCONTEXT_PB
#define SUPPORT_HW_RECOVERY
#define SUPPORT_ACTIVE_POWER_MANAGEMENT
#define PVR_NO_FULL_CACHE_OPS
#define PVRSRV_NEED_PVR_DPF
#define SUPPORT_SGX_HWPERF
#define SUPPORT_SGX_LOW_LATENCY_SCHEDULING
#define SUPPORT_MEMINFO_IDS
#define SUPPORT_SGX_NEW_STATUS_VALS
#define SYS_USING_INTERRUPTS
#define PVRSRV_NEW_PVR_DPF
#define SUPPORT_OPENGLES1
#define SUPPORT_OPENGLES2
#define SUPPORT_SOURCE_SHADER
#define SUPPORT_BINARY_SHADER
#define CLIENT_DRIVER_DEFAULT_WAIT_RETRIES 50
#define API_MODULES_RUNTIME_CHECKED
#define OPK_DEFAULT ""
#define OPK_FALLBACK ""
#include <linux/ioctl.h>
#define GLSL_COMPILER_BASENAME "glslcompiler"
