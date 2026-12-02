#import <UIKit/UIKit.h>

NSInteger WHOption(NSString *key, NSInteger fallback, NSInteger maximum);
BOOL WHEnabled(void);
UIColor *WHColor(NSInteger column);
id WHRead(NSString *key);
void WHWrite(NSString *key, id value);
void WHApplyDockGesture(UIView *view);
void WHApplyLockLine(UIView *view);
