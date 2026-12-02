#import <UIKit/UIKit.h>
#import <notify.h>

// Public selectors of the iOS Preferences bundle interface used by PreferenceLoader.
@class PSSpecifier;
@interface PSListController : UIViewController
- (NSArray *)loadSpecifiersFromPlistName:(NSString *)name target:(id)target;
- (void)reloadSpecifiers;
@property(nonatomic,strong) PSSpecifier *specifier;
@property(nonatomic,strong) UITableView *tableView;
- (PSSpecifier *)specifierForID:(NSString *)identifier;
- (NSIndexPath *)indexPathForSpecifier:(PSSpecifier *)specifier;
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
@property(nonatomic,copy) NSString *explicitPage;
@property(nonatomic,copy) NSString *focusKey;
- (NSString *)page;
@end
@interface WHSectionPrefs : WinterHomePrefs
@end
@implementation WHSectionPrefs
- (NSString *)page { return self.explicitPage ?: [self.specifier propertyForKey:@"winterPage"] ?: @"Root"; }
@end

@interface WHSettingSearch : UITableViewController <UISearchResultsUpdating>
@property(nonatomic,strong) UISearchController *search;
@property(nonatomic,copy) NSArray *entries;
@property(nonatomic,copy) NSArray *matches;
@property(nonatomic,weak) WinterHomePrefs *home;
@end

static id readValue(NSString *key) {
    return CFBridgingRelease(CFPreferencesCopyAppValue((__bridge CFStringRef)key,(__bridge CFStringRef)domain));
}
static void saveValue(NSString *key,id value) {
    CFPreferencesSetAppValue((__bridge CFStringRef)key,(__bridge CFPropertyListRef)value,(__bridge CFStringRef)domain);
    CFPreferencesAppSynchronize((__bridge CFStringRef)domain);
}
static NSArray *searchEntries(void) {
    NSBundle *bundle=[NSBundle bundleForClass:WinterHomePrefs.class];
    return [NSArray arrayWithContentsOfURL:[bundle URLForResource:@"Search" withExtension:@"plist"]] ?: @[];
}

