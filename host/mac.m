#import <Cocoa/Cocoa.h>
#import <IOKit/ps/IOPSKeys.h>
#import <IOKit/ps/IOPowerSources.h>
#import <IOKit/pwr_mgt/IOPMLib.h>
#import <IOSurface/IOSurface.h>
#import <QuartzCore/QuartzCore.h>
#include <dlfcn.h>
#include <libproc.h>
#include <string.h>

enum { MOST = 8, PAGES = 3 };
static const CGFloat TALLEST = 1600;

typedef struct {
    IOSurfaceRef page[PAGES];
    size_t stale[PAGES];
    size_t w, h;
} Glass;

static NSWindow *covers[MOST];
static Glass glass[MOST];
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
            CALayer *layer = [CALayer layer];
            layer.opaque = YES;
            layer.contentsGravity = kCAGravityResize;
            view.layer = layer;
            view.wantsLayer = YES;
            win.contentView = view;
            win.alphaValue = 0;
            covers[i] = win;
        }
        [win setFrame:frame display:NO];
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
