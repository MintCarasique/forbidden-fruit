# GPU rendering for iOS: how the UI is drawn and where our GL goes in (D-043)

Status: 2026-12-22. Steps 1 to 3 ran on the phone (0093: GPU fills from backboardd, every pixel right; 0094: GL frames with shaders, a
texture and a framebuffer object). The interfaces for step 4 come from static analysis of the 10B329 dyld shared cache. Addresses are unslid cache addresses.

## How iOS draws the UI today
- backboardd owns the screen. QuartzCore's `CA::WindowServer::EAGLServer` (0x32da6798) renders each update.
- `EAGLServer::renderer()` (0x32da6964) asks for an `EAGLContext`. Without one, `render_surface` (0x32da6a10) calls the base class,
  `Server::render_surface` (0x32daf0d8), which uses `CA::OGL::SWContext`: a NEON scanline rasteriser (`CA::OGL::SW::scan_convert`).
  This is our case: OpenGLES.framework finds no usable driver.
- The question is asked again whenever there is no renderer yet, so a GL that starts working is picked up without patching QuartzCore.
  `CA_ENABLE_OGL` in the environment is Apple's own switch for it.
- The GL renderer (`GLContext` / `GLESContext`) writes GLSL ES source and compiles it at run time. It needs OpenGL ES 2.0, IOSurface
  textures and render targets (`-[EAGLContext texImageIOSurface:...]`, `attachImage:toCoreSurface:invertedRender:`);
  `GL_EXT_shader_framebuffer_fetch` is named too, but every extension it looks for is optional (see "What QuartzCore needs").
- QuartzCore imports no `gl*` function. It calls through the context's dispatch table (`EAGLGetCurrentMacroContextPrivate`).

CPU share, phone log 0089 (1000 ticks per second): 3026 of 8657 ticks were backboardd in the window with the first frames, and 1967 of
4492 busy ticks in the busiest later window. So compositing is the largest single user of the CPU while the UI moves. Views
and text are drawn by the apps with CoreGraphics; that stays on the CPU, as on a real iPhone.

## The seam: OpenGLES.framework loads its GL as a plugin
`eagl_init` (0x32594898) builds `<OpenGLES.framework>/GLEngine.bundle/GLEngine`, calls `dlopen` on it, then `gliInitializeLibrary`,
and looks up 17 functions by name:

`gliChoosePixelFormat gliDestroyPixelFormat gliQueryRendererInfo gliDestroyRendererInfo gliCreateContext gliCreateContextWithShared
gliDestroyContext gliAttachDrawable gliAttachDrawableWithOptions gliSetInteger gliGetInteger gliGetAttribute gliSetAttribute
gliCopyAttributes gliGetVersion gliBindViewES gliPresentViewES`

A context carries a table of GL entry points, filled by GLEngine's `gliInitDispatchTable` (0x324d314c). Everything that uses GL in iOS,
the UI and the apps, goes through this file. Apple's kext, microkernel, GL driver and command format are all below it.

The path is a string in the shared cache (0x325959a5). `/../../../../var/GLENGINE` has the same length (25), so the
kernel can point it at our file while it maps the cache: no change to the card's system partition.

## Compile probe: IMG's GLES2 driver for iOS
Sources: the DDK 1.8@869593 user side in `local/sgx` (never in git). It has the whole driver: OpenGL ES 1.1 and 2.0, the GLSL ES compiler,
usc2, usp, the USSE assembler, srvclient; its prebuilt reference is for SGX540 rev 120, our core.
- clang 18, `armv7-apple-ios6.0`, small hand-written libc headers: **158 of 163 C files build**, without changes to the sources
  (ES 2.0 driver, compilers, services client; ES 1.1 since 0214, see below).
- The other five: one syntax error in `shader.c` (a module name macro is missing from our configuration) and four files of the
  Linux OS layer (`osfunc_mutex.c`, `osfunc_um.c`, `pvr_apphint.c`, `pvr_mmap.c`), which we replace anyway.
- Unresolved symbols, apart from what those five files define: libc / libm / pthread, compiler helpers (`__divsi3` ...), and the EGL
  side (`KEGLGetDrawableParameters`, `KEGLCreateRenderSurface`, `KEGLBindImage` and five more), which our glue has to provide.
- Since then linked into the plugin (150 objects, 1.4 MB) with our own OS layer (`userland/gleng/gx_services.c`) and EGL stand-in (`gx_gl.c`).

## Options compared
| | (A) blits with CPU fallback | (B) our own GLEngine | (C) emulate Apple's SGX535 driver |
|---|---|---|---|
| Hook | `SWContext::draw_elements` in backboardd | the GLI plugin | IMGSGX user clients |
| Work | small: the transfer queue already runs | large, all interfaces known | very large, closed formats |
| Gain | copies, blends, fills; every fallback waits for the GPU | all UI compositing, plus GL in apps | same as (B) |
| Dead end? | yes, thrown away once (B) exists | no | likely |

