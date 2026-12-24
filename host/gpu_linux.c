#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <poll.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef int32_t wl_fixed_t;
struct wl_display;
struct wl_proxy;
struct wl_registry;
struct wl_compositor;
struct wl_surface;
struct wl_region;
struct wl_callback;
struct wl_output;
struct wl_egl_window;

struct wl_message {
    const char *name;
    const char *signature;
    const struct wl_interface **types;
};

struct wl_interface {
    const char *name;
    int version;
    int method_count;
    const struct wl_message *methods;
    int event_count;
    const struct wl_message *events;
};

union wl_argument {
    int32_t i;
    uint32_t u;
    wl_fixed_t f;
    const char *s;
    void *o;
    uint32_t n;
    void *a;
    int32_t h;
};

typedef void *EGLDisplay;
typedef void *EGLConfig;
typedef void *EGLSurface;
typedef void *EGLContext;
typedef int32_t EGLint;
typedef unsigned int EGLenum;
typedef unsigned int EGLBoolean;
typedef uint32_t GLuint;
typedef int32_t GLint;
typedef int32_t GLsizei;
typedef uint32_t GLenum;
typedef float GLfloat;
typedef unsigned char GLboolean;
typedef ptrdiff_t GLsizeiptr;

#define EGL_NO_DISPLAY ((EGLDisplay)0)
#define EGL_NO_CONTEXT ((EGLContext)0)
#define EGL_NO_SURFACE ((EGLSurface)0)
#define EGL_NONE 0x3038
#define EGL_SURFACE_TYPE 0x3033
#define EGL_WINDOW_BIT 0x0004
#define EGL_RENDERABLE_TYPE 0x3040
#define EGL_OPENGL_ES3_BIT 0x0040
#define EGL_RED_SIZE 0x3024
#define EGL_GREEN_SIZE 0x3023
#define EGL_BLUE_SIZE 0x3022
#define EGL_ALPHA_SIZE 0x3021
#define EGL_OPENGL_ES_API 0x30A0
#define EGL_CONTEXT_CLIENT_VERSION 0x3098

#define GL_FALSE 0
#define GL_TRUE 1
#define GL_TRIANGLES 0x0004
#define GL_FLOAT 0x1406
#define GL_UNSIGNED_BYTE 0x1401
#define GL_RGBA 0x1908
#define GL_RGBA8 0x8058
#define GL_RED 0x1903
#define GL_R8 0x8229
#define GL_TEXTURE_2D 0x0DE1
#define GL_TEXTURE0 0x84C0
#define GL_TEXTURE_MIN_FILTER 0x2801
#define GL_TEXTURE_MAG_FILTER 0x2800
#define GL_TEXTURE_WRAP_S 0x2802
#define GL_TEXTURE_WRAP_T 0x2803
#define GL_LINEAR 0x2601
#define GL_NEAREST 0x2600
#define GL_REPEAT 0x2901
#define GL_CLAMP_TO_EDGE 0x812F
#define GL_UNPACK_ALIGNMENT 0x0CF5
#define GL_UNPACK_ROW_LENGTH 0x0CF2
#define GL_VERTEX_SHADER 0x8B31
#define GL_FRAGMENT_SHADER 0x8B30
#define GL_COMPILE_STATUS 0x8B81
#define GL_LINK_STATUS 0x8B82
#define GL_ARRAY_BUFFER 0x8892
#define GL_STREAM_DRAW 0x88E0
#define GL_BLEND 0x0BE2
#define GL_ONE 1
#define GL_ONE_MINUS_SRC_ALPHA 0x0303
#define GL_COLOR_BUFFER_BIT 0x4000

static void *lib_wl, *lib_wlegl, *lib_egl, *lib_gl;

static struct wl_display *(*p_wl_display_connect)(const char *);
static void (*p_wl_display_disconnect)(struct wl_display *);
static int (*p_wl_display_get_fd)(struct wl_display *);
static int (*p_wl_display_flush)(struct wl_display *);
static int (*p_wl_display_roundtrip)(struct wl_display *);
static int (*p_wl_display_dispatch_pending)(struct wl_display *);
static int (*p_wl_display_prepare_read)(struct wl_display *);
static int (*p_wl_display_read_events)(struct wl_display *);
static void (*p_wl_display_cancel_read)(struct wl_display *);
static int (*p_wl_proxy_add_listener)(struct wl_proxy *, void (**)(void), void *);
static void (*p_wl_proxy_destroy)(struct wl_proxy *);
static struct wl_proxy *(*p_wl_proxy_marshal_array_flags)(struct wl_proxy *, uint32_t, const struct wl_interface *, uint32_t, uint32_t, union wl_argument *);
static const struct wl_interface *p_wl_registry_iface;
static const struct wl_interface *p_wl_compositor_iface;
static const struct wl_interface *p_wl_surface_iface;
static const struct wl_interface *p_wl_region_iface;
static const struct wl_interface *p_wl_callback_iface;
static const struct wl_interface *p_wl_output_iface;

static struct wl_egl_window *(*p_wl_egl_window_create)(struct wl_surface *, int, int);
static void (*p_wl_egl_window_destroy)(struct wl_egl_window *);
static void (*p_wl_egl_window_resize)(struct wl_egl_window *, int, int, int, int);

static EGLDisplay (*p_eglGetDisplay)(void *);
static EGLBoolean (*p_eglInitialize)(EGLDisplay, EGLint *, EGLint *);
static EGLBoolean (*p_eglTerminate)(EGLDisplay);
static EGLBoolean (*p_eglBindAPI)(EGLenum);
static EGLBoolean (*p_eglChooseConfig)(EGLDisplay, const EGLint *, EGLConfig *, EGLint, EGLint *);
static EGLSurface (*p_eglCreateWindowSurface)(EGLDisplay, EGLConfig, void *, const EGLint *);
static EGLBoolean (*p_eglDestroySurface)(EGLDisplay, EGLSurface);
static EGLContext (*p_eglCreateContext)(EGLDisplay, EGLConfig, EGLContext, const EGLint *);
static EGLBoolean (*p_eglDestroyContext)(EGLDisplay, EGLContext);
static EGLBoolean (*p_eglMakeCurrent)(EGLDisplay, EGLSurface, EGLSurface, EGLContext);
static EGLBoolean (*p_eglSwapBuffers)(EGLDisplay, EGLSurface);
static EGLBoolean (*p_eglSwapInterval)(EGLDisplay, EGLint);

