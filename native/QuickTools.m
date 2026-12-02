#import "WinterInternal.h"
#import <objc/runtime.h>

static char gestureOwnerKey;

@interface WHNoteEditor : UIViewController
@property(nonatomic,strong) UITextView *textView;
@end
@implementation WHNoteEditor
- (void)viewDidLoad {
    [super viewDidLoad]; self.title=@"Быстрая заметка"; self.view.backgroundColor=UIColor.systemBackgroundColor;
    self.navigationItem.rightBarButtonItem=[[UIBarButtonItem alloc] initWithTitle:@"Сохранить" style:UIBarButtonItemStyleDone target:self action:@selector(saveNote)];
    UITextView *text=[UITextView new]; self.textView=text;
    text.translatesAutoresizingMaskIntoConstraints=NO; text.font=[UIFont preferredFontForTextStyle:UIFontTextStyleBody];
    text.adjustsFontForContentSizeCategory=YES; text.accessibilityLabel=@"Текст заметки";
    id saved=WHRead(@"quickNote"); text.text=[saved isKindOfClass:NSString.class]?saved:@"";
    [self.view addSubview:text]; UILayoutGuide *safe=self.view.safeAreaLayoutGuide;
    [NSLayoutConstraint activateConstraints:@[
        [text.topAnchor constraintEqualToAnchor:safe.topAnchor constant:12],
        [text.leadingAnchor constraintEqualToAnchor:safe.leadingAnchor constant:16],
        [text.trailingAnchor constraintEqualToAnchor:safe.trailingAnchor constant:-16],
        [text.bottomAnchor constraintEqualToAnchor:self.view.keyboardLayoutGuide.topAnchor constant:-8]]];
}
- (void)saveNote {
    NSString *s=self.textView.text ?: @"";
    if(s.length>4000) {
        UIAlertController *a=[UIAlertController alertControllerWithTitle:@"Заметка длиннее 4000 знаков" message:@"Сократи текст и нажми «Сохранить»." preferredStyle:UIAlertControllerStyleAlert];
        [a addAction:[UIAlertAction actionWithTitle:@"Понятно" style:UIAlertActionStyleDefault handler:nil]];
        [self presentViewController:a animated:YES completion:nil]; return;
    }
    WHWrite(@"quickNote",s.length?s:nil); [self.navigationController popViewControllerAnimated:YES];
}
@end

@interface WHQuickPanel : UITableViewController
@property(nonatomic,copy) NSArray<NSString *> *items;
@end
@implementation WHQuickPanel
- (void)viewDidLoad {
    [super viewDidLoad]; self.title=@"Быстрые действия";
    self.navigationItem.rightBarButtonItem=[[UIBarButtonItem alloc] initWithBarButtonSystemItem:UIBarButtonSystemItemDone target:self action:@selector(closePanel)];
    NSMutableArray *items=[NSMutableArray array];
    if(WHOption(@"quickNoteItem",1,1)) [items addObject:@"note"];
    if(WHOption(@"quickBadgeItem",1,1)) [items addObject:@"pause"];
    if(WHOption(@"quickPaletteItem",1,1)) [items addObject:@"palette"];
    if(WHOption(@"quickCalendar",1,1)) [items addObject:@"calendar"];
    self.items=items;
}
- (void)closePanel { [self dismissViewControllerAnimated:YES completion:nil]; }
- (NSInteger)tableView:(UITableView *)table numberOfRowsInSection:(NSInteger)section { return self.items.count; }
- (NSString *)tableView:(UITableView *)table titleForFooterInSection:(NSInteger)section {
    return self.items.count?nil:@"Выбери пункты меню в «Настройки» → «Winter Home» → «Быстрые действия».";
}
- (UITableViewCell *)tableView:(UITableView *)table cellForRowAtIndexPath:(NSIndexPath *)index {
    UITableViewCell *cell=[table dequeueReusableCellWithIdentifier:@"action"];
    if(!cell) cell=[[UITableViewCell alloc] initWithStyle:UITableViewCellStyleDefault reuseIdentifier:@"action"];
    NSString *item=self.items[index.row];
    NSDictionary *names=@{@"note":@"Быстрая заметка",@"calendar":@"Открыть Календарь",@"palette":@"Следующая палитра"};
    NSDictionary *icons=@{@"note":@"square.and.pencil",@"calendar":@"calendar",@"palette":@"paintpalette",@"pause":@"app.badge"};
    cell.imageView.image=[UIImage systemImageNamed:icons[item]];
    cell.textLabel.text=names[item];
    if([item isEqual:@"pause"]){
        BOOL active=[WHRead(@"quietBadgeUntil") doubleValue]>NSDate.date.timeIntervalSince1970;
        cell.textLabel.text=active?@"Завершить паузу бейджей":[NSString stringWithFormat:@"Скрыть бейджи на %ld мин",(long)WHOption(@"quietMinutes",30,180)];
    }
    cell.accessoryType=[item isEqual:@"note"]?UITableViewCellAccessoryDisclosureIndicator:UITableViewCellAccessoryNone;
    return cell;
}
- (void)tableView:(UITableView *)table didSelectRowAtIndexPath:(NSIndexPath *)index {
    [table deselectRowAtIndexPath:index animated:YES];
    NSString *item=self.items[index.row];
    if([item isEqual:@"note"]){ [self.navigationController pushViewController:[WHNoteEditor new] animated:YES]; return; }
    if([item isEqual:@"pause"]){
        NSTimeInterval now=NSDate.date.timeIntervalSince1970;
        BOOL active=[WHRead(@"quietBadgeUntil") doubleValue]>now;
        WHWrite(@"quietBadgeUntil",active?nil:@(now+WHOption(@"quietMinutes",30,180)*60));
    } else if([item isEqual:@"palette"]){
        WHWrite(@"palette",@((WHOption(@"palette",0,5)+1)%6));
    } else if([item isEqual:@"calendar"]){
        [self dismissViewControllerAnimated:YES completion:^{
            NSURL *url=[NSURL URLWithString:[NSString stringWithFormat:@"calshow:%.0f",NSDate.date.timeIntervalSinceReferenceDate]];
            [UIApplication.sharedApplication openURL:url options:@{} completionHandler:^(BOOL ok){
                if(!ok) UIAccessibilityPostNotification(UIAccessibilityAnnouncementNotification,@"Календарь недоступен.");
            }];
        }];
        return;
    }
    [self closePanel];
}
@end