@implementation WinterHomePrefs
- (NSString *)page { return @"Root"; }
- (void)viewDidAppear:(BOOL)animated {
    [super viewDidAppear:animated];
    if (!self.focusKey) return;
    PSSpecifier *spec=[self specifierForID:self.focusKey];
    NSIndexPath *index=spec?[self indexPathForSpecifier:spec]:nil;
    if(index){
        [self.tableView scrollToRowAtIndexPath:index atScrollPosition:UITableViewScrollPositionMiddle animated:NO];
        UITableViewCell *cell=[self.tableView cellForRowAtIndexPath:index];
        [cell setHighlighted:YES animated:NO];
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW,NSEC_PER_SEC/2),dispatch_get_main_queue(),^{ [cell setHighlighted:NO animated:YES]; });
    }
    self.focusKey=nil;
}
- (void)searchSettings {
    WHSettingSearch *search=[[WHSettingSearch alloc] initWithStyle:UITableViewStyleInsetGrouped];
    search.home=self; [self.navigationController pushViewController:search animated:YES];
}
- (void)applySettings:(NSDictionary *)values {
    CFPreferencesSetMultiple((__bridge CFDictionaryRef)values,NULL,(__bridge CFStringRef)domain,kCFPreferencesCurrentUser,kCFPreferencesAnyHost);
    CFPreferencesAppSynchronize((__bridge CFStringRef)domain);
    notify_post("dev.winter.home.changed");
    self.winterSpecifiers=nil; [self reloadSpecifiers];
}
- (void)manageProfiles {
    UIViewController *list=[[NSClassFromString(@"WHProfiles") alloc] init];
    [self.navigationController pushViewController:list animated:YES];
}
- (NSArray *)specifiers {
    if (!self.winterSpecifiers) self.winterSpecifiers=[self loadSpecifiersFromPlistName:self.page target:self];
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
            [self applySettings:preset[@"settings"]];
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


@implementation WHSettingSearch
- (void)viewDidLoad {
    [super viewDidLoad]; self.title=@"Поиск настроек";
    self.entries=searchEntries(); self.matches=self.entries;
    self.search=[[UISearchController alloc] initWithSearchResultsController:nil];
    self.search.obscuresBackgroundDuringPresentation=NO; self.search.searchResultsUpdater=self;
    self.search.searchBar.placeholder=@"Название или раздел"; self.definesPresentationContext=YES;
    self.navigationItem.searchController=self.search; self.navigationItem.hidesSearchBarWhenScrolling=NO;
}
- (void)updateSearchResultsForSearchController:(UISearchController *)controller {
    NSString *q=[controller.searchBar.text stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
    NSMutableArray *out=[NSMutableArray array];
    for(NSDictionary *item in self.entries){
        if(!q.length || [item[@"label"] localizedCaseInsensitiveContainsString:q] || [item[@"section"] localizedCaseInsensitiveContainsString:q]) [out addObject:item];
    }
    self.matches=out; [self.tableView reloadData];
}
- (NSInteger)tableView:(UITableView *)v numberOfRowsInSection:(NSInteger)section { return self.matches.count; }
- (UITableViewCell *)tableView:(UITableView *)v cellForRowAtIndexPath:(NSIndexPath *)index {
    UITableViewCell *cell=[v dequeueReusableCellWithIdentifier:@"result"];
    if(!cell) cell=[[UITableViewCell alloc] initWithStyle:UITableViewCellStyleSubtitle reuseIdentifier:@"result"];
    NSDictionary *entry=self.matches[index.row]; cell.textLabel.text=entry[@"label"]; cell.detailTextLabel.text=entry[@"section"];
    cell.accessoryType=UITableViewCellAccessoryDisclosureIndicator;
    return cell;
}
- (void)tableView:(UITableView *)v didSelectRowAtIndexPath:(NSIndexPath *)index {
    NSDictionary *entry=self.matches[index.row]; self.search.active=NO;
    if([entry[@"page"] isEqual:@"General"]){
        self.home.focusKey=entry[@"key"]; [self.navigationController popToViewController:self.home animated:YES]; return;
    }
    WHSectionPrefs *page=[WHSectionPrefs new]; page.explicitPage=entry[@"page"];
    page.focusKey=entry[@"key"]; page.title=entry[@"section"];
    [self.navigationController pushViewController:page animated:YES];
}
@end

@interface WHProfiles : UITableViewController
@property(nonatomic,copy) NSArray *profiles;
@end
@implementation WHProfiles
- (instancetype)init { return [super initWithStyle:UITableViewStyleInsetGrouped]; }
- (void)viewDidLoad {
    [super viewDidLoad]; self.title=@"Мои профили";
    id saved=readValue(@"userProfiles");
    self.profiles=[saved isKindOfClass:NSArray.class]?saved:@[];
    self.navigationItem.rightBarButtonItem=[[UIBarButtonItem alloc] initWithBarButtonSystemItem:UIBarButtonSystemItemAdd target:self action:@selector(createProfile)];
    [self updateList];
}
- (void)updateList {
    [self.tableView reloadData];
    self.navigationItem.rightBarButtonItem.enabled=self.profiles.count<12;
}
- (void)createProfile {
    UIAlertController *a=[UIAlertController alertControllerWithTitle:@"Сохранить текущие настройки" message:nil preferredStyle:UIAlertControllerStyleAlert];
    [a addTextFieldWithConfigurationHandler:^(UITextField *f){ f.placeholder=@"Название профиля"; }];
    __weak UIAlertController *weak=a;
    [a addAction:[UIAlertAction actionWithTitle:@"Сохранить" style:UIAlertActionStyleDefault handler:^(UIAlertAction *action){
        NSString *name=[weak.textFields.firstObject.text stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
        if (!name.length) name=[NSString stringWithFormat:@"Профиль %lu",(unsigned long)self.profiles.count+1];
        NSMutableDictionary *settings=[NSMutableDictionary dictionary];
        for(NSDictionary *entry in searchEntries()){
            NSString *key=entry[@"key"]; settings[key]=readValue(key) ?: entry[@"default"];
        }
        self.profiles=[self.profiles arrayByAddingObject:@{@"name":name,@"values":settings}]; saveValue(@"userProfiles",self.profiles); [self updateList];
    }]];
    [a addAction:[UIAlertAction actionWithTitle:@"Отмена" style:UIAlertActionStyleCancel handler:nil]]; [self presentViewController:a animated:YES completion:nil];
}
- (NSString *)tableView:(UITableView *)v titleForFooterInSection:(NSInteger)section {
    return @"Нажми «+», чтобы сохранить текущие настройки. Нажми профиль, чтобы применить его. Смахни влево, чтобы удалить.";
}
- (NSInteger)tableView:(UITableView *)v numberOfRowsInSection:(NSInteger)section { return self.profiles.count; }
- (UITableViewCell *)tableView:(UITableView *)v cellForRowAtIndexPath:(NSIndexPath *)index {
    UITableViewCell *cell=[v dequeueReusableCellWithIdentifier:@"profile"];
    if(!cell) cell=[[UITableViewCell alloc] initWithStyle:UITableViewCellStyleDefault reuseIdentifier:@"profile"];
    cell.textLabel.text=self.profiles[index.row][@"name"]; return cell;
}
- (void)tableView:(UITableView *)v didSelectRowAtIndexPath:(NSIndexPath *)index {
    [v deselectRowAtIndexPath:index animated:YES];
    NSDictionary *profile=self.profiles[index.row];
    UIAlertController *a=[UIAlertController alertControllerWithTitle:profile[@"name"] message:@"Применить сохранённые настройки?" preferredStyle:UIAlertControllerStyleAlert];
    [a addAction:[UIAlertAction actionWithTitle:@"Применить" style:UIAlertActionStyleDefault handler:^(UIAlertAction *action){
        for (UIViewController *vc in self.navigationController.viewControllers){
            if([vc isKindOfClass:WinterHomePrefs.class]){
                [(WinterHomePrefs *)vc applySettings:profile[@"values"]];
                [self.navigationController popToViewController:vc animated:YES]; break;
            }
        }
    }]];
    [a addAction:[UIAlertAction actionWithTitle:@"Отмена" style:UIAlertActionStyleCancel handler:nil]]; [self presentViewController:a animated:YES completion:nil];
}
- (void)tableView:(UITableView *)v commitEditingStyle:(UITableViewCellEditingStyle)style forRowAtIndexPath:(NSIndexPath *)index {
    if(style!=UITableViewCellEditingStyleDelete) return;
    NSMutableArray *items=[self.profiles mutableCopy]; [items removeObjectAtIndex:index.row];
    self.profiles=items; saveValue(@"userProfiles",items); [self updateList];
}
@end