static void (*p_glViewport)(GLint, GLint, GLsizei, GLsizei);
static void (*p_glClearColor)(GLfloat, GLfloat, GLfloat, GLfloat);
static void (*p_glClear)(GLenum);
static void (*p_glEnable)(GLenum);
static void (*p_glDisable)(GLenum);
static void (*p_glBlendFunc)(GLenum, GLenum);
static void (*p_glGenTextures)(GLsizei, GLuint *);
static void (*p_glDeleteTextures)(GLsizei, const GLuint *);
static void (*p_glActiveTexture)(GLenum);
static void (*p_glBindTexture)(GLenum, GLuint);
static void (*p_glTexParameteri)(GLenum, GLenum, GLint);
static void (*p_glPixelStorei)(GLenum, GLint);
static void (*p_glTexImage2D)(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void *);
static void (*p_glTexSubImage2D)(GLenum, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const void *);
static GLuint (*p_glCreateShader)(GLenum);
static void (*p_glShaderSource)(GLuint, GLsizei, const char *const *, const GLint *);
static void (*p_glCompileShader)(GLuint);
static void (*p_glGetShaderiv)(GLuint, GLenum, GLint *);
static void (*p_glDeleteShader)(GLuint);
static GLuint (*p_glCreateProgram)(void);
static void (*p_glAttachShader)(GLuint, GLuint);
static void (*p_glLinkProgram)(GLuint);
static void (*p_glGetProgramiv)(GLuint, GLenum, GLint *);
static void (*p_glDeleteProgram)(GLuint);
static void (*p_glUseProgram)(GLuint);
static GLint (*p_glGetUniformLocation)(GLuint, const char *);
static void (*p_glUniform1i)(GLint, GLint);
static void (*p_glUniform1fv)(GLint, GLsizei, const GLfloat *);
static void (*p_glUniform4f)(GLint, GLfloat, GLfloat, GLfloat, GLfloat);
static void (*p_glGenVertexArrays)(GLsizei, GLuint *);
static void (*p_glDeleteVertexArrays)(GLsizei, const GLuint *);
static void (*p_glBindVertexArray)(GLuint);
static void (*p_glGenBuffers)(GLsizei, GLuint *);
static void (*p_glDeleteBuffers)(GLsizei, const GLuint *);
static void (*p_glBindBuffer)(GLenum, GLuint);
static void (*p_glBufferData)(GLenum, GLsizeiptr, const void *, GLenum);
static void (*p_glEnableVertexAttribArray)(GLuint);
static void (*p_glVertexAttribPointer)(GLuint, GLint, GLenum, GLboolean, GLsizei, const void *);
static void (*p_glVertexAttribDivisor)(GLuint, GLuint);
static void (*p_glDrawArrays)(GLenum, GLint, GLsizei);
static void (*p_glDrawArraysInstanced)(GLenum, GLint, GLsizei, GLsizei);

static const struct wl_interface *null_types[8] = { NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL };
static const struct wl_interface *layer_shell_req_types[5];
static const struct wl_interface *pres_req_types[2];
static const struct wl_interface *pres_fb_evt_types[1];

static struct wl_interface zwlr_layer_surface_iface;
static struct wl_interface zwlr_layer_shell_iface;
static struct wl_interface wp_presentation_feedback_iface;
static struct wl_interface wp_presentation_iface;

static struct wl_message layer_shell_reqs[2] = {
    { "get_layer_surface", "no?ous", layer_shell_req_types },
    { "destroy", "", null_types },
};

static struct wl_message layer_surface_reqs[8] = {
    { "set_size", "uu", null_types },
    { "set_anchor", "u", null_types },
    { "set_exclusive_zone", "i", null_types },
    { "set_margin", "iiii", null_types },
    { "set_keyboard_interactivity", "u", null_types },
    { "get_popup", "o", null_types },
    { "ack_configure", "u", null_types },
    { "destroy", "", null_types },
};

static struct wl_message layer_surface_evts[2] = {
    { "configure", "uuu", null_types },
    { "closed", "", null_types },
};

static struct wl_message pres_reqs[2] = {
    { "destroy", "", null_types },
    { "feedback", "on", pres_req_types },
};

static struct wl_message pres_evts[1] = {
    { "clock_id", "u", null_types },
};

static struct wl_message pres_fb_evts[3] = {
    { "sync_output", "o", pres_fb_evt_types },
    { "presented", "uuuuuuu", null_types },
    { "discarded", "", null_types },
};

static void init_ifaces(void) {
    zwlr_layer_surface_iface.name = "zwlr_layer_surface_v1";
    zwlr_layer_surface_iface.version = 1;
    zwlr_layer_surface_iface.method_count = 8;
    zwlr_layer_surface_iface.methods = layer_surface_reqs;
    zwlr_layer_surface_iface.event_count = 2;
    zwlr_layer_surface_iface.events = layer_surface_evts;

    layer_shell_req_types[0] = &zwlr_layer_surface_iface;
    layer_shell_req_types[1] = p_wl_surface_iface;
    layer_shell_req_types[2] = p_wl_output_iface;
    layer_shell_req_types[3] = NULL;
    layer_shell_req_types[4] = NULL;

    zwlr_layer_shell_iface.name = "zwlr_layer_shell_v1";
    zwlr_layer_shell_iface.version = 1;
    zwlr_layer_shell_iface.method_count = 2;
    zwlr_layer_shell_iface.methods = layer_shell_reqs;
    zwlr_layer_shell_iface.event_count = 0;
    zwlr_layer_shell_iface.events = NULL;

    pres_fb_evt_types[0] = p_wl_output_iface;
    wp_presentation_feedback_iface.name = "wp_presentation_feedback";
    wp_presentation_feedback_iface.version = 1;
    wp_presentation_feedback_iface.method_count = 0;
    wp_presentation_feedback_iface.methods = NULL;
    wp_presentation_feedback_iface.event_count = 3;
    wp_presentation_feedback_iface.events = pres_fb_evts;

    pres_req_types[0] = p_wl_surface_iface;
    pres_req_types[1] = &wp_presentation_feedback_iface;

    wp_presentation_iface.name = "wp_presentation";
    wp_presentation_iface.version = 1;
    wp_presentation_iface.method_count = 2;
    wp_presentation_iface.methods = pres_reqs;
    wp_presentation_iface.event_count = 1;
    wp_presentation_iface.events = pres_evts;
}

typedef struct {
    struct wl_display *dpy;
    struct wl_proxy *registry;
    struct wl_proxy *compositor;
    struct wl_proxy *layer_shell;
    struct wl_proxy *presentation;
    struct wl_proxy *surface;
    struct wl_proxy *layer_surface;
    struct wl_proxy *frame_cb;
    struct wl_proxy *pres_fb;
    struct wl_egl_window *egl_win;
    EGLDisplay egl_dpy;
    EGLSurface egl_surf;
    EGLContext egl_ctx;
    uint64_t w, h;
    uint64_t new_w, new_h;
    int configured, closed, resized, ready, opaque;
    uint64_t flip_ns, refresh_ns;
    GLuint prog_bg, prog_sp;
    GLuint vao_bg, vao_sp, vbo_sp;
    GLuint tex_sky, tex_rays;
    GLuint tex_strip[12];
    uint64_t layers, sky_rows, bw, bh;
    float layer_top[12], layer_rows[12], layer_texw[12];
    GLint u_screen, u_layers, u_top, u_rows, u_texw, u_scroll, u_key, u_rays_dim, u_water;
    GLint sp_screen, sp_wash;
} GpuState;

