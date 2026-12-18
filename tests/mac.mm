// Build with mac/check.sh. No sound, visible windows, or registration at login.
#define SNOWDAY_TESTING
#import "../mac/main.mm"
#include <cassert>
#include <set>
#include "../src/snow.h"
#import "melting-menu.h"

static void checkAudio(NSData *bank) {
    for (Mode mode : {Music,Voice}) {
        std::set<uint64_t> fingerprints;
        for (int i=0; i<counts[mode]; ++i) @autoreleasepool {
            NSData *wave = snow::audio(bank,mode==Music ? i : 0,mode==Voice ? i : 0,
                                       mode==Music,mode==Voice,mode==Voice);
            AVAudioPlayer *player = [[AVAudioPlayer alloc] initWithData:wave error:nil];
            assert(player && player.numberOfChannels == 1);
            assert(mode==Music ? player.duration == 60 : (player.duration > 1 && player.duration < 10));
            uint64_t hash = 14695981039346656037ull;
            const auto *pcm = static_cast<const int16_t *>(wave.bytes)+22;
            size_t samples = (wave.length-44)/2;
            int peak = 0;
            for (size_t j=0; j<samples; ++j) {
                hash = (hash ^ uint16_t(pcm[j])) * 1099511628211ull;
                peak = std::max(peak,std::abs(int(pcm[j])));
            }
            assert(peak>1000);
            assert(fingerprints.insert(hash).second);
        }
        printf("%zu distinct %s decoded by AVAudioPlayer\n",fingerprints.size(),mode==Music ? "songs" : "greetings");
    }
    assert(!snow::audio(bank,0,366,false,true,true));
    assert(!snow::audio(bank,-1,0,true,false));
    assert(!snow::audio(bank,0,0,false,false));
    for (int track : {0,15,30}) {
        NSData *mix = snow::audio(bank,track,31-track,true,true);
        AVAudioPlayer *player = [[AVAudioPlayer alloc] initWithData:mix error:nil];
        assert(player && player.duration == 60);
    }
}

