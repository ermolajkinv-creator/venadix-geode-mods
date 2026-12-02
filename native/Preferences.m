#import <UIKit/UIKit.h>
#import <notify.h>

// Public selectors of the iOS Preferences bundle interface used by PreferenceLoader.
@interface PSListController : UIViewController
- (NSArray *)loadSpecifiersFromPlistName:(NSString *)name target:(id)target;
- (void)reloadSpecifiers;
@end
@interface PSSpecifier : NSObject
- (id)propertyForKey:(NSString *)key;
@end
static NSString *const domain=@"dev.winter.home";

@interface WinterGallery : UITableViewController
@property(nonatomic,strong) NSArray *papers;
@end

@interface WinterHomePrefs : PSListController
@property(nonatomic,strong) NSArray *winterSpecifiers;
@end

@implementation WinterHomePrefs
- (NSArray *)specifiers {
    if (!self.winterSpecifiers) self.winterSpecifiers=[self loadSpecifiersFromPlistName:@"Root" target:self];
    return self.winterSpecifiers;
}
- (id)readPreferenceValue:(PSSpecifier *)specifier {
    NSString *key=[specifier propertyForKey:@"key"];
    id value=CFBridgingRelease(CFPreferencesCopyAppValue((__bridge CFStringRef)key,(__bridge CFStringRef)domain));
    return value ?: [specifier propertyForKey:@"default"];
}
- (void)setPreferenceValue:(id)value specifier:(PSSpecifier *)specifier {
    CFPreferencesSetAppValue((__bridge CFStringRef)[specifier propertyForKey:@"key"],
                             (__bridge CFPropertyListRef)value,(__bridge CFStringRef)domain);
    CFPreferencesAppSynchronize((__bridge CFStringRef)domain);
    notify_post("dev.winter.home.changed");
}
- (void)choosePreset {
    NSURL *url=[[NSBundle bundleForClass:self.class] URLForResource:@"Presets" withExtension:@"plist"];
    NSArray *presets=[NSArray arrayWithContentsOfURL:url];
    UIAlertController *menu=[UIAlertController alertControllerWithTitle:@"Готовый образ" message:nil preferredStyle:UIAlertControllerStyleAlert];
    for (NSDictionary *preset in presets) {
        [menu addAction:[UIAlertAction actionWithTitle:preset[@"name"] style:UIAlertActionStyleDefault handler:^(UIAlertAction *action){
            NSDictionary *values=preset[@"settings"];
            CFPreferencesSetMultiple((__bridge CFDictionaryRef)values,NULL,(__bridge CFStringRef)domain,kCFPreferencesCurrentUser,kCFPreferencesAnyHost);
            CFPreferencesAppSynchronize((__bridge CFStringRef)domain);
            notify_post("dev.winter.home.changed");
            self.winterSpecifiers=nil; [self reloadSpecifiers];
        }]];
    }
    [menu addAction:[UIAlertAction actionWithTitle:@"Отмена" style:UIAlertActionStyleCancel handler:nil]];
    [self presentViewController:menu animated:YES completion:nil];
}
- (void)wallpapers {
    UITableViewController *gallery=[[WinterGallery alloc] initWithStyle:UITableViewStyleInsetGrouped];
    [self.navigationController pushViewController:gallery animated:YES];
}
@end

@implementation WinterGallery
- (void)viewDidLoad {
    [super viewDidLoad]; self.title=@"Обои Winter";
    NSBundle *bundle=[NSBundle bundleForClass:self.class];
    self.papers=[NSArray arrayWithContentsOfURL:[bundle URLForResource:@"Wallpapers" withExtension:@"plist"]];
    self.tableView.rowHeight=105;
}
- (NSInteger)tableView:(UITableView *)table numberOfRowsInSection:(NSInteger)section { return self.papers.count; }
- (UITableViewCell *)tableView:(UITableView *)table cellForRowAtIndexPath:(NSIndexPath *)index {
    UITableViewCell *cell=[table dequeueReusableCellWithIdentifier:@"paper"];
    if (!cell) cell=[[UITableViewCell alloc] initWithStyle:UITableViewCellStyleSubtitle reuseIdentifier:@"paper"];
    NSDictionary *paper=self.papers[index.row];
    NSBundle *bundle=[NSBundle bundleForClass:self.class];
    cell.textLabel.text=paper[@"title"];
    cell.detailTextLabel.text=@"Открыть меню сохранения";
    cell.imageView.image=[UIImage imageWithContentsOfFile:[bundle pathForResource:paper[@"file"] ofType:@"png" inDirectory:@"Thumbs"]];
    cell.imageView.layer.cornerRadius=9; cell.imageView.clipsToBounds=YES;
    cell.accessoryType=UITableViewCellAccessoryDisclosureIndicator;
    return cell;
}
- (void)tableView:(UITableView *)table didSelectRowAtIndexPath:(NSIndexPath *)index {
    [table deselectRowAtIndexPath:index animated:YES];
    NSURL *url=[[NSBundle bundleForClass:self.class] URLForResource:self.papers[index.row][@"file"] withExtension:@"jpg" subdirectory:@"Walls"];
    if (!url) return;
    UIActivityViewController *share=[[UIActivityViewController alloc] initWithActivityItems:@[url] applicationActivities:nil];
    share.popoverPresentationController.sourceView=table;
    share.popoverPresentationController.sourceRect=[table rectForRowAtIndexPath:index];
    [self presentViewController:share animated:YES completion:nil];
}
@end
