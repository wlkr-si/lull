#import <Cocoa/Cocoa.h>
#import <IOKit/ps/IOPSKeys.h>
#import <IOKit/ps/IOPowerSources.h>
#import <IOKit/pwr_mgt/IOPMLib.h>
#import <IOSurface/IOSurface.h>
#import <Metal/Metal.h>
#import <QuartzCore/QuartzCore.h>
#include <dlfcn.h>
#include <libproc.h>
#include <stdlib.h>
#include <string.h>

enum { MOST = 8, PAGES = 3 };
static const CGFloat TALLEST = 1600;

typedef struct {
    IOSurfaceRef page[PAGES];
    size_t stale[PAGES];
    size_t w, h;
} Glass;

typedef struct {
    CAMetalLayer *layer;
    id<MTLTexture> sky;
    id<MTLTexture> rays;
    id<MTLTexture> strip[9];
    uint64_t layers, sky_rows, bw, bh;
    float top[9], rows[9], texw[9];
} MetalGlass;

typedef struct {
    float screen[4];
    float key[4];
    float rays_dim[4];
    float water[4];
    float wash[4];
    uint32_t layers;
    uint32_t pad[3];
    float top[12];
    float rows[12];
    float texw[12];
    float scroll[12];
} BgUniforms;

static NSWindow *covers[MOST];
static Glass glass[MOST];
static MetalGlass mglass[MOST];
static id<MTLDevice> mtl_dev;
static id<MTLCommandQueue> mtl_q;
static id<MTLRenderPipelineState> mtl_bg_pso;
static id<MTLRenderPipelineState> mtl_sp_pso;
static id<MTLSamplerState> mtl_samp_strip;
static id<MTLSamplerState> mtl_samp_sky;
static id<MTLSamplerState> mtl_samp_rays;
static int mtl_inited;
static int mtl_ok;
static BOOL shown;
static int changed, picked;
static BOOL locked, asleep, elsewhere;
static CFTimeInterval touched;
static NSStatusItem *item;
static IOPMAssertionID held;
static int holding;

@interface LullMenu : NSObject
- (void)pick:(NSMenuItem *)sender;
@end

@implementation LullMenu
- (void)pick:(NSMenuItem *)sender { picked = (int)sender.tag; }
@end

static LullMenu *menu_target;

static NSArray<NSScreen *> *screens(void) {
    NSArray<NSScreen *> *all = [NSScreen.screens sortedArrayUsingComparator:^NSComparisonResult(NSScreen *a, NSScreen *b) {
        if (a.frame.origin.x == b.frame.origin.x) return NSOrderedSame;
        return a.frame.origin.x < b.frame.origin.x ? NSOrderedAscending : NSOrderedDescending;
    }];
    return all.count > MOST ? [all subarrayWithRange:NSMakeRange(0, MOST)] : all;
}

static void hear(NSNotificationCenter *from, NSString *name, void (^then)(void)) {
    [from addObserverForName:name object:nil queue:NSOperationQueue.mainQueue usingBlock:^(NSNotification *note) {
        (void)note;
        then();
    }];
}

static double unused(CGEventType kind) { return CGEventSourceSecondsSinceLastEventType(kCGEventSourceStateHIDSystemState, kind); }

static void back(void) { touched = CACurrentMediaTime(); }

static BOOL person(int64_t pid) {
    char path[PROC_PIDPATHINFO_MAXSIZE] = "";
    return !pid || (proc_pidpath((int)pid, path, sizeof path) > 0 && !strncmp(path, "/System/", 8));
}

static double untyped(void) {
    double least = -1;
    CFMutableDictionaryRef keyboards = IOServiceMatching("IOHIDEventService");
    CFDictionarySetValue(keyboards, CFSTR(kIOPropertyMatchKey), (__bridge CFDictionaryRef) @{@"PrimaryUsagePage" : @1, @"PrimaryUsage" : @6});
    io_iterator_t found = IO_OBJECT_NULL;
    if (IOServiceGetMatchingServices(kIOMainPortDefault, keyboards, &found)) found = IO_OBJECT_NULL;
    for (io_object_t board; found && (board = IOIteratorNext(found)); IOObjectRelease(board)) {
        io_iterator_t listeners = IO_OBJECT_NULL;
        if (IORegistryEntryGetChildIterator(board, kIOServicePlane, &listeners)) continue;
        for (io_object_t one; (one = IOIteratorNext(listeners)); IOObjectRelease(one)) {
            NSDictionary *state = CFBridgingRelease(IORegistryEntryCreateCFProperty(one, CFSTR("DebugState"), NULL, 0));
            NSNumber *since = [state isKindOfClass:NSDictionary.class] ? state[@"LastEventTime"] : nil;
            if (![since isKindOfClass:NSNumber.class]) continue;
            double s = since.doubleValue / NSEC_PER_SEC;
            if (least < 0 || s < least) least = s;
        }
        IOObjectRelease(listeners);
    }
    if (found) IOObjectRelease(found);
    return least < 0 ? fmin(unused(kCGEventKeyDown), unused(kCGEventFlagsChanged)) : least;
}

