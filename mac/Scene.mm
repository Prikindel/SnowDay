#import "Scene.h"
#import <QuartzCore/QuartzCore.h>
#include "../src/snow.h"
#include <dlfcn.h>

#ifndef SNOWDAY_SNOW_ONLY
namespace {
NSColor *rgb(int c, CGFloat alpha = 1) {
    return [NSColor colorWithSRGBRed:((c >> 16) & 255) / 255.0 green:((c >> 8) & 255) / 255.0
                              blue:(c & 255) / 255.0 alpha:alpha];
}
void polygon(NSColor *color, std::initializer_list<NSPoint> points) {
    NSBezierPath *path = [NSBezierPath bezierPath];
    [path moveToPoint:*points.begin()];
    for (auto pt : points) [path lineToPoint:pt];
    [path closePath];
    [color setFill];
    [path fill];
}
void pine(CGFloat x, CGFloat y, CGFloat h, NSColor *color) {
    for (int i = 0; i < 4; ++i) {
        CGFloat r = h * (.10 + .05 * i), t = y + h * (1 - .18 * i);
        polygon(color, {{x,t},{x+r,t-.42*h},{x,t-.36*h},{x-r,t-.42*h}});
    }
}
void disc(CGFloat x, CGFloat y, CGFloat r, NSColor *color) {
    [color setFill];
    [[NSBezierPath bezierPathWithOvalInRect:NSMakeRect(x-r,y-r,2*r,2*r)] fill];
}
}

@implementation WinterView
- (void)drawRect:(NSRect)dirty {
    [rgb(0x101c2c) setFill];
    NSRectFill(dirty);
    NSRect sky = NSMakeRect(0,350,648,180);
    if (NSIntersectsRect(sky, dirty)) {
        [NSGraphicsContext saveGraphicsState];
        NSRectClip(sky);
        NSGradient *air = [[NSGradient alloc] initWithColors:@[rgb(0x172b50),rgb(0x295880),rgb(0x6bb2c1)]];
        [air drawInRect:sky angle:-78];
        uint32_t seed = 43;
        auto random = [&seed]() { seed = seed * 1664525u + 1013904223u; return (seed >> 8) / 16777216.; };
        for (int i=0; i<137; i++) {
            double x = random()*648, y = 365+random()*165;
            disc(x,y,.4+random()*.8,rgb(0xe4f8ff,.22+random()*.64));
        }
        for (int i=1; i<=5; ++i) disc(517,465,23+i*6,rgb(0xffe6a3,.038));
        disc(517,465,22,rgb(0xffedc2));
        polygon(rgb(0x789db4),{{156,350},{315,400},{360,390},{445,444},{555,383},{610,426},{670,380},{670,350}});
        polygon(rgb(0xc0e4ea),{{377,401},{445,444},{492,418},{447,430},{437,424},{430,426}});
        polygon(rgb(0x507495),{{445,444},{559,382},{479,390},{464,412},{448,424},{463,422}});
        polygon(rgb(0x36587b),{{0,350},{172,366},{312,400},{372,382},{410,394},{515,370},{649,425},{649,350}});
        for (int i=0; i<92; i++) {
            CGFloat x = 225+random()*430;
            pine(x,355+std::sin(x*.024)*10+(x-225)*.042,14+random()*24,rgb(0x254362));
        }
        polygon(rgb(0x254362),{{0,333},{0,368},{158,358},{327,366},{456,366},{590,390},{648,391},{648,333}});
        polygon(rgb(0x87b7cc),{{258,350},{373,373},{459,381},{521,385},{610,375},{638,350}});
        // A small cabin on the hillside.
        polygon(rgb(0x1d344c),{{448,378},{448,394},{465,410},{498,410},{512,394},{512,378}});
        polygon(rgb(0x416486),{{465,410},{498,410},{513,394},{480,394}});
        polygon(rgb(0xd3ecf1),{{441,393},{463,414},{500,414},{517,393},{510,394},{496,407},{466,407},{448,391}});
        for (int x : {454,462,486,499}) {
            [rgb(0xffcb76) setFill];
            NSRectFill(NSMakeRect(x,383,5,8));
            disc(x+2,386,7,rgb(0xffd26c,.1));
        }
        NSColor *near = rgb(0x142a43);
        for (auto pos : {NSMakePoint(354,56),NSMakePoint(400,42),NSMakePoint(554,70),
                         NSMakePoint(580,50),NSMakePoint(624,113),NSMakePoint(596,88)})
            pine(pos.x,358,pos.y,near);
        polygon(near,{{0,325},{0,375},{145,361},{263,355},{390,366},{493,356},{598,380},{648,374},{648,325}});
        NSGradient *shade = [[NSGradient alloc] initWithStartingColor:rgb(0x101c2c,.62) endingColor:rgb(0x101c2c,0)];
        [shade drawInRect:NSMakeRect(0,350,415,180) angle:0];
        NSGradient *ground = [[NSGradient alloc] initWithStartingColor:rgb(0x101c2c) endingColor:rgb(0x101c2c,0)];
        [ground drawInRect:NSMakeRect(0,350,648,47) angle:90];
        for (int i=0; i<35; i++) {
            double x = random()*648, y = 365+random()*145;
            if (x>304 || y>480) disc(x,y,random()*1.7+.8,rgb(0xffffff,.52));
        }
        [NSGraphicsContext restoreGraphicsState];
    }
    for (CGFloat y : {260.,174.}) {
        NSBezierPath *row = [NSBezierPath bezierPathWithRoundedRect:NSMakeRect(28,y,592,77) xRadius:16 yRadius:16];
        [rgb(0x1b2c42) setFill];
        [row fill];
        [rgb(0xb6d8ff,.11) setStroke];
        [row stroke];
    }
}
@end