static GpuState G;

static int load_libs(void) {
    if (lib_wl && lib_wlegl && lib_egl && lib_gl) return 0;
    lib_wl = dlopen("libwayland-client.so.0", RTLD_LAZY);
    lib_wlegl = dlopen("libwayland-egl.so.1", RTLD_LAZY);
    lib_egl = dlopen("libEGL.so.1", RTLD_LAZY);
    lib_gl = dlopen("libGLESv2.so.2", RTLD_LAZY);
    if (!lib_wl || !lib_wlegl || !lib_egl || !lib_gl) return -1;
#define LOAD(L, N) if (!(p_##N = dlsym(L, #N))) return -1
    LOAD(lib_wl, wl_display_connect);
    LOAD(lib_wl, wl_display_disconnect);
    LOAD(lib_wl, wl_display_get_fd);
    LOAD(lib_wl, wl_display_flush);
    LOAD(lib_wl, wl_display_roundtrip);
    LOAD(lib_wl, wl_display_dispatch_pending);
    LOAD(lib_wl, wl_display_prepare_read);
    LOAD(lib_wl, wl_display_read_events);
    LOAD(lib_wl, wl_display_cancel_read);
    LOAD(lib_wl, wl_proxy_add_listener);
    LOAD(lib_wl, wl_proxy_destroy);
    LOAD(lib_wl, wl_proxy_marshal_array_flags);
    p_wl_registry_iface = dlsym(lib_wl, "wl_registry_interface");
    p_wl_compositor_iface = dlsym(lib_wl, "wl_compositor_interface");
    p_wl_surface_iface = dlsym(lib_wl, "wl_surface_interface");
    p_wl_region_iface = dlsym(lib_wl, "wl_region_interface");
    p_wl_callback_iface = dlsym(lib_wl, "wl_callback_interface");
    p_wl_output_iface = dlsym(lib_wl, "wl_output_interface");
    if (!p_wl_registry_iface || !p_wl_compositor_iface || !p_wl_surface_iface || !p_wl_region_iface || !p_wl_callback_iface || !p_wl_output_iface) return -1;
    LOAD(lib_wlegl, wl_egl_window_create);
    LOAD(lib_wlegl, wl_egl_window_destroy);
    LOAD(lib_wlegl, wl_egl_window_resize);
    LOAD(lib_egl, eglGetDisplay);
    LOAD(lib_egl, eglInitialize);
    LOAD(lib_egl, eglTerminate);
    LOAD(lib_egl, eglBindAPI);
    LOAD(lib_egl, eglChooseConfig);
    LOAD(lib_egl, eglCreateWindowSurface);
    LOAD(lib_egl, eglDestroySurface);
    LOAD(lib_egl, eglCreateContext);
    LOAD(lib_egl, eglDestroyContext);
    LOAD(lib_egl, eglMakeCurrent);
    LOAD(lib_egl, eglSwapBuffers);
    LOAD(lib_egl, eglSwapInterval);
    LOAD(lib_gl, glViewport);
    LOAD(lib_gl, glClearColor);
    LOAD(lib_gl, glClear);
    LOAD(lib_gl, glEnable);
    LOAD(lib_gl, glDisable);
    LOAD(lib_gl, glBlendFunc);
    LOAD(lib_gl, glGenTextures);
    LOAD(lib_gl, glDeleteTextures);
    LOAD(lib_gl, glActiveTexture);
    LOAD(lib_gl, glBindTexture);
    LOAD(lib_gl, glTexParameteri);
    LOAD(lib_gl, glPixelStorei);
    LOAD(lib_gl, glTexImage2D);
    LOAD(lib_gl, glTexSubImage2D);
    LOAD(lib_gl, glCreateShader);
    LOAD(lib_gl, glShaderSource);
    LOAD(lib_gl, glCompileShader);
    LOAD(lib_gl, glGetShaderiv);
    LOAD(lib_gl, glDeleteShader);
    LOAD(lib_gl, glCreateProgram);
    LOAD(lib_gl, glAttachShader);
    LOAD(lib_gl, glLinkProgram);
    LOAD(lib_gl, glGetProgramiv);
    LOAD(lib_gl, glDeleteProgram);
    LOAD(lib_gl, glUseProgram);
    LOAD(lib_gl, glGetUniformLocation);
    LOAD(lib_gl, glUniform1i);
    LOAD(lib_gl, glUniform1fv);
    LOAD(lib_gl, glUniform4f);
    LOAD(lib_gl, glGenVertexArrays);
    LOAD(lib_gl, glDeleteVertexArrays);
    LOAD(lib_gl, glBindVertexArray);
    LOAD(lib_gl, glGenBuffers);
    LOAD(lib_gl, glDeleteBuffers);
    LOAD(lib_gl, glBindBuffer);
    LOAD(lib_gl, glBufferData);
    LOAD(lib_gl, glEnableVertexAttribArray);
    LOAD(lib_gl, glVertexAttribPointer);
    LOAD(lib_gl, glVertexAttribDivisor);
    LOAD(lib_gl, glDrawArrays);
    LOAD(lib_gl, glDrawArraysInstanced);
#undef LOAD
    init_ifaces();
    return 0;
}

static void on_registry_global(void *data, struct wl_proxy *reg, uint32_t name, const char *iface, uint32_t ver) {
    (void)data; (void)ver;
    if (!strcmp(iface, "wl_compositor")) {
        union wl_argument a[4] = { { .u = name }, { .s = iface }, { .u = 4 }, { .o = NULL } };
        G.compositor = p_wl_proxy_marshal_array_flags(reg, 0, p_wl_compositor_iface, 4, 0, a);
    } else if (!strcmp(iface, "zwlr_layer_shell_v1")) {
        union wl_argument a[4] = { { .u = name }, { .s = iface }, { .u = 1 }, { .o = NULL } };
        G.layer_shell = p_wl_proxy_marshal_array_flags(reg, 0, &zwlr_layer_shell_iface, 1, 0, a);
    } else if (!strcmp(iface, "wp_presentation")) {
        union wl_argument a[4] = { { .u = name }, { .s = iface }, { .u = 1 }, { .o = NULL } };
        G.presentation = p_wl_proxy_marshal_array_flags(reg, 0, &wp_presentation_iface, 1, 0, a);
    }
}

static void on_registry_remove(void *data, struct wl_proxy *reg, uint32_t name) { (void)data; (void)reg; (void)name; }

static void (*registry_listener[2])(void) = { (void (*)(void))on_registry_global, (void (*)(void))on_registry_remove };

static void on_layer_configure(void *data, struct wl_proxy *ls, uint32_t serial, uint32_t w, uint32_t h) {
    (void)data;
    union wl_argument a[1] = { { .u = serial } };
    p_wl_proxy_marshal_array_flags(ls, 6, NULL, 1, 0, a);
    if (G.configured && (w != G.w || h != G.h)) {
        G.resized = 1;
        G.new_w = w;
        G.new_h = h;
    } else {
        G.w = w;
        G.h = h;
        G.configured = 1;
    }
}