// The recognizer belongs to the home dock; it never handles taps elsewhere.
@interface WHDockActions : NSObject <UIGestureRecognizerDelegate>
@property(nonatomic,weak) UIView *dock;
@property(nonatomic,strong) UIGestureRecognizer *gesture;
@property(nonatomic) NSInteger mode;
@end

@implementation WHDockActions
- (BOOL)gestureRecognizer:(UIGestureRecognizer *)gesture shouldRecognizeSimultaneouslyWithGestureRecognizer:(UIGestureRecognizer *)other { return YES; }
- (UIViewController *)presenter {
    if (!self.dock.window || !UIApplication.sharedApplication.protectedDataAvailable) return nil;
    for(UIResponder *r=self.dock;r;r=r.nextResponder) {
        if([r isKindOfClass:UIViewController.class]){
            UIViewController *vc=(UIViewController *)r;
            if(vc.viewIfLoaded.window==self.dock.window && !vc.presentedViewController) return vc;
        }
    }
    return nil;
}
- (void)trigger:(UIGestureRecognizer *)gesture {
    BOOL fired=[gesture isKindOfClass:UILongPressGestureRecognizer.class] ? gesture.state==UIGestureRecognizerStateBegan : gesture.state==UIGestureRecognizerStateRecognized;
    if (!fired || !WHEnabled()) return;
    UIViewController *vc=[self presenter];
    if (!vc) return;
    if (WHOption(@"quickHaptic",1,1)) [[[UIImpactFeedbackGenerator alloc] initWithStyle:UIImpactFeedbackStyleLight] impactOccurred];
    WHQuickPanel *panel=[[WHQuickPanel alloc] initWithStyle:UITableViewStyleInsetGrouped];
    UINavigationController *nav=[[UINavigationController alloc] initWithRootViewController:panel];
    nav.modalPresentationStyle=UIModalPresentationPageSheet;
    nav.sheetPresentationController.detents=@[UISheetPresentationControllerDetent.mediumDetent,UISheetPresentationControllerDetent.largeDetent];
    nav.sheetPresentationController.prefersGrabberVisible=YES;
    [vc presentViewController:nav animated:YES completion:nil];
}
@end

void WHApplyDockGesture(UIView *view) {
    NSInteger mode=WHEnabled()?WHOption(@"dockGesture",0,2):0;
    WHDockActions *owner=objc_getAssociatedObject(view,&gestureOwnerKey);
    if (owner.mode==mode) return;
    if (owner.gesture) [view removeGestureRecognizer:owner.gesture];
    if (!mode) { objc_setAssociatedObject(view,&gestureOwnerKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC); return; }
    owner=[WHDockActions new]; owner.dock=view; owner.mode=mode;
    if (mode==1) {
        UITapGestureRecognizer *tap=[[UITapGestureRecognizer alloc] initWithTarget:owner action:@selector(trigger:)];
        tap.numberOfTouchesRequired=2; owner.gesture=tap;
    } else {
        UILongPressGestureRecognizer *press=[[UILongPressGestureRecognizer alloc] initWithTarget:owner action:@selector(trigger:)];
        press.numberOfTouchesRequired=2; press.minimumPressDuration=.55; owner.gesture=press;
    }
    owner.gesture.delegate=owner; owner.gesture.cancelsTouchesInView=NO;
    owner.gesture.delaysTouchesBegan=NO; owner.gesture.delaysTouchesEnded=NO;
    [view addGestureRecognizer:owner.gesture];
    objc_setAssociatedObject(view,&gestureOwnerKey,owner,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}