## Steps for (B)
1. **Plugin loads.** (0092, ran in QEMU) The kernel writes our file to `/private/var/GLENGINE` and redirects the path; the plugin reports "no context", so the UI stays on
   the software renderer. Check in QEMU: a log line per process, the UI unchanged. Boot-arg `galaxys_gl=0` leaves the path alone.
2. **User processes reach the GPU.** (0093, ran on the phone) A device node carries the DDK bridge calls, maps GPU memory into the process, and frees
   everything when the process dies. Check: the bridge in QEMU, a memory test and a blit from a user process on the phone.
3. **First GL frame.** (0094, ran on the phone) The driver linked into the plugin draws a textured, blended quad off screen and compares the pixels.
   Phone only: QEMU has no SGX540. With `PVRSRV_FLIP_Y` a surface has y = 0 in its first row, like a framebuffer object.
4. **EAGL.** (0096, ran in QEMU, pictures not checked there) Dispatch table, contexts and share groups, IOSurface textures and render targets.
5. **The UI on the GPU.** backboardd gets a context; compare frame time and CPU share with log 0089. Then the G3D clock,
   200 MHz since 0100, as in the vendor kernel.
6. **Apps**: GL in other processes (bit 2048 of `galaxys_gl`, D-058). OpenGL ES 1.1 came with 0214 (D-097): of the libraries in the shared cache only FaceCoreLight
   (faces in photos) imports its functions, GLKit, VectorKit, WebCore and the video ones use ES 2.0, so it is for programs from outside.

## Interfaces for step 4 (static analysis)
**Dispatch table.** 914 slots; slot = (offset - 20) / 4 in the private struct of EAGLContext. All 213 ES 2.0 slots agree between GLEngine's
`gliInitDispatchTable` and the `gl*` functions of OpenGLES.framework. Every entry gets the GLI context as an extra first argument.

**EAGLContext private struct** (its pointer is in thread slot 120): +4 share group, +8 API (2 = ES 2.0), +12 flags, +16 GLI context, +20 dispatch table
(3656 bytes), +3676 a second table. It is created with `gliCreateContextWithShared(&p[16], pixel format = &group[12], shared = group[64],
&p[20], &p[3676], API bits)`, API bits 8 for ES 2.0 and 4 for ES 1.1, 0 = success.

**Pixel format.** `gliGetVersion` must return non-zero, then `gliChoosePixelFormat` 0 and a list: next at +0, renderer id at +4, flags at +8, bit 0
of byte +9 set. 52 bytes are copied to the share group (+12).

**Share group.** `-[EAGLSharegroup loadGLIPlugin:sharedWithCompute:]` calls `gfxCreateSharedState` in libGFXShared, which looks for a registered
driver and device: plugin+264 = id & 0xffff00, device+8 = id & ~0xff, and calls `plugin[+320](device[+16], &shared[+296], 4)` to create the driver's
part of the shared state (0 = ok) and `plugin[+324](shared[+296])` to destroy it. The functions that register them are not exported:
`gfxAddDevice` 0x325a0848, `gfxAddPlugin` 0x325a0890, next to the exported `gfxGetPlugins` 0x325a0778. Both take no arguments and return an empty
entry (296 and 764 bytes). We call them by their distance from `gfxGetPlugins`, after a look at their first instruction.

**IOSurface.** `gliSetInteger(ctx, 910, {surface id, target, internal format, width, height, format, type, plane, 0})`, then
`gliSetInteger(ctx, 921, {target, inverted})`; 0 = success. IMG's driver takes foreign memory as a texture or render target through
`glEGLImageTargetTexture2DOES`, with any row length, and asks our EGL stand-in for the address. Formats: RGB565, ARGB4444, ARGB1555, ARGB8888,
ABGR8888, XRGB8888, XBGR8888; the 8-bit ones (alpha, luminance, video planes) are missing.

### Our side (`userland/gleng/gx_eagl.c`, patch 0096)
- backboardd is offered a pixel format with bit 16 of `galaxys_gl`, applications (path with `/Applications/`) with bit 2048. All others, daemons for example, are refused.
- In an application every flush waits until the GPU has finished: the display takes its picture through backboardd, which knows nothing of renders under way. It keeps 4 MiB of GPU memory for reuse, backboardd 12.
- `gx_dispatch.h` (generated) maps 149 slots to IMG's functions. IMG's driver knows only the current context of the thread, the table's functions get
  theirs as an argument: every entry compares the two and switches when they differ, as `eglMakeCurrent` would. The other slots lead to a few bytes of code that log their
  number once and return 0.