int32_t lull_mac_open(void) {
    @autoreleasepool {
        CFDictionaryRef session = CGSessionCopyCurrentDictionary();
        if (!session) return -1;
        NSDictionary *about = CFBridgingRelease(session);
        locked = [about[@"CGSSessionScreenIsLocked"] boolValue];
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
        [NSApp finishLaunching];
        NSNotificationCenter *work = NSWorkspace.sharedWorkspace.notificationCenter;
        hear(work, NSWorkspaceScreensDidSleepNotification, ^{ asleep = YES; });
        hear(work, NSWorkspaceScreensDidWakeNotification, ^{ asleep = NO; back(); });
        hear(work, NSWorkspaceSessionDidResignActiveNotification, ^{ elsewhere = YES; });
        hear(work, NSWorkspaceSessionDidBecomeActiveNotification, ^{ elsewhere = NO; back(); });
        hear(NSNotificationCenter.defaultCenter, NSApplicationDidChangeScreenParametersNotification, ^{ changed = 1; });
        NSNotificationCenter *far = NSDistributedNotificationCenter.defaultCenter;
        hear(far, @"com.apple.screenIsLocked", ^{ locked = YES; });
        hear(far, @"com.apple.screenIsUnlocked", ^{ locked = NO; back(); });
        touched = CACurrentMediaTime() - unused(kCGAnyInputEventType);
        NSEventMask hands = NSEventMaskMouseMoved | NSEventMaskScrollWheel | NSEventMaskLeftMouseDown | NSEventMaskLeftMouseDragged |
                            NSEventMaskRightMouseDown | NSEventMaskRightMouseDragged | NSEventMaskOtherMouseDown | NSEventMaskOtherMouseDragged;
        void (^notice)(NSEvent *) = ^(NSEvent *e) {
            if (person(CGEventGetIntegerValueField(e.CGEvent, kCGEventSourceUnixProcessID))) back();
        };
        [NSEvent addGlobalMonitorForEventsMatchingMask:hands handler:notice];
        [NSEvent addLocalMonitorForEventsMatchingMask:hands handler:^NSEvent *(NSEvent *e) {
            notice(e);
            return e;
        }];
        return 0;
    }
}

int32_t lull_mac_screens(uint64_t *out, size_t n) {
    @autoreleasepool {
        size_t i = 0;
        for (NSScreen *s in screens()) {
            if (i * 2 + 1 >= n) break;
            CGFloat scale = s.backingScaleFactor;
            CGFloat w = s.frame.size.width * scale, h = s.frame.size.height * scale;
            CGFloat fit = h > TALLEST ? TALLEST / h : 1;
            out[i * 2] = (uint64_t)llround(w * fit);
            out[i * 2 + 1] = (uint64_t)llround(h * fit);
            i++;
        }
        return (int32_t)i;
    }
}

int32_t lull_mac_changed(void) {
    int was = changed;
    changed = 0;
    return was;
}

double lull_mac_idle(void) {
    @autoreleasepool {
        return fmin(CACurrentMediaTime() - touched, untyped());
    }
}

int32_t lull_mac_away(void) { return locked || asleep || elsewhere; }

static void cursor(BOOL hide) {
    static BOOL hidden;
    if (hide == hidden) return;
    typedef int (*Connection)(void);
    typedef int (*Set)(int, int, CFStringRef, CFTypeRef);
    Connection mine = (Connection)dlsym(RTLD_DEFAULT, "_CGSDefaultConnection");
    Set set = (Set)dlsym(RTLD_DEFAULT, "CGSSetConnectionProperty");
    if (mine && set) set(mine(), mine(), CFSTR("SetsCursorInBackground"), kCFBooleanTrue);
    if (hide) CGDisplayHideCursor(kCGDirectMainDisplay); else CGDisplayShowCursor(kCGDirectMainDisplay);
    hidden = hide;
}

static void drop(int i) {
    for (int p = 0; p < PAGES; p++) {
        if (glass[i].page[p]) CFRelease(glass[i].page[p]);
        glass[i].page[p] = NULL;
    }
    glass[i].w = glass[i].h = 0;
    mglass[i].layer = nil;
    mglass[i].sky = nil;
    mglass[i].rays = nil;
    for (int k = 0; k < 9; k++) mglass[i].strip[k] = nil;
    mglass[i].layers = 0;
}

