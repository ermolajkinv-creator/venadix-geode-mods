#import <UIKit/UIKit.h>
#import <QuartzCore/QuartzCore.h>
#import <objc/runtime.h>
#import <notify.h>

// Only SpringBoard loads this file. The substrate filter is shipped in this package.
extern void MSHookMessageEx(Class, SEL, IMP, IMP *);
static NSString *const domain = @"dev.winter.home";
static NSDictionary *prefs;
static NSHashTable<UIView *> *visibleViews;
static char decorationKey, originalTintsKey;

static NSInteger option(NSString *key, NSInteger fallback, NSInteger maximum) {
    NSNumber *number = prefs[key];
    return [number isKindOfClass:NSNumber.class] ? MAX(0, MIN(number.integerValue, maximum)) : fallback;
}

static UIColor *rgb(unsigned color) {
    return [UIColor colorWithRed:(color >> 16) / 255.0 green:((color >> 8) & 255) / 255.0 blue:(color & 255) / 255.0 alpha:1];
}

static UIColor *colorAt(NSInteger column) {
    static const unsigned palettes[][2] = {
        {0x8EDBFF,0x596BEA}, {0x89F6D2,0x346DB2}, {0xC6A7FF,0x7451BB},
        {0xFFB4CC,0xAD547E}, {0xDCEAF3,0x445C72}, {0xFFC992,0xC56445}
    };
    return rgb(palettes[option(@"palette",0,5)][column]);
}