static void on_layer_closed(void *data, struct wl_proxy *ls) { (void)data; (void)ls; G.closed = 1; }

static void (*layer_listener[2])(void) = { (void (*)(void))on_layer_configure, (void (*)(void))on_layer_closed };

static void on_frame_done(void *data, struct wl_proxy *cb, uint32_t time) {
    (void)data; (void)time;
    p_wl_proxy_destroy(cb);
    if (G.frame_cb == cb) G.frame_cb = NULL;
    G.ready = 1;
}

static void (*frame_listener[1])(void) = { (void (*)(void))on_frame_done };

static void on_pres_clock(void *data, struct wl_proxy *p, uint32_t clk) { (void)data; (void)p; (void)clk; }
static void (*pres_listener[1])(void) = { (void (*)(void))on_pres_clock };

static void on_pres_sync(void *data, struct wl_proxy *fb, struct wl_proxy *out) { (void)data; (void)fb; (void)out; }
static void on_pres_presented(void *data, struct wl_proxy *fb, uint32_t sec_hi, uint32_t sec_lo, uint32_t nsec, uint32_t refresh, uint32_t seq_hi, uint32_t seq_lo, uint32_t flags) {
    (void)data; (void)seq_hi; (void)seq_lo; (void)flags;
    G.flip_ns = (((uint64_t)sec_hi << 32) | (uint64_t)sec_lo) * 1000000000ULL + (uint64_t)nsec;
    G.refresh_ns = (uint64_t)refresh;
    p_wl_proxy_destroy(fb);
    if (G.pres_fb == fb) G.pres_fb = NULL;
}
static void on_pres_discarded(void *data, struct wl_proxy *fb) {
    (void)data;
    p_wl_proxy_destroy(fb);
    if (G.pres_fb == fb) G.pres_fb = NULL;
}
static void (*pres_fb_listener[3])(void) = { (void (*)(void))on_pres_sync, (void (*)(void))on_pres_presented, (void (*)(void))on_pres_discarded };

static const char *BG_VS =
    "#version 300 es\n"
    "void main() {\n"
    "  vec2 p = vec2((gl_VertexID == 1) ? 3.0 : -1.0, (gl_VertexID == 2) ? 3.0 : -1.0);\n"
    "  gl_Position = vec4(p, 0.0, 1.0);\n"
    "}\n";

static const char *BG_FS =
    "#version 300 es\n"
    "precision highp float;\n"
    "out vec4 fragColor;\n"
    "uniform vec4 u_screen;\n"
    "uniform int u_layers;\n"
    "uniform float u_top[12];\n"
    "uniform float u_rows[12];\n"
    "uniform float u_texw[12];\n"
    "uniform float u_scroll[12];\n"
    "uniform vec4 u_key;\n"
    "uniform vec4 u_rays_dim;\n"
    "uniform vec4 u_water;\n"
    "uniform sampler2D u_sky;\n"
    "uniform sampler2D u_rays;\n"
    "uniform sampler2D u_s0, u_s1, u_s2, u_s3, u_s4, u_s5, u_s6, u_s7, u_s8;\n"
    "float knot(int ix, int iy, uint seed) {\n"
    "  uint h = (uint(ix) * 0x9E3779B1u) ^ (uint(iy) * 0x85EBCA77u) ^ (seed * 0xC2B2AE3Du);\n"
    "  h = (h ^ (h >> 15u)) * 0x2C1B3C6Du;\n"
    "  h = (h ^ (h >> 13u)) * 0x297A2D39u;\n"
    "  h = h ^ (h >> 16u);\n"
    "  return float(h >> 8u) * 0.000000059604644775390625;\n"
    "}\n"
    "float vnoise(float x, float y, uint seed) {\n"
    "  float fx = floor(x); float fy = floor(y);\n"
    "  int ix = int(fx); int iy = int(fy);\n"
    "  float u = x - fx; float v = y - fy;\n"
    "  float su = u * u * (3.0 - 2.0 * u); float sv = v * v * (3.0 - 2.0 * v);\n"
    "  float a = knot(ix, iy, seed); float b = knot(ix + 1, iy, seed);\n"
    "  float c = knot(ix, iy + 1, seed); float d = knot(ix + 1, iy + 1, seed);\n"
    "  float p = a + (b - a) * su;\n"
    "  return p + (c + (d - c) * su - p) * sv;\n"
    "}\n"
    "#define STEP(N, SAMP) \\\n"
    "  if (N < u_layers && acc.a < 0.992 && py >= u_top[N] && py < u_top[N] + u_rows[N]) { \\\n"
    "    float u = (u_scroll[N] + px) / u_texw[N]; \\\n"
    "    float v = (py - u_top[N]) / u_rows[N]; \\\n"
    "    vec4 s = texture(SAMP, vec2(u, v)).bgra; \\\n"
    "    if (N == 7 && u_water.x > 0.5 && py >= u_water.y && acc.a < 0.01 && s.a > 0.994 && s.a < 0.9985) { \\\n"
    "      float yw = floor(py) / u_screen.z; \\\n"
    "      float deep = 0.30 * smoothstep(1434.0, 1364.0, yw); \\\n"
    "      float xw = floor(px) / u_screen.z + u_water.z; \\\n"
    "      float a = deep * smoothstep(0.62, 0.80, vnoise(xw / 46.0 + u_water.w, yw / 6.0, 283u)); \\\n"
    "      s.rgb = vec3(0.611765, 0.964706, 1.0) * a + s.rgb * (1.0 - a); \\\n"
    "      s.a = 1.0; \\\n"
    "    } \\\n"
    "    acc.rgb += (1.0 - acc.a) * s.rgb; \\\n"
    "    acc.a += (1.0 - acc.a) * s.a; \\\n"
    "  }\n"
    "void main() {\n"
    "  float px = gl_FragCoord.x;\n"
    "  float py = u_screen.y - gl_FragCoord.y;\n"
    "  vec4 acc = vec4(0.0);\n"
    "  STEP(8, u_s8)\n"
    "  STEP(7, u_s7)\n"
    "  STEP(6, u_s6)\n"
    "  STEP(5, u_s5)\n"
    "  STEP(4, u_s4)\n"
    "  STEP(3, u_s3)\n"
    "  STEP(2, u_s2)\n"
    "  STEP(1, u_s1)\n"
    "  STEP(0, u_s0)\n"
    "  if (acc.a < 0.992) {\n"
    "    vec3 sky = texture(u_sky, vec2(px / u_screen.x, min(py, u_screen.w - 0.5) / u_screen.w)).bgr;\n"
    "    acc.rgb += (1.0 - acc.a) * sky;\n"
    "  }\n"
    "  if (u_key.w > 0.5 && py <= u_rays_dim.z) {\n"
    "    float ru = (px + 4.0) / (8.0 * u_rays_dim.x);\n"
    "    float rv = clamp(py / 8.0, 0.5, u_rays_dim.y - 0.5) / u_rays_dim.y;\n"
    "    float k = texture(u_rays, vec2(ru, rv)).r;\n"
    "    if (k > 0.0039) acc.rgb = mix(acc.rgb, u_key.rgb, k);\n"
    "  }\n"
    "  fragColor = vec4(acc.rgb, 1.0);\n"
    "}\n";

