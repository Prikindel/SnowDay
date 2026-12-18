#pragma once
#import <QuartzCore/QuartzCore.h>
#include "../src/melt.h"
#include <cassert>

// Exercise real menu actions on invisible panels and a private defaults suite.
static void checkMeltingMenu(id<NSMenuDelegate> app, NSUserDefaults *prefs, NSArray<SnowWindow *> *windows) {
    NSMenu *menu = [NSMenu new];
    NSString *title = @"Прилипание и таяние снежинок";
    assert(windows.count && [prefs boolForKey:@"melting"]);
    NSArray *before = windows.firstObject.contentView.layer.sublayers;
    const auto density = [prefs integerForKey:@"density"];
    for (BOOL enabled : {NO,YES}) {
        [app menuNeedsUpdate:menu];
        NSInteger index = [menu indexOfItemWithTitle:title];
        assert(index>=0 && [menu itemAtIndex:index].state==!enabled);
        [menu performActionForItemAtIndex:index];
        [app menuNeedsUpdate:menu];
        assert([menu itemWithTitle:title].state==enabled);
        assert([prefs boolForKey:@"melting"]==enabled && [prefs integerForKey:@"density"]==density);
        assert([before isEqualToArray:windows.firstObject.contentView.layer.sublayers]);
        for (SnowWindow *window in windows) {
            NSUInteger count = 0;
            for (CALayer *layer in window.contentView.layer.sublayers) {
                CAKeyframeAnimation *fall = (CAKeyframeAnimation *)[layer animationForKey:@"fall"];
                assert(fall && fall.repeatCount>10000);
                CAKeyframeAnimation *melt = (CAKeyframeAnimation *)[layer animationForKey:@"melt"];
                if (!melt) {
                    assert(layer.opacity>0 && ![layer animationForKey:@"evaporate"]);
                    continue;
                }
                ++count;
                assert([melt.calculationMode isEqual:kCAAnimationDiscrete]);
                assert(melt.keyTimes.count==melt.values.count+1 && melt.values.count>snow::meltSteps);
                assert(melt.keyTimes.firstObject.doubleValue==0 && melt.keyTimes.lastObject.doubleValue==1);
                assert(melt.duration==fall.duration && melt.timeOffset==fall.timeOffset);
                assert([layer animationForKey:@"approach"] && [layer animationForKey:@"evaporate"]);
                assert(![layer animationForKey:@"turn"]);
            }
            assert(enabled ? (count>0 && count<=snow::meltLimit) : count==0);
        }
    }
    puts("Melt checkbox toggles real layers in place and preserves density");
}
