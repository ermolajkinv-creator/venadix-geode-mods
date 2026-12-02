#import <UIKit/UIKit.h>
#import <QuartzCore/QuartzCore.h>
#import <objc/runtime.h>
#import <notify.h>
#import "WinterInternal.h"

// Only SpringBoard loads this file. The substrate filter is shipped in this package.
extern void MSHookMessageEx(Class, SEL, IMP, IMP *);
static NSString *const domain = @"dev.winter.home";
static NSDictionary *prefs;
static NSHashTable<UIView *> *visibleViews;
static char decorationKey, originalTintsKey;

NSInteger WHOption(NSString *key, NSInteger fallback, NSInteger maximum) {
    NSNumber *number = prefs[key];
    return [number isKindOfClass:NSNumber.class] ? MAX(0, MIN(number.integerValue, maximum)) : fallback;
}

BOOL WHEnabled(void) { return WHOption(@"enabled",1,1)!=0; }
id WHRead(NSString *key) { return prefs[key]; }
void WHWrite(NSString *key, id value) {
    CFPreferencesSetAppValue((__bridge CFStringRef)key,(__bridge CFPropertyListRef)value,(__bridge CFStringRef)domain);
    CFPreferencesAppSynchronize((__bridge CFStringRef)domain);
    notify_post("dev.winter.home.changed");
}

