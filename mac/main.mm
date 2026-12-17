#import <AppKit/AppKit.h>
#import <AVFoundation/AVFoundation.h>
#import <ServiceManagement/ServiceManagement.h>
#import "Controls.h"
#import "Scene.h"
#import "Library.h"
#include "../src/rotation.h"
#include "../src/arrival.h"
#include <ctime>
#include <cwchar>

namespace {
enum Mode { Music, Voice, Show, Idle };
using snow::Arrival;
uint64_t uptimeMs() { return uint64_t(NSProcessInfo.processInfo.systemUptime*1000); }
constexpr int counts[] = {snow::tracks,snow::greetings};
snow::Date today() {
    time_t now = time(nullptr);
    tm date;
    localtime_r(&now,&date);
    return {date.tm_year+1900,date.tm_mon+1,date.tm_mday};
}
NSString *dayName(int day) {
    if (!day) return @"С Новым годом!";
    const wchar_t *suffix = snow::unit(day);
    NSString *unit = [[NSString alloc] initWithBytes:suffix length:wcslen(suffix)*sizeof(*suffix)
                                             encoding:NSUTF32LittleEndianStringEncoding];
    return [NSString stringWithFormat:@"%d %@",day,unit];
}
NSString *clockText(double seconds) {
    int t = int(seconds);
    return [NSString stringWithFormat:@"%d:%02d", t / 60, t % 60];
}
NSMenuItem *menuAction(NSMenu *menu, NSString *title, id target, SEL selector, NSString *key = @"") {
    NSMenuItem *item = [menu addItemWithTitle:title action:selector keyEquivalent:key];
    item.target = target;
    return item;
}
BOOL loginLaunch() {
    NSAppleEventDescriptor *event = NSAppleEventManager.sharedAppleEventManager.currentAppleEvent;
    return [event paramDescriptorForKeyword:keyAEPropData].enumCodeValue == keyAELaunchedAsLogInItem ||
           [event paramDescriptorForKeyword:keyAELaunchedAsLogInItem].booleanValue;
}
}

@interface SnowDay : NSObject <NSApplicationDelegate,NSWindowDelegate,NSMenuDelegate,AVAudioPlayerDelegate> {
    NSData *_bank;
    NSUserDefaults *_prefs;
    NSStatusItem *_status;
    NSWindow *_panel;
    NSPopUpButton *_pick[2];
    PlayerButton *_play[2], *_all[2];
    NSTextField *_headline, *_position, *_length, *_songInfo;
    NSSlider *_progress, *_volume;
    NSButton *_login;
    PlayerButton *_snowButton;
    BOOL _onlySnow; // Session only, independent of the greeting preferences.
    AVAudioPlayer *_player, *_backing;
    NSArray<NSURL *> *_files;
    NSPopUpButton *_source;
    NSTimer *_envelope;
    double _speechSeconds;
    BOOL _vocalAlbum;
    Mode _mode;
    BOOL _sequence, _automatic;
    Arrival _arrival;
    NSTimer *_arrivalTimer;
    int _selectionDate;
    NSTimer *_timer;
    NSArray<SnowWindow *> *_overlays;
    SnowOverlaySpace *_snowSpace;
    NSTimeInterval _finish;
    int _track, _day;
}
@end

