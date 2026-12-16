#import "../mac/Scene.h"
int main() {
    @autoreleasepool {
        [NSApplication sharedApplication];
        WinterView *v = [[WinterView alloc] initWithFrame:NSMakeRect(0,0,648,530)];
        NSRect rect = NSMakeRect(0,350,648,180);
        NSBitmapImageRep *image = [v bitmapImageRepForCachingDisplayInRect:rect];
        [v cacheDisplayInRect:rect toBitmapImageRep:image];
        if (![[image representationUsingType:NSBitmapImageFileTypeBMP properties:@{}] writeToFile:@"build/winter.bmp" atomically:YES]) return 1;
    }
}