#endif

// Bitmaps are shared across flakes. Core Animation moves the small layers
// directly, without allocating or redrawing a screen-sized image each frame.
static id makeSprite(int radius, int type, int density, int frame = 0) {
    size_t s = (radius*2+1)*density;
    CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
    CGContextRef ctx = CGBitmapContextCreate(nullptr,s,s,8,s*4,space,
        kCGBitmapByteOrder32Little | (uint32_t)kCGImageAlphaPremultipliedFirst);
    CGColorSpaceRelease(space);
    auto *pixels = static_cast<uint32_t *>(CGBitmapContextGetData(ctx));
    snow::drawSprite(pixels,radius,type,0,density);
    snow::thawSprite(pixels,radius,density,frame);
    CGImageRef image = CGBitmapContextCreateImage(ctx);
    CGContextRelease(ctx);
    return CFBridgingRelease(image);
}

// The same precomputed motion used on Windows runs in Core Animation here.
// Keep the full-size window and ordinary flake layers untouched. The only
// discrete animation swaps small, shared images as the crystal melts.
static void animateContact(CALayer *layer, const snow::MeltTrack& track, NSArray *frames, int height) {
    NSMutableArray *times = [NSMutableArray array], *points = [NSMutableArray array];
    NSMutableArray *transforms = [NSMutableArray array], *opacity = [NSMutableArray array];
    NSMutableArray *images = [NSMutableArray array], *switches = [NSMutableArray array];
    double duration = track.keys.back().time;
    int previous = -1;
    for (const auto& k : track.keys) {
        NSNumber *time = @(k.time / duration);
        [times addObject:time];
        [points addObject:[NSValue valueWithPoint:NSMakePoint(k.x,height-k.y)]];
        CATransform3D transform = CATransform3DMakeRotation(-k.angle,0,0,1);
        [transforms addObject:[NSValue valueWithCATransform3D:CATransform3DScale(transform,k.size,k.size,1)]];
        [opacity addObject:@(k.alpha)];
        if (previous != k.frame) {
            [switches addObject:time];
            [images addObject:frames[k.frame]];
            previous = k.frame;
        }
    }
    // Discrete key times include one extra endpoint for the last image.
    [switches addObject:@1];
    auto animate = [&](NSString *path, NSString *key, NSArray *values, BOOL discrete) {
        CAKeyframeAnimation *animation = [CAKeyframeAnimation animationWithKeyPath:path];
        animation.duration = duration;
        animation.timeOffset = track.offset;
        animation.repeatCount = HUGE_VALF;
        animation.keyTimes = discrete ? switches : times;
        animation.values = values;
        if (discrete) animation.calculationMode = kCAAnimationDiscrete;
        [layer addAnimation:animation forKey:key];
    };
    animate(@"position",@"fall",points,NO);
    animate(@"transform",@"approach",transforms,NO);
    animate(@"opacity",@"evaporate",opacity,NO);
    animate(@"contents",@"melt",images,YES);
}

