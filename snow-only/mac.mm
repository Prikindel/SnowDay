#import <AppKit/AppKit.h>
#import <ServiceManagement/ServiceManagement.h>
#import "../mac/Scene.h"
#include "state.h"
#include <algorithm>
#include <ctime>

namespace {
int today() {
    time_t now = time(nullptr);
    tm date{};
    localtime_r(&now,&date);
    return (date.tm_year+1900)*10000 + (date.tm_mon+1)*100 + date.tm_mday;
}
BOOL loginLaunch() {
    NSAppleEventDescriptor *event = NSAppleEventManager.sharedAppleEventManager.currentAppleEvent;
    return [event paramDescriptorForKeyword:keyAEPropData].enumCodeValue == keyAELaunchedAsLogInItem ||
           [event paramDescriptorForKeyword:keyAELaunchedAsLogInItem].booleanValue;
}
BOOL registered(SMAppServiceStatus status) {
    return status == SMAppServiceStatusEnabled || status == SMAppServiceStatusRequiresApproval;
}
}

@interface SnowOnly : NSObject <NSApplicationDelegate,NSMenuDelegate> {
    NSUserDefaults *_prefs;
    NSStatusItem *_status;
    NSArray<SnowWindow *> *_windows;
    SnowOverlaySpace *_space;
    BOOL _sleeping, _inactive, _locked, _stopping;
}
@end

