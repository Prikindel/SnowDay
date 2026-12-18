#define SNOWDAY_TESTING
#import "../snow-only/mac.mm"
#import "melting-menu.h"

@implementation SnowOnly (Tests)
- (void)checkMenu {
    NSString *suite = [@"io.github.prikindel.SnowOnlyTests." stringByAppendingString:NSUUID.UUID.UUIDString];
    _prefs = [[NSUserDefaults alloc] initWithSuiteName:suite];
    [_prefs registerDefaults:@{@"density":@1,@"melting":@YES}];
    _windows = syncSnowWindows(nil,self.density,0,YES,NO);
    checkMeltingMenu(self,_prefs,_windows);
    NSMenu *menu = [NSMenu new];
    [self menuNeedsUpdate:menu];
    [menu performActionForItemAtIndex:[menu indexOfItemWithTitle:@"Прилипание и таяние снежинок"]];
    [self clearSnow];
    _prefs = [[NSUserDefaults alloc] initWithSuiteName:suite];
    [_prefs registerDefaults:@{@"melting":@YES}];
    assert(![_prefs boolForKey:@"melting"]);
    _windows = syncSnowWindows(nil,2,0,[_prefs boolForKey:@"melting"],NO);
    for (SnowWindow *window in _windows) {
        assert(!window.isVisible);
        for (CALayer *flake in window.contentView.layer.sublayers)
            assert([flake animationForKey:@"fall"] && ![flake animationForKey:@"melt"]);
    }
    [self clearSnow];
    [_prefs removePersistentDomainForName:suite];
    puts("SnowDay Snow: disabled choice retained on new windows and preference reload");
}
@end
int main() {
    @autoreleasepool {
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
        [[SnowOnly new] checkMenu];
    }
}