static CAGradientLayer *decorate(UIView *view, CALayer *host, CGRect frame,
                                 NSInteger mode, CGFloat radius, CGFloat opacity, CGFloat border) {
    CAGradientLayer *layer = objc_getAssociatedObject(view, &decorationKey);
    if (!mode || !host || CGRectIsEmpty(frame)) {
        [layer removeFromSuperlayer];
        objc_setAssociatedObject(view, &decorationKey, nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        return nil;
    }
    if (!layer) {
        layer = [CAGradientLayer layer];
        objc_setAssociatedObject(view, &decorationKey, layer, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
    [CATransaction begin];
    [CATransaction setDisableActions:YES];
    if (layer.superlayer != host) [host insertSublayer:layer atIndex:0];
    UIColor *a = colorAt(0), *b = mode == 1 ? a : colorAt(1);
    layer.frame = frame;
    layer.cornerRadius = MIN(radius, MIN(frame.size.height, frame.size.width) / 2);
    layer.colors = @[(id)a.CGColor,(id)b.CGColor];
    layer.startPoint = CGPointMake(0,0);
    layer.endPoint = mode == 3 ? CGPointMake(0,1) : CGPointMake(1,0);
    layer.opacity = opacity;
    layer.borderColor = UIColor.whiteColor.CGColor;
    layer.borderWidth = border;
    [CATransaction commit];
    return layer;
}

static void styleDock(UIView *view) {
    [visibleViews addObject:view];
    // Dock backgrounds own the effect; icon views and touch targets stay above it.
    UIView *background = nil;
    for (UIView *child in view.subviews) {
        NSString *name = NSStringFromClass(child.class);
        if ([child isKindOfClass:UIVisualEffectView.class] || [name containsString:@"Material"] ||
            [name containsString:@"Background"] || [name containsString:@"Backdrop"]) {
            background = child; break;
        }
    }
    CALayer *host = background ? background.layer : view.layer;
    CGRect box = host.bounds;
    NSInteger inset = option(@"dockInset",0,12);
    box = CGRectInset(box,inset,inset);
    NSInteger mode = option(@"enabled",1,1) ? option(@"dockMode",2,3) : 0;
    CAGradientLayer *layer = decorate(view,host,box,mode,option(@"dockRadius",24,40),
        option(@"dockOpacity",55,100)/100.0,option(@"dockBorder",1,3));
    // The material's own backdrop can be opaque; place our layer above that material.
    if (layer && background) layer.zPosition = 1;
    else if (layer) layer.zPosition = 0;
}

static void styleLabel(UIView *view) {
    [visibleViews addObject:view];
    NSInteger mode = option(@"enabled",1,1) ? option(@"labelMode",0,3) : 0;
    CGFloat padding = option(@"labelPadding",3,6);
    decorate(view,view.layer,CGRectInset(view.bounds,-padding,0),mode,option(@"labelRadius",6,12),
             option(@"labelOpacity",35,100)/100.0,0);
}

static void styleDots(UIView *view) {
    [visibleViews addObject:view];
    BOOL on = option(@"enabled",1,1) && option(@"dotTint",0,1);
    if ([view isKindOfClass:UIPageControl.class]) {
        UIPageControl *control = (UIPageControl *)view;
        NSArray *saved = objc_getAssociatedObject(view, &originalTintsKey);
        if (on) {
            if (!saved) {
                saved = @[control.currentPageIndicatorTintColor ?: NSNull.null,control.pageIndicatorTintColor ?: NSNull.null];
                objc_setAssociatedObject(view, &originalTintsKey, saved, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
            }
            UIColor *a=colorAt(0), *b=[colorAt(1) colorWithAlphaComponent:option(@"dotOpacity",65,100)/100.0];
            if (![a isEqual:control.currentPageIndicatorTintColor]) control.currentPageIndicatorTintColor=a;
            if (![b isEqual:control.pageIndicatorTintColor]) control.pageIndicatorTintColor=b;
        } else if (saved) {
            control.currentPageIndicatorTintColor = saved[0] == NSNull.null ? nil : saved[0];
            control.pageIndicatorTintColor = saved[1] == NSNull.null ? nil : saved[1];
            objc_setAssociatedObject(view, &originalTintsKey, nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        }
    }
    NSInteger mode = option(@"enabled",1,1) && option(@"dotCapsule",0,1) ? 2 : 0;
    CGFloat w=MIN(CGRectGetWidth(view.bounds),option(@"dotWidth",74,140));
    CGFloat h=MIN(CGRectGetHeight(view.bounds),option(@"dotHeight",20,36));
    CGRect box=CGRectMake(CGRectGetMidX(view.bounds)-w/2,CGRectGetMidY(view.bounds)-h/2,w,h);
    decorate(view,view.layer,box,mode,h/2,0.42,0);
}

#define LAYOUT_HOOK(name, style) \
    static void (*original##name)(UIView *, SEL); \
    static void layout##name(UIView *v, SEL cmd) { original##name(v,cmd); style(v); }

LAYOUT_HOOK(Dock,styleDock)
LAYOUT_HOOK(Floating,styleDock)
LAYOUT_HOOK(Legible,styleLabel)
LAYOUT_HOOK(Simple,styleLabel)
LAYOUT_HOOK(Pages,styleDots)

static void loadPrefs(void) {
    CFPreferencesAppSynchronize((__bridge CFStringRef)domain);
    prefs = CFBridgingRelease(CFPreferencesCopyMultiple(NULL,(__bridge CFStringRef)domain,
                              kCFPreferencesCurrentUser,kCFPreferencesAnyHost)) ?: @{};
    for (UIView *view in visibleViews.allObjects) [view setNeedsLayout];
}

#define INSTALL(name, cls) do { \
    Class c=NSClassFromString(@cls); \
    if(c && [c isSubclassOfClass:UIView.class]) \
        MSHookMessageEx(c,@selector(layoutSubviews),(IMP)layout##name,(IMP *)&original##name); \
} while(0)

__attribute__((constructor)) static void startWinter(void) {
    dispatch_async(dispatch_get_main_queue(), ^{
        visibleViews = [NSHashTable weakObjectsHashTable];
        loadPrefs();
        INSTALL(Dock,"SBDockView");
        INSTALL(Floating,"SBFloatingDockPlatterView");
        INSTALL(Legible,"SBIconLegibilityLabelView");
        INSTALL(Simple,"SBIconSimpleLabelView");
        INSTALL(Pages,"SBIconListPageControl");
        int token;
        notify_register_dispatch("dev.winter.home.changed",&token,dispatch_get_main_queue(),^(int t){ loadPrefs(); });
    });
}
