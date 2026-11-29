// Foreground automatic reposting through TikTok's native publishing interfaces.
typedef signed char BOOL;
typedef unsigned long NSUInteger;
typedef double CGFloat;
typedef struct { CGFloat x,y; } CGPoint;
typedef struct { CGFloat width,height; } CGSize;
typedef struct { CGPoint origin; CGSize size; } CGRect;
typedef struct { NSUInteger location,length; } NSRange;
typedef void *SEL;
typedef void *Method;
typedef void (*IMP)(void);
#define nil ((id)0)
#define YES ((BOOL)1)
#define NO ((BOOL)0)
extern Class objc_getClass(const char *);
extern SEL sel_registerName(const char *);
extern Method class_getInstanceMethod(Class,SEL);
extern IMP method_getImplementation(Method);
extern const char *method_getTypeEncoding(Method);
extern BOOL class_addMethod(Class,SEL,IMP,const char *);
extern IMP class_replaceMethod(Class,SEL,IMP,const char *);
extern char _dispatch_main_q;
extern void dispatch_async(void *,void (^)(void));

__attribute__((objc_root_class)) @interface NSObject
+ (id)alloc; + (id)new; + (Class)class;
- (id)init; - (BOOL)isKindOfClass:(Class)c; - (BOOL)respondsToSelector:(SEL)s;
- (id)valueForKey:(id)k; - (id)description;
@end
@interface NSString:NSObject
+ (id)stringWithUTF8String:(const char *)s;
+ (id)stringWithFormat:(id)f,...;
- (BOOL)isEqualToString:(id)s; - (NSUInteger)length;
- (NSRange)rangeOfString:(id)s;
@end
@interface NSArray:NSObject
+ (id)array; - (NSUInteger)count; - (id)objectAtIndex:(NSUInteger)i;
@end
@interface NSMutableArray:NSArray
+ (id)array; - (void)addObject:(id)x; - (void)removeObjectAtIndex:(NSUInteger)i;
@end
@interface NSDictionary:NSObject
+ (id)dictionaryWithObjectsAndKeys:(id)x,...;
- (id)objectForKey:(id)k;
@end
@interface NSNumber:NSObject
+ (id)numberWithBool:(BOOL)b; - (BOOL)boolValue;
@end
@interface NSUserDefaults:NSObject
+ (id)standardUserDefaults; - (id)objectForKey:(id)k;
- (void)setObject:(id)o forKey:(id)k;
@end
@interface NSData:NSObject @end
@interface NSJSONSerialization:NSObject
+ (id)dataWithJSONObject:(id)o options:(NSUInteger)n error:(id *)e;
@end
@interface NSString(Encoding)
- (id)initWithData:(id)d encoding:(NSUInteger)e;
@end
@interface NSTimer:NSObject
+ (id)scheduledTimerWithTimeInterval:(double)t repeats:(BOOL)r block:(void (^)(id))b;
@end
@interface UIView:NSObject
- (id)initWithFrame:(CGRect)r; - (CGRect)bounds; - (void)setFrame:(CGRect)r;
- (void)addSubview:(id)v; - (id)superview; - (void)setAutoresizingMask:(NSUInteger)m;
@end
@interface UIViewController:NSObject
- (void)loadView; - (id)view; - (void)setView:(id)v;
- (id)presentedViewController;
- (void)presentViewController:(id)v animated:(BOOL)a completion:(void (^)(void))c;
- (void)dismissViewControllerAnimated:(BOOL)a completion:(void (^)(void))c;
@end
@interface UIWindow:UIView
- (id)rootViewController; - (BOOL)isKeyWindow;
@end
@interface UIApplication:NSObject
+ (id)sharedApplication; - (id)windows;
@end
@interface UIButton:UIView
+ (id)buttonWithType:(NSUInteger)t;
- (void)setTitle:(id)s forState:(NSUInteger)n;
- (void)addTarget:(id)t action:(SEL)s forControlEvents:(NSUInteger)n;
@end
@interface WKUserContentController:NSObject
- (void)addScriptMessageHandler:(id)x name:(id)n;
@end
@interface WKWebViewConfiguration:NSObject
- (id)userContentController;
@end
@interface WKWebView:UIView
- (id)initWithFrame:(CGRect)r configuration:(id)c;
- (void)loadHTMLString:(id)h baseURL:(id)u;
- (void)evaluateJavaScript:(id)js completionHandler:(id)h;
@end
@interface WKScriptMessage:NSObject
- (id)body;
@end
static id candidates, controller, button;
static id get(id o,id key) { @try { return [o valueForKey:key]; } @catch(id e) { return nil; } }
static id text(id o) { return o ? [o description] : @""; }
static id cfg(void) { return [[NSUserDefaults standardUserDefaults] objectForKey:@"RPSettings.v1"] ?: [NSDictionary dictionaryWithObjectsAndKeys:@"",@"username",@"",@"sounds",@"",@"message",@"both",@"rule",@"60",@"interval",@"10",@"limit",nil]; }
static id json(id o) { id d=[NSJSONSerialization dataWithJSONObject:o options:0 error:0]; return [[NSString alloc] initWithData:d encoding:4] ?: @"{}"; }
static void capture(id model);
#include "RepostAutomation.inc"
static void capture(id model) {
    id videoID=text(get(model,@"itemID")); if (![videoID length]) return;
    id soundID=text(get(get(model,@"music"),@"musicID"));
    id extras=get(model,@"textExtras"); id username=text([cfg() objectForKey:@"username"]);
    BOOL tag=NO;
    if ([extras respondsToSelector:sel_registerName("count")]) {
        for(NSUInteger i=0;i<[extras count];i++) {
            id x=[extras objectAtIndex:i]; id name=text(get(x,@"userUniqueID"));
            if (![name length]) name=text(get(x,@"userUniqueId"));
            if ([username length] && [name isEqualToString:username]) tag=YES;
        }
    }
    if(running && liveModels)[liveModels setObject:model forKey:videoID];
    for(NSUInteger i=0;i<[candidates count];i++)
        if ([[[candidates objectAtIndex:i] objectForKey:@"id"] isEqualToString:videoID]){[candidates removeObjectAtIndex:i];break;}
    BOOL can=NO;
    if ([model respondsToSelector:sel_registerName("canBeReposted")]) {
        Method m=class_getInstanceMethod(objc_getClass("AWEAwemeModel"),sel_registerName("canBeReposted"));
        can=((BOOL(*)(id,SEL))method_getImplementation(m))(model,sel_registerName("canBeReposted"));
    }
    [candidates addObject:[NSDictionary dictionaryWithObjectsAndKeys:videoID,@"id",soundID,@"sound",[NSNumber numberWithBool:tag],@"tagged",[NSNumber numberWithBool:can],@"repostable",nil]];
    if ([candidates count]>100){[liveModels removeObjectForKey:[[candidates objectAtIndex:0] objectForKey:@"id"]];[candidates removeObjectAtIndex:0];}
}
static void (*originalSetMusic)(id,SEL,id);
static void modelSetMusic(id self,SEL cmd,id music) {
    originalSetMusic(self,cmd,music);
    dispatch_async(&_dispatch_main_q,^{capture(self);});
}
static void (*originalSetExtras)(id,SEL,id);
static void modelSetExtras(id self,SEL cmd,id extras){originalSetExtras(self,cmd,extras);dispatch_async(&_dispatch_main_q,^{capture(self);});}
static NSString *html(void);
@interface RPController:UIViewController { WKWebView *web; }
- (void)open; - (void)refresh;
@end
@implementation RPController
- (void)loadView {
    WKWebViewConfiguration *config=[WKWebViewConfiguration new];
    [[config userContentController] addScriptMessageHandler:self name:@"rp"];
    web=[[WKWebView alloc] initWithFrame:(CGRect){{0,0},{390,800}} configuration:config];
    [self setView:web]; [web loadHTMLString:html() baseURL:nil];
}
- (void)refresh {
    id payload=[NSDictionary dictionaryWithObjectsAndKeys:cfg(),@"settings",candidates,@"candidates",automationState(),@"automation",nil];
    [web evaluateJavaScript:[NSString stringWithFormat:@"window.receive(%@)",json(payload)] completionHandler:nil];
}
- (void)userContentController:(id)c didReceiveScriptMessage:(WKScriptMessage *)msg {
    id body=[msg body]; if (![body isKindOfClass:[NSDictionary class]])return;
    id action=[body objectForKey:@"action"];
    if ([action isEqualToString:@"save"]) {
        id v=[body objectForKey:@"settings"];
        if ([v isKindOfClass:[NSDictionary class]] && !running && !phase) [[NSUserDefaults standardUserDefaults] setObject:v forKey:@"RPSettings.v1"];
    }
    if ([action isEqualToString:@"start"])startEngine(NO);
    if ([action isEqualToString:@"activity"]) {
        startEngine(YES);
        if (running) [self dismissViewControllerAnimated:YES completion:nil];
    }
    if ([action isEqualToString:@"stop"])stopEngine(@"Stopped by you. Outstanding operations will still be verified.");
    if ([action isEqualToString:@"close"]) [self dismissViewControllerAnimated:YES completion:0];
    [self refresh];
}
- (void)upvoteDataControllerDidRefresh:(id)dc error:(id)error {
    dispatch_async(&_dispatch_main_q,^{
        @try { refreshed(dc,error); }
        @catch(id exception) {
            if(dc==activeDC) {
                finish(@"uncertain",@"TikTok changed the repost screen or state during the operation.");
                stopEngine(engineMessage);
            }
        }
    });
}
- (void)upvoteDataController:(id)dc didPublishMyUpvote:(id)upvote error:(id)error {
    dispatch_async(&_dispatch_main_q,^{if(dc==activeDC && phase==2 && error)finish(@"uncertain",@"TikTok reported a publish error. Check manually; no automatic retry.");});
}
- (void)open {
    id app=[UIApplication sharedApplication];id windows=[app windows];id window=nil;
    for(NSUInteger i=0;i<[windows count];i++) { id w=[windows objectAtIndex:i];if([w isKeyWindow])window=w; }
    id root=[window rootViewController];
    while([root presentedViewController])root=[root presentedViewController];
    if(root && root!=self) [root presentViewController:self animated:YES completion:^{[self refresh];}];
}
@end
static void boot(void) {
    candidates=[NSMutableArray array];controller=[RPController new];
    automationBoot();
    Class cls=objc_getClass("AWEAwemeModel");SEL sel=sel_registerName("setMusic:");
    Method m=class_getInstanceMethod(cls,sel);
    if(m) {
        originalSetMusic=(void *)method_getImplementation(m);
        if(!class_addMethod(cls,sel,(IMP)modelSetMusic,method_getTypeEncoding(m)))
            class_replaceMethod(cls,sel,(IMP)modelSetMusic,method_getTypeEncoding(m));
    }
    sel=sel_registerName("setTextExtras:");m=class_getInstanceMethod(cls,sel);
    if(m){originalSetExtras=(void *)method_getImplementation(m);if(!class_addMethod(cls,sel,(IMP)modelSetExtras,method_getTypeEncoding(m)))class_replaceMethod(cls,sel,(IMP)modelSetExtras,method_getTypeEncoding(m));}
    [NSTimer scheduledTimerWithTimeInterval:3 repeats:YES block:^(id timer){
        id windows=[[UIApplication sharedApplication] windows];
        for(NSUInteger i=0;i<[windows count];i++) {
            id w=[windows objectAtIndex:i];if(![w isKeyWindow])continue;
            if(!button) {button=[UIButton buttonWithType:1];[button setTitle:@"RP Settings" forState:0];[button addTarget:controller action:sel_registerName("open") forControlEvents:64];}
            CGRect b=[w bounds];[button setFrame:(CGRect){{b.size.width-116,70},{110,42}}];
            if([button superview]!=w)[w addSubview:button];
        }
    }];
}
__attribute__((constructor)) static void start(void) {dispatch_async(&_dispatch_main_q,^{boot();});}

static NSString *html(void) {
    return @RP_HTML;
}