@implementation SnowDay (Checks)
- (void)checkDensityMenu {
    NSMenu *menu = [NSMenu new];
    NSArray<SnowWindow *> *panels = _overlays;
    NSTimer *timer = _timer;
    NSTimeInterval deadline = _finish;
    AVAudioPlayer *player = _player, *music = _backing;
    assert(panels.count);
    checkMeltingMenu(self,_prefs,panels);
    for (int level : {0, 2, 1, 1, 0, 2}) {
        [self menuNeedsUpdate:menu];
        NSMenu *choices = [menu itemWithTitle:@"Густота снега"].submenu;
        assert(choices.numberOfItems==3 && [choices itemAtIndex:level].tag==level);
        NSMutableArray *layers = [NSMutableArray array];
        for (SnowWindow *panel in panels) [layers addObject:panel.contentView.layer.sublayers];
        [choices performActionForItemAtIndex:level];
        assert([_prefs integerForKey:@"density"]==level);
        assert([panels isEqualToArray:_overlays] && _timer==timer && _finish==deadline);
        assert(_player==player && _backing==music);
        for (NSMenuItem *choice in choices.itemArray) assert(choice.state==(choice.tag==level));
        for (NSUInteger i=0; i<panels.count; ++i) {
            SnowWindow *panel=panels[i];
            CALayer *root=panel.contentView.layer;
            NSArray *before=layers[i], *after=root.sublayers;
            snow::Snowfall field;
            field.reset(panel.frame.size.width,panel.frame.size.height,level,1);
            assert(after.count==field.flakes.size());
            for (NSUInteger j=0; j<std::min(before.count,after.count); ++j) assert(before[j]==after[j]);
            for (CALayer *flake in after) assert([flake animationForKey:@"fall"]);
            assert(([root animationForKey:@"fade"]!=nil)==!_onlySnow);
            if (_snowSpace) assert(panel.isVisible && [_snowSpace containsPanel:panel]);
        }
    }
    [self menuNeedsUpdate:menu];
    assert([menu itemWithTitle:@"Густота снега"].submenu.itemArray.lastObject.state==NSControlStateValueOn);
    puts("Density menu: exact flake counts, same panels, retained layers, audio and deadline OK");
}
// Optional WindowServer integration test. Only order fully transparent panels.
// No need to switch the user's desktop or capture the screen.
- (void)checkOverlaySpace {
    _prefs = [[NSUserDefaults alloc] initWithSuiteName:[@"io.github.prikindel.DensityTests." stringByAppendingString:NSUUID.UUID.UUIDString]];
    [_prefs registerDefaults:@{@"melting":@YES}];
    _onlySnow = YES;
    for (int pass=0; pass<2; ++pass) @autoreleasepool {
        NSMutableArray<SnowWindow *> *panels = [NSMutableArray array];
        for (NSScreen *screen in NSScreen.screens) {
            SnowWindow *panel = [[SnowWindow alloc] initOnScreen:screen intensity:1 duration:0 melting:YES];
            panel.contentView.layer.hidden = YES;
            [panel orderFrontRegardless];
            [panels addObject:panel];
        }
        assert(panels.count);
        _overlays = panels;
        [self maintainSnowSpace:nil];
        for (SnowWindow *panel in panels)
            assert(panel.collectionBehavior & NSWindowCollectionBehaviorCanJoinAllSpaces);
        _snowSpace = [SnowOverlaySpace new];
        assert(_snowSpace);
        __weak SnowOverlaySpace *active = _snowSpace;
        [self maintainSnowSpace:nil];
        [NSRunLoop.mainRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.15]];
        for (SnowWindow *panel in panels) {
            assert(panel.isVisible && [_snowSpace containsPanel:panel]);
            assert(!(panel.collectionBehavior & NSWindowCollectionBehaviorCanJoinAllSpaces));
            assert(!panel.isKeyWindow && panel.ignoresMouseEvents);
        }
        [self maintainSnowSpace:nil];
        for (SnowWindow *panel in panels) assert([_snowSpace containsPanel:panel]);
        [self checkDensityMenu];
        [self clearSnow];
        assert(!active && !_overlays);
        for (SnowWindow *panel in panels) assert(!panel.isVisible);
    }
    puts("WindowServer: shared floating space, AppKit fallback, repeat attachment and teardown OK");
}
- (void)checkWithBank:(NSData *)bank {
    _bank = bank;
    _mode = Idle;
    _prefs = [[NSUserDefaults alloc] initWithSuiteName:[@"io.github.prikindel.SnowDay.Tests." stringByAppendingString:NSUUID.UUID.UUIDString]];
    [_prefs registerDefaults:@{@"volume":@0,@"melting":@YES,@"music":@YES,@"voice":@YES}];
    assert([_prefs floatForKey:@"volume"] == 0);
    [self buildPanel];
    [self resetToday:nil];
    assert(_pick[Voice].numberOfItems == 366 && _pick[Music].numberOfItems == [self countFor:Music]);
    assert(snow::musicGain(0,3) == 0 && snow::musicGain(60,3) == 0);
    assert(snow::musicGain(3,3) < .14 && snow::musicGain(10,3) > .69);
    assert(snow::musicGain(3,0) > .69);
    BOOL personal = [NSBundle.mainBundle.infoDictionary[@"SnowDaySpeaker"] length] > 0;
    NSUInteger songCount = [NSBundle.mainBundle.infoDictionary[@"SnowDayTrackLevels"] count];
    if (personal) {
        assert(_files.count == (songCount ? songCount : 8));
        if (songCount) {
            assert(_vocalAlbum && [_source.menu itemWithTitle:@"Новогодние песни"]);
            assert([_source.title isEqual:@"Песни"]);
            int i=0;
            for (NSURL *url in _files) {
                _track=i++;
                [self preview:Music sequence:NO];
                assert(_player.url && [_player.url isEqual:url] && _player.isPlaying && _player.volume==0);
                assert(_player.duration > 60 && _player.duration < 500);
                assert([self songLevel] > .1f && [self songLevel] <= 1.f);
                [self stopPlayback];
            }
            printf("%lu complete vocal recordings opened in the player\n",(unsigned long)songCount);
            [self holiday:nil];
        }
        assert(!_vocalAlbum && _files.count == 8);
        for (NSURL *url in _files) {
            AVAudioPlayer *song = [[AVAudioPlayer alloc] initWithContentsOfURL:url error:nil];
            assert(song.numberOfChannels == 2 && std::abs(song.duration-60) < .2);
        }
        if (songCount) [self vocalSongs:nil];
    }
    assert([_pick[Voice] indexOfSelectedItem] == today().daysLeft());
    assert([_pick[Music] indexOfSelectedItem] == [self trackForDate:today()]);
    if (songCount==14) {
        int eve = [self trackForDate:snow::Date{2026,12,31}];
        int jan = [self trackForDate:snow::Date{2027,1,1}];
        assert([_files[eve].lastPathComponent.precomposedStringWithCanonicalMapping hasSuffix:@"Новогодняя — Дискотека Авария.mp3"]);
        assert([_files[jan].lastPathComponent hasSuffix:@"Happy New Year — ABBA.mp3"]);
        [self holiday:nil];
        _automatic = YES;
        [self selectDate:snow::Date{2026,12,31}];
        assert(_vocalAlbum && _track==eve && _day==1);
        [self selectDate:snow::Date{2027,1,1}];
        assert(_vocalAlbum && _track==jan && _day==0);
        [self selectDate:snow::Date{2026,12,30}];
        assert(!_vocalAlbum && _files.count==8);
        _automatic = NO;
        [self vocalSongs:nil];
        printf("Calendar uses the correct holiday files, Dec 31 and Jan 1. Today: %s\n",_files[_track].lastPathComponent.UTF8String);
    }
    NSMenu *menu = [[NSMenu alloc] init];
    [self menuNeedsUpdate:menu];
    assert([menu itemWithTitle:@"Запустить поздравление"]);
    _volume.doubleValue = .55;
    NSView *view = _panel.contentView;
    [view layoutSubtreeIfNeeded];
    NSBitmapImageRep *image = [view bitmapImageRepForCachingDisplayInRect:view.bounds];
    [view cacheDisplayInRect:view.bounds toBitmapImageRep:image];
    assert([[image representationUsingType:NSBitmapImageFileTypePNG properties:@{}]
             writeToFile:personal ? @"build/personal/preview.png" : @"build/mac-preview.png" atomically:YES]);
    if (personal) {
        assert([_source.menu itemWithTitle:@"Выбрать папку с музыкой…"]);
        assert([_source.menu itemWithTitle:@"31 встроенная мелодия"]);
        [self preview:Music sequence:YES];
        assert(_player.isPlaying && _player.volume==0 && _player.url);
        [self stopPlayback];
        _finish = NSProcessInfo.processInfo.systemUptime+60;
        [self showAudioAt:0];
        assert(_player.isPlaying && _backing.isPlaying && _envelope && _speechSeconds>1);
        assert(_player.volume==0 && _backing.volume==0);
        [self stopPlayback];
        assert(!_backing && !_envelope && !_player);
        [self original:nil];
        assert(!_files.count && _pick[Music].numberOfItems == 31);
        [self holiday:nil];
        assert(_files.count == 8);
        if (songCount) [self vocalSongs:nil];
        puts("Bundled songs, voice, simultaneous playback, timers and original scores OK");
    }
    for (NSScreen *screen in NSScreen.screens) {
        SnowWindow *snow = [[SnowWindow alloc] initOnScreen:screen intensity:1 duration:60 melting:YES];
        assert(snow.ignoresMouseEvents && !snow.opaque && NSEqualRects(snow.frame,screen.frame));
        assert((snow.styleMask & NSWindowStyleMaskNonactivatingPanel) && !snow.hidesOnDeactivate);
        assert(!snow.canBecomeKeyWindow && !snow.canBecomeMainWindow);
        assert(snow.level==CGWindowLevelForKey(kCGOverlayWindowLevelKey));
        auto flags = NSWindowCollectionBehaviorCanJoinAllSpaces | NSWindowCollectionBehaviorStationary |
                     NSWindowCollectionBehaviorIgnoresCycle | NSWindowCollectionBehaviorFullScreenAuxiliary |
                     NSWindowCollectionBehaviorCanJoinAllApplications;
        assert((snow.collectionBehavior & flags)==flags);
        assert([snow matchesScreen:screen continuous:NO]);
        assert(![snow matchesScreen:screen continuous:YES]);
        assert(snow.contentView.layer.sublayers.count >= 30);
        assert([snow.contentView.layer.sublayers.firstObject animationForKey:@"fall"]);
        for (CALayer *flake in snow.contentView.layer.sublayers) {
            CGImageRef image = (__bridge CGImageRef)flake.contents;
            assert(image && flake.contentsScale == std::round(screen.backingScaleFactor));
            assert(CGImageGetWidth(image) == flake.bounds.size.width * flake.contentsScale);
            assert(CGImageGetHeight(image) == flake.bounds.size.height * flake.contentsScale);
            CABasicAnimation *turn = (CABasicAnimation *)[flake animationForKey:@"turn"];
            if (!turn) continue; // Only the two largest flake types rotate.
            double angle = [turn.toValue doubleValue] - [turn.fromValue doubleValue];
            assert(std::abs(std::abs(angle) - 2*M_PI) < 1e-5);
            // Inspect the installed animation, including Core Animation's duration fallback.
            double speed = std::abs(angle) / turn.duration;
            assert(speed >= .16 - 1e-6 && speed <= .58 + 1e-6);
        }
        printf("Offscreen snow: %lu layers, click-through OK\n",(unsigned long)snow.contentView.layer.sublayers.count);
    }
    assert([menu itemWithTitle:@"Включить снежинки без звука"].action==@selector(toggleSnow:));
    assert([_snowButton.title isEqual:@"Только снег"]);
    [self preview:Music sequence:YES];
    assert(_player && _timer);
    [self toggleSnow:_snowButton];
    assert(_onlySnow && _mode==Idle && !_player && !_backing && !_timer && !_envelope);
    assert([_snowButton.title isEqual:@"Выключить снег"]);
    assert(_overlays.count && _overlays.count==NSScreen.screens.count);
    for (SnowWindow *window in _overlays) {
        CALayer *root=window.contentView.layer;
        assert(window.ignoresMouseEvents && ![root animationForKey:@"fade"]);
        assert([root.sublayers.firstObject animationForKey:@"fall"].repeatCount>10000);
    }
    [self menuNeedsUpdate:menu];
    assert([menu itemWithTitle:@"Выключить снежинки"].action==@selector(toggleSnow:));
    _finish=NSProcessInfo.processInfo.systemUptime-100;
    NSNotification *changed = [NSNotification notificationWithName:NSApplicationDidChangeScreenParametersNotification object:NSApp];
    NSArray<SnowWindow *> *original = _overlays;
    CALayer *flake = original.firstObject.contentView.layer.sublayers.firstObject;
    _overlays = original.reverseObjectEnumerator.allObjects;
    for (int i=0; i<10; ++i) [self applicationDidChangeScreenParameters:changed];
    assert([_overlays isEqualToArray:original]);
    assert(_overlays.firstObject.contentView.layer.sublayers.firstObject==flake);
    assert([flake animationForKey:@"fall"]);
    // Resize a single offscreen panel. All other displays must keep falling.
    NSRect smaller = NSInsetRect(original.firstObject.frame,8,8);
    [original.firstObject setFrame:smaller display:NO];
    [self applicationDidChangeScreenParameters:changed];
    assert(_overlays.count==NSScreen.screens.count && _overlays.firstObject!=original.firstObject);
    for (NSUInteger i=1; i<original.count; ++i) assert(_overlays[i]==original[i]);
    [self checkDensityMenu];
    assert(_overlays.count && ![_overlays.firstObject.contentView.layer animationForKey:@"fade"]);
    [self windowWillClose:[NSNotification notificationWithName:NSWindowWillCloseNotification object:_panel]];
    assert(_onlySnow && _overlays.count);
    [self toggleSnow:nil];
    assert(!_onlySnow && !_overlays && !_player && !_timer);
    assert([_prefs boolForKey:@"voice"] && [_prefs boolForKey:@"music"]);
    _automatic=YES;
    [self startShow:nil];
    assert(_timer && _mode==Show && [_overlays.firstObject.contentView.layer animationForKey:@"fade"]);
    original = _overlays;
    NSTimeInterval deadline = _finish;
    [self applicationDidChangeScreenParameters:changed];
    assert([_overlays isEqualToArray:original] && _finish==deadline);
    [self checkDensityMenu];
    [self toggleSnow:nil];
    assert(_overlays.firstObject!=original.firstObject && ![_overlays.firstObject.contentView.layer animationForKey:@"fade"]);
    puts("Space overlay flags, unchanged layers, per-display resize and greeting deadline OK");
    assert(!_automatic && _onlySnow && _overlays.count && !_timer && !_player && !_backing && !_envelope);
    [self toggleSnow:nil];
    assert(!_overlays && !_timer && !_onlySnow);
    puts("Silent snow: no deadline or audio, density, display changes, closing player, menu and greeting transitions OK");
    for (Mode type : {Voice,Music}) {
        [self playAll:_all[type]];
        assert(_player && _player.isPlaying && _player.volume == 0 && _mode == type && _sequence);
        assert([_pick[type] indexOfSelectedItem] == 0);
        _player.currentTime = _player.duration-.2;
        NSDate *deadline = [NSDate dateWithTimeIntervalSinceNow:3];
        while ([_pick[type] indexOfSelectedItem]==0 && deadline.timeIntervalSinceNow > 0) {
            [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.05]];
        }
        assert([_pick[type] indexOfSelectedItem]==1 && _player.isPlaying);
        [self step:type by:-1];
        assert([_pick[type] indexOfSelectedItem]==0);
        [self step:type by:-1];
        assert([_pick[type] indexOfSelectedItem]==[self countFor:type]-1);
        [self audioPlayerDidFinishPlaying:_player successfully:YES];
        assert(!_player && !_timer && !_sequence && _mode==Idle);
        [self toggle:_play[type]];
        assert(_player && !_sequence);
        [self toggle:_play[type]];
        assert(!_player && !_timer);
    }
    NSString *tmp = [NSTemporaryDirectory() stringByAppendingPathComponent:NSUUID.UUID.UUIDString];
    NSFileManager *fm=NSFileManager.defaultManager;
    assert([fm createDirectoryAtPath:tmp withIntermediateDirectories:YES attributes:nil error:nil]);
    for (NSString *name in @[@"02 test.wav",@"01 Ёлочка.WAV",@".hidden.wav",@"notes.txt"]) {
        NSData *data=snow::audio(bank,0,16,false,true,true);
        assert([data writeToFile:[tmp stringByAppendingPathComponent:name] atomically:YES]);
    }
    [_prefs setObject:tmp forKey:@"songDirectory"];
    [self resetToday:nil];
    assert(_files.count==2 && [_files.firstObject.lastPathComponent hasPrefix:@"01"]);
    [self playAll:_all[Music]];
    assert(_player.url && _player.playing && _player.volume==0);
    [self stopPlayback];
    assert([fm removeItemAtPath:tmp error:nil]);
    [self resetToday:nil];
    assert(_files.count==(songCount ? songCount : personal ? 8 : 0));
    [self vocalSongs:nil];
    puts("Muted playback, autoplay, stop, selection, personal folder, fallback, menu and snow OK");
}
@end
// Exercise the real event handlers with isolated preferences and a fake
// session. Never send a system-wide lock notification or change the clock.
@interface ArrivalProbe : SnowDay {
    BOOL _enabled;
    snow::Date _date;
    Arrival::Desktop _desktop;
}
@end
@implementation ArrivalProbe
- (BOOL)autoEnabled { return _enabled; }
- (snow::Date)currentDate { return _date; }
- (Arrival::Desktop)desktopState { return _desktop; }
- (void)checkArrivalsWithBank:(NSData *)bank {
    _bank = bank;
    NSString *suite = [@"io.github.prikindel.SnowDay.SessionTests." stringByAppendingString:NSUUID.UUID.UUIDString];
    _prefs = [[NSUserDefaults alloc] initWithSuiteName:suite];
    [_prefs registerDefaults:@{@"volume":@0,@"melting":@YES,@"music":@NO,@"voice":@NO}];
    _date = {2026,12,30};
    _mode = Idle;
    _desktop = Arrival::Desktop::ready;
    [self arrived:nil];
    assert(!_arrivalTimer); // disabled
    _enabled = YES;
    [self arrived:nil];
    assert(_arrivalTimer && !_timer && !_overlays && !_player && ![_prefs integerForKey:@"last"]);
    [self sessionInactive:nil];
    assert(!_arrivalTimer && !_arrival.day);
    _desktop = Arrival::Desktop::locked;
    [self arrived:nil];
    _arrival.due=uptimeMs();
    [_arrivalTimer fire];
    assert(!_arrivalTimer && _mode==Idle && ![_prefs integerForKey:@"last"]);
    _desktop = Arrival::Desktop::ready;
    [self arrived:nil];
    _enabled = NO;
    [_arrivalTimer fire];
    assert(!_arrivalTimer && _mode==Idle && ![_prefs integerForKey:@"last"]);
    _enabled = YES;
    [_prefs setBool:YES forKey:@"voice"];
    [_prefs setBool:YES forKey:@"music"];
    [self arrived:nil];
    NSTimer *first = _arrivalTimer;
    [self arrived:nil];
    assert(!first.valid && _arrivalTimer.valid && _mode==Idle);
    uint64_t due=_arrival.due;
    while (_mode==Idle && uptimeMs()<due+2500) {
        [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.05]];
    }
    assert(uptimeMs()>=due && _mode==Show && _automatic && !_arrivalTimer && !_panel);
    assert(_overlays.count && [_prefs integerForKey:@"last"]==_date.key());
    assert(_player.isPlaying && _player.volume==0);
    [self sessionInactive:nil];
    assert(!_timer && !_overlays && !_automatic && _mode==Idle && !_player && !_backing);
    [self arrived:nil];
    assert(!_arrivalTimer);
    _date = {2026,12,31};
    assert(!_arrivalTimer); // remaining signed in across midnight
    [self toggleSnow:nil];
    [self arrived:nil];
    _arrival.due=uptimeMs();
    [_arrivalTimer fire];
    assert(_automatic && _mode==Show && _onlySnow && _day==1);
    [self endShow:nil];
    assert(_mode==Idle && _onlySnow && _overlays.count && !_timer && !_panel);
    [self toggleSnow:nil];
    _date = {2027,1,1};
    [self arrived:nil];
    [self skip:nil];
    [self arrived:nil];
    assert(!_arrivalTimer && !_overlays && _mode==Idle && [_prefs integerForKey:@"skip"]==_date.key());
    [_prefs removePersistentDomainForName:suite];
    puts("macOS login/unlock delay, cancellation, disabled startup, daily guard and silent snow restoration OK");
}
@end

int main() {
    @autoreleasepool {
        NSString *path = [NSBundle.mainBundle pathForResource:@"voice" ofType:@"bin"];
        NSData *bank = [NSData dataWithContentsOfFile:path ?: @"dist/SnowDay.app/Contents/Resources/voice.bin"];
        assert(bank);
        checkAudio(bank);
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
        if (getenv("SNOWDAY_TEST_SPACES")) [[SnowDay new] checkOverlaySpace];
        [[SnowDay new] checkWithBank:bank];
        [[ArrivalProbe new] checkArrivalsWithBank:bank];
    }
}
