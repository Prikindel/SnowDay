#pragma once
#import <AppKit/AppKit.h>

@interface WinterView : NSView
@end

@interface SnowWindow : NSPanel
- (BOOL)matchesScreen:(NSScreen *)screen continuous:(BOOL)continuous;
- (void)setIntensity:(int)intensity;
- (instancetype)initOnScreen:(NSScreen *)screen intensity:(int)intensity duration:(double)seconds;
@end

@interface SnowOverlaySpace : NSObject
- (BOOL)containsPanel:(SnowWindow *)panel;
- (void)pinPanel:(SnowWindow *)panel;
@end

NSArray<SnowWindow *> *syncSnowWindows(NSArray<SnowWindow *> *current, int density,
                                       double seconds, BOOL show);