static const char *SP_VS =
    "#version 300 es\n"
    "layout(location = 0) in vec4 a_pos;\n"
    "layout(location = 1) in vec4 a_col;\n"
    "layout(location = 2) in vec4 a_ext;\n"
    "uniform vec4 u_screen;\n"
    "out vec2 v_d;\n"
    "out vec4 v_pos;\n"
    "out vec4 v_col;\n"
    "out vec4 v_ext;\n"
    "void main() {\n"
    "  vec2 c[6] = vec2[6](vec2(-1.0,-1.0), vec2(1.0,-1.0), vec2(1.0,1.0), vec2(-1.0,-1.0), vec2(1.0,1.0), vec2(-1.0,1.0));\n"
    "  vec2 q = c[gl_VertexID];\n"
    "  float rad = (a_ext.x < 0.5) ? max(a_pos.z + 1.0, a_pos.w) + 1.0 : ((a_ext.x < 1.5) ? a_pos.z + 4.0 : 148.0);\n"
    "  vec2 wpos = a_pos.xy + q * rad;\n"
    "  v_d = q * rad;\n"
    "  if (a_ext.x > 2.5) {\n"
    "    float pad = a_pos.z + 1.5;\n"
    "    v_d = vec2((q.x < 0.0) ? a_pos.w + pad : -pad, q.y * pad);\n"
    "    wpos = a_pos.xy - a_ext.yz * v_d.x + vec2(a_ext.z, -a_ext.y) * v_d.y;\n"
    "  }\n"
    "  vec2 p = wpos * u_screen.z;\n"
    "  vec2 ndc = vec2(p.x / u_screen.x * 2.0 - 1.0, 1.0 - p.y / u_screen.y * 2.0);\n"
    "  gl_Position = vec4(ndc, 0.0, 1.0);\n"
    "  v_pos = a_pos;\n"
    "  v_col = a_col;\n"
    "  v_ext = a_ext;\n"
    "}\n";

static const char *SP_FS =
    "#version 300 es\n"
    "precision highp float;\n"
    "in vec2 v_d;\n"
    "in vec4 v_pos;\n"
    "in vec4 v_col;\n"
    "in vec4 v_ext;\n"
    "uniform vec4 u_wash;\n"
    "out vec4 fragColor;\n"
    "float cut_f(float d, float s) { return clamp(0.5 - d / s, 0.0, 1.0); }\n"
    "void main() {\n"
    "  if (v_ext.x < 0.5) {\n"
    "    float q = length(v_d);\n"
    "    float core = cut_f(q - v_pos.z, 1.6);\n"
    "    float far = max(0.0, 1.0 - q / max(v_pos.w, 0.01));\n"
    "    float glow = (v_pos.w > 0.0) ? (0.46 * far * far * far) : 0.0;\n"
    "    float a = (core + glow * (1.0 - core)) * v_col.w;\n"
    "    if (a < 0.004) discard;\n"
    "    fragColor = vec4(v_col.rgb * a, a);\n"
    "  } else if (v_ext.x < 1.5) {\n"
    "    float a = cut_f(length(v_d) - v_pos.z, 5.0) * v_col.w;\n"
    "    if (a < 0.004) discard;\n"
    "    fragColor = vec4(v_col.rgb * a, a);\n"
    "  } else if (v_ext.x > 2.5) {\n"
    "    float back = v_d.x; float side = abs(v_d.y); float a;\n"
    "    if (v_ext.w <= 0.0) {\n"
    "      a = cut_f(length(vec2(back - clamp(back, 0.0, v_pos.w), side)) - v_pos.z, 1.2);\n"
    "    } else {\n"
    "      a = cut_f(max(abs(back), side) - v_pos.z, 1.0);\n"
    "      if (back >= 0.0 && back <= v_pos.w) a = max(a, cut_f(side - v_pos.z * 0.62, 1.0) * v_ext.w * (1.0 - back / v_pos.w));\n"
    "    }\n"
    "    a *= v_col.w;\n"
    "    if (a < 0.004) discard;\n"
    "    fragColor = vec4(v_col.rgb * a, a);\n"
    "  } else {\n"
    "    float dx = v_d.x; float ry = -v_d.y;\n"
    "    float r2 = dx * dx + ry * ry;\n"
    "    vec3 wash = u_wash.rgb; vec3 glow = v_col.rgb;\n"
    "    if (r2 < 81.0) {\n"
    "      float a = cut_f(sqrt(r2) - 8.0, 1.8);\n"
    "      if (a <= 0.0) discard;\n"
    "      vec3 c = min(vec3(0.419608, 0.258824, 0.219608) * wash * glow, vec3(1.0));\n"
    "      fragColor = vec4(c * a, a);\n"
    "      return;\n"
    "    }\n"
    "    if (r2 >= 21316.0) discard;\n"
    "    float sn = v_ext.y; float cs = v_ext.z;\n"
    "    float u0 = dx * cs + ry * sn; float v0 = ry * cs - dx * sn;\n"
    "    if (abs(u0) > 27.0 && abs(v0) > 27.0) discard;\n"
    "    float u = 0.0; float v = 0.0;\n"
    "    if (u0 > 4.0 && v0 > -4.0 && v0 < 26.0) { u = u0; v = v0; }\n"
    "    else if (v0 > 4.0 && u0 > -26.0 && u0 < 4.0) { u = v0; v = -u0; }\n"
    "    else if (u0 < -4.0 && v0 > -26.0 && v0 < 4.0) { u = -u0; v = -v0; }\n"
    "    else if (v0 < -4.0 && u0 > -4.0 && u0 < 26.0) { u = -v0; v = u0; }\n"
    "    else discard;\n"
    "    if (u >= 144.0) discard;\n"
    "    float spar = abs(v) - 2.6;\n"
    "    if (spar < 1.0) {\n"
    "      float a = cut_f(spar, 1.8);\n"
    "      if (a <= 0.0) discard;\n"
    "      vec3 c = min(vec3(0.419608, 0.258824, 0.219608) * wash * glow, vec3(1.0));\n"
    "      fragColor = vec4(c * a, a);\n"
    "      return;\n"
    "    }\n"
    "    float cloth = max(max(30.0 - u, u - 138.0), max(3.0 - v, v - 25.0));\n"
    "    if (cloth >= 0.0) discard;\n"
    "    float a = cut_f(cloth, 1.8);\n"
    "    if (a <= 0.0) discard;\n"
    "    float weave = max(cloth + 2.6, 2.0 - fract((u - 30.0) / 18.0) * 18.0);\n"
    "    vec3 sheet = mix(vec3(0.964706, 0.901961, 0.768627), vec3(0.850980, 0.662745, 0.541176), smoothstep(4.0, 25.0, v));\n"
    "    vec3 base = (weave > 0.0) ? vec3(0.494118, 0.317647, 0.274510) : sheet;\n"
    "    vec3 c = min(base * wash * glow, vec3(1.0));\n"
    "    fragColor = vec4(c * a, a);\n"
    "  }\n"
    "}\n";

