#pragma once
#import <AppKit/AppKit.h>

@interface WinterView : NSView
@end

@interface SnowWindow : NSWindow
- (instancetype)initOnScreen:(NSScreen *)screen intensity:(int)intensity duration:(double)seconds;
@end
