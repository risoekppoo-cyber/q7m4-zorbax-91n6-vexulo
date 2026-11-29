// Included after the SDK-free UIKit/Foundation declarations in RepostSettings.m.
// All publishing uses the host app's own authenticated publisher.
#include "RPPolicy.h"
@interface NSString (RPStrings)
- (id)lowercaseString; - (id)componentsSeparatedByString:(id)s;
- (id)stringByTrimmingCharactersInSet:(id)s; - (id)substringFromIndex:(NSUInteger)n;
- (id)substringWithRange:(NSRange)r; - (unsigned short)characterAtIndex:(NSUInteger)i;
- (long long)longLongValue; - (double)doubleValue;
@end
@interface NSCharacterSet:NSObject
+ (id)whitespaceAndNewlineCharacterSet;
@end
@interface NSMutableDictionary:NSDictionary
+ (id)dictionary; - (void)setObject:(id)o forKey:(id)k; - (void)removeObjectForKey:(id)k; - (void)removeAllObjects;
@end
@interface NSObject (RPHost)
- (id)copy; - (id)mutableCopy; - (void)setValue:(id)v forKey:(id)k;
+ (id)shared; + (id)sharedService;
- (id)getUpvoteDataControllerWithAwemeId:(id)i;
- (id)publishModelWithAwemeModel:(id)m; - (void)publishWithModel:(id)m;
- (void)addObserver:(id)o; - (void)removeObserver:(id)o;
- (void)refreshWithInsertId:(id)i completion:(id)c;
- (BOOL)haveMyVideoRepost; - (BOOL)hadRequestedData; - (BOOL)publishRequesting;
- (BOOL)canBeReposted; - (id)findMyUpvote;
- (void)addTextWithPublishModel:(id)m;
- (void)setNotePayload:(id)p; - (void)setText:(id)s; - (void)setTextExtras:(id)e;
- (void)setUpvote:(id)u; - (void)setUpvoteType:(NSUInteger)t; - (void)setAwemeModel:(id)m;
- (long)applicationState;
- (id)subviews; - (BOOL)isHidden; - (CGFloat)alpha;
- (id)text; - (id)accessibilityLabel; - (id)accessibilityIdentifier;
- (id)childViewControllers; - (id)navigationController;
- (id)visibleViewController; - (id)selectedViewController;
- (id)popToViewController:(id)c animated:(BOOL)a;
- (id)visibleCells; - (id)indexPathForCell:(id)c; - (id)delegate;
- (void)collectionView:(id)v didSelectItemAtIndexPath:(id)p;
- (void)tableView:(id)v didSelectRowAtIndexPath:(id)p;
- (CGPoint)contentOffset; - (CGSize)contentSize;
- (void)setContentOffset:(CGPoint)p animated:(BOOL)a;
- (long)row; - (long)item; - (long)section;
@end
@interface NSDate:NSObject
+ (double)timeIntervalSinceReferenceDate;
@end
extern const char *class_getName(Class c);
extern Class object_getClass(id o);
static id liveModels, ledger, activitySeen;
static BOOL running=NO, activityMode=NO;
static id sessionSettings, engineMessage=@"Stopped", activeDC, activeVideo, activeAccount;
static id scanVideo;
static void resetMacro(void);
static void completeMacroRow(void);
static void submitAfterRefresh(void);
static NSUInteger sentCount=0, successCount=0;
static BOOL noteOnly=NO;
static id pendingNoteModel;
static int phase=0; // 0 idle, 1 refreshing state, 2 publishing, 3 verifying
static double phaseTime=0, nextWork=0;
static BOOL scanOpened=NO;
static id stringValue(id o) {return [o isKindOfClass:[NSString class]]?o:@"";}
static double now(void) {return [NSDate timeIntervalSinceReferenceDate];}
static BOOL truth(id o) {return [o respondsToSelector:sel_registerName("boolValue")] && [o boolValue];}
static id trim(id o) {return [stringValue(o) stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]];}
static BOOL contains(id s,id part) {return [s rangeOfString:part].location!=(NSUInteger)-1;}
static id className(id o) {return o?[NSString stringWithUTF8String:class_getName(object_getClass(o))]:@"";}
static BOOL has(id o,const char *s) {return o && [o respondsToSelector:sel_registerName(s)];}
static BOOL allDigits(id s) {
    if(![s length])return NO;
    for(NSUInteger i=0;i<[s length];i++){unsigned short c=[s characterAtIndex:i];if(c<'0'||c>'9')return NO;}
    return YES;
}
static id soundIDFromLine(id line) {
    line=trim(line);if(allDigits(line))return line;
    // Full /music/ URLs only; do not accidentally match a number in a short URL.
    if(!contains(line,@"/music/"))return @"";
    id parts=[line componentsSeparatedByString:@"?"];line=[parts objectAtIndex:0];
    parts=[line componentsSeparatedByString:@"#"];line=[parts objectAtIndex:0];
    parts=[line componentsSeparatedByString:@"/"];id tail=@"";
    for(NSUInteger i=0;i<[parts count];i++)if([[parts objectAtIndex:i] length])tail=[parts objectAtIndex:i];
    NSUInteger end=[tail length],start=end;
    while(start){unsigned short c=[tail characterAtIndex:start-1];if(c<'0'||c>'9')break;start--;}
    return end-start>=10?[tail substringWithRange:(NSRange){start,end-start}]:@"";
}
static BOOL soundMatches(id sound,id settings) {
    if(![sound length])return NO;
    id lines=[stringValue([settings objectForKey:@"sounds"]) componentsSeparatedByString:@"\n"];
    for(NSUInteger i=0;i<[lines count];i++)if([sound isEqualToString:soundIDFromLine([lines objectAtIndex:i])])return YES;
    return NO;
}
static BOOL taggedModel(id model,id settings) {
    id username=[[trim([settings objectForKey:@"username"]) lowercaseString] copy];
    if(![username length])return NO;
    id extras=get(model,@"textExtras");
    if(![extras isKindOfClass:[NSArray class]])return NO;
    for(NSUInteger i=0;i<[extras count];i++) {
        id extra=[extras objectAtIndex:i];
        id n=stringValue(get(extra,@"userUniqueID"));if(![n length])n=stringValue(get(extra,@"userUniqueId"));
        if([[n lowercaseString] isEqualToString:username])return YES;
    }
    return NO;
}
static BOOL matchesModel(id model,id settings) {
    BOOL noticeTag=activityMode && scanOpened && [text(get(model,@"itemID")) isEqualToString:scanVideo];
    BOOL tag=taggedModel(model,settings)||noticeTag,sound=soundMatches(text(get(get(model,@"music"),@"musicID")),settings);
    id rule=[settings objectForKey:@"rule"];
    return [rule isEqualToString:@"both"]?(tag&&sound):[rule isEqualToString:@"tag"]?tag:[rule isEqualToString:@"sound"]?sound:NO;
}
static id accountIdentity(id dc) {
    // Resolve through the same user service the repost controller uses.
    id service=get(dc,@"userService"),user=get(service,@"currentUser");
    if(!user)user=get(service,@"currentLoginUser");
    id uid=text(get(user,@"userID") ?: get(user,@"uid"));
    return allDigits(uid)?uid:@"";
}
static id ledgerKey(id account,id video) {return [NSString stringWithFormat:@"%@:%@",account,video];}
static void remember(id account,id video,id status,id detail) {
    if(![account length]||![video length])return;
    [ledger setObject:[NSDictionary dictionaryWithObjectsAndKeys:status,@"status",detail?:@"",@"detail",nil] forKey:ledgerKey(account,video)];
    [[NSUserDefaults standardUserDefaults] setObject:ledger forKey:@"RPAutomation.ledger.v1"];
}
static void detach(void) {
    if(has(activeDC,"removeObserver:"))[activeDC removeObserver:controller];
    activeDC=nil;activeVideo=nil;activeAccount=nil;pendingNoteModel=nil;noteOnly=NO;phase=0;
}
static void finish(id status,id detail) {
    if(!([status isEqualToString:@"skipped"] && [ledger objectForKey:ledgerKey(activeAccount,activeVideo)]))remember(activeAccount,activeVideo,status,detail);
    engineMessage=detail;
    if([status isEqualToString:@"confirmed"])successCount++;
    if(activeVideo)[liveModels removeObjectForKey:activeVideo];
    detach();
    if(activityMode)completeMacroRow();
    nextWork=now()+[stringValue([sessionSettings objectForKey:@"interval"]) doubleValue];
}
static void stopEngine(id reason) {
    running=NO;engineMessage=reason;
    // Keep an outstanding publication observable. Stop prevents any next submission.
    if(phase==1)detach();
    scanOpened=NO;scanVideo=nil;
    resetMacro();
}
static BOOL configured(id s) {
    id rule=[s objectForKey:@"rule"];
    if(![rule isEqualToString:@"both"]&&![rule isEqualToString:@"tag"]&&![rule isEqualToString:@"sound"])return NO;
    long long interval=[stringValue([s objectForKey:@"interval"]) longLongValue],limit=[stringValue([s objectForKey:@"limit"]) longLongValue];
    if(interval<30||interval>3600||limit<1||limit>100)return NO;
    if(![trim([s objectForKey:@"username"]) length])return NO;
    if([rule isEqualToString:@"tag"])return YES;
    id lines=[stringValue([s objectForKey:@"sounds"]) componentsSeparatedByString:@"\n"];
    for(NSUInteger i=0;i<[lines count];i++)if([soundIDFromLine([lines objectAtIndex:i]) length])return YES;
    return NO;
}
static id keyWindow(void) {
    id windows=[[UIApplication sharedApplication] windows];
    for(NSUInteger i=0;i<[windows count];i++){id w=[windows objectAtIndex:i];if([w isKeyWindow])return w;}
    return nil;
}
static id currentRoot(void) { return [keyWindow() rootViewController]; }
static id frontVC(id vc) {
    for(int i=0;vc&&i<20;i++){
        id next=nil;
        if([vc presentedViewController])next=[vc presentedViewController];
        if(!next && has(vc,"visibleViewController"))next=[vc visibleViewController];
        if(!next && has(vc,"selectedViewController"))next=[vc selectedViewController];
        if(!next||next==vc)break;vc=next;
    }return vc;
}
#include "RepostMacro.inc"
static void completeMacroRow(void) { if(running)macroStage=5; }
static BOOL submitNativeNote(id dataController,id model,id repost,id note) {
    id publish=[objc_getClass("TTKUpvoteDataControllerPublishModel") new];
    id payload=[objc_getClass("TTKRepostNotePayloadModel") new];
    if (!repost || !has(dataController,"addTextWithPublishModel:") ||
        !has(publish,"setAwemeModel:") || !has(publish,"setNotePayload:") || !has(payload,"setText:"))
        return NO;
    [payload setText:note];
    [payload setTextExtras:[NSArray array]];
    [publish setAwemeModel:model];
    [publish setUpvote:repost];
    [publish setNotePayload:payload];
    [dataController addTextWithPublishModel:publish];
    return YES;
}
static void startEngine(BOOL activity) {
    if(phase){engineMessage=@"Wait for the outstanding operation to finish before starting again.";return;}
    id s=cfg();if(!configured(s)){engineMessage=@"Save a username, valid sound IDs, matching rule, interval and limit first.";return;}
    sessionSettings=[s copy];activityMode=activity;sentCount=0;successCount=0;
    resetMacro();
    activitySeen=[NSMutableDictionary dictionary];
    scanOpened=NO;
    scanVideo=nil;
    running=YES;
    nextWork=now();
    macroDeadline=0;
    engineMessage=activity?@"Ready to scan Activity after settings closes.":@"Automatic reposting started for newly loaded videos. Close settings to continue.";
    // Existing preview entries do not get published merely by pressing Start.
    [liveModels removeAllObjects];
}
static BOOL settingsVisible(void) {
    id view=[controller viewIfLoaded];
    return [view window] && ![controller isBeingDismissed];
}
static void submitAfterRefresh(void) {
    if(!running||!activeDC||!activeVideo){detach();return;}
    if([[UIApplication sharedApplication] applicationState]!=0 || settingsVisible()){
        stopEngine(@"Submission paused. Return to TikTok and start again.");
        return;
    }
    id account=accountIdentity(activeDC);id service=get(activeDC,@"userService"),user=get(service,@"currentUser");
    if(!user)user=get(service,@"currentLoginUser");
    id username=[stringValue(get(user,@"uniqueID")) lowercaseString];
    if(![username length])username=[stringValue(get(user,@"uniqueId")) lowercaseString];
    if(![account length]||![username isEqualToString:[stringValue([sessionSettings objectForKey:@"username"]) lowercaseString]]){stopEngine(@"Cannot verify that the signed-in account matches your configured username.");detach();return;}
    activeAccount=account;
    if([ledger objectForKey:ledgerKey(account,activeVideo)]){finish(@"skipped",@"Previously attempted or confirmed; not submitting again.");return;}
    id model=activityMode?playedModel:[liveModels objectForKey:activeVideo];
    if(!model||!matchesModel(model,sessionSettings)){
        detach();
        if(activityMode)skipMacroRow(@"The selected video no longer matches the session rules.");
        return;
    }
    BOOL reposted=[activeDC haveMyVideoRepost];id mine=[activeDC findMyUpvote];id message=trim([sessionSettings objectForKey:@"message"]);
    enum RPDecision decision=rp_decide(running,sentCount>=[stringValue([sessionSettings objectForKey:@"limit"]) longLongValue],matchesModel(model,sessionSettings),0,reposted,has(model,"canBeReposted")&&[model canBeReposted],[message length]>0,[stringValue(get(mine,@"text")) length]>0);
    if(decision==RP_WAIT){detach();return;}
    if(decision==RP_SKIP){finish(@"skipped",reposted?@"Already reposted; existing note preserved.":@"TikTok reports that this video cannot be reposted.");return;}
    if(activityMode) {
        if (decision==RP_REPOST && (!hittable(get(macroRepostView,@"upvoteButton")) ||
            !has(macroRepostView,"upvoted") || [macroRepostView upvoted] ||
            !truth(get(get(macroRepostView,@"upvoteButton"),@"enabled")) ||
            !has(macroRepostView,"p_upvoteClicked"))) {
            finish(@"skipped",@"The Repost button changed or became unavailable.");
            return;
        }
        if (decision==RP_ADD_NOTE && (!mine || truth(get(mine,@"isFake")))) {
            finish(@"skipped",@"Could not verify the existing repost before adding its note.");
            return;
        }
        noteOnly=decision==RP_ADD_NOTE;
        pendingNoteModel=model;
        remember(account,activeVideo,@"pending",noteOnly?@"Adding note to existing repost":@"Tapped TikTok’s Repost control");
        sentCount++;
        phase=2;
        phaseTime=now();
        engineMessage=noteOnly?@"Adding a note to the existing repost.":@"Tapped Repost. Waiting for TikTok to confirm.";
        if (noteOnly) {
            if (!submitNativeNote(activeDC,model,mine,message)) finish(@"uncertain",@"The note interface is unavailable.");
        } else {
            [macroRepostView p_upvoteClicked];
        }
        return;
    }
    id publisher=[objc_getClass("TTKRepostPublisher") shared];
    if(!has(publisher,"publishModelWithAwemeModel:")||!has(publisher,"publishWithModel:")){stopEngine(@"Native repost publisher is unavailable.");detach();return;}
    id publish=[publisher publishModelWithAwemeModel:model];
    if(![publish isKindOfClass:objc_getClass("TTKUpvoteDataControllerPublishModel")]||!has(publish,"setNotePayload:")||!get(publish,@"upvote")){stopEngine(@"Unsupported publish model; no repost was submitted.");detach();return;}
    if([message length]){id payload=[objc_getClass("TTKRepostNotePayloadModel") new];if(!has(payload,"setText:")){stopEngine(@"Native note payload is unavailable.");detach();return;}[payload setText:message];[payload setTextExtras:[NSArray array]];[publish setNotePayload:payload];}
    if(reposted){if(!mine||!has(activeDC,"addTextWithPublishModel:")){finish(@"skipped",@"Cannot safely add a note to the existing repost.");return;}[publish setUpvote:mine];[publish setUpvoteType:0];}
    // Persist before dispatch: a crash or timeout must never cause a duplicate retry.
    remember(account,activeVideo,@"pending",reposted?@"Adding note to existing repost":@"Submitting repost");
    sentCount++;phase=2;phaseTime=now();engineMessage=@"Submitted to TikTok; waiting for server verification.";
    if(reposted)[activeDC addTextWithPublishModel:publish];else [publisher publishWithModel:publish];
}
static void refreshed(id dc,id error) {
    if(dc!=activeDC)return;
    if(phase==1){if(error){finish(@"skipped",@"Could not fetch current repost state.");}else submitAfterRefresh();return;}
    if(phase!=3)return;
    if(![accountIdentity(dc) isEqualToString:activeAccount]){finish(@"uncertain",@"Account changed during verification. Check manually.");running=NO;return;}
    if(error){finish(@"uncertain",@"Server verification failed. Check this repost manually; it will not be retried.");return;}
    id mine=[dc findMyUpvote];BOOL remote=mine && !truth(get(mine,@"isFake")) && [dc haveMyVideoRepost];
    id wanted=trim([sessionSettings objectForKey:@"message"]);
    id existing=stringValue(get(mine,@"text"));
    if(remote&&(![wanted length]||[existing isEqualToString:wanted])) {
        finish(@"confirmed",[wanted length]?@"TikTok confirmed the repost and note.":@"TikTok confirmed the repost.");
        return;
    }
    if(activityMode && remote && !noteOnly && ![existing length] && [wanted length] &&
        running && [[UIApplication sharedApplication] applicationState]==0 && !settingsVisible()) {
        noteOnly=YES;
        phase=2;
        phaseTime=now();
        engineMessage=@"Repost confirmed. Adding the requested note.";
        if(!submitNativeNote(dc,pendingNoteModel,mine,wanted))finish(@"uncertain",@"Repost confirmed. TikTok's note interface was unavailable.");
        return;
    }
    finish(@"uncertain",remote?@"Repost confirmed. The requested note was not confirmed.":@"TikTok did not confirm the repost. Check the video manually.");
}
static void engineTick(void) {
    @try {
        if(!running&&!phase)return;
        if([[UIApplication sharedApplication] applicationState]!=0)return;
        if(phase && now()-phaseTime>60){finish(@"uncertain",@"Timed out. Check the repost manually; no automatic retry.");running=NO;return;}
        if(phase==2&&now()-phaseTime>=8 && !truth(get(activeDC,@"publishRequesting"))){
            phase=3;phaseTime=now();[activeDC refreshWithInsertId:nil completion:nil];return;
        }
        if(phase)return;
        if(!running)return;
        if(settingsVisible())return;
        if(sentCount>=[stringValue([sessionSettings objectForKey:@"limit"]) longLongValue]){
            if(activityMode && (macroStage==5 || macroStage==6)){activityStep();return;}
            stopEngine([NSString stringWithFormat:@"Session limit reached. %@ confirmed.",[NSString stringWithFormat:@"%lu",successCount]]);return;
        }
        if(activityMode){
            if(!macroDeadline)macroDeadline=now()+12;
            activityStep();
            return;
        }
        if(now()<nextWork)return;
        for(NSUInteger i=0;i<[candidates count];i++){
            id summary=[candidates objectAtIndex:i];id video=[summary objectForKey:@"id"],model=[liveModels objectForKey:video];
            if(!model||!matchesModel(model,sessionSettings))continue;
            if(activityMode&&(!scanOpened||![video isEqualToString:scanVideo]))continue;
            id dc=[[objc_getClass("TTKUpvoteService") sharedService] getUpvoteDataControllerWithAwemeId:video];
            if(!has(dc,"refreshWithInsertId:completion:")||!has(dc,"addObserver:")||!has(dc,"haveMyVideoRepost")||!has(dc,"findMyUpvote")){stopEngine(@"Repost state controller unavailable.");return;}
            id account=accountIdentity(dc);
            if([account length]&&[ledger objectForKey:ledgerKey(account,video)]){[liveModels removeObjectForKey:video];continue;}
            activeVideo=video;activeDC=dc;phase=1;phaseTime=now();engineMessage=@"Checking the current repost state with TikTok.";
            [dc addObserver:controller];[dc refreshWithInsertId:nil completion:nil];return;
        }
    } @catch(id exception){stopEngine(@"Native interface error. Automation stopped; check any outstanding repost manually.");if(phase)finish(@"uncertain",engineMessage);}
}
static id automationState(void) {
    return [NSDictionary dictionaryWithObjectsAndKeys:[NSNumber numberWithBool:running],@"running",[NSNumber numberWithBool:phase!=0],@"busy",engineMessage,@"message",[NSString stringWithFormat:@"%lu",(unsigned long)sentCount],@"submitted",[NSString stringWithFormat:@"%lu",(unsigned long)successCount],@"confirmed",ledger,@"history",nil];
}
static void (*originalFeedPlay)(id,SEL,id);
static void feedPlay(id self,SEL cmd,id model) {
    originalFeedPlay(self,cmd,model);
    dispatch_async(&_dispatch_main_q,^{
        if(running && activityMode && macroStage==2 && [text(get(model,@"itemID")) isEqualToString:rowVideo])
            playedModel=model;
        capture(model);
    });
}
static void automationBoot(void) {
    liveModels=[NSMutableDictionary dictionary];activitySeen=[NSMutableDictionary dictionary];
    id stored=[[NSUserDefaults standardUserDefaults] objectForKey:@"RPAutomation.ledger.v1"];
    ledger=[stored isKindOfClass:[NSDictionary class]]?[stored mutableCopy]:[NSMutableDictionary dictionary];
    Class cls=objc_getClass("TTKNoticeAwemePreCacheManager");SEL s=sel_registerName("feedWillPlayAweme:");Method m=class_getInstanceMethod(cls,s);
    if(m){originalFeedPlay=(void *)method_getImplementation(m);class_replaceMethod(cls,s,(IMP)feedPlay,method_getTypeEncoding(m));}
    [NSTimer scheduledTimerWithTimeInterval:1 repeats:YES block:^(id timer){engineTick();}];
}