static GLuint make_shader(GLenum kind, const char *src) {
    GLuint s = p_glCreateShader(kind);
    p_glShaderSource(s, 1, &src, NULL);
    p_glCompileShader(s);
    GLint ok = 0;
    p_glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) { p_glDeleteShader(s); return 0; }
    return s;
}

static GLuint make_program(const char *vs_src, const char *fs_src) {
    GLuint vs = make_shader(GL_VERTEX_SHADER, vs_src);
    GLuint fs = make_shader(GL_FRAGMENT_SHADER, fs_src);
    if (!vs || !fs) { if (vs) p_glDeleteShader(vs); if (fs) p_glDeleteShader(fs); return 0; }
    GLuint p = p_glCreateProgram();
    p_glAttachShader(p, vs);
    p_glAttachShader(p, fs);
    p_glLinkProgram(p);
    p_glDeleteShader(vs);
    p_glDeleteShader(fs);
    GLint ok = 0;
    p_glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) { p_glDeleteProgram(p); return 0; }
    return p;
}

static void set_opaque(int yes) {
    if (G.opaque == yes || !G.surface || !G.compositor) return;
    G.opaque = yes;
    if (yes) {
        union wl_argument cr[1] = { { .o = NULL } };
        struct wl_proxy *reg = p_wl_proxy_marshal_array_flags(G.compositor, 1, p_wl_region_iface, 4, 0, cr);
        union wl_argument ad[4] = { { .i = 0 }, { .i = 0 }, { .i = (int32_t)G.w }, { .i = (int32_t)G.h } };
        p_wl_proxy_marshal_array_flags(reg, 1, NULL, 4, 0, ad);
        union wl_argument so[1] = { { .o = reg } };
        p_wl_proxy_marshal_array_flags(G.surface, 4, NULL, 4, 0, so);
        union wl_argument de[1] = { { .i = 0 } };
        p_wl_proxy_marshal_array_flags(reg, 0, NULL, 4, 1, de);
    } else {
        union wl_argument so[1] = { { .o = NULL } };
        p_wl_proxy_marshal_array_flags(G.surface, 4, NULL, 4, 0, so);
    }
}

static void arm_callbacks(void) {
    if (!G.frame_cb) {
        union wl_argument a[1] = { { .o = NULL } };
        G.frame_cb = p_wl_proxy_marshal_array_flags(G.surface, 3, p_wl_callback_iface, 4, 0, a);
        p_wl_proxy_add_listener(G.frame_cb, frame_listener, NULL);
        G.ready = 0;
    }
    if (G.presentation && !G.pres_fb) {
        union wl_argument a[2] = { { .o = G.surface }, { .o = NULL } };
        G.pres_fb = p_wl_proxy_marshal_array_flags(G.presentation, 1, &wp_presentation_feedback_iface, 1, 0, a);
        p_wl_proxy_add_listener(G.pres_fb, pres_fb_listener, NULL);
    }
}