static NSString *const MSL_SRC =
    @"#include <metal_stdlib>\n"
    @"using namespace metal;\n"
    @"struct BgU {\n"
    @"    float4 screen;\n"
    @"    float4 key;\n"
    @"    float4 rays_dim;\n"
    @"    float4 water;\n"
    @"    float4 wash;\n"
    @"    uint layers;\n"
    @"    uint pad0, pad1, pad2;\n"
    @"    float top[12];\n"
    @"    float rows[12];\n"
    @"    float texw[12];\n"
    @"    float scroll[12];\n"
    @"};\n"
    @"struct VOut { float4 pos [[position]]; };\n"
    @"vertex VOut bg_vs(uint vid [[vertex_id]]) {\n"
    @"    VOut o;\n"
    @"    float2 p = float2((vid == 1) ? 3.0 : -1.0, (vid == 2) ? 3.0 : -1.0);\n"
    @"    o.pos = float4(p, 0.0, 1.0);\n"
    @"    return o;\n"
    @"}\n"
    @"static inline float knot(int ix, int iy, uint seed) {\n"
    @"    uint h = (uint(ix) * 0x9E3779B1u) ^ (uint(iy) * 0x85EBCA77u) ^ (seed * 0xC2B2AE3Du);\n"
    @"    h = (h ^ (h >> 15u)) * 0x2C1B3C6Du;\n"
    @"    h = (h ^ (h >> 13u)) * 0x297A2D39u;\n"
    @"    h = h ^ (h >> 16u);\n"
    @"    return float(h >> 8u) * 0.000000059604644775390625;\n"
    @"}\n"
    @"static inline float vnoise(float x, float y, uint seed) {\n"
    @"    float fx = floor(x), fy = floor(y);\n"
    @"    int ix = int(fx), iy = int(fy);\n"
    @"    float u = x - fx, v = y - fy;\n"
    @"    float su = u * u * (3.0 - 2.0 * u), sv = v * v * (3.0 - 2.0 * v);\n"
    @"    float a = knot(ix, iy, seed), b = knot(ix + 1, iy, seed);\n"
    @"    float c = knot(ix, iy + 1, seed), d = knot(ix + 1, iy + 1, seed);\n"
    @"    float p = a + (b - a) * su;\n"
    @"    return p + (c + (d - c) * su - p) * sv;\n"
    @"}\n"
    @"fragment float4 bg_fs(\n"
    @"    VOut in [[stage_in]],\n"
    @"    constant BgU &u [[buffer(0)]],\n"
    @"    texture2d<float> t_sky [[texture(0)]],\n"
    @"    texture2d<float> t_rays [[texture(1)]],\n"
    @"    texture2d<float> t0 [[texture(2)]],\n"
    @"    texture2d<float> t1 [[texture(3)]],\n"
    @"    texture2d<float> t2 [[texture(4)]],\n"
    @"    texture2d<float> t3 [[texture(5)]],\n"
    @"    texture2d<float> t4 [[texture(6)]],\n"
    @"    texture2d<float> t5 [[texture(7)]],\n"
    @"    texture2d<float> t6 [[texture(8)]],\n"
    @"    texture2d<float> t7 [[texture(9)]],\n"
    @"    texture2d<float> t8 [[texture(10)]],\n"
    @"    sampler s_strip [[sampler(0)]],\n"
    @"    sampler s_sky [[sampler(1)]],\n"
    @"    sampler s_rays [[sampler(2)]]\n"
    @") {\n"
    @"    float px = in.pos.x;\n"
    @"    float py = in.pos.y;\n"
    @"    float4 acc = float4(0.0);\n"
    @"    array<texture2d<float>, 9> ts = { t0, t1, t2, t3, t4, t5, t6, t7, t8 };\n"
    @"    for (int idx = 8; idx >= 0; idx--) {\n"
    @"        uint n = uint(idx);\n"
    @"        if (n >= u.layers) continue;\n"
    @"        if (acc.a >= 0.992) break;\n"
    @"        if (py < u.top[n] || py >= u.top[n] + u.rows[n]) continue;\n"
    @"        float su = (u.scroll[n] + px) / u.texw[n];\n"
    @"        float sv = (py - u.top[n]) / u.rows[n];\n"
    @"        float4 s = ts[n].sample(s_strip, float2(su, sv));\n"
    @"        if (n == 7u && u.water.x > 0.5 && py >= u.water.y && acc.a < 0.01 && s.a > 0.994 && s.a < 0.9985) {\n"
    @"            float yw = floor(py) / u.screen.z;\n"
    @"            float deep = 0.30 * smoothstep(1434.0, 1364.0, yw);\n"
    @"            float xw = floor(px) / u.screen.z + u.water.z;\n"
    @"            float a = deep * smoothstep(0.62, 0.80, vnoise(xw / 46.0 + u.water.w, yw / 6.0, 283u));\n"
    @"            s.rgb = float3(0.611765, 0.964706, 1.0) * a + s.rgb * (1.0 - a);\n"
    @"            s.a = 1.0;\n"
    @"        }\n"
    @"        acc.rgb += (1.0 - acc.a) * s.rgb;\n"
    @"        acc.a += (1.0 - acc.a) * s.a;\n"
    @"    }\n"
    @"    if (acc.a < 0.992) {\n"
    @"        float3 sky = t_sky.sample(s_sky, float2(px / u.screen.x, min(py, u.screen.w - 0.5) / u.screen.w)).rgb;\n"
    @"        acc.rgb += (1.0 - acc.a) * sky;\n"
    @"    }\n"
    @"    if (u.key.w > 0.5 && py <= u.rays_dim.z) {\n"
    @"        float ru = (px + 4.0) / (8.0 * u.rays_dim.x);\n"
    @"        float rv = clamp(py / 8.0, 0.5, u.rays_dim.y - 0.5) / u.rays_dim.y;\n"
    @"        float k = t_rays.sample(s_rays, float2(ru, rv)).r;\n"
    @"        if (k > 0.0039) acc.rgb = mix(acc.rgb, u.key.rgb, k);\n"
    @"    }\n"
    @"    return float4(acc.rgb, 1.0);\n"
    @"}\n"
    @"struct SpriteIn {\n"
    @"    float4 pos;\n"
    @"    float4 col;\n"
    @"    float4 ext;\n"
    @"};\n"
    @"struct SpOut {\n"
    @"    float4 position [[position]];\n"
    @"    float2 d;\n"
    @"    float4 pos;\n"
    @"    float4 col;\n"
    @"    float4 ext;\n"
    @"};\n"
    @"vertex SpOut sp_vs(uint vid [[vertex_id]], uint iid [[instance_id]], constant BgU &u [[buffer(0)]], const device SpriteIn *sp [[buffer(1)]]) {\n"
    @"    const float2 c[6] = { float2(-1,-1), float2(1,-1), float2(1,1), float2(-1,-1), float2(1,1), float2(-1,1) };\n"
    @"    SpriteIn s = sp[iid];\n"
    @"    float2 q = c[vid];\n"
    @"    float rad = (s.ext.x < 0.5) ? max(s.pos.z + 1.0, s.pos.w) + 1.0 : ((s.ext.x < 1.5) ? s.pos.z + 4.0 : 148.0);\n"
    @"    float2 wpos = s.pos.xy + q * rad;\n"
    @"    float2 d = q * rad;\n"
    @"    if (s.ext.x > 2.5) {\n"
    @"        float pad = s.pos.z + 1.5;\n"
    @"        d = float2((q.x < 0.0) ? s.pos.w + pad : -pad, q.y * pad);\n"
    @"        wpos = s.pos.xy - s.ext.yz * d.x + float2(s.ext.z, -s.ext.y) * d.y;\n"
    @"    }\n"
    @"    float2 p = wpos * u.screen.z;\n"
    @"    float2 ndc = float2(p.x / u.screen.x * 2.0 - 1.0, 1.0 - p.y / u.screen.y * 2.0);\n"
    @"    SpOut o;\n"
    @"    o.position = float4(ndc, 0.0, 1.0);\n"
    @"    o.d = d;\n"
    @"    o.pos = s.pos;\n"
    @"    o.col = s.col;\n"
    @"    o.ext = s.ext;\n"
    @"    return o;\n"
    @"}\n"
    @"static inline float cut_f(float d, float s) { return clamp(0.5 - d / s, 0.0, 1.0); }\n"
    @"fragment float4 sp_fs(SpOut in [[stage_in]], constant BgU &u [[buffer(0)]]) {\n"
    @"    if (in.ext.x < 0.5) {\n"
    @"        float q = length(in.d);\n"
    @"        float core = cut_f(q - in.pos.z, 1.6);\n"
    @"        float far = max(0.0, 1.0 - q / max(in.pos.w, 0.01));\n"
    @"        float glow = (in.pos.w > 0.0) ? (0.46 * far * far * far) : 0.0;\n"
    @"        float a = (core + glow * (1.0 - core)) * in.col.w;\n"
    @"        if (a < 0.004) discard_fragment();\n"
    @"        return float4(in.col.rgb * a, a);\n"
    @"    } else if (in.ext.x < 1.5) {\n"
    @"        float a = cut_f(length(in.d) - in.pos.z, 5.0) * in.col.w;\n"
    @"        if (a < 0.004) discard_fragment();\n"
    @"        return float4(in.col.rgb * a, a);\n"
    @"    } else if (in.ext.x > 2.5) {\n"
    @"        float back = in.d.x, side = abs(in.d.y), a;\n"
    @"        if (in.ext.w <= 0.0) {\n"
    @"            a = cut_f(length(float2(back - clamp(back, 0.0, in.pos.w), side)) - in.pos.z, 1.2);\n"
    @"        } else {\n"
    @"            a = cut_f(max(abs(back), side) - in.pos.z, 1.0);\n"
    @"            if (back >= 0.0 && back <= in.pos.w) a = max(a, cut_f(side - in.pos.z * 0.62, 1.0) * in.ext.w * (1.0 - back / in.pos.w));\n"
    @"        }\n"
    @"        a *= in.col.w;\n"
    @"        if (a < 0.004) discard_fragment();\n"
    @"        return float4(in.col.rgb * a, a);\n"
    @"    } else {\n"
    @"        float dx = in.d.x, ry = -in.d.y;\n"
    @"        float r2 = dx * dx + ry * ry;\n"
    @"        float3 wash = u.wash.rgb, glow = in.col.rgb;\n"
    @"        if (r2 < 81.0) {\n"
    @"            float a = cut_f(sqrt(r2) - 8.0, 1.8);\n"
    @"            if (a <= 0.0) discard_fragment();\n"
    @"            float3 c = min(float3(0.419608, 0.258824, 0.219608) * wash * glow, float3(1.0));\n"
    @"            return float4(c * a, a);\n"
    @"        }\n"
    @"        if (r2 >= 21316.0) discard_fragment();\n"
    @"        float sn = in.ext.y, cs = in.ext.z;\n"
    @"        float u0 = dx * cs + ry * sn, v0 = ry * cs - dx * sn;\n"
    @"        if (abs(u0) > 27.0 && abs(v0) > 27.0) discard_fragment();\n"
    @"        float lu = 0.0, lv = 0.0;\n"
    @"        if (u0 > 4.0 && v0 > -4.0 && v0 < 26.0) { lu = u0; lv = v0; }\n"
    @"        else if (v0 > 4.0 && u0 > -26.0 && u0 < 4.0) { lu = v0; lv = -u0; }\n"
    @"        else if (u0 < -4.0 && v0 > -26.0 && v0 < 4.0) { lu = -u0; lv = -v0; }\n"
    @"        else if (v0 < -4.0 && u0 > -4.0 && u0 < 26.0) { lu = -v0; lv = u0; }\n"
    @"        else discard_fragment();\n"
    @"        if (lu >= 144.0) discard_fragment();\n"
    @"        float spar = abs(lv) - 2.6;\n"
    @"        if (spar < 1.0) {\n"
    @"            float a = cut_f(spar, 1.8);\n"
    @"            if (a <= 0.0) discard_fragment();\n"
    @"            float3 c = min(float3(0.419608, 0.258824, 0.219608) * wash * glow, float3(1.0));\n"
    @"            return float4(c * a, a);\n"
    @"        }\n"
    @"        float cloth = max(max(30.0 - lu, lu - 138.0), max(3.0 - lv, lv - 25.0));\n"
    @"        if (cloth >= 0.0) discard_fragment();\n"
    @"        float a = cut_f(cloth, 1.8);\n"
    @"        if (a <= 0.0) discard_fragment();\n"
    @"        float weave = max(cloth + 2.6, 2.0 - fract((lu - 30.0) / 18.0) * 18.0);\n"
    @"        float3 sheet = mix(float3(0.964706, 0.901961, 0.768627), float3(0.850980, 0.662745, 0.541176), smoothstep(4.0, 25.0, lv));\n"
    @"        float3 base = (weave > 0.0) ? float3(0.494118, 0.317647, 0.274510) : sheet;\n"
    @"        float3 c = min(base * wash * glow, float3(1.0));\n"
    @"        return float4(c * a, a);\n"
    @"    }\n"
    @"}\n";