@implementation SnowWindow {
    NSNumber *_displayID;
    NSSize _sceneSize;
    CGFloat _sceneScale;
    int _intensity;
    uint32_t _seed;
    id _sprites[5];
    NSArray *_thawFrames;
    BOOL _continuous, _melting;
}
- (BOOL)canBecomeKeyWindow { return NO; }
- (BOOL)canBecomeMainWindow { return NO; }
- (BOOL)matchesScreen:(NSScreen *)screen continuous:(BOOL)continuous {
    // AppKit can replace NSScreen instances and move an existing window.
    // The animation's coordinates and sprite scale were fixed at creation.
    return [_displayID isEqual:screen.deviceDescription[@"NSScreenNumber"]] &&
           NSEqualRects(self.frame,screen.frame) && NSEqualSizes(_sceneSize,screen.frame.size) &&
           _sceneScale == screen.backingScaleFactor && _continuous == continuous;
}
- (instancetype)initOnScreen:(NSScreen *)screen intensity:(int)intensity duration:(double)seconds melting:(BOOL)melting {
    NSRect bounds = screen.frame;
    self = [super initWithContentRect:bounds
                            styleMask:NSWindowStyleMaskBorderless | NSWindowStyleMaskNonactivatingPanel
                              backing:NSBackingStoreBuffered defer:NO];
    if (!self) return nil;
    _displayID = screen.deviceDescription[@"NSScreenNumber"];
    _sceneSize = bounds.size;
    _sceneScale = screen.backingScaleFactor;
    _intensity = -1;
    _melting = melting;
    _seed = arc4random();
    _continuous = seconds <= 0;
    self.hidesOnDeactivate = NO;
    self.excludedFromWindowsMenu = YES;
    self.backgroundColor = NSColor.clearColor;
    self.opaque = NO;
    self.hasShadow = NO;
    self.ignoresMouseEvents = YES;
    self.releasedWhenClosed = NO;
    // Keep a single nonactivating overlay per display across Spaces, including
    // other apps' full-screen windows and Stage Manager sets.
    self.level = CGWindowLevelForKey(kCGOverlayWindowLevelKey);
    self.collectionBehavior = NSWindowCollectionBehaviorCanJoinAllSpaces |
        NSWindowCollectionBehaviorStationary | NSWindowCollectionBehaviorIgnoresCycle |
        NSWindowCollectionBehaviorFullScreenAuxiliary | NSWindowCollectionBehaviorCanJoinAllApplications;
    self.animationBehavior = NSWindowAnimationBehaviorNone;
    self.contentView.wantsLayer = YES;
    CALayer *root = self.contentView.layer;
    root.masksToBounds = YES;
    [self setIntensity:intensity];
    [CATransaction begin];
    [CATransaction setDisableActions:YES];
    // A zero duration means continuous snow. Only timed greetings fade out.
    if (seconds > 0) {
        CAKeyframeAnimation *fade = [CAKeyframeAnimation animationWithKeyPath:@"opacity"];
        fade.values = @[@0,@1,@1,@0];
        fade.keyTimes = @[@0,@(std::min(.2,1./seconds)),@(std::max(.7,1.-1.9/seconds)),@1];
        fade.duration = seconds;
        fade.removedOnCompletion = NO;
        fade.fillMode = kCAFillModeForwards;
        [root addAnimation:fade forKey:@"fade"];
    }
    [CATransaction commit];
    return self;
}
- (void)setIntensity:(int)intensity {
    intensity = std::clamp(intensity,0,2);
    if (_intensity == intensity) return;
    _intensity = intensity;
    [self updateFlakes:NO];
}
- (void)setMelting:(BOOL)enabled {
    if (_melting == enabled) return;
    _melting = enabled;
    [self updateFlakes:YES];
    if (!enabled) _thawFrames = nil;
}
- (void)updateFlakes:(BOOL)toggle {
    // The generator uses intensity only to choose the count. Reusing the seed
    // keeps the same prefix of flakes, including their trajectories and sizes.
    snow::Snowfall field;
    field.reset(_sceneSize.width,_sceneSize.height,_intensity,_seed);
    int density = std::max(1,int(std::round(_sceneScale)));
    CALayer *root = self.contentView.layer;
    NSArray<CALayer *> *existing = root.sublayers;
    const NSUInteger count = field.flakes.size();
    [CATransaction begin];
    [CATransaction setDisableActions:YES];
    for (NSUInteger i=existing.count; i>count; --i) [existing[i-1] removeFromSuperlayer];
    for (NSUInteger i=toggle ? 0 : existing.count; i<count; ++i) {
        int slot = snow::meltSlot(int(i));
        if (toggle && slot<0) continue;
        CALayer *flake = i<existing.count ? existing[i] : [CALayer layer];
        if (i<existing.count) [flake removeAllAnimations];
        else [root addSublayer:flake];
        flake.contentsScale = density;
        if (_melting && slot>=0) {
            int r = snow::meltRadius(field.scale);
            if (!_thawFrames) {
                NSMutableArray *frames = [NSMutableArray array];
                for (int step=0; step<=snow::meltSteps; ++step)
                    [frames addObject:makeSprite(r,4,density,step)];
                _thawFrames = frames;
            }
            flake.bounds = CGRectMake(0,0,2*r+1,2*r+1);
            flake.contents = _thawFrames.firstObject;
            flake.opacity = 0;
            snow::MeltTrack track;
            track.reset(field.width,field.height,field.scale,_seed,slot);
            animateContact(flake,track,_thawFrames,field.height);
            continue;
        }
        const auto &f = field.flakes[i];
        if (!_sprites[f.type]) _sprites[f.type] = makeSprite(field.radius(f.type),f.type,density);
        int side = 2*field.radius(f.type)+1;
        flake.bounds = CGRectMake(0,0,side,side);
        flake.contents = _sprites[f.type];
        flake.opacity = f.light;
        CAKeyframeAnimation *fall = [CAKeyframeAnimation animationWithKeyPath:@"position"];
        double height = field.height + 64.;
        fall.duration = height/f.speed;
        fall.timeOffset = (f.y+32)/f.speed;
        fall.repeatCount = HUGE_VALF;
        NSMutableArray *points = [NSMutableArray array];
        for (int k = 0; k<=48; ++k) {
            double t = k/48.0 * fall.duration;
            double x = f.x+f.sway*std::sin(f.phase+t*(.8+f.spin*.34))+field.scale*22*std::sin(t*.41);
            double y = field.height+32-height*k/48.0;
            [points addObject:[NSValue valueWithPoint:NSMakePoint(x,y)]];
        }
        fall.values = points;
        [flake addAnimation:fall forKey:@"fall"];
        if (f.type>=3) {
            CABasicAnimation *turn = [CABasicAnimation animationWithKeyPath:@"transform.rotation"];
            turn.fromValue = @(f.phase);
            // The angle sets the direction. Core Animation replaces negative durations with its default.
            turn.toValue = @(f.phase + std::copysign(2*M_PI, f.spin));
            turn.duration = 2*M_PI / std::abs(f.spin);
            turn.repeatCount = HUGE_VALF;
            [flake addAnimation:turn forKey:@"turn"];
        }
    }
    [CATransaction commit];
}
@end

