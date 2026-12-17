#pragma once
#import <AppKit/AppKit.h>

@interface WinterView : NSView
@end

@interface SnowWindow : NSPanel
- (BOOL)matchesScreen:(NSScreen *)screen intensity:(int)intensity continuous:(BOOL)continuous;
- (instancetype)initOnScreen:(NSScreen *)screen intensity:(int)intensity duration:(double)seconds;
@end

@interface SnowOverlaySpace : NSObject
- (BOOL)containsPanel:(SnowWindow *)panel;
- (void)pinPanel:(SnowWindow *)panel;
@end