static int ensure_metal(void) {
    if (mtl_inited) return mtl_ok;
    mtl_inited = 1;
    const char *no_gpu = getenv("LULL_NO_GPU");
    if (no_gpu && no_gpu[0] && strcmp(no_gpu, "0") != 0) return 0;
    mtl_dev = MTLCreateSystemDefaultDevice();
    if (!mtl_dev) return 0;
    mtl_q = [mtl_dev newCommandQueue];
    if (!mtl_q) return 0;
    NSError *err = nil;
    id<MTLLibrary> lib = [mtl_dev newLibraryWithSource:MSL_SRC options:nil error:&err];
    if (!lib) return 0;
    MTLRenderPipelineDescriptor *bd = [MTLRenderPipelineDescriptor new];
    bd.vertexFunction = [lib newFunctionWithName:@"bg_vs"];
    bd.fragmentFunction = [lib newFunctionWithName:@"bg_fs"];
    bd.colorAttachments[0].pixelFormat = MTLPixelFormatBGRA8Unorm;
    mtl_bg_pso = [mtl_dev newRenderPipelineStateWithDescriptor:bd error:&err];
    if (!mtl_bg_pso) return 0;
    MTLRenderPipelineDescriptor *sd = [MTLRenderPipelineDescriptor new];
    sd.vertexFunction = [lib newFunctionWithName:@"sp_vs"];
    sd.fragmentFunction = [lib newFunctionWithName:@"sp_fs"];
    sd.colorAttachments[0].pixelFormat = MTLPixelFormatBGRA8Unorm;
    sd.colorAttachments[0].blendingEnabled = YES;
    sd.colorAttachments[0].sourceRGBBlendFactor = MTLBlendFactorOne;
    sd.colorAttachments[0].destinationRGBBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
    sd.colorAttachments[0].sourceAlphaBlendFactor = MTLBlendFactorOne;
    sd.colorAttachments[0].destinationAlphaBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
    mtl_sp_pso = [mtl_dev newRenderPipelineStateWithDescriptor:sd error:&err];
    if (!mtl_sp_pso) return 0;
    MTLSamplerDescriptor *ss = [MTLSamplerDescriptor new];
    ss.minFilter = MTLSamplerMinMagFilterLinear;
    ss.magFilter = MTLSamplerMinMagFilterLinear;
    ss.sAddressMode = MTLSamplerAddressModeRepeat;
    ss.tAddressMode = MTLSamplerAddressModeClampToEdge;
    mtl_samp_strip = [mtl_dev newSamplerStateWithDescriptor:ss];
    ss.minFilter = MTLSamplerMinMagFilterNearest;
    ss.magFilter = MTLSamplerMinMagFilterNearest;
    ss.sAddressMode = MTLSamplerAddressModeClampToEdge;
    mtl_samp_sky = [mtl_dev newSamplerStateWithDescriptor:ss];
    ss.minFilter = MTLSamplerMinMagFilterLinear;
    ss.magFilter = MTLSamplerMinMagFilterLinear;
    ss.sAddressMode = MTLSamplerAddressModeClampToEdge;
    mtl_samp_rays = [mtl_dev newSamplerStateWithDescriptor:ss];
    mtl_ok = (mtl_samp_strip && mtl_samp_sky && mtl_samp_rays) ? 1 : 0;
    return mtl_ok;
}