// AppKit's canJoinAllSpaces still composites the panel with the sliding
// desktops. When available, use one application-owned floating space for
// the snow panels. Never operate on a user's desktop or another app's window.
// SkyLight is private; missing symbols or unexpected results keep AppKit's
// standard all-Spaces behavior. Resolve once, without a hard link dependency.
namespace {
struct SpaceAPI {
    using ID = uint64_t;
    template<class T> static T symbol(const char *name) {
        return reinterpret_cast<T>(dlsym(RTLD_DEFAULT,name));
    }
    int (*connection)() = symbol<decltype(connection)>("SLSMainConnectionID");
    ID (*create)(int,int,CFDictionaryRef) = symbol<decltype(create)>("SLSSpaceCreate");
    void (*destroy)(int,ID) = symbol<decltype(destroy)>("SLSSpaceDestroy");
    int (*type)(int,ID) = symbol<decltype(type)>("SLSSpaceGetType");
    CGError (*level)(int,ID,int) = symbol<decltype(level)>("SLSSpaceSetAbsoluteLevel");
    CGError (*show)(int,CFArrayRef) = symbol<decltype(show)>("SLSShowSpaces");
    CGError (*attach)(int,ID,CFArrayRef,int) = symbol<decltype(attach)>("SLSSpaceAddWindowsAndRemoveFromSpaces");
    CFArrayRef (*memberships)(int,int,CFArrayRef) = symbol<decltype(memberships)>("SLSCopySpacesForWindows");
    bool available() const {
        return connection && create && destroy && type && level && show && attach && memberships;
    }
};
const SpaceAPI &spaceAPI() {
    static const SpaceAPI api;
    return api;
}
}