- `glGetError` after every call, with the function's name in the kernel log: iOS hardly ever asks.
- A context has a 32x32 drawable of its own, because the driver wants one; iOS draws to framebuffer objects only.
- BGRA images arrive as internal format RGBA (Apple's extension), the driver wants BGRA twice.
- **Row bytes.** QuartzCore sets `GL_UNPACK_ROW_BYTES_APPLE` (0x8A16) before every image upload without asking for an extension. The driver knows only rows
  that follow each other; where they do not, the image is copied with tight rows first.
- Shaders: `2DRect` becomes `2D`, and a fragment shader with a plain `uniform float` gets a default precision.
- **IOSurface** = `PVRSRVWrapExtMemory` on the surface's address, then an "EGL image" for the driver. The kernel wires the pages (`IOMemoryDescriptor::prepare`). The surface
  stays retained as long as the driver uses the image, and the same surface is wrapped only once. The 8-bit formats are copied into an ordinary texture instead.
- **Tile mode (0098).** With a GL renderer QuartzCore wants tiled frame buffers (`IOSurfaceBufferTileMode`) and compares that with `IOSurfaceIsTiled` before it uses a
  buffer again. The kernel must report the mode it was asked for, or iOS takes a new buffer each time until none is left. The pixels are linear all the same.
- **Texture upload (0099).** By default the driver has the GPU copy a texture out of a ring of 128 KiB, 16 or 32 rows at a time. Suspected of the thin lines of phone run 0098, so
  contexts now get `DisableHWTQTextureUpload` and the CPU writes the texture. Phone run 0099: `gx_upload_test` found no wrong row with either way, so the
  suspicion is not confirmed. The test takes about 14 s there and only runs with bit 32 of `galaxys_gl`; bit 64 gives the ring back.
- `glFlush` and the swap notification wait for the GPU: `glFinish`, then the write counter of every IOSurface (0097). `glFinish` alone waits for the target
  bound now, and iOS has already taken its surface off. On Apple's hardware the kernel orders the work of all processes; here the display, the transfer queue and other processes
  do not know that a render is under way.

### What QuartzCore needs
- About 55 GL functions. IMG's driver has all but `glFinishObjectAPPLE` (slot 470) and `glFramebufferParameteriAPPLE` (902); the second is only used if
  an extension that we do not report is there. 64 of the 213 slots are missing in the driver (fences, queries, pipelines, sync, texture storage); most of them are ours since 0214, see below.
- It draws into a texture made from the display's IOSurface, attached to a framebuffer object.
- Shaders are GLSL ES with precision qualifiers. The fixed ones (blur, resampling, threshold) say `sampler2DRect` / `texture2DRect`, which ES does not know;
  their coordinates are already multiplied by the texture matrix, so our `glShaderSource` only changes the names.
- A frame ends with a swap notification (`gliSetInteger` 705) between `IOMobileFramebufferSwapBegin` and `SwapEnd`, or with `glFlush`. A layer that fills the screen
  is shown directly, without any GL work: more swaps than flushes in the log is normal.
- `gl_LastFragData` is written only if framebuffer fetch is reported, which IMG's compiler
  does not know; the blend modes that need it then have to go another way.

### OpenGL ES 1.1, and functions that the driver does not have (0214, D-097)
- IMG's driver for 1.1 is a second one with the same names inside. `build-gleng.sh` links it on its own first (`ld -r`), with a second copy of `gx_eagl.c` (`GX_ES1`), and
  only `_gx1_*` stay visible. iOS calls the first copy, which hands a context for 1.1 on. The services, the memory and the shader compiler exist once.
- `gx_dispatch1.h`: 182 of the 202 slots that Apple's plugin fills for 1.1 come from the driver, most of the rest from `gx_more.h`.
- `gx_more.h`: fences and sync objects (all wait for the GPU: right, but not fast), occlusion queries (always "visible"), texture storage, buffer ranges, labels (ignored),
  and `APPLE_framebuffer_multisample`: a renderbuffer with samples is a texture attached with `IMG_multisampled_render_to_texture`, resolving draws it into the other framebuffer.
- Still missing: program pipelines (only the uniform calls are there), `glCopyTextureLevelsAPPLE`.
- `glGetString` does not name these extensions yet. Safari and Maps would take ways that nobody has seen working on the phone.

### What a frame costs the processor (0214, D-097)
- The first places in the profile of backboardd (phone run 0207) were our own: looking through all surfaces for those that were drawn to, clearing 4 KB of parameters for each
  bridge call, checking the kernel stack at each call, asking for errors, mutexes of the C library, copying vertices word by word.
- Now: the driver's kicks write down where they draw to; the kernel clears what the last call left; a mutex is one `ldrex`/`strex` as long as nobody waits; the GL context of
  a thread is read from its register; vertices are copied with NEON. The kernel logs "N calls in M ms took K ms".

## Risks
- Steps 3-6 can only be tested on the phone, one log per try.
- A GPU hang now stops the UI, not only the last copy. The way back is `galaxys_gl=0`.
- A wrong slot in the dispatch table crashes backboardd. The shader compiler calls `abort()` on internal errors, with the same result.
- CPU caches: the GPU does not see them. Reading back what the GPU drew needs an invalidate; writes are fine while the caches are write-through.
- Memory: each GL process gets its own parameter buffer and heaps on a 512 MB phone.