@implementation SnowDay
- (snow::Date)currentDate { return today(); }
- (void)applicationDidFinishLaunching:(NSNotification *)note {
    BOOL atLogin = loginLaunch();
    _mode = Idle;
    _prefs = NSUserDefaults.standardUserDefaults;
    [_prefs registerDefaults:@{@"volume":@.55, @"music":@YES, @"voice":@YES, @"density":@1}];
    NSURL *url = [NSBundle.mainBundle URLForResource:@"voice" withExtension:@"bin"];
    if (url) _bank = [NSData dataWithContentsOfURL:url options:NSDataReadingMappedIfSafe error:nil];
    if (!_bank) {
        [self message:@"Не удалось открыть записи голоса" detail:@"Скопируйте SnowDay.app целиком из архива."];
        [NSApp terminate:nil];
        return;
    }
    _status = [NSStatusBar.systemStatusBar statusItemWithLength:NSSquareStatusItemLength];
    _status.button.image = symbol(@"snowflake",16);
    _status.button.toolTip = @"SnowDay";
    _status.menu = [[NSMenu alloc] init];
    _status.menu.delegate = self;
    NSMenu *main = [[NSMenu alloc] init];
    NSMenuItem *root = [main addItemWithTitle:@"SnowDay" action:nil keyEquivalent:@""];
    root.submenu = [[NSMenu alloc] initWithTitle:@"SnowDay"];
    [root.submenu addItemWithTitle:@"Закрыть окно" action:@selector(performClose:) keyEquivalent:@"w"];
    menuAction(root.submenu,@"Завершить SnowDay",NSApp,@selector(terminate:),@"q");
    NSApp.mainMenu = main;
    [self observeSession];
    if (atLogin) {
        [self arrived:nil];
    } else if ([NSProcessInfo.processInfo.arguments containsObject:@"--snow-only"]) {
        [self toggleSnow:nil];
    } else {
        [self showPanel:nil];
    }
}
- (BOOL)autoEnabled {
    return SMAppService.mainAppService.status == SMAppServiceStatusEnabled;
}
- (Arrival::Desktop)desktopState {
    NSDictionary *session = CFBridgingRelease(CGSessionCopyCurrentDictionary());
    if (!session) return Arrival::Desktop::unavailable;
    // The lock key is absent in an unlocked session. Never infer an unlock
    // from this key alone: only a login or screenIsUnlocked arms the timer.
    if ([session[@"CGSSessionScreenIsLocked"] boolValue]) return Arrival::Desktop::locked;
    return [session[(__bridge NSString *)kCGSessionOnConsoleKey] boolValue] &&
           [session[(__bridge NSString *)kCGSessionLoginDoneKey] boolValue]
           ? Arrival::Desktop::ready : Arrival::Desktop::unavailable;
}
- (void)observeSession {
    // macOS sends these distributed notifications separately from display
    // wake. Neither a wake nor returning to an app authorizes playback.
    NSDistributedNotificationCenter *dist = NSDistributedNotificationCenter.defaultCenter;
    [dist addObserver:self selector:@selector(arrived:) name:@"com.apple.screenIsUnlocked"
               object:nil suspensionBehavior:NSNotificationSuspensionBehaviorDeliverImmediately];
    [dist addObserver:self selector:@selector(sessionInactive:) name:@"com.apple.screenIsLocked"
               object:nil suspensionBehavior:NSNotificationSuspensionBehaviorDeliverImmediately];
    NSNotificationCenter *workspace = NSWorkspace.sharedWorkspace.notificationCenter;
    [workspace addObserver:self selector:@selector(maintainSnowSpace:)
                      name:NSWorkspaceActiveSpaceDidChangeNotification object:nil];
    for (NSString *name in @[NSWorkspaceWillSleepNotification,NSWorkspaceScreensDidSleepNotification,
                             NSWorkspaceSessionDidResignActiveNotification]) {
        [workspace addObserver:self selector:@selector(sessionInactive:) name:name object:nil];
    }
}
- (void)cancelArrival {
    [_arrivalTimer invalidate];
    _arrivalTimer = nil;
    _arrival.cancel();
}
- (void)sessionInactive:(NSNotification *)note {
    [self cancelArrival];
    if (_automatic && _mode==Show) [self endShow:nil];
}
- (void)scheduleArrival:(NSTimeInterval)delay {
    [_arrivalTimer invalidate];
    _arrivalTimer = [NSTimer scheduledTimerWithTimeInterval:delay target:self
                       selector:@selector(tryGreeting:) userInfo:nil repeats:NO];
}
- (void)arrived:(NSNotification *)note {
    if (![self autoEnabled] || _mode==Show) return;
    if (_arrival.arm([self currentDate],int([_prefs integerForKey:@"last"]),int([_prefs integerForKey:@"skip"]),uptimeMs()))
        [self scheduleArrival:Arrival::delayMs/1000.];
}
- (void)tryGreeting:(NSTimer *)timer {
    if (timer != _arrivalTimer) return;
    _arrivalTimer = nil;
    if (![self autoEnabled] || _mode==Show) {
        [self cancelArrival];
        return;
    }
    auto date=[self currentDate];
    auto action=_arrival.check(date,int([_prefs integerForKey:@"last"]),int([_prefs integerForKey:@"skip"]),
                               uptimeMs(),[self desktopState]);
    if (action==Arrival::Action::retry) {
        [self scheduleArrival:.5];
        return;
    }
    if (action!=Arrival::Action::play) return;
    _automatic = YES;
    [self selectDate:date];
    if ([self desktopState]!=Arrival::Desktop::ready || [self currentDate].key()!=date.key()) {
        _automatic = NO;
        return;
    }
    [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
    [self startShow:nil];
    if (_mode==Show && (_overlays.count || _player || _backing))
        [_prefs setInteger:date.key() forKey:@"last"];
}
- (void)applicationWillTerminate:(NSNotification *)note {
    [self cancelArrival];
    [NSDistributedNotificationCenter.defaultCenter removeObserver:self];
    [NSWorkspace.sharedWorkspace.notificationCenter removeObserver:self];
    [self clearSnow];
}
- (void)message:(NSString *)title detail:(NSString *)detail {
    NSAlert *alert = [[NSAlert alloc] init];
    alert.messageText = title;
    alert.informativeText = detail;
    [alert runModal];
}
- (int)countFor:(Mode)mode {
    return mode==Music && _files.count ? int(_files.count) : counts[mode];
}
- (void)selectDate:(snow::Date)date {
    _selectionDate = date.key();
    [self reloadMusic];
    // Honor the two calendar specials at login even after a manual preview
    // of an instrumental album. Do not overwrite the saved music source.
    if (_automatic && !_vocalAlbum && (date.newYear() || (date.month==12 && date.day==31)) &&
            NSBundle.mainBundle.infoDictionary[@"SnowDayTrackLevels"]) {
        NSURL *url = [NSBundle.mainBundle.resourceURL URLByAppendingPathComponent:@"Songs"];
        NSArray<NSURL *> *songs = snow::songs(url);
        if (songs.count) { _files=songs; _vocalAlbum=YES; }
    }
    _track = [self trackForDate:date];
    _day = date.daysLeft();
}
- (int)trackForDate:(snow::Date)date {
    int count = [self countFor:Music];
    snow::HolidayTracks fixed;
    for (NSUInteger i=0; i<_files.count; ++i) {
        NSString *name = _files[i].lastPathComponent.precomposedStringWithCanonicalMapping;
        fixed.identify(int(i),name.UTF8String);
    }
    return snow::dailyTrack(date,count,fixed);
}
- (void)reloadMusic {
    NSString *path = [_prefs stringForKey:@"songDirectory"];
    NSURL *bundled = [NSBundle.mainBundle.resourceURL URLByAppendingPathComponent:@"Holiday"];
    NSURL *recordings = [NSBundle.mainBundle.resourceURL URLByAppendingPathComponent:@"Songs"];
    _files = path.length ? snow::songs([NSURL fileURLWithPath:path isDirectory:YES]) : @[];
    _vocalAlbum = NO;
    NSString *title = @"Мои песни";
    if (!_files.count && ![_prefs boolForKey:@"originalScores"]) {
        if (![_prefs boolForKey:@"instrumentalOnly"]) _files = snow::songs(recordings);
        _vocalAlbum = _files.count > 0;
        if (!_vocalAlbum) _files = snow::songs(bundled);
        title = _vocalAlbum ? @"Песни" : @"Мелодии";
    }
    if (!_source) return;
    [_source removeAllItems];
    [_source addItemWithTitle:_files.count ? title : @"Встроенные"];
    NSMenu *menu = _source.menu;
    menuAction(menu,@"Выбрать папку с музыкой…",self,@selector(chooseFolder:));
    if (path.length) menuAction(menu,@"Обновить список",self,@selector(resetToday:));
    if ([NSFileManager.defaultManager fileExistsAtPath:recordings.path])
        menuAction(menu,@"Новогодние песни",self,@selector(vocalSongs:));
    if ([NSFileManager.defaultManager fileExistsAtPath:bundled.path])
        menuAction(menu,@"Праздничные мелодии",self,@selector(holiday:));
    menuAction(menu,@"31 встроенная мелодия",self,@selector(original:));
    NSPopUpButton *pick = _pick[Music];
    [pick removeAllItems];
    for (int n=0; n<[self countFor:Music]; ++n) {
        NSString *name = _files.count ? _files[n].lastPathComponent :
            [NSString stringWithFormat:@"%d декабря  ·  %d BPM",n+1,snow::playlist[n].bpm];
        NSString *display = _vocalAlbum ? name.stringByDeletingPathExtension : name;
        [pick addItemWithTitle:display];
        pick.lastItem.toolTip = display;
    }
}
- (void)chooseFolder:(id)sender {
    NSOpenPanel *panel = [NSOpenPanel openPanel];
    panel.canChooseDirectories = YES;
    panel.canChooseFiles = NO;
    panel.allowsMultipleSelection = NO;
    panel.prompt = @"Выбрать";
    panel.message = @"SnowDay будет выбирать одну песню в день из этой папки по имени файла.";
    if ([panel runModal] != NSModalResponseOK) return;
    if (!snow::songs(panel.URL).count) {
        [self message:@"Не нашёл музыку в папке" detail:@"Выберите папку с MP3, M4A, AAC, WAV или AIFF без защиты от копирования."];
        return;
    }
    [_prefs setObject:panel.URL.path forKey:@"songDirectory"];
    [_prefs removeObjectForKey:@"instrumentalOnly"];
    [_prefs removeObjectForKey:@"originalScores"];
    [self resetToday:nil];
}
- (void)original:(id)sender {
    [_prefs removeObjectForKey:@"songDirectory"];
    [_prefs setBool:YES forKey:@"originalScores"];
    [self resetToday:nil];
}
- (void)vocalSongs:(id)sender {
    [_prefs removeObjectForKey:@"songDirectory"];
    [_prefs removeObjectForKey:@"originalScores"];
    [_prefs removeObjectForKey:@"instrumentalOnly"];
    [self resetToday:nil];
}
- (void)holiday:(id)sender {
    [_prefs setBool:YES forKey:@"instrumentalOnly"];
    [_prefs removeObjectForKey:@"songDirectory"];
    [_prefs removeObjectForKey:@"originalScores"];
    [self resetToday:nil];
}
- (void)buildPanel {
    NSRect rect = NSMakeRect(0,0,648,530);
    NSWindowStyleMask style = NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
        NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskFullSizeContentView;
    _panel = [[NSWindow alloc] initWithContentRect:rect styleMask:style backing:NSBackingStoreBuffered defer:NO];
    _panel.title = NSBundle.mainBundle.infoDictionary[@"CFBundleDisplayName"] ?: @"SnowDay";
    _panel.titleVisibility = NSWindowTitleHidden;
    _panel.titlebarAppearsTransparent = YES;
    _panel.movableByWindowBackground = YES;
    _panel.releasedWhenClosed = NO;
    _panel.restorable = NO;
    _panel.delegate = self;
    _panel.appearance = [NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
    NSView *view = [[WinterView alloc] initWithFrame:rect];
    _panel.contentView = view;
    label(view,@"SnowDay",NSMakeRect(30,420,340,52),41,NSFontWeightBold,NSColor.whiteColor);
    _headline = label(view,@"",NSMakeRect(32,393,380,25),18,NSFontWeightMedium,ice());
    _songInfo = label(view,@"",NSMakeRect(32,366,372,20),13,NSFontWeightMedium,NSColor.whiteColor);
    _songInfo.lineBreakMode = NSLineBreakByTruncatingTail;
    for (int i=0; i<2; ++i) {
        CGFloat y = i == Music ? 260 : 174;
        NSString *speaker = NSBundle.mainBundle.infoDictionary[@"SnowDaySpeaker"] ?: @"Дмитрий";
        NSString *name = i == Music ? @"Музыка" : [@"Голос · " stringByAppendingString:speaker];
        label(view,name,NSMakeRect(48,y+44,203,22),15,NSFontWeightSemibold,NSColor.whiteColor);
        NSPopUpButton *pick = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(44,y+10,204,30) pullsDown:NO];
        if (i == Voice) {
            for (int n=0; n<counts[Voice]; ++n) [pick addItemWithTitle:dayName(n)];
        } else {
            _source = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(122,y+42,126,25) pullsDown:YES];
            _source.controlSize = NSControlSizeSmall;
            _source.font = [NSFont systemFontOfSize:12 weight:NSFontWeightMedium];
            _source.toolTip = @"Выбрать папку с музыкой или встроенный плейлист";
            [_source setAccessibilityLabel:@"Источник музыки"];
            [view addSubview:_source];
        }
        pick.target = self;
        pick.action = @selector(selectItem:);
        pick.tag = i;
        [pick setAccessibilityLabel:name];
        pick.toolTip = i==Music ? @"Выберите песню" : @"Откройте список и наберите число дней";
        [view addSubview:pick];
        _pick[i] = pick;
        button(view,NSMakeRect(261,y+19,40,40),@"",@"backward.end.fill",@"Предыдущая запись",
               self,@selector(stepBack:),0,NO).tag = i;
        _play[i] = button(view,NSMakeRect(305,y+16,46,46),@"",@"play.fill",
                          i==Music ? @"Слушать мелодию" : @"Слушать фразу",self,@selector(toggle:),23,YES);
        _play[i].tag = i;
        button(view,NSMakeRect(355,y+19,40,40),@"",@"forward.end.fill",@"Следующая запись",
               self,@selector(stepForward:),0,NO).tag = i;
        _all[i] = button(view,NSMakeRect(414,y+19,186,40),@"",@"music.note.list",
                         i==Music ? @"Слушать все мелодии с первой" : @"Слушать все фразы с поздравления",
                         self,@selector(playAll:),11,NO);
        _all[i].tag = i;
    }
    _position = label(view,@"0:00",NSMakeRect(30,133,45,19),13,NSFontWeightMedium,muted());
    _progress = slider(view,NSMakeRect(75,133,293,20),@"Позиция",self,@selector(seek:));
    _length = label(view,@"1:00",NSMakeRect(377,133,47,19),13,NSFontWeightMedium,muted());
    NSImageView *speaker = [NSImageView imageViewWithImage:symbol(@"speaker.wave.2.fill",14)];
    speaker.contentTintColor = muted();
    speaker.frame = NSMakeRect(447,133,23,20);
    [view addSubview:speaker];
    _volume = slider(view,NSMakeRect(479,133,139,20),@"Громкость",self,@selector(volume:));
    _volume.doubleValue = [_prefs doubleForKey:@"volume"];
    button(view,NSMakeRect(28,66,134,48),@"Сегодня",@"calendar",@"Выбрать музыку и фразу на сегодня",
           self,@selector(resetToday:),14,NO);
    _snowButton = button(view,NSMakeRect(172,66,178,48),@"Только снег",@"snowflake",
           @"Включить снежинки без звука до отключения или выхода из системы",self,@selector(toggleSnow:),14,NO);
    button(view,NSMakeRect(360,66,260,48),@"Поздравление  ·  1 мин",@"play.fill",
           @"Запустить снегопад с выбранной мелодией и фразой",self,@selector(startShow:),14,YES);
    _login = [NSButton checkboxWithTitle:@"Запускать при входе в систему" target:self action:@selector(toggleLogin:)];
    _login.frame = NSMakeRect(29,22,295,23);
    [view addSubview:_login];
    NSTextField *season = label(view,@"Раз в день с 1 декабря по 1 января",NSMakeRect(324,22,293,20),13,NSFontWeightRegular,muted());
    season.alignment = NSTextAlignmentRight;
    [self reloadMusic];
    [_panel center];
}
- (void)showPanel:(id)sender {
    [self cancelArrival];
    _automatic = NO;
    if (_mode == Show) [self stopPlayback];
    if (!_panel) [self buildPanel];
    if (_selectionDate != [self currentDate].key()) [self selectDate:[self currentDate]];
    [self updateControls];
    [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
    [_panel deminiaturize:nil];
    [_panel makeKeyAndOrderFront:nil];
    [NSApp activateIgnoringOtherApps:YES];
}
- (BOOL)applicationShouldHandleReopen:(NSApplication *)app hasVisibleWindows:(BOOL)visible {
    [self showPanel:nil];
    return YES;
}
- (void)windowWillClose:(NSNotification *)note {
    if (note.object != _panel) return;
    if (_onlySnow || [self autoEnabled]) {
        [self stopPlayback];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
    } else [NSApp terminate:nil];
}
- (void)applicationDidBecomeActive:(NSNotification *)note {
    [self updateLogin];
}
- (void)updateControls {
    if (!_panel) return;
    _snowButton.title = _onlySnow ? @"Выключить снег" : @"Только снег";
    _snowButton.toolTip = _onlySnow ? @"Выключить снежинки" :
        @"Включить снежинки без звука до отключения или выхода из системы";
    [_snowButton setAccessibilityLabel:_snowButton.toolTip];
    _track %= [self countFor:Music];
    [_pick[Music] selectItemAtIndex:_track];
    _pick[Music].toolTip = _files.count ? _pick[Music].titleOfSelectedItem : @"Выберите мелодию";
    NSString *trackName = _pick[Music].titleOfSelectedItem;
    if (_vocalAlbum && trackName.length>3) trackName = [trackName substringFromIndex:3];
    _songInfo.stringValue = _vocalAlbum ? [@"♫  " stringByAppendingString:trackName] : @"";
    _songInfo.toolTip = _songInfo.stringValue;
    [_pick[Voice] selectItemAtIndex:_day];
    _headline.stringValue = _day ? [NSString stringWithFormat:@"%@ до Нового года",dayName(_day)] : dayName(0);
    for (int i=0; i<2; i++) {
        BOOL playing = _mode == i;
        _play[i].image = symbol(playing ? @"stop.fill" : @"play.fill",17);
        NSString *hint = playing ? @"Остановить" : i==Music ? @"Слушать мелодию" : @"Слушать фразу";
        _play[i].toolTip = hint;
        [_play[i] setAccessibilityLabel:hint];
        _all[i].title = playing && _sequence ? @"Остановить" :
            [NSString stringWithFormat:@"Слушать все %d",[self countFor:Mode(i)]];
        _all[i].image = symbol(playing && _sequence ? @"stop.fill" : @"music.note.list",14);
        _all[i].toolTip = _all[i].title;
        [_all[i] setAccessibilityLabel:_all[i].title];
    }
    _progress.enabled = _mode == Voice || _mode == Music;
    _progress.maxValue = _player ? _player.duration : snow::duration;
    _length.stringValue = clockText(ceil(_progress.maxValue));
    [self tick:nil];
    [self updateLogin];
}
- (void)tick:(NSTimer *)timer {
    _progress.doubleValue = _player.currentTime;
    _position.stringValue = clockText(_player.currentTime);
}
- (void)seek:(NSSlider *)slider {
    _player.currentTime = std::min(slider.doubleValue,_player.duration-.01);
    [self tick:nil];
}
- (void)volume:(NSSlider *)slider {
    _player.volume = slider.floatValue * (_mode==Music ? [self songLevel] : 1.f);
    [_prefs setDouble:slider.doubleValue forKey:@"volume"];
}
- (void)resetToday:(id)sender {
    [self stopPlayback];
    auto date = [self currentDate];
    [self selectDate:date];
    [self updateControls];
}
- (void)setIndex:(int)index forMode:(Mode)mode {
    if (mode == Music) _track = index;
    else _day = index;
}
- (void)selectItem:(NSPopUpButton *)sender {
    Mode mode = Mode(sender.tag);
    [self setIndex:int(sender.indexOfSelectedItem) forMode:mode];
    if (_mode == mode) [self preview:mode sequence:NO];
    else [self updateControls];
}
- (void)step:(Mode)mode by:(int)delta {
    int current = mode == Music ? _track : _day;
    int count = [self countFor:mode];
    [self setIndex:(current+delta+count)%count forMode:mode];
    [self preview:mode sequence:_sequence && _mode==mode];
}
- (void)stepBack:(NSButton *)sender { [self step:Mode(sender.tag) by:-1]; }
- (void)stepForward:(NSButton *)sender { [self step:Mode(sender.tag) by:1]; }
- (void)toggle:(NSButton *)sender {
    if (_mode == sender.tag) { [self stopPlayback]; [self updateControls]; }
    else [self preview:Mode(sender.tag) sequence:NO];
}
- (void)playAll:(NSButton *)sender {
    Mode mode = Mode(sender.tag);
    if (_mode == mode && _sequence) { [self stopPlayback]; [self updateControls]; return; }
    [self setIndex:0 forMode:mode];
    [self preview:mode sequence:YES];
}
- (void)stopPlayback {
    [_timer invalidate];
    _timer = nil;
    [self stopAudio];
    if (!_onlySnow) [self clearSnow];
    _mode = Idle;
    _sequence = NO;
}
- (void)stopAudio {
    [_envelope invalidate];
    _envelope = nil;
    [_backing stop];
    _backing = nil;
    _player.delegate = nil;
    [_player stop];
    _player = nil;
}
- (float)songLevel {
    if (!_vocalAlbum) return 1.f;
    NSDictionary *levels = NSBundle.mainBundle.infoDictionary[@"SnowDayTrackLevels"];
    NSNumber *gain = levels[_files[_track].lastPathComponent.precomposedStringWithCanonicalMapping];
    return gain ? std::clamp(gain.floatValue,.1f,1.f) : 1.f;
}
- (void)updateMusic:(NSTimer *)timer {
    double t = snow::duration-(_finish-NSProcessInfo.processInfo.systemUptime);
    _backing.volume = [_prefs floatForKey:@"volume"]*[self songLevel]*snow::musicGain(t,_speechSeconds);
}
- (void)showAudioAt:(double)position {
    [self stopAudio];
    BOOL music = [_prefs boolForKey:@"music"], voice = [_prefs boolForKey:@"voice"];
    if (!music && !voice) return;
    if (music && _files.count) {
        _backing = [[AVAudioPlayer alloc] initWithContentsOfURL:_files[_track] error:nil];
        _backing.numberOfLoops = -1;
        _backing.volume = 0;
        if (_backing.duration > 0) _backing.currentTime = fmod(position,_backing.duration);
        if (![_backing play]) _backing = nil;
    }
    _speechSeconds = 0;
    if (_backing) {
        snow::Speech line;
        if (voice && line.open(static_cast<const uint8_t *>(_bank.bytes),_bank.length,_day))
            _speechSeconds = double(line.frames)/snow::rate;
        _envelope = [NSTimer timerWithTimeInterval:1./25 target:self selector:@selector(updateMusic:) userInfo:nil repeats:YES];
        [NSRunLoop.mainRunLoop addTimer:_envelope forMode:NSRunLoopCommonModes];
        [self updateMusic:nil];
    }
    if (voice || !_backing) {
        int base = _files.count ? [self currentDate].song(snow::tracks) : _track;
        NSData *wave = snow::audio(_bank,base,_day,music && !_backing,voice);
        if (![self play:wave at:position]) _speechSeconds = 0;
    }
}
- (BOOL)play:(NSData *)wave at:(double)position {
    NSError *error = nil;
    if (wave) _player = [[AVAudioPlayer alloc] initWithData:wave error:&error];
    else if (_files.count) _player = [[AVAudioPlayer alloc] initWithContentsOfURL:_files[_track] error:&error];
    if (position > 0) _player.currentTime = position;
    _player.volume = [_prefs floatForKey:@"volume"] * (wave ? 1.f : [self songLevel]);
    _player.delegate = self;
    if ([_player play]) return YES;
    _player = nil;
    if (!_automatic) [self message:@"Не удалось включить звук" detail:error.localizedDescription ?: @"Проверьте устройство вывода звука."];
    return NO;
}
- (void)preview:(Mode)mode sequence:(BOOL)sequence {
    [self stopPlayback];
    NSData *wave = mode==Music && _files.count ? nil :
        snow::audio(_bank,mode==Music ? _track : 0,_day,mode==Music,mode==Voice,mode==Voice);
    if ([self play:wave at:0]) {
        _mode = mode;
        _sequence = sequence;
        _timer = [NSTimer scheduledTimerWithTimeInterval:.2 target:self selector:@selector(tick:) userInfo:nil repeats:YES];
    }
    [self updateControls];
}
- (void)audioPlayerDidFinishPlaying:(AVAudioPlayer *)player successfully:(BOOL)success {
    if (player != _player || _mode == Show) return;
    if (success && _sequence && (_mode == Music ? _track : _day)+1 < [self countFor:_mode]) {
        [self step:_mode by:1];
    } else {
        [self stopPlayback];
        [self updateControls];
    }
}
- (void)clearSnow {
    for (NSWindow *window in _overlays) [window orderOut:nil];
    _overlays = nil;
    _snowSpace = nil;
}
- (void)maintainSnowSpace:(NSNotification *)note {
    // AppKit may reassign panels after a display change or leaving full screen.
    if (!_snowSpace) return;
    for (SnowWindow *window in _overlays) [_snowSpace pinPanel:window];
}
- (void)toggleSnow:(id)sender {
    [self cancelArrival];
    _automatic = NO;
    _onlySnow = !_onlySnow;
    [self stopPlayback];
    if (_onlySnow) {
        [_panel orderOut:nil];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
        [self rebuildSnow];
    }
    [self updateControls];
}
- (void)rebuildSnow {
    // A Space change can affect the visible frame without changing the display.
    // Keep the existing layers and their animation clocks on unchanged screens.
    double left = _onlySnow ? 0 : _finish - NSProcessInfo.processInfo.systemUptime;
    if (!_onlySnow && left <= 0) { [self clearSnow]; return; }
    int density = std::clamp(int([_prefs integerForKey:@"density"]),0,2);
    NSMutableArray<SnowWindow *> *next = [NSMutableArray array];
    for (NSScreen *screen in NSScreen.screens) {
        SnowWindow *snow = nil;
        for (SnowWindow *window in _overlays) {
            if ([window matchesScreen:screen continuous:_onlySnow]) {
                [window setIntensity:density];
                snow = window;
                break;
            }
        }
        if (!snow) {
            snow = [[SnowWindow alloc] initOnScreen:screen intensity:density duration:left];
#ifndef SNOWDAY_TESTING
            [snow orderFrontRegardless];
#endif
        }
        [next addObject:snow];
    }
    // Show replacements before retiring panels for changed or removed displays.
    for (SnowWindow *old in _overlays) if (![next containsObject:old]) [old orderOut:nil];
    _overlays = next;
#ifndef SNOWDAY_TESTING
    if (!next.count) _snowSpace = nil;
    else if (!_snowSpace) _snowSpace = [SnowOverlaySpace new];
    [self maintainSnowSpace:nil];
#endif
}
- (void)applicationDidChangeScreenParameters:(NSNotification *)note {
    if (_onlySnow || _mode == Show) [self rebuildSnow];
}
- (void)startShow:(id)sender {
    [self cancelArrival];
    [self stopPlayback];
    if (!_automatic && _selectionDate!=[self currentDate].key()) [self selectDate:[self currentDate]];
    _mode = Show;
    [_panel orderOut:nil];
    _finish = NSProcessInfo.processInfo.systemUptime + snow::duration;
    [self showAudioAt:0];
    if (!_onlySnow) [self rebuildSnow];
    _timer = [NSTimer timerWithTimeInterval:snow::duration target:self selector:@selector(endShow:) userInfo:nil repeats:NO];
    [NSRunLoop.mainRunLoop addTimer:_timer forMode:NSRunLoopCommonModes];
}
- (void)endShow:(id)sender {
    [self stopPlayback];
    if (_automatic) {
        _automatic = NO;
        if (!_onlySnow && ![self autoEnabled]) [NSApp terminate:nil];
    } else [self showPanel:nil];
}
- (void)skip:(id)sender {
    [_prefs setInteger:[self currentDate].key() forKey:@"skip"];
    [self cancelArrival];
    _automatic = _onlySnow = NO;
    [self stopPlayback];
    [_panel orderOut:nil];
    [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
    if (![self autoEnabled]) [NSApp terminate:nil];
}
- (void)togglePart:(NSMenuItem *)item {
    NSString *key = item.representedObject;
    [_prefs setBool:![_prefs boolForKey:key] forKey:key];
    if (_mode != Show) return;
    NSTimeInterval position = snow::duration - (_finish-NSProcessInfo.processInfo.systemUptime);
    [self showAudioAt:position];
}
- (void)density:(NSMenuItem *)item {
    int intensity = std::clamp(int(item.tag),0,2);
    [_prefs setInteger:intensity forKey:@"density"];
    // Update the actual panels immediately, including those pinned to a
    // floating space. Leave the greeting fade, audio and timer untouched.
    for (SnowWindow *window in _overlays) [window setIntensity:intensity];
    for (NSMenuItem *choice in item.menu.itemArray) choice.state = choice.tag == intensity;
}
- (void)updateLogin {
    if (!_login) return;
    SMAppServiceStatus status = SMAppService.mainAppService.status;
    _login.allowsMixedState = status == SMAppServiceStatusRequiresApproval;
    _login.state = status == SMAppServiceStatusEnabled ? NSControlStateValueOn :
        status == SMAppServiceStatusRequiresApproval ? NSControlStateValueMixed : NSControlStateValueOff;
}
- (void)toggleLogin:(id)sender {
    SMAppService *service = SMAppService.mainAppService;
    NSError *error = nil;
    if (service.status == SMAppServiceStatusRequiresApproval) {
        [SMAppService openSystemSettingsLoginItems];
    } else if (service.status == SMAppServiceStatusEnabled) {
        [service unregisterAndReturnError:&error];
    } else {
        [service registerAndReturnError:&error];
        if (service.status == SMAppServiceStatusRequiresApproval) [SMAppService openSystemSettingsLoginItems];
    }
    if (error) [self message:@"Не удалось изменить автозапуск" detail:error.localizedDescription];
    [self updateLogin];
    if (![self autoEnabled]) {
        [self cancelArrival];
        if (!_panel.visible && !_onlySnow && _mode==Idle) [NSApp terminate:nil];
    }
}
- (void)cleanup:(id)sender {
    NSAlert *alert = [[NSAlert alloc] init];
    alert.messageText = @"Подготовить SnowDay к удалению?";
    alert.informativeText = @"Автозапуск и настройки будут удалены. Затем переместите SnowDay.app в Корзину.";
    [alert addButtonWithTitle:@"Удалить настройки и выйти"];
    [alert addButtonWithTitle:@"Отмена"];
    if ([alert runModal] != NSAlertFirstButtonReturn) return;
    SMAppService *service = SMAppService.mainAppService;
    if (service.status == SMAppServiceStatusEnabled || service.status == SMAppServiceStatusRequiresApproval) {
        NSError *error = nil;
        if (![service unregisterAndReturnError:&error]) {
            [self message:@"Не удалось выключить автозапуск" detail:error.localizedDescription];
            return;
        }
    }
    [_prefs removePersistentDomainForName:NSBundle.mainBundle.bundleIdentifier];
    [NSApp terminate:nil];
}
- (void)menuNeedsUpdate:(NSMenu *)menu {
    [menu removeAllItems];
    menuAction(menu,_onlySnow ? @"Выключить снежинки" : @"Включить снежинки без звука",self,@selector(toggleSnow:));
    if (_mode == Show) {
        menuAction(menu,@"Остановить и открыть плеер",self,@selector(showPanel:));
    } else {
        menuAction(menu,@"Открыть плеер",self,@selector(showPanel:));
        menuAction(menu,@"Запустить поздравление",self,@selector(startShow:));
    }
    [menu addItem:NSMenuItem.separatorItem];
    for (NSString *key in @[@"music",@"voice"]) {
        NSMenuItem *part = menuAction(menu,[key isEqual:@"music"] ? @"Музыка в поздравлении" : @"Голос в поздравлении",
                                      self,@selector(togglePart:));
        part.representedObject = key;
        part.state = [_prefs boolForKey:key];
    }
    NSMenu *density = [[NSMenu alloc] init];
    [menu addItemWithTitle:@"Густота снега" action:nil keyEquivalent:@""].submenu = density;
    int i=0;
    for (NSString *name in @[@"Лёгкий",@"Обычный",@"Метель"]) {
        NSMenuItem *choice = menuAction(density,name,self,@selector(density:));
        choice.tag = i++;
        choice.state = choice.tag == [_prefs integerForKey:@"density"];
    }
    [menu addItem:NSMenuItem.separatorItem];
    SMAppServiceStatus login = SMAppService.mainAppService.status;
    NSMenuItem *item = menuAction(menu,login==SMAppServiceStatusRequiresApproval ?
        @"Разрешить в настройках входа…" : @"Запуск при входе",self,@selector(toggleLogin:));
    item.state = login == SMAppServiceStatusEnabled;
    menuAction(menu,@"Подготовить к удалению…",self,@selector(cleanup:));
    [menu addItem:NSMenuItem.separatorItem];
    menuAction(menu,@"Выключить до завтра",self,@selector(skip:));
    menuAction(menu,@"Завершить SnowDay",NSApp,@selector(terminate:),@"q");
}
@end

#ifndef SNOWDAY_TESTING
int main(int argc,char **argv) {
    @autoreleasepool {
        if (argc==2 && !std::strcmp(argv[1],"--login-status")) {
            auto status = SMAppService.mainAppService.status;
            puts(status==SMAppServiceStatusEnabled ? "enabled" :
                 status==SMAppServiceStatusRequiresApproval ? "requires approval" :
                 status==SMAppServiceStatusNotRegistered ? "not registered" : "unavailable");
            return 0;
        }
        NSApplication *app = NSApplication.sharedApplication;
        __attribute__((objc_precise_lifetime)) SnowDay *delegate = [SnowDay new];
        app.delegate = delegate;
        [app run];
    }
    return 0;
}
#endif
