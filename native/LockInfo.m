#import "WinterInternal.h"
#import <objc/runtime.h>

static char lockLineKey;
@interface WHLockLine : UILabel
@property(nonatomic,strong) NSTimer *timer;
@property(nonatomic,strong) NSDateFormatter *formatter;
@property(nonatomic) NSInteger mode;
@property(nonatomic) NSInteger zoneIndex;
@property(nonatomic) BOOL twentyFour;
@property(nonatomic) NSInteger dateStyle;
@property(nonatomic) BOOL showCity;
- (void)refreshFormat;
- (void)tick;
@end

@implementation WHLockLine
- (void)refreshFormat {
    static NSArray *zones;
    if (!zones) zones=@[@"UTC",@"Europe/Moscow",@"Asia/Yekaterinburg",@"Asia/Novosibirsk",@"Asia/Vladivostok",@"Europe/London",@"America/New_York",@"America/Los_Angeles",@"Asia/Tokyo",@"Asia/Kolkata",@"Australia/Adelaide",@"Asia/Kathmandu"];
    NSDateFormatter *format=[NSDateFormatter new];
    format.locale=NSLocale.autoupdatingCurrentLocale;
    format.timeZone=self.mode==1?[NSTimeZone timeZoneWithName:zones[self.zoneIndex]]:NSTimeZone.localTimeZone;
    if (self.mode==1) { format.locale=[NSLocale localeWithLocaleIdentifier:@"en_US_POSIX"]; format.dateFormat=self.twentyFour?@"HH:mm":@"h:mm a"; }
    else [format setLocalizedDateFormatFromTemplate:@[@"EEEEdMMMM",@"dMMM",@"EEEEdMMMMy"][self.dateStyle]];
    self.formatter=format;
}
- (void)tick {
    NSDate *now=NSDate.date;
    if(self.mode==1){
        NSArray *labels=@[@"UTC",@"Москва",@"Екатеринбург",@"Новосибирск",@"Владивосток",@"Лондон",@"Нью-Йорк",@"Лос-Анджелес",@"Токио",@"Дели",@"Аделаида",@"Катманду"];
        NSString *time=[self.formatter stringFromDate:now];
        self.text=self.showCity?[NSString stringWithFormat:@"%@ · %@",labels[self.zoneIndex],time]:time;
    } else if(self.mode==2){
        self.text=[self.formatter stringFromDate:now];
    } else if(self.mode==4){
        NSCalendar *calendar=[[NSCalendar alloc] initWithCalendarIdentifier:NSCalendarIdentifierGregorian];
        calendar.timeZone=NSTimeZone.localTimeZone;
        NSUInteger day=[calendar ordinalityOfUnit:NSCalendarUnitDay inUnit:NSCalendarUnitYear forDate:now];
        NSUInteger total=[calendar rangeOfUnit:NSCalendarUnitDay inUnit:NSCalendarUnitYear forDate:now].length;
        self.text=[NSString stringWithFormat:@"День %lu из %lu",(unsigned long)day,(unsigned long)total];
    } else {
        NSCalendar *iso=[[NSCalendar alloc] initWithCalendarIdentifier:NSCalendarIdentifierISO8601];
        iso.timeZone=NSTimeZone.localTimeZone;
        NSDateComponents *c=[iso components:NSCalendarUnitWeekOfYear|NSCalendarUnitYearForWeekOfYear fromDate:now];
        self.text=[NSString stringWithFormat:@"Неделя %ld · %ld",(long)c.weekOfYear,(long)c.yearForWeekOfYear];
    }
}
- (void)didMoveToWindow {
    [super didMoveToWindow]; [self.timer invalidate]; self.timer=nil;
    if (!self.window) return;
    [self tick];
    __weak WHLockLine *line=self;
    self.timer=[NSTimer scheduledTimerWithTimeInterval:30 repeats:YES block:^(NSTimer *t){ [line tick]; }];
    self.timer.tolerance=2;
}
- (void)dealloc { [_timer invalidate]; }
@end

void WHApplyLockLine(UIView *view) {
    NSInteger mode=WHEnabled()?WHOption(@"lockLine",0,4):0;
    WHLockLine *line=objc_getAssociatedObject(view,&lockLineKey);
    if (!mode) {
        [line removeFromSuperview]; objc_setAssociatedObject(view,&lockLineKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC); return;
    }
    BOOL fresh=!line;
    if (!line) {
        line=[WHLockLine new]; line.userInteractionEnabled=NO; line.textAlignment=NSTextAlignmentCenter;
        line.adjustsFontSizeToFitWidth=YES; line.minimumScaleFactor=.65; line.isAccessibilityElement=YES;
        objc_setAssociatedObject(view,&lockLineKey,line,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
    NSInteger zone=WHOption(@"lockZone",1,11); BOOL military=WHOption(@"lock24Hour",1,1);
    NSInteger style=WHOption(@"lockDateStyle",0,2); BOOL city=WHOption(@"lockCity",1,1);
    if(fresh || line.dateStyle!=style || line.showCity!=city || line.mode!=mode || line.zoneIndex!=zone || line.twentyFour!=military){
        line.dateStyle=style; line.showCity=city;
        line.mode=mode; line.zoneIndex=zone; line.twentyFour=military;
        [line refreshFormat]; [line tick];
    }
    const CGFloat weights[]={UIFontWeightRegular,UIFontWeightSemibold,UIFontWeightBold};
    line.font=[UIFont monospacedDigitSystemFontOfSize:WHOption(@"lockFont",14,22) weight:weights[WHOption(@"lockWeight",1,2)]];
    line.textColor=WHOption(@"lockAccent",0,1)?WHColor(0):UIColor.whiteColor;
    line.backgroundColor=WHOption(@"lockChip",0,1)?[UIColor.blackColor colorWithAlphaComponent:WHOption(@"lockChipOpacity",38,100)/100.0]:UIColor.clearColor;
    line.layer.cornerRadius=11; line.clipsToBounds=YES;
    // The host may fill much of CoverSheet. Align the line with the quick-action buttons.
    CGFloat cy=CGRectGetMidY(view.bounds);
    for (UIView *child in view.subviews) {
        if ([child isKindOfClass:NSClassFromString(@"CSQuickActionsButton")]) { cy=CGRectGetMidY(child.frame); break; }
    }
    CGFloat width=MAX(0,MIN(220,CGRectGetWidth(view.bounds)-148));
    line.frame=CGRectMake(CGRectGetMidX(view.bounds)-width/2,cy-14,width,28);
    if (fresh) [view addSubview:line];
}