void lull_gpu_close(void) {
    if (G.egl_dpy != EGL_NO_DISPLAY) {
        p_eglMakeCurrent(G.egl_dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        if (G.tex_sky) p_glDeleteTextures(1, &G.tex_sky);
        if (G.tex_rays) p_glDeleteTextures(1, &G.tex_rays);
        for (int i = 0; i < 12; i++) if (G.tex_strip[i]) p_glDeleteTextures(1, &G.tex_strip[i]);
        if (G.vbo_sp) p_glDeleteBuffers(1, &G.vbo_sp);
        if (G.vao_sp) p_glDeleteVertexArrays(1, &G.vao_sp);
        if (G.vao_bg) p_glDeleteVertexArrays(1, &G.vao_bg);
        if (G.prog_bg) p_glDeleteProgram(G.prog_bg);
        if (G.prog_sp) p_glDeleteProgram(G.prog_sp);
        if (G.egl_ctx != EGL_NO_CONTEXT) p_eglDestroyContext(G.egl_dpy, G.egl_ctx);
        if (G.egl_surf != EGL_NO_SURFACE) p_eglDestroySurface(G.egl_dpy, G.egl_surf);
        p_eglTerminate(G.egl_dpy);
    }
    if (G.egl_win) p_wl_egl_window_destroy(G.egl_win);
    if (G.frame_cb) p_wl_proxy_destroy(G.frame_cb);
    if (G.pres_fb) p_wl_proxy_destroy(G.pres_fb);
    if (G.layer_surface) {
        union wl_argument a[1] = { { .i = 0 } };
        p_wl_proxy_marshal_array_flags(G.layer_surface, 7, NULL, 1, 1, a);
    }
    if (G.surface) {
        union wl_argument a[1] = { { .i = 0 } };
        p_wl_proxy_marshal_array_flags(G.surface, 0, NULL, 4, 1, a);
    }
    if (G.presentation) p_wl_proxy_destroy(G.presentation);
    if (G.layer_shell) p_wl_proxy_destroy(G.layer_shell);
    if (G.compositor) p_wl_proxy_destroy(G.compositor);
    if (G.registry) p_wl_proxy_destroy(G.registry);
    if (G.dpy) p_wl_display_disconnect(G.dpy);
    memset(&G, 0, sizeof G);
}

int32_t lull_gpu_open(uint64_t *dims, size_t n) {
    const char *no_gpu = getenv("LULL_NO_GPU");
    if (no_gpu && no_gpu[0] && strcmp(no_gpu, "0") != 0) return -1;
    if (n < 2) return -1;
    if (load_libs() != 0) return -1;
    memset(&G, 0, sizeof G);
    G.ready = 1;
    G.opaque = -1;
    G.dpy = p_wl_display_connect(NULL);
    if (!G.dpy) goto fail;
    {
        union wl_argument a[1] = { { .o = NULL } };
        G.registry = p_wl_proxy_marshal_array_flags((struct wl_proxy *)G.dpy, 1, p_wl_registry_iface, 1, 0, a);
    }
    p_wl_proxy_add_listener(G.registry, registry_listener, NULL);
    p_wl_display_roundtrip(G.dpy);
    if (!G.compositor || !G.layer_shell) goto fail;
    if (G.presentation) p_wl_proxy_add_listener(G.presentation, pres_listener, NULL);
    {
        union wl_argument a[1] = { { .o = NULL } };
        G.surface = p_wl_proxy_marshal_array_flags(G.compositor, 0, p_wl_surface_iface, 4, 0, a);
        struct wl_proxy *empty = p_wl_proxy_marshal_array_flags(G.compositor, 1, p_wl_region_iface, 4, 0, a);
        union wl_argument si[1] = { { .o = empty } };
        p_wl_proxy_marshal_array_flags(G.surface, 5, NULL, 4, 0, si);
        union wl_argument de[1] = { { .i = 0 } };
        p_wl_proxy_marshal_array_flags(empty, 0, NULL, 4, 1, de);
    }
    {
        union wl_argument a[5] = { { .o = NULL }, { .o = G.surface }, { .o = NULL }, { .u = 3 }, { .s = "lull" } };
        G.layer_surface = p_wl_proxy_marshal_array_flags(G.layer_shell, 0, &zwlr_layer_surface_iface, 1, 0, a);
        p_wl_proxy_add_listener(G.layer_surface, layer_listener, NULL);
        union wl_argument an[1] = { { .u = 15 } };
        p_wl_proxy_marshal_array_flags(G.layer_surface, 1, NULL, 1, 0, an);
        union wl_argument ex[1] = { { .i = -1 } };
        p_wl_proxy_marshal_array_flags(G.layer_surface, 2, NULL, 1, 0, ex);
        union wl_argument kb[1] = { { .u = 0 } };
        p_wl_proxy_marshal_array_flags(G.layer_surface, 4, NULL, 1, 0, kb);
        union wl_argument cm[1] = { { .i = 0 } };
        p_wl_proxy_marshal_array_flags(G.surface, 6, NULL, 4, 0, cm);
    }
    p_wl_display_roundtrip(G.dpy);
    if (!G.configured || G.closed || G.w < 16 || G.h < 8) goto fail;
    G.egl_win = p_wl_egl_window_create((struct wl_surface *)G.surface, (int)G.w, (int)G.h);
    if (!G.egl_win) goto fail;
    G.egl_dpy = p_eglGetDisplay(G.dpy);
    if (G.egl_dpy == EGL_NO_DISPLAY) goto fail;
    EGLint maj = 0, min = 0;
    if (!p_eglInitialize(G.egl_dpy, &maj, &min)) goto fail;
    if (!p_eglBindAPI(EGL_OPENGL_ES_API)) goto fail;
    EGLint cfg_attr[] = {
        EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
        EGL_NONE
    };
    EGLConfig cfg = NULL;
    EGLint ncfg = 0;
    if (!p_eglChooseConfig(G.egl_dpy, cfg_attr, &cfg, 1, &ncfg) || ncfg < 1) goto fail;
    G.egl_surf = p_eglCreateWindowSurface(G.egl_dpy, cfg, G.egl_win, NULL);
    if (G.egl_surf == EGL_NO_SURFACE) goto fail;
    EGLint ctx_attr[] = { EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE };
    G.egl_ctx = p_eglCreateContext(G.egl_dpy, cfg, EGL_NO_CONTEXT, ctx_attr);
    if (G.egl_ctx == EGL_NO_CONTEXT) goto fail;
    if (!p_eglMakeCurrent(G.egl_dpy, G.egl_surf, G.egl_surf, G.egl_ctx)) goto fail;
    p_eglSwapInterval(G.egl_dpy, 0);
    G.prog_bg = make_program(BG_VS, BG_FS);
    G.prog_sp = make_program(SP_VS, SP_FS);
    if (!G.prog_bg || !G.prog_sp) goto fail;
    p_glGenVertexArrays(1, &G.vao_bg);
    p_glGenVertexArrays(1, &G.vao_sp);
    p_glGenBuffers(1, &G.vbo_sp);
    p_glBindVertexArray(G.vao_sp);
    p_glBindBuffer(GL_ARRAY_BUFFER, G.vbo_sp);
    for (GLuint loc = 0; loc < 3; loc++) {
        p_glEnableVertexAttribArray(loc);
        p_glVertexAttribPointer(loc, 4, GL_FLOAT, GL_FALSE, 48, (const void *)(uintptr_t)(loc * 16));
        p_glVertexAttribDivisor(loc, 1);
    }
    p_glBindVertexArray(0);
    p_glUseProgram(G.prog_bg);
    G.u_screen = p_glGetUniformLocation(G.prog_bg, "u_screen");
    G.u_layers = p_glGetUniformLocation(G.prog_bg, "u_layers");
    G.u_top = p_glGetUniformLocation(G.prog_bg, "u_top");
    G.u_rows = p_glGetUniformLocation(G.prog_bg, "u_rows");
    G.u_texw = p_glGetUniformLocation(G.prog_bg, "u_texw");
    G.u_scroll = p_glGetUniformLocation(G.prog_bg, "u_scroll");
    G.u_key = p_glGetUniformLocation(G.prog_bg, "u_key");
    G.u_rays_dim = p_glGetUniformLocation(G.prog_bg, "u_rays_dim");
    G.u_water = p_glGetUniformLocation(G.prog_bg, "u_water");
    p_glUniform1i(p_glGetUniformLocation(G.prog_bg, "u_sky"), 0);
    p_glUniform1i(p_glGetUniformLocation(G.prog_bg, "u_rays"), 1);
    for (int i = 0; i < 9; i++) {
        char nm[8];
        snprintf(nm, sizeof nm, "u_s%d", i);
        p_glUniform1i(p_glGetUniformLocation(G.prog_bg, nm), 2 + i);
    }
    G.sp_screen = p_glGetUniformLocation(G.prog_sp, "u_screen");
    G.sp_wash = p_glGetUniformLocation(G.prog_sp, "u_wash");
    dims[0] = G.w;
    dims[1] = G.h;
    return 0;
fail:
    lull_gpu_close();
    return -1;
}

int32_t lull_gpu_scene(uint64_t layers, uint64_t sky_rows, uint64_t bw, uint64_t bh, const uint64_t *meta, size_t nmeta) {
    if (layers > 9 || nmeta < layers * 3) return -1;
    if (G.tex_sky) p_glDeleteTextures(1, &G.tex_sky);
    if (G.tex_rays) p_glDeleteTextures(1, &G.tex_rays);
    for (int i = 0; i < 12; i++) if (G.tex_strip[i]) { p_glDeleteTextures(1, &G.tex_strip[i]); G.tex_strip[i] = 0; }
    G.layers = layers;
    G.sky_rows = sky_rows;
    G.bw = bw;
    G.bh = bh;
    p_glGenTextures(1, &G.tex_sky);
    p_glBindTexture(GL_TEXTURE_2D, G.tex_sky);
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    p_glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, (GLsizei)G.w, (GLsizei)sky_rows, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);

    p_glGenTextures(1, &G.tex_rays);
    p_glBindTexture(GL_TEXTURE_2D, G.tex_rays);
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    p_glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    p_glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, (GLsizei)bw, (GLsizei)bh, 0, GL_RED, GL_UNSIGNED_BYTE, NULL);
    p_glPixelStorei(GL_UNPACK_ALIGNMENT, 4);

    for (uint64_t i = 0; i < layers; i++) {
        uint64_t top = meta[i * 3];
        uint64_t rows = meta[i * 3 + 1];
        uint64_t ring = meta[i * 3 + 2];
        uint64_t tw = ring * 16;
        G.layer_top[i] = (float)top;
        G.layer_rows[i] = (float)rows;
        G.layer_texw[i] = (float)tw;
        p_glGenTextures(1, &G.tex_strip[i]);
        p_glBindTexture(GL_TEXTURE_2D, G.tex_strip[i]);
        p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        p_glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, (GLsizei)tw, (GLsizei)rows, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    }
    return 0;
}

