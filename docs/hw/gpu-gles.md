# GPU rendering for iOS: how the UI is drawn and where our GL goes in (D-043)

Status: 2026-12-22, static analysis of the 10B329 dyld shared cache and a compile probe. Nothing here has run yet, neither
in QEMU nor on the phone. Addresses are unslid shared cache addresses.

## How iOS draws the UI today
- backboardd owns the screen. QuartzCore's `CA::WindowServer::EAGLServer` (0x32da6798) renders each update.
- `EAGLServer::renderer()` (0x32da6964) asks for an `EAGLContext`. Without one, `render_surface` (0x32da6a10) calls the base class,
  `Server::render_surface` (0x32daf0d8), which uses `CA::OGL::SWContext`: a NEON scanline rasteriser (`CA::OGL::SW::scan_convert`).
  This is our case: OpenGLES.framework finds no usable driver.
- The question is asked again whenever there is no renderer yet, so a GL that starts working is picked up without patching QuartzCore.
  `CA_ENABLE_OGL` in the environment is Apple's own switch for it.
- The GL renderer (`GLContext` / `GLESContext`) writes GLSL ES source and compiles it at run time. It needs OpenGL ES 2.0, IOSurface
  textures and render targets (`-[EAGLContext texImageIOSurface:...]`, `attachImage:toCoreSurface:invertedRender:`);
  `GL_EXT_shader_framebuffer_fetch` is named too. Which extensions are mandatory is not checked yet.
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
  (ES 2.0 driver, compilers, services client; ES 1.1 not tried).
- The other five: one syntax error in `shader.c` (a module name macro is missing from our configuration) and four files of the
  Linux OS layer (`osfunc_mutex.c`, `osfunc_um.c`, `pvr_apphint.c`, `pvr_mmap.c`), which we replace anyway.
- Unresolved symbols, apart from what those five files define: libc / libm / pthread, compiler helpers (`__divsi3` ...), and the EGL
  side (`KEGLGetDrawableParameters`, `KEGLCreateRenderSurface`, `KEGLBindImage` and five more), which our glue has to provide.
- Not linked, not run.

## Options compared
| | (A) blits with CPU fallback | (B) our own GLEngine | (C) emulate Apple's SGX535 driver |
|---|---|---|---|
| Hook | `SWContext::draw_elements` in backboardd | the GLI plugin | IMGSGX user clients |
| Work | small: the transfer queue already runs | large, all interfaces known | very large, closed formats |
| Gain | copies, blends, fills; every fallback waits for the GPU | all UI compositing, plus GL in apps | same as (B) |
| Dead end? | yes, thrown away once (B) exists | no | likely |

## Steps for (B)
1. **Plugin loads.** The kernel writes our file to `/private/var/GLENGINE` and redirects the path; the plugin reports "no context", so the UI stays on
   the software renderer. Check in QEMU: a log line per process, the UI unchanged. Boot-arg `galaxys_gl=0` leaves the path alone.
2. **User processes reach the GPU.** A device node carries the DDK bridge calls, maps GPU memory into the process, and frees
   everything when the process dies. Check: the bridge in QEMU, a memory test and a blit from a user process on the phone.
3. **First GL frame.** The driver linked into the plugin draws a textured, blended quad off screen and compares the pixels.
   Phone only: QEMU has no SGX540.
4. **EAGL.** Dispatch table, contexts and share groups, IOSurface textures and render targets.
5. **The UI on the GPU.** backboardd gets a context; compare frame time and CPU share with log 0089. Then the G3D clock,
   66.7 MHz now, 200 MHz by the vendor kernel.
6. **Apps**: GL in other processes, then OpenGL ES 1.1.

## Risks
- Steps 3-6 can only be tested on the phone, one log per try.
- A GPU hang now stops the UI, not only the last copy. The way back is `galaxys_gl=0`.
- The layout of the GLI dispatch table for this build has to be derived from GLEngine; a wrong slot crashes backboardd.
- Memory: each GL process gets its own parameter buffer and heaps on a 512 MB phone.