@implementation SnowOnly
- (void)setLogin:(BOOL)enabled {
    SMAppService *service = SMAppService.mainAppService;
    // Keep an explicit opt-out even if a pending login event arrives later.
    [_prefs setInteger:enabled ? flakes::on : flakes::off forKey:@"login"];
    NSError *error = nil;
    if (enabled && !registered(service.status)) {
        if (![service registerAndReturnError:&error]) [_prefs setInteger:flakes::off forKey:@"login"];
    } else if (!enabled && registered(service.status)) {
        [service unregisterAndReturnError:&error];
    }
    if (error) {
        NSAlert *alert = [NSAlert new];
        alert.messageText = enabled ? @"Не удалось включить автозапуск" : @"Не удалось убрать SnowDay Snow из автозапуска";
        alert.informativeText = error.localizedDescription;
        [alert addButtonWithTitle:@"Открыть настройки входа"];
        [alert addButtonWithTitle:@"Закрыть"];
        if ([alert runModal] == NSAlertFirstButtonReturn) [SMAppService openSystemSettingsLoginItems];
    } else if (enabled && service.status == SMAppServiceStatusRequiresApproval) {
        [SMAppService openSystemSettingsLoginItems];
    }
}
- (void)applicationDidFinishLaunching:(NSNotification *)note {
    _prefs = NSUserDefaults.standardUserDefaults;
    [_prefs registerDefaults:@{@"density":@1, @"melting":@YES}];
    const int choice = int([_prefs integerForKey:@"login"]);
    const auto status = SMAppService.mainAppService.status;
    auto plan = flakes::plan(loginLaunch(),choice,registered(status));
    if (plan == flakes::Launch::exit) { [NSApp terminate:nil]; return; }

    _status = [NSStatusBar.systemStatusBar statusItemWithLength:NSSquareStatusItemLength];
    _status.button.image = [NSImage imageWithSystemSymbolName:@"cloud.snow.fill" accessibilityDescription:@"SnowDay Snow"];
    _status.button.toolTip = @"SnowDay Snow";
    _status.menu = [NSMenu new];
    _status.menu.delegate = self;
    if (plan == flakes::Launch::registerOnce) [self setLogin:YES];
    else if (choice == flakes::fresh) [_prefs setInteger:flakes::on forKey:@"login"];

    NSNotificationCenter *workspace = NSWorkspace.sharedWorkspace.notificationCenter;
    for (NSString *name in @[NSWorkspaceWillSleepNotification,NSWorkspaceScreensDidSleepNotification,
             NSWorkspaceDidWakeNotification,NSWorkspaceScreensDidWakeNotification,
             NSWorkspaceSessionDidResignActiveNotification,NSWorkspaceSessionDidBecomeActiveNotification]) {
        [workspace addObserver:self selector:@selector(sessionChanged:) name:name object:nil];
    }
    [workspace addObserver:self selector:@selector(pin:) name:NSWorkspaceActiveSpaceDidChangeNotification object:nil];
    for (NSString *name in @[@"com.apple.screenIsLocked",@"com.apple.screenIsUnlocked"]) {
        [NSDistributedNotificationCenter.defaultCenter addObserver:self selector:@selector(sessionChanged:)
            name:name object:nil suspensionBehavior:NSNotificationSuspensionBehaviorDeliverImmediately];
    }
    for (NSString *name in @[NSCalendarDayChangedNotification,NSSystemTimeZoneDidChangeNotification,
                             NSSystemClockDidChangeNotification]) {
        [NSNotificationCenter.defaultCenter addObserver:self selector:@selector(refresh:) name:name object:nil];
    }
    [self refresh:nil];
}
- (void)applicationWillTerminate:(NSNotification *)note {
    [NSObject cancelPreviousPerformRequestsWithTarget:self];
    [NSDistributedNotificationCenter.defaultCenter removeObserver:self];
    [NSWorkspace.sharedWorkspace.notificationCenter removeObserver:self];
    [NSNotificationCenter.defaultCenter removeObserver:self];
    [self clearSnow];
}
- (void)sessionChanged:(NSNotification *)note {
    NSString *name = note.name;
    if ([name isEqual:NSWorkspaceWillSleepNotification] || [name isEqual:NSWorkspaceScreensDidSleepNotification])
        _sleeping = YES;
    if ([name isEqual:NSWorkspaceDidWakeNotification] || [name isEqual:NSWorkspaceScreensDidWakeNotification])
        _sleeping = NO;
    if ([name isEqual:NSWorkspaceSessionDidResignActiveNotification]) _inactive = YES;
    if ([name isEqual:NSWorkspaceSessionDidBecomeActiveNotification]) _inactive = NO;
    if ([name isEqual:@"com.apple.screenIsLocked"]) _locked = YES;
    if ([name isEqual:@"com.apple.screenIsUnlocked"]) _locked = _sleeping = NO;
    [self refresh:nil];
}
- (void)clearSnow {
    for (SnowWindow *window in _windows) [window orderOut:nil];
    _windows = nil;
    _space = nil;
}
- (void)pin:(NSNotification *)note {
    for (SnowWindow *window in _windows) [_space pinPanel:window];
}
- (BOOL)paused {
    return flakes::paused(int([_prefs integerForKey:@"pausedDay"]),today());
}
- (int)density { return std::clamp(int([_prefs integerForKey:@"density"]),0,2); }
- (void)refresh:(NSNotification *)note {
    [NSObject cancelPreviousPerformRequestsWithTarget:self selector:@selector(refresh:) object:nil];
    if (_stopping || _sleeping || _inactive || _locked || self.paused) { [self clearSnow]; return; }
    if ([_prefs integerForKey:@"pausedDay"]) [_prefs removeObjectForKey:@"pausedDay"];
    NSDictionary *session = CFBridgingRelease(CGSessionCopyCurrentDictionary());
    if (![session[(__bridge NSString *)kCGSessionOnConsoleKey] boolValue] ||
        ![session[(__bridge NSString *)kCGSessionLoginDoneKey] boolValue] ||
        [session[@"CGSSessionScreenIsLocked"] boolValue]) {
        [self clearSnow];
        // Unlock notification and the login database can arrive out of order.
        [self performSelector:@selector(refresh:) withObject:nil afterDelay:3];
        return;
    }
    _windows = syncSnowWindows(_windows,self.density,0,[_prefs boolForKey:@"melting"],YES);
    if (!_windows.count) _space = nil;
    else if (!_space) _space = [SnowOverlaySpace new];
    [self pin:nil];
}
- (void)applicationDidChangeScreenParameters:(NSNotification *)note {
    if (_status) [self refresh:nil];
}
- (void)togglePause:(id)sender {
    if (self.paused) [_prefs removeObjectForKey:@"pausedDay"];
    else [_prefs setInteger:today() forKey:@"pausedDay"];
    [self refresh:nil];
}
- (void)chooseDensity:(NSMenuItem *)item {
    [_prefs setInteger:item.tag forKey:@"density"];
    for (SnowWindow *window in _windows) [window setIntensity:self.density];
}
- (void)toggleLogin:(id)sender {
    SMAppServiceStatus status = SMAppService.mainAppService.status;
    [self setLogin:status != SMAppServiceStatusEnabled || [_prefs integerForKey:@"login"] != flakes::on];
}
- (void)disable:(id)sender {
    _stopping = YES;
    [self clearSnow];
    [_prefs removeObjectForKey:@"pausedDay"];
    [self setLogin:NO];
    [NSApp terminate:nil];
}
- (void)toggleMelting:(NSMenuItem *)item {
    BOOL enabled = ![_prefs boolForKey:@"melting"];
    [_prefs setBool:enabled forKey:@"melting"];
    for (SnowWindow *window in _windows) [window setMelting:enabled];
    item.state = enabled ? NSControlStateValueOn : NSControlStateValueOff;
}
- (void)menuNeedsUpdate:(NSMenu *)menu {
    [menu removeAllItems];
    [menu addItemWithTitle:@"SnowDay Snow" action:nil keyEquivalent:@""].enabled = NO;
    [menu addItem:NSMenuItem.separatorItem];
    [menu addItemWithTitle:self.paused ? @"Возобновить снег" : @"Приостановить до завтра"
                    action:@selector(togglePause:) keyEquivalent:@""].target = self;
    NSMenu *levels = [NSMenu new];
    [menu addItemWithTitle:@"Густота снега" action:nil keyEquivalent:@""].submenu = levels;
    NSArray *names = @[@"Лёгкий снег",@"Снегопад",@"Метель"];
    for (int i=0;i<3;i++) {
        NSMenuItem *item = [levels addItemWithTitle:names[i] action:@selector(chooseDensity:) keyEquivalent:@""];
        item.target = self;
        item.tag = i;
        item.state = i == self.density ? NSControlStateValueOn : NSControlStateValueOff;
    }
    NSMenuItem *melt = [menu addItemWithTitle:@"Прилипание и таяние снежинок"
                                      action:@selector(toggleMelting:) keyEquivalent:@""];
    melt.target = self;
    melt.state = [_prefs boolForKey:@"melting"] ? NSControlStateValueOn : NSControlStateValueOff;
    auto status = SMAppService.mainAppService.status;
    BOOL approved = [_prefs integerForKey:@"login"] == flakes::on;
    BOOL pending = approved && status == SMAppServiceStatusRequiresApproval;
    NSMenuItem *login = [menu addItemWithTitle:pending ? @"Разрешить запуск при входе…" : @"Запускать при входе"
                               action:@selector(toggleLogin:) keyEquivalent:@""];
    login.target = self;
    login.state = approved && status == SMAppServiceStatusEnabled ? NSControlStateValueOn : NSControlStateValueOff;
    [menu addItem:NSMenuItem.separatorItem];
    [menu addItemWithTitle:@"Выключить насовсем" action:@selector(disable:) keyEquivalent:@""].target = self;
}
@end

#ifndef SNOWDAY_TESTING
int main() {
    @autoreleasepool {
        NSApplication *app = NSApplication.sharedApplication;
        __attribute__((objc_precise_lifetime)) SnowOnly *delegate = [SnowOnly new];
        app.delegate = delegate;
        [app run];
    }
    return 0;
}
#endif