int32_t lull_mac_gpu_ready(void) {
    @autoreleasepool { return ensure_metal(); }
}

int32_t lull_mac_cover(int32_t i, uint64_t w, uint64_t h) {
    @autoreleasepool {
        NSArray<NSScreen *> *all = screens();
        if (i < 0 || i >= MOST || (NSUInteger)i >= all.count) return -1;
        if (i == 0) for (NSUInteger n = all.count; n < MOST; n++) {
            [covers[n] orderOut:nil];
            covers[n] = nil;
            drop((int)n);
        }
        drop(i);
        if (!ensure_metal()) {
            CFTypeRef colours = CGColorSpaceCopyPropertyList((CGColorSpaceRef)CFAutorelease(CGColorSpaceCreateWithName(kCGColorSpaceSRGB)));
            for (int p = 0; p < PAGES; p++) {
                glass[i].page[p] = IOSurfaceCreate((__bridge CFDictionaryRef)@{
                    (id)kIOSurfaceWidth : @(w),
                    (id)kIOSurfaceHeight : @(h),
                    (id)kIOSurfaceBytesPerElement : @4,
                    (id)kIOSurfacePixelFormat : @((uint32_t)'BGRA'),
                });
                if (!glass[i].page[p]) return -1;
                if (colours) IOSurfaceSetValue(glass[i].page[p], kIOSurfaceColorSpace, colours);
                glass[i].stale[p] = 0;
            }
            if (colours) CFRelease(colours);
        }
        glass[i].w = w;
        glass[i].h = h;
        NSRect frame = all[(NSUInteger)i].frame;
        NSWindow *win = covers[i];
        if (!win) {
            win = [[NSWindow alloc] initWithContentRect:frame styleMask:NSWindowStyleMaskBorderless backing:NSBackingStoreBuffered defer:NO];
            win.releasedWhenClosed = NO;
            win.level = NSScreenSaverWindowLevel;
            win.opaque = NO;
            win.backgroundColor = NSColor.clearColor;
            win.hasShadow = NO;
            win.ignoresMouseEvents = YES;
            win.sharingType = NSWindowSharingNone;
            win.animationBehavior = NSWindowAnimationBehaviorNone;
            win.collectionBehavior = NSWindowCollectionBehaviorCanJoinAllSpaces | NSWindowCollectionBehaviorFullScreenAuxiliary |
                                     NSWindowCollectionBehaviorStationary | NSWindowCollectionBehaviorIgnoresCycle;
            win.title = @"Lull";
            NSView *view = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, frame.size.width, frame.size.height)];
            if (ensure_metal()) {
                CAMetalLayer *ml = [CAMetalLayer layer];
                ml.device = mtl_dev;
                ml.pixelFormat = MTLPixelFormatBGRA8Unorm;
                ml.framebufferOnly = YES;
                ml.opaque = YES;
                ml.displaySyncEnabled = NO;
                ml.contentsGravity = kCAGravityResize;
                CGColorSpaceRef cs = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
                if (cs) { ml.colorspace = cs; CGColorSpaceRelease(cs); }
                view.layer = ml;
                view.wantsLayer = YES;
            } else {
                CALayer *layer = [CALayer layer];
                layer.opaque = YES;
                layer.contentsGravity = kCAGravityResize;
                view.layer = layer;
                view.wantsLayer = YES;
            }
            win.contentView = view;
            win.alphaValue = 0;
            covers[i] = win;
        }
        [win setFrame:frame display:NO];
        if (ensure_metal() && [win.contentView.layer isKindOfClass:CAMetalLayer.class]) {
            CAMetalLayer *ml = (CAMetalLayer *)win.contentView.layer;
            ml.drawableSize = CGSizeMake((CGFloat)w, (CGFloat)h);
            mglass[i].layer = ml;
        }
        return 0;
    }
}

