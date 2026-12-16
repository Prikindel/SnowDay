#pragma once
#import <AppKit/AppKit.h>

static NSColor *ice() {
    return [NSColor colorWithSRGBRed:.57 green:.87 blue:.99 alpha:1];
}
static NSColor *muted() {
    return [NSColor colorWithSRGBRed:.70 green:.79 blue:.89 alpha:1];
}
static NSTextField *label(NSView *view, NSString *text, NSRect frame, CGFloat size, NSFontWeight weight, NSColor *color) {
    NSTextField *field = [NSTextField labelWithString:text];
    field.frame = frame;
    field.font = [NSFont systemFontOfSize:size weight:weight];
    field.textColor = color;
    [view addSubview:field];
    return field;
}
static NSImage *symbol(NSString *name, CGFloat size) {
    NSImageSymbolConfiguration *config = [NSImageSymbolConfiguration configurationWithPointSize:size weight:NSFontWeightSemibold];
    return [[NSImage imageWithSystemSymbolName:name accessibilityDescription:nil] imageWithSymbolConfiguration:config];
}

// Keep native target/action, keyboard and accessibility behavior for all buttons.
@interface PlayerButton : NSButton
@property(nonatomic) BOOL accent;
@property(nonatomic) CGFloat radius;
@end
@implementation PlayerButton
- (void)drawRect:(NSRect)dirty {
    if (self.accent || self.radius > 0) {
        NSColor *bg = self.accent ? ice() : [NSColor colorWithWhite:1 alpha:.075];
        if (self.cell.isHighlighted) bg = [bg blendedColorWithFraction:.25 ofColor:NSColor.blackColor];
        [bg setFill];
        [[NSBezierPath bezierPathWithRoundedRect:self.bounds xRadius:self.radius yRadius:self.radius] fill];
    }
    if (!self.title.length) {
        [super drawRect:dirty];
        return;
    }
    NSDictionary *attrs = @{NSFontAttributeName:self.font,NSForegroundColorAttributeName:self.contentTintColor};
    NSSize text = [self.title sizeWithAttributes:attrs];
    NSImageSymbolConfiguration *tint = [NSImageSymbolConfiguration configurationWithPaletteColors:@[self.contentTintColor]];
    NSImage *icon = [self.image imageWithSymbolConfiguration:tint];
    NSSize size = icon.size;
    CGFloat gap = icon ? 8 : 0;
    CGFloat x = round((NSWidth(self.bounds)-text.width-size.width-gap)/2);
    CGFloat cy = NSMidY(self.bounds);
    [icon drawInRect:NSMakeRect(x,round(cy-size.height/2),size.width,size.height)
            fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:YES hints:nil];
    [self.title drawAtPoint:NSMakePoint(x+size.width+gap,round(cy-text.height/2)) withAttributes:attrs];
}
@end
static PlayerButton *button(NSView *view, NSRect frame, NSString *title, NSString *icon,
                            NSString *hint, id target, SEL action, CGFloat radius, BOOL accent) {
    PlayerButton *b = [[PlayerButton alloc] initWithFrame:frame];
    b.title = title;
    b.toolTip = hint;
    [b setAccessibilityLabel:hint];
    b.bordered = NO;
    b.accent = accent;
    b.radius = radius;
    b.font = [NSFont systemFontOfSize:frame.size.height > 42 ? 15 : 13 weight:NSFontWeightSemibold];
    b.contentTintColor = accent ? [NSColor colorWithSRGBRed:.04 green:.16 blue:.25 alpha:1] : NSColor.whiteColor;
    if (icon) {
        b.image = symbol(icon,frame.size.height >= 42 ? 17 : 14);
        b.imagePosition = title.length ? NSImageLeading : NSImageOnly;
    }
    b.target = target;
    b.action = action;
    [view addSubview:b];
    return b;
}
static NSSlider *slider(NSView *view, NSRect frame, NSString *hint, id target, SEL action) {
    NSSlider *s = [NSSlider sliderWithValue:0 minValue:0 maxValue:1 target:target action:action];
    s.frame = frame;
    s.controlSize = NSControlSizeSmall;
    s.trackFillColor = ice();
    s.toolTip = hint;
    [s setAccessibilityLabel:hint];
    [view addSubview:s];
    return s;
}