void lull_gpu_sky(const uint32_t *px, size_t n, uint64_t w, uint64_t rows) {
    if (n < w * rows || !G.tex_sky) return;
    p_glBindTexture(GL_TEXTURE_2D, G.tex_sky);
    p_glPixelStorei(GL_UNPACK_ROW_LENGTH, (GLint)w);
    p_glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, (GLsizei)G.w, (GLsizei)rows, GL_RGBA, GL_UNSIGNED_BYTE, px);
    p_glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
}

void lull_gpu_col(uint64_t layer, const uint32_t *px, size_t n, uint64_t stride, uint64_t rows, uint64_t k0, uint64_t kcount) {
    if (layer >= G.layers || !G.tex_strip[layer] || n < stride * rows) return;
    p_glBindTexture(GL_TEXTURE_2D, G.tex_strip[layer]);
    p_glPixelStorei(GL_UNPACK_ROW_LENGTH, (GLint)stride);
    p_glTexSubImage2D(GL_TEXTURE_2D, 0, (GLint)(k0 * 16), 0, (GLsizei)(kcount * 16), (GLsizei)rows, GL_RGBA, GL_UNSIGNED_BYTE, px + k0 * 16);
    p_glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
}

void lull_gpu_rays(const uint8_t *rays, size_t n, uint64_t bw, uint64_t bh) {
    if (n < bw * bh || !G.tex_rays) return;
    p_glBindTexture(GL_TEXTURE_2D, G.tex_rays);
    p_glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    p_glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, (GLsizei)bw, (GLsizei)bh, GL_RED, GL_UNSIGNED_BYTE, rays);
    p_glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
}

int32_t lull_gpu_draw(const float *params, size_t np, const float *scrolls, size_t ns, const float *sprites, size_t nsp) {
    if (np < 16 || ns < G.layers) return -1;
    set_opaque(1);
    p_glViewport(0, 0, (GLsizei)G.w, (GLsizei)G.h);
    p_glDisable(GL_BLEND);
    p_glUseProgram(G.prog_bg);
    p_glUniform4f(G.u_screen, (float)G.w, (float)G.h, params[0], (float)G.sky_rows);
    p_glUniform1i(G.u_layers, (GLint)G.layers);
    p_glUniform1fv(G.u_top, (GLsizei)G.layers, G.layer_top);
    p_glUniform1fv(G.u_rows, (GLsizei)G.layers, G.layer_rows);
    p_glUniform1fv(G.u_texw, (GLsizei)G.layers, G.layer_texw);
    p_glUniform1fv(G.u_scroll, (GLsizei)G.layers, scrolls);
    p_glUniform4f(G.u_key, params[1], params[2], params[3], params[4]);
    p_glUniform4f(G.u_rays_dim, (float)G.bw, (float)G.bh, params[5], 0.0f);
    p_glUniform4f(G.u_water, params[6], params[7], params[8], params[9]);
    p_glActiveTexture(GL_TEXTURE0);
    p_glBindTexture(GL_TEXTURE_2D, G.tex_sky);
    p_glActiveTexture(GL_TEXTURE0 + 1);
    p_glBindTexture(GL_TEXTURE_2D, G.tex_rays);
    for (uint64_t i = 0; i < G.layers; i++) {
        p_glActiveTexture(GL_TEXTURE0 + 2 + (GLenum)i);
        p_glBindTexture(GL_TEXTURE_2D, G.tex_strip[i]);
    }
    p_glBindVertexArray(G.vao_bg);
    p_glDrawArrays(GL_TRIANGLES, 0, 3);
    size_t count = nsp / 12;
    if (count > 0) {
        p_glEnable(GL_BLEND);
        p_glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        p_glUseProgram(G.prog_sp);
        p_glUniform4f(G.sp_screen, (float)G.w, (float)G.h, params[0], 0.0f);
        p_glUniform4f(G.sp_wash, params[10], params[11], params[12], 1.0f);
        p_glBindVertexArray(G.vao_sp);
        p_glBindBuffer(GL_ARRAY_BUFFER, G.vbo_sp);
        p_glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(count * 48), sprites, GL_STREAM_DRAW);
        p_glDrawArraysInstanced(GL_TRIANGLES, 0, 6, (GLsizei)count);
        p_glDisable(GL_BLEND);
    }
    arm_callbacks();
    if (!p_eglSwapBuffers(G.egl_dpy, G.egl_surf)) return -1;
    p_wl_display_flush(G.dpy);
    return 0;
}

int32_t lull_gpu_hide(void) {
    set_opaque(0);
    p_glViewport(0, 0, (GLsizei)G.w, (GLsizei)G.h);
    p_glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
    p_glClear(GL_COLOR_BUFFER_BIT);
    arm_callbacks();
    if (!p_eglSwapBuffers(G.egl_dpy, G.egl_surf)) return -1;
    p_wl_display_flush(G.dpy);
    return 0;
}

int32_t lull_gpu_poll(int32_t ms, uint64_t *info, size_t n) {
    if (!G.dpy || n < 5) return -1;
    while (p_wl_display_prepare_read(G.dpy) != 0) {
        if (p_wl_display_dispatch_pending(G.dpy) < 0) { G.closed = 1; break; }
    }
    if (!G.closed) {
        if (p_wl_display_flush(G.dpy) < 0 && errno != EAGAIN) {
            p_wl_display_cancel_read(G.dpy);
            G.closed = 1;
        } else {
            struct pollfd p = { p_wl_display_get_fd(G.dpy), POLLIN, 0 };
            int r = poll(&p, 1, ms);
            if (r > 0) {
                if (p_wl_display_read_events(G.dpy) < 0) G.closed = 1;
            } else {
                p_wl_display_cancel_read(G.dpy);
            }
            if (!G.closed && p_wl_display_dispatch_pending(G.dpy) < 0) G.closed = 1;
        }
    }
    info[0] = (uint64_t)G.ready;
    info[1] = (uint64_t)G.closed;
    info[2] = (uint64_t)G.resized;
    info[3] = G.flip_ns;
    info[4] = G.refresh_ns;
    return 0;
}