// Restore only presentation state modified by Winter. Avoid changing UIKit's hit testing.
static char opacityKey, outlineKey;
static void opacity(UIView *view, CGFloat factor) {
    NSNumber *original=objc_getAssociatedObject(view,&opacityKey);
    if (factor>=1) {
        if (original) {
            view.layer.opacity=original.floatValue;
            objc_setAssociatedObject(view,&opacityKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        }
        return;
    }
    if (!original) {
        original=@(view.layer.opacity);
        objc_setAssociatedObject(view,&opacityKey,original,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
    float desired=original.floatValue*factor;
    if (view.layer.opacity!=desired) view.layer.opacity=desired;
}

static UIColor *rgb(unsigned color) {
    return [UIColor colorWithRed:(color >> 16) / 255.0 green:((color >> 8) & 255) / 255.0 blue:(color & 255) / 255.0 alpha:1];
}

UIColor *WHColor(NSInteger column) {
    static const unsigned palettes[][2] = {
        {0x8EDBFF,0x596BEA}, {0x89F6D2,0x346DB2}, {0xC6A7FF,0x7451BB},
        {0xFFB4CC,0xAD547E}, {0xDCEAF3,0x445C72}, {0xFFC992,0xC56445}
    };
    return rgb(palettes[WHOption(@"palette",0,5)][column]);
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
    UIColor *a = WHColor(0), *b = mode == 1 ? a : WHColor(1);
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
    WHApplyDockGesture(view);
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
    NSInteger inset = WHOption(@"dockInset",0,12);
    box = CGRectInset(box,inset,inset);
    NSInteger mode = WHOption(@"enabled",1,1) ? WHOption(@"dockMode",2,3) : 0;
    CAGradientLayer *layer = decorate(view,host,box,mode,WHOption(@"dockRadius",24,40),
        WHOption(@"dockOpacity",55,100)/100.0,WHOption(@"dockBorder",1,3));
    // The material's own backdrop can be opaque; place our layer above that material.
    if (layer && background) layer.zPosition = 1;
    else if (layer) layer.zPosition = 0;
}

static void styleLabel(UIView *view) {
    [visibleViews addObject:view];
    opacity(view,WHEnabled() && WHOption(@"hideLabels",0,1)?0:1);
    NSInteger mode = WHOption(@"enabled",1,1) ? WHOption(@"labelMode",0,3) : 0;
    CGFloat padding = WHOption(@"labelPadding",3,6);
    decorate(view,view.layer,CGRectInset(view.bounds,-padding,0),mode,WHOption(@"labelRadius",6,12),
             WHOption(@"labelOpacity",35,100)/100.0,0);
}

static void styleDots(UIView *view) {
    [visibleViews addObject:view];
    opacity(view,WHEnabled() && WHOption(@"dimPages",0,1)?.35:1);
    BOOL on = WHOption(@"enabled",1,1) && WHOption(@"dotTint",0,1);
    if ([view isKindOfClass:UIPageControl.class]) {
        UIPageControl *control = (UIPageControl *)view;
        NSArray *saved = objc_getAssociatedObject(view, &originalTintsKey);
        if (on) {
            if (!saved) {
                saved = @[control.currentPageIndicatorTintColor ?: NSNull.null,control.pageIndicatorTintColor ?: NSNull.null];
                objc_setAssociatedObject(view, &originalTintsKey, saved, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
            }
            UIColor *a=WHColor(0), *b=[WHColor(1) colorWithAlphaComponent:WHOption(@"dotOpacity",65,100)/100.0];
            if (![a isEqual:control.currentPageIndicatorTintColor]) control.currentPageIndicatorTintColor=a;
            if (![b isEqual:control.pageIndicatorTintColor]) control.pageIndicatorTintColor=b;
        } else if (saved) {
            control.currentPageIndicatorTintColor = saved[0] == NSNull.null ? nil : saved[0];
            control.pageIndicatorTintColor = saved[1] == NSNull.null ? nil : saved[1];
            objc_setAssociatedObject(view, &originalTintsKey, nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        }
    }
    NSInteger mode = WHOption(@"enabled",1,1) && WHOption(@"dotCapsule",0,1) ? 2 : 0;
    CGFloat w=MIN(CGRectGetWidth(view.bounds),WHOption(@"dotWidth",74,140));
    CGFloat h=MIN(CGRectGetHeight(view.bounds),WHOption(@"dotHeight",20,36));
    CGRect box=CGRectMake(CGRectGetMidX(view.bounds)-w/2,CGRectGetMidY(view.bounds)-h/2,w,h);
    decorate(view,view.layer,box,mode,h/2,0.42,0);
}

// A separate transparent outline preserves the system blur, content and native corners.
static void WHOutline(UIView *view, NSInteger width, NSInteger radius, NSInteger strength) {
    CALayer *line=objc_getAssociatedObject(view,&outlineKey);
    if (!width || !WHEnabled()) {
        [line removeFromSuperlayer];
        objc_setAssociatedObject(view,&outlineKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        return;
    }
    if (!line) {
        line=[CALayer layer]; line.zPosition=2;
        [view.layer addSublayer:line];
        objc_setAssociatedObject(view,&outlineKey,line,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
    [CATransaction begin]; [CATransaction setDisableActions:YES];
    line.frame=view.bounds; line.cornerRadius=MIN(radius,CGRectGetHeight(view.bounds)/2);
    line.borderWidth=width; line.borderColor=[WHColor(0) colorWithAlphaComponent:strength/100.0].CGColor;
    [CATransaction commit];
}
static void styleBadge(UIView *v) {
    [visibleViews addObject:v];
    NSTimeInterval until=[WHRead(@"quietBadgeUntil") doubleValue];
    BOOL silent=WHOption(@"hideBadges",0,1) || until>NSDate.date.timeIntervalSince1970;
    opacity(v,WHEnabled()?(silent?0:WHOption(@"badgeOpacity",100,100)/100.0):1);
    WHOutline(v,WHOption(@"badgeBorder",0,3),24,90);
}
static void styleFolderIcon(UIView *v) {
    [visibleViews addObject:v];
    WHOutline(v,WHOption(@"folderBorder",0,3),WHOption(@"folderRadius",14,28),100);
}
static void styleFolderBackground(UIView *v) {
    [visibleViews addObject:v];
    decorate(v,v.layer,v.bounds,WHEnabled()?WHOption(@"folderFill",0,3):0,
             WHOption(@"folderRadius",14,28),WHOption(@"folderOpacity",30,90)/100.0,0);
}
static char titleStateKey;
static void styleFolderTitle(UIView *view) {
    if (![view isKindOfClass:UITextField.class]) return;
    [visibleViews addObject:view];
    UITextField *f=(UITextField *)view;
    NSArray *saved=objc_getAssociatedObject(f,&titleStateKey);
    NSInteger align=WHOption(@"folderAlign",0,3);
    BOOL manual=WHEnabled() && (align || WHOption(@"folderSpell",0,1) || WHOption(@"folderDone",0,1));
    if (!manual && !saved) return;
    if (!saved) {
        saved=@[@(f.textAlignment),@(f.autocorrectionType),@(f.spellCheckingType),@(f.returnKeyType)];
        objc_setAssociatedObject(f,&titleStateKey,saved,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
    NSTextAlignment positions[]={ [saved[0] integerValue],NSTextAlignmentLeft,NSTextAlignmentCenter,NSTextAlignmentRight };
    f.textAlignment=positions[manual?align:0];
    BOOL plain=manual && WHOption(@"folderSpell",0,1);
    f.autocorrectionType=plain?UITextAutocorrectionTypeNo:[saved[1] integerValue];
    f.spellCheckingType=plain?UITextSpellCheckingTypeNo:[saved[2] integerValue];
    f.returnKeyType=manual && WHOption(@"folderDone",0,1)?UIReturnKeyDone:[saved[3] integerValue];
    if (!manual) objc_setAssociatedObject(f,&titleStateKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}
static void styleModule(UIView *v) {
    [visibleViews addObject:v];
    WHOutline(v,WHOption(@"moduleBorder",0,3),WHOption(@"moduleRadius",18,32),WHOption(@"moduleOpacity",70,100));
}
static char stripeKey;
static void styleNotification(UIView *v) {
    [visibleViews addObject:v];
    NSInteger edge=WHEnabled()?WHOption(@"noticeEdge",0,3):0;
    CALayer *stripe=objc_getAssociatedObject(v,&stripeKey);
    if (!edge) {
        [stripe removeFromSuperlayer]; objc_setAssociatedObject(v,&stripeKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        return;
    }
    if (!stripe) {
        stripe=[CALayer layer]; stripe.zPosition=2; [v.layer addSublayer:stripe];
        objc_setAssociatedObject(v,&stripeKey,stripe,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
    CGFloat w=CGRectGetWidth(v.bounds),h=CGRectGetHeight(v.bounds);
    CGFloat pad=WHOption(@"noticeInset",12,24), stroke=WHOption(@"noticeWidth",3,6);
    [CATransaction begin]; [CATransaction setDisableActions:YES];
    if (edge==3) stripe.frame=CGRectMake(pad,h-stroke-2,MAX(0,w-2*pad),stroke);
    else stripe.frame=CGRectMake(edge==1?2:w-2-stroke,pad,stroke,MAX(0,h-2*pad));
    stripe.cornerRadius=stroke/2;
    stripe.backgroundColor=[WHColor(0) colorWithAlphaComponent:WHOption(@"noticeOpacity",75,100)/100.0].CGColor;
    [CATransaction commit];
}
static void styleLock(UIView *v) { [visibleViews addObject:v]; WHApplyLockLine(v); }

// A visual cover on the switcher card only; system snapshots are never read or stored.
@interface WHCardCover : UIView
@property(nonatomic,strong) UIVisualEffectView *blur;
@property(nonatomic,strong) UILabel *caption;
@property(nonatomic,strong) UIImageView *symbol;
@property(nonatomic) NSInteger mode;
@end
@implementation WHCardCover
- (instancetype)initWithFrame:(CGRect)frame {
    if((self=[super initWithFrame:frame])){
        self.userInteractionEnabled=NO; self.accessibilityElementsHidden=YES;
        _blur=[[UIVisualEffectView alloc] initWithEffect:nil]; [self addSubview:_blur];
        _symbol=[[UIImageView alloc] initWithImage:[UIImage systemImageNamed:@"eye.slash"]];
        _symbol.contentMode=UIViewContentModeScaleAspectFit; [self addSubview:_symbol];
        _caption=[UILabel new]; _caption.text=@"Миниатюра скрыта"; _caption.textColor=UIColor.whiteColor;
        _caption.textAlignment=NSTextAlignmentCenter; _caption.font=[UIFont preferredFontForTextStyle:UIFontTextStyleCaption1]; [self addSubview:_caption];
    }
    return self;
}
- (void)layoutSubviews {
    [super layoutSubviews]; self.blur.frame=self.bounds;
    CGFloat x=CGRectGetMidX(self.bounds),y=CGRectGetMidY(self.bounds);
    self.symbol.frame=CGRectMake(x-15,y-(self.caption.hidden?15:28),30,30);
    self.caption.frame=CGRectMake(0,y+(self.symbol.hidden?-12:6),CGRectGetWidth(self.bounds),24);
}
@end
static char coverKey;
static void styleCard(UIView *card){
    [visibleViews addObject:card];
    NSInteger mode=WHEnabled()?WHOption(@"switcherCover",0,2):0;
    WHCardCover *cover=objc_getAssociatedObject(card,&coverKey);
    BOOL inSwitcher=NO;
    if(mode){
        Class scroll=NSClassFromString(@"SBAppSwitcherScrollView"), content=NSClassFromString(@"SBFluidSwitcherContentView");
        for (UIView *parent=card.superview;parent;parent=parent.superview){
            if([parent isKindOfClass:scroll] || [parent isKindOfClass:content]) { inSwitcher=YES; break; }
        }
    }
    if(!inSwitcher){
        [cover removeFromSuperview]; objc_setAssociatedObject(card,&coverKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC); return;
    }
    if(!cover){
        cover=[[WHCardCover alloc] initWithFrame:card.bounds]; cover.clipsToBounds=YES; cover.autoresizingMask=UIViewAutoresizingFlexibleWidth|UIViewAutoresizingFlexibleHeight;
        [card addSubview:cover]; objc_setAssociatedObject(card,&coverKey,cover,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
    cover.frame=card.bounds;
    cover.layer.cornerRadius=MAX(card.layer.cornerRadius,0);
    if(cover.mode!=mode){
        cover.mode=mode; cover.blur.effect=mode==1?[UIBlurEffect effectWithStyle:UIBlurEffectStyleSystemThickMaterialDark]:nil;
    }
    BOOL accent=WHOption(@"switcherAccent",0,1);
    cover.backgroundColor=mode==1?UIColor.clearColor:(accent?WHColor(1):[UIColor colorWithWhite:.13 alpha:1]);
    cover.symbol.tintColor=accent?WHColor(0):UIColor.whiteColor;
    cover.caption.hidden=!WHOption(@"switcherCaption",1,1);
    cover.symbol.hidden=!WHOption(@"switcherSymbol",1,1);
    if(card.subviews.lastObject!=cover) [card bringSubviewToFront:cover];
    [cover setNeedsLayout];
}
static void styleCardHeader(UIView *header){
    [visibleViews addObject:header];
    opacity(header,WHEnabled()?WHOption(@"switcherHeaderOpacity",100,100)/100.0:1);
}

#define LAYOUT_HOOK(name, style) \
    static void (*original##name)(UIView *, SEL); \
    static void layout##name(UIView *v, SEL cmd) { original##name(v,cmd); style(v); }

LAYOUT_HOOK(Dock,styleDock)
LAYOUT_HOOK(Floating,styleDock)
LAYOUT_HOOK(Legible,styleLabel)
LAYOUT_HOOK(Simple,styleLabel)
LAYOUT_HOOK(Pages,styleDots)

LAYOUT_HOOK(Badge,styleBadge)
LAYOUT_HOOK(FolderIcon,styleFolderIcon)
LAYOUT_HOOK(FolderBackground,styleFolderBackground)
LAYOUT_HOOK(FolderTitle,styleFolderTitle)
LAYOUT_HOOK(Lock,styleLock)
LAYOUT_HOOK(Module,styleModule)
LAYOUT_HOOK(Notice,styleNotification)
LAYOUT_HOOK(Card,styleCard)
LAYOUT_HOOK(CardHeader,styleCardHeader)

static NSTimer *quietTimer;
static void redraw(void) {
    for (UIView *view in visibleViews.allObjects) [view setNeedsLayout];
}
static void loadPrefs(void) {
    CFPreferencesAppSynchronize((__bridge CFStringRef)domain);
    prefs = CFBridgingRelease(CFPreferencesCopyMultiple(NULL,(__bridge CFStringRef)domain,
                              kCFPreferencesCurrentUser,kCFPreferencesAnyHost)) ?: @{};
    [quietTimer invalidate]; quietTimer=nil;
    NSTimeInterval delay=[WHRead(@"quietBadgeUntil") doubleValue]-NSDate.date.timeIntervalSince1970;
    if (delay>0) quietTimer=[NSTimer scheduledTimerWithTimeInterval:delay+.1 repeats:NO block:^(NSTimer *t){redraw();}];
    redraw();
}

#define INSTALL(name, cls) do { \
    Class c=NSClassFromString(@cls); \
    if(!original##name && c && [c isSubclassOfClass:UIView.class]) \
        MSHookMessageEx(c,@selector(layoutSubviews),(IMP)layout##name,(IMP *)&original##name); \
} while(0)

static void installViews(void) {
    INSTALL(Dock,"SBDockView");
    INSTALL(Floating,"SBFloatingDockPlatterView");
    INSTALL(Legible,"SBIconLegibilityLabelView");
    INSTALL(Simple,"SBIconSimpleLabelView");
    INSTALL(Pages,"SBIconListPageControl");
    INSTALL(Badge,"SBIconBadgeView");
    INSTALL(FolderIcon,"SBFolderIconImageView");
    INSTALL(FolderBackground,"SBFolderBackgroundView");
    INSTALL(FolderTitle,"SBFolderTitleTextField");
    INSTALL(Lock,"CSQuickActionsView");
    INSTALL(Module,"CCUIContentModuleContainerView");
    INSTALL(Notice,"NCNotificationShortLookView");
    INSTALL(Card,"SBAppSwitcherPageView");
    INSTALL(CardHeader,"SBFluidSwitcherItemContainerHeaderView");
}
__attribute__((constructor)) static void startWinter(void) {
    dispatch_async(dispatch_get_main_queue(), ^{
        visibleViews = [NSHashTable weakObjectsHashTable];
        loadPrefs(); installViews();
        NSNotificationCenter *center=NSNotificationCenter.defaultCenter;
        // Optional system frameworks can first appear after SpringBoard starts.
        for (NSString *event in @[UIWindowDidBecomeVisibleNotification,UIApplicationDidBecomeActiveNotification]) {
            [center addObserverForName:event object:nil queue:NSOperationQueue.mainQueue usingBlock:^(NSNotification *n){ installViews(); redraw(); }];
        }
        [center addObserverForName:UIApplicationSignificantTimeChangeNotification object:nil queue:NSOperationQueue.mainQueue usingBlock:^(NSNotification *n){loadPrefs();}];
        [center addObserverForName:UITextFieldTextDidBeginEditingNotification object:nil queue:NSOperationQueue.mainQueue usingBlock:^(NSNotification *n){
            UITextField *f=n.object;
            if (WHEnabled() && WHOption(@"folderSelect",0,1) && [f isKindOfClass:NSClassFromString(@"SBFolderTitleTextField")]) {
                dispatch_async(dispatch_get_main_queue(),^{ if(f.isFirstResponder) [f selectAll:nil]; });
            }
        }];
        int token;
        notify_register_dispatch("dev.winter.home.changed",&token,dispatch_get_main_queue(),^(int t){ loadPrefs(); });
    });
}