@implementation SnowOverlaySpace {
    int _connection;
    SpaceAPI::ID _space;
}
- (instancetype)init {
    self = [super init];
    if (!self) return nil;
    const auto &api = spaceAPI();
    if (!api.available()) return nil;
    _connection = api.connection();
    if (!_connection) return nil;
    // Create a floating space (kind 1), separate from managed desktops.
    _space = api.create(_connection,1,nullptr);
    if (!_space || api.type(_connection,_space)!=3 ||
        api.level(_connection,_space,0)!=kCGErrorSuccess ||
        api.show(_connection,(__bridge CFArrayRef)@[@(_space)])!=kCGErrorSuccess) return nil;
    return self;
}
- (void)dealloc {
    if (_space) spaceAPI().destroy(_connection,_space);
}
- (BOOL)containsPanel:(SnowWindow *)panel {
    // Include auxiliary spaces in the query, otherwise this layer is omitted.
    constexpr int allSpaces = 0xf;
    NSArray *ids = @[@(panel.windowNumber)];
    NSArray *spaces = CFBridgingRelease(spaceAPI().memberships(_connection,allSpaces,(__bridge CFArrayRef)ids));
    return spaces.count==1 && [spaces.firstObject isEqual:@(_space)];
}
- (void)pinPanel:(SnowWindow *)panel {
    if (!panel.isVisible || panel.windowNumber<=0 || [self containsPanel:panel]) return;
    // Do not let AppKit also attach the same panel to individual desktops.
    panel.collectionBehavior &= ~NSWindowCollectionBehaviorCanJoinAllSpaces;
    NSArray *ids = @[@(panel.windowNumber)];
    constexpr int managedSpaces = 0x7;
    if (spaceAPI().attach(_connection,_space,(__bridge CFArrayRef)ids,managedSpaces)!=kCGErrorSuccess ||
        ![self containsPanel:panel]) {
        panel.collectionBehavior |= NSWindowCollectionBehaviorCanJoinAllSpaces;
    }
}
@end

NSArray<SnowWindow *> *syncSnowWindows(NSArray<SnowWindow *> *current, int density,
                                       double seconds, BOOL melting, BOOL show) {
    NSMutableArray<SnowWindow *> *next = [NSMutableArray array];
    for (NSScreen *screen in NSScreen.screens) {
        SnowWindow *snow = nil;
        for (SnowWindow *window in current) {
            if ([window matchesScreen:screen continuous:seconds <= 0]) {
                [window setMelting:melting];
                [window setIntensity:density];
                snow = window;
                break;
            }
        }
        if (!snow) {
            snow = [[SnowWindow alloc] initOnScreen:screen intensity:density duration:seconds melting:melting];
            if (!snow) continue;
            if (show) [snow orderFrontRegardless];
        }
        [next addObject:snow];
    }
    // Show replacements before retiring panels for changed or removed displays.
    for (SnowWindow *old in current) if (![next containsObject:old]) [old orderOut:nil];
    return next;
}