int32_t lull_mac_gpu_scene(int32_t i, uint64_t layers, uint64_t sky_rows, uint64_t bw, uint64_t bh, const uint64_t *meta, size_t nmeta) {
    @autoreleasepool {
        if (i < 0 || i >= MOST || !ensure_metal() || !mglass[i].layer || layers > 9 || nmeta < layers * 3) return -1;
        MetalGlass *mg = &mglass[i];
        mg->layers = layers;
        mg->sky_rows = sky_rows;
        mg->bw = bw;
        mg->bh = bh;
        MTLTextureDescriptor *sd = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatBGRA8Unorm width:glass[i].w height:sky_rows mipmapped:NO];
        sd.storageMode = MTLStorageModeShared;
        sd.usage = MTLTextureUsageShaderRead;
        mg->sky = [mtl_dev newTextureWithDescriptor:sd];
        MTLTextureDescriptor *rd = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR8Unorm width:bw height:bh mipmapped:NO];
        rd.storageMode = MTLStorageModeShared;
        rd.usage = MTLTextureUsageShaderRead;
        mg->rays = [mtl_dev newTextureWithDescriptor:rd];
        for (uint64_t k = 0; k < layers; k++) {
            uint64_t top = meta[k * 3];
            uint64_t rows = meta[k * 3 + 1];
            uint64_t ring = meta[k * 3 + 2];
            uint64_t tw = ring * 16;
            mg->top[k] = (float)top;
            mg->rows[k] = (float)rows;
            mg->texw[k] = (float)tw;
            MTLTextureDescriptor *td = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatBGRA8Unorm width:tw height:rows mipmapped:NO];
            td.storageMode = MTLStorageModeShared;
            td.usage = MTLTextureUsageShaderRead;
            mg->strip[k] = [mtl_dev newTextureWithDescriptor:td];
        }
        return (mg->sky && mg->rays) ? 0 : -1;
    }
}

void lull_mac_gpu_sky(int32_t i, const uint32_t *px, size_t n, uint64_t w, uint64_t rows) {
    if (i < 0 || i >= MOST || !mglass[i].sky || n < w * rows) return;
    [mglass[i].sky replaceRegion:MTLRegionMake2D(0, 0, glass[i].w, rows) mipmapLevel:0 withBytes:px bytesPerRow:w * 4];
}

void lull_mac_gpu_col(int32_t i, uint64_t layer, const uint32_t *px, size_t n, uint64_t stride, uint64_t rows, uint64_t k0, uint64_t kcount) {
    if (i < 0 || i >= MOST || layer >= mglass[i].layers || !mglass[i].strip[layer] || n < stride * rows) return;
    [mglass[i].strip[layer] replaceRegion:MTLRegionMake2D(k0 * 16, 0, kcount * 16, rows) mipmapLevel:0 withBytes:(px + k0 * 16) bytesPerRow:stride * 4];
}

void lull_mac_gpu_rays(int32_t i, const uint8_t *rays, size_t n, uint64_t bw, uint64_t bh) {
    if (i < 0 || i >= MOST || !mglass[i].rays || n < bw * bh) return;
    [mglass[i].rays replaceRegion:MTLRegionMake2D(0, 0, bw, bh) mipmapLevel:0 withBytes:rays bytesPerRow:bw];
}

int32_t lull_mac_gpu_draw(int32_t i, const float *params, size_t np, const float *scrolls, size_t ns, const float *sprites, size_t nsp) {
    @autoreleasepool {
        if (i < 0 || i >= MOST || !covers[i] || !mglass[i].layer || np < 16 || ns < mglass[i].layers) return -1;
        MetalGlass *mg = &mglass[i];
        id<CAMetalDrawable> drawable = [mg->layer nextDrawable];
        if (!drawable) return 1;
        BgUniforms u;
        memset(&u, 0, sizeof u);
        u.screen[0] = (float)glass[i].w; u.screen[1] = (float)glass[i].h; u.screen[2] = params[0]; u.screen[3] = (float)mg->sky_rows;
        u.key[0] = params[1]; u.key[1] = params[2]; u.key[2] = params[3]; u.key[3] = params[4];
        u.rays_dim[0] = (float)mg->bw; u.rays_dim[1] = (float)mg->bh; u.rays_dim[2] = params[5];
        u.water[0] = params[6]; u.water[1] = params[7]; u.water[2] = params[8]; u.water[3] = params[9];
        u.wash[0] = params[10]; u.wash[1] = params[11]; u.wash[2] = params[12]; u.wash[3] = 1.0f;
        u.layers = (uint32_t)mg->layers;
        for (uint64_t k = 0; k < mg->layers; k++) {
            u.top[k] = mg->top[k]; u.rows[k] = mg->rows[k]; u.texw[k] = mg->texw[k]; u.scroll[k] = scrolls[k];
        }
        MTLRenderPassDescriptor *rpd = [MTLRenderPassDescriptor renderPassDescriptor];
        rpd.colorAttachments[0].texture = drawable.texture;
        rpd.colorAttachments[0].loadAction = MTLLoadActionDontCare;
        rpd.colorAttachments[0].storeAction = MTLStoreActionStore;
        id<MTLCommandBuffer> cb = [mtl_q commandBuffer];
        id<MTLRenderCommandEncoder> enc = [cb renderCommandEncoderWithDescriptor:rpd];
        [enc setRenderPipelineState:mtl_bg_pso];
        [enc setFragmentBytes:&u length:sizeof u atIndex:0];
        [enc setFragmentTexture:mg->sky atIndex:0];
        [enc setFragmentTexture:mg->rays atIndex:1];
        for (uint64_t k = 0; k < 9; k++) [enc setFragmentTexture:(k < mg->layers ? mg->strip[k] : mg->sky) atIndex:(2 + k)];
        [enc setFragmentSamplerState:mtl_samp_strip atIndex:0];
        [enc setFragmentSamplerState:mtl_samp_sky atIndex:1];
        [enc setFragmentSamplerState:mtl_samp_rays atIndex:2];
        [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
        size_t count = nsp / 12;
        if (count > 0) {
            [enc setRenderPipelineState:mtl_sp_pso];
            [enc setVertexBytes:&u length:sizeof u atIndex:0];
            id<MTLBuffer> spb = [mtl_dev newBufferWithBytes:sprites length:(count * 48) options:MTLResourceStorageModeShared];
            [enc setVertexBuffer:spb offset:0 atIndex:1];
            [enc setFragmentBytes:&u length:sizeof u atIndex:0];
            [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:6 instanceCount:count];
        }
        [enc endEncoding];
        [cb presentDrawable:drawable];
        [cb commit];
        if (!covers[i].visible) {
            [covers[i] orderFrontRegardless];
            [NSAnimationContext runAnimationGroup:^(NSAnimationContext *c) {
                c.duration = 0.9;
                c.timingFunction = [CAMediaTimingFunction functionWithName:kCAMediaTimingFunctionEaseOut];
                covers[i].animator.alphaValue = 1;
            }];
            shown = YES;
            cursor(YES);
        }
        return 0;
    }
}

int32_t lull_mac_put(int32_t i, const uint32_t *px, size_t n, uint64_t stride, uint64_t from) {
    @autoreleasepool {
        if (i < 0 || i >= MOST || !covers[i] || !glass[i].page[0]) return -1;
        Glass *g = &glass[i];
        if (n < stride * g->h) return -1;
        for (int p = 0; p < PAGES; p++) if (from < g->stale[p]) g->stale[p] = from;
        int free = -1;
        for (int p = 0; p < PAGES; p++) if (!IOSurfaceIsInUse(g->page[p])) free = p;
        if (free < 0) return 1;
        IOSurfaceRef page = g->page[free];
        if (IOSurfaceLock(page, 0, NULL)) return -1;
        char *to = IOSurfaceGetBaseAddress(page);
        size_t row = IOSurfaceGetBytesPerRow(page);
        for (size_t y = g->stale[free]; y < g->h; y++) memcpy(to + y * row, px + y * stride, g->w * 4);
        IOSurfaceUnlock(page, 0, NULL);
        g->stale[free] = g->h;
        [CATransaction begin];
        [CATransaction setDisableActions:YES];
        covers[i].contentView.layer.contents = (__bridge id)page;
        [CATransaction commit];
        if (!covers[i].visible) {
            [covers[i] orderFrontRegardless];
            [NSAnimationContext runAnimationGroup:^(NSAnimationContext *c) {
                c.duration = 0.9;
                c.timingFunction = [CAMediaTimingFunction functionWithName:kCAMediaTimingFunctionEaseOut];
                covers[i].animator.alphaValue = 1;
            }];
            shown = YES;
            cursor(YES);
        }
        return 0;
    }
}

void lull_mac_clear(void) {
    @autoreleasepool {
        if (!shown) return;
        shown = NO;
        cursor(NO);
        for (int i = 0; i < MOST; i++) {
            NSWindow *win = covers[i];
            covers[i] = nil;
            drop(i);
            if (!win) continue;
            [NSAnimationContext runAnimationGroup:^(NSAnimationContext *c) {
                c.duration = 0.18;
                c.timingFunction = [CAMediaTimingFunction functionWithName:kCAMediaTimingFunctionEaseOut];
                win.animator.alphaValue = 0;
            } completionHandler:^{ [win orderOut:nil]; }];
        }
    }
}

void lull_mac_pump(int32_t ms) {
    @autoreleasepool {
        NSDate *end = [NSDate dateWithTimeIntervalSinceNow:ms / 1000.0];
        do {
            NSEvent *e = [NSApp nextEventMatchingMask:NSEventMaskAny untilDate:end inMode:NSDefaultRunLoopMode dequeue:YES];
            if (e) [NSApp sendEvent:e];
        } while (end.timeIntervalSinceNow > 0);
    }
}

static BOOL plugged(void) {
    CFTypeRef info = IOPSCopyPowerSourcesInfo();
    if (!info) return YES;
    CFStringRef kind = IOPSGetProvidingPowerSourceType(info);
    BOOL yes = !kind || CFEqual(kind, CFSTR(kIOPMACPowerKey));
    CFRelease(info);
    return yes;
}

void lull_mac_awake(int32_t what) {
    static CFAbsoluteTime looked;
    static BOOL power = YES;
    CFAbsoluteTime now = CFAbsoluteTimeGetCurrent();
    if (what && (now - looked > 5 || now < looked)) {
        looked = now;
        power = plugged();
    }
    int want = power ? what : 0;
    if (want == holding) return;
    if (holding) IOPMAssertionRelease(held);
    holding = 0;
    if (!want) return;
    CFStringRef type = want == 2 ? kIOPMAssertionTypePreventUserIdleDisplaySleep : kIOPMAssertionTypePreventUserIdleSystemSleep;
    if (IOPMAssertionCreateWithName(type, kIOPMAssertionLevelOn, CFSTR("Lull is showing a picture"), &held) == kIOReturnSuccess) holding = want;
}

static NSMenuItem *line(NSString *title, int tag) {
    NSMenuItem *m = [[NSMenuItem alloc] initWithTitle:title action:@selector(pick:) keyEquivalent:@""];
    m.target = menu_target;
    m.tag = tag;
    return m;
}

void lull_mac_menu(const uint8_t *names, size_t n, int32_t chosen) {
    @autoreleasepool {
        if (!menu_target) menu_target = [LullMenu new];
        if (!item) {
            item = [NSStatusBar.systemStatusBar statusItemWithLength:NSSquareStatusItemLength];
            NSImage *icon = [NSImage imageWithSystemSymbolName:@"moon.stars" accessibilityDescription:@"Lull"];
            icon.template = YES;
            item.button.image = icon;
            item.button.toolTip = @"Lull";
        }
        NSMenu *menu = [NSMenu new];
        [menu addItem:line(@"Show Now", 1)];
        [menu addItem:NSMenuItem.separatorItem];
        NSString *all = [[NSString alloc] initWithBytes:names length:n encoding:NSUTF8StringEncoding];
        int i = 0;
        for (NSString *name in [all componentsSeparatedByString:@"\n"]) {
            NSMenuItem *m = line(name.capitalizedString, 100 + i);
            m.state = i == chosen ? NSControlStateValueOn : NSControlStateValueOff;
            [menu addItem:m];
            i++;
        }
        [menu addItem:NSMenuItem.separatorItem];
        [menu addItem:line(@"Quit Lull", 2)];
        item.menu = menu;
    }
}

int32_t lull_mac_picked(void) {
    int was = picked;
    picked = 0;
    return was;
}
