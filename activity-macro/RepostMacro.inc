// Follow the visible Activity -> video -> Share -> Repost flow.
@interface NSObject (RPMacroUI)
- (id)nextResponder;
- (id)window;
- (id)superview;
- (CGRect)convertRect:(CGRect)r toView:(id)v;
- (id)hitTest:(CGPoint)p withEvent:(id)e;
- (id)allTargets;
- (id)allObjects;
- (id)actionsForTarget:(id)t forControlEvent:(NSUInteger)e;
- (BOOL)isEnabled;
- (BOOL)accessibilityActivate;
- (void)sendActionsForControlEvents:(NSUInteger)events;
- (id)topViewController;
- (id)viewIfLoaded;
- (id)presentingViewController;
- (BOOL)isBeingDismissed;
- (void)onShareButtonClicked;
- (void)p_upvoteClicked;
- (BOOL)upvoted;
- (id)parseAwemeIDFromNotice:(id)n;
+ (id)sharedInstance;
- (void)didSelectCellAtIndex:(long)i;
- (void)clickRightPicture;
@end

static id sourceList, sourceNav, sourceTop, openingFront, shareFront;
static id rowVideo, playedModel, macroRepostView;
static __weak id openedCell;
static BOOL triedThumbnail;
static int macroStage;
static double macroDeadline, macroReadyAt;
static NSUInteger rowsOpened, rowsSkipped;

static BOOL inside(id view, id ancestor) {
    for (int i=0; view && i<80; i++, view=[view superview])
        if (view==ancestor) return YES;
    return NO;
}

static BOOL visibleView(id view) {
    id window=[view window];
    if (!window) return NO;
    for (id parent=view; parent; parent=[parent superview])
        if ([parent isHidden] || [parent alpha]<0.05) return NO;
    CGRect frame=[view convertRect:[view bounds] toView:window];
    CGRect screen=[window bounds];
    return frame.size.width>0 && frame.size.height>0 &&
        frame.origin.x<screen.origin.x+screen.size.width &&
        frame.origin.y<screen.origin.y+screen.size.height &&
        frame.origin.x+frame.size.width>screen.origin.x &&
        frame.origin.y+frame.size.height>screen.origin.y;
}

static BOOL hittable(id view) {
    if (!visibleView(view)) return NO;
    id window=[view window];
    CGRect frame=[view convertRect:[view bounds] toView:window];
    CGPoint center={frame.origin.x+frame.size.width/2,frame.origin.y+frame.size.height/2};
    return inside([window hitTest:center withEvent:nil],view);
}

static id viewOwner(id view) {
    Class cls=objc_getClass("UIViewController");
    for (int i=0; view && i<80; i++,view=[view nextResponder])
        if ([view isKindOfClass:cls]) return view;
    return nil;
}

static id cellText(id view, int depth) {
    if (!view || depth>8 || [view isHidden] || [view alpha]<0.05) return @"";
    id label=stringValue([view accessibilityLabel]);
    id plain=stringValue(get(view,@"text"));
    id attributed=stringValue(get(get(view,@"attributedText"),@"string"));
    id result=[NSString stringWithFormat:@"%@ %@ %@",label,plain,attributed];
    id children=[view subviews];
    for (NSUInteger i=0;i<[children count];i++) {
        id part=cellText([children objectAtIndex:i],depth+1);
        if ([trim(part) length]) result=[NSString stringWithFormat:@"%@ %@",result,part];
    }
    return result;
}

static id noticeForCell(id cell) {
    id notice=get(cell,@"noticeModel") ?: get(cell,@"mNoticeModel");
    return notice ?: get(cell,@"templateModel");
}

static BOOL isMention(id cell) {
    if (!noticeForCell(cell)) return NO;
    id label=[cellText(cell,0) lowercaseString];
    return contains(label,@"mentioned you") || contains(label,@"tagged you") ||
        contains(label,@"\u63d0\u5230\u4e86\u4f60") || contains(label,@"@\u4e86\u4f60");
}

static id videoForNotice(id notice) {
    id manager=[objc_getClass("TTKNoticeAwemePreCacheManager") sharedInstance];
    id video=has(manager,"parseAwemeIDFromNotice:")?text([manager parseAwemeIDFromNotice:notice]):@"";
    if (!allDigits(video)) {
        id model=get(notice,@"aweme") ?: get(get(notice,@"extraData"),@"aweme");
        video=text(get(model,@"itemID"));
    }
    return allDigits(video)?video:nil;
}

static id currentVideoModel(id vc) {
    if (!vc) return nil;
    id context=get(vc,@"currentAwemeContext");
    id model=get(vc,@"currentAweme") ?: get(context,@"aweme") ?: get(context,@"awemeModel");
    return [model isKindOfClass:objc_getClass("AWEAwemeModel")]?model:nil;
}

static BOOL isCollection(id view) {
    return [view isKindOfClass:objc_getClass("UICollectionView")];
}

static void findActivity(id view, int depth, id __strong *best, int *bestScore) {
    if (!view || depth>22 || [view isHidden] || [view alpha]<0.05) return;
    if ((isCollection(view) || [view isKindOfClass:objc_getClass("UITableView")]) && hittable(view)) {
        int score=0;
        id cells=[view visibleCells];
        for (NSUInteger i=0;i<[cells count];i++) {
            id cell=[cells objectAtIndex:i];
            if (noticeForCell(cell)) score+=2;
            if (isMention(cell)) score+=12;
        }
        id name=className(viewOwner(view));
        if (contains(name,@"NoticeSubList") || contains(name,@"ClassifiedNotice")) score+=3;
        if (score>*bestScore) { *best=view; *bestScore=score; }
    }
    id children=[view subviews];
    for (NSUInteger i=0;i<[children count];i++)
        findActivity([children objectAtIndex:i],depth+1,best,bestScore);
}

static id shareControl(id view, int depth, id __strong *target) {
    if (!view || depth>25 || [view isHidden] || [view alpha]<0.05) return nil;
    if ([view isKindOfClass:objc_getClass("UIControl")] && [view isEnabled]) {
        id targets=[[view allTargets] allObjects];
        for (NSUInteger i=0;i<[targets count];i++) {
            id candidate=[targets objectAtIndex:i];
            if (![candidate isKindOfClass:objc_getClass("AWEPlayInteractionShareElement")]) continue;
            id actions=[view actionsForTarget:candidate forControlEvent:64];
            for (NSUInteger j=0;j<[actions count];j++) {
                if ([[actions objectAtIndex:j] isEqualToString:@"onShareButtonClicked"] && hittable(view)) {
                    *target=candidate;
                    return view;
                }
            }
        }
        id name=[trim([view accessibilityLabel]) lowercaseString];
        if (([name isEqualToString:@"share"] || [name isEqualToString:@"\u5206\u4eab"]) && hittable(view))
            return view;
    }
    id children=[view subviews];
    for (NSUInteger i=0;i<[children count];i++) {
        id found=shareControl([children objectAtIndex:i],depth+1,target);
        if (found) return found;
    }
    return nil;
}

static id repostControl(id view, int depth) {
    if (!view || depth>24 || [view isHidden] || [view alpha]<0.05) return nil;
    Class cls=objc_getClass("TTKUpvoteCollectionCellView");
    if (cls && [view isKindOfClass:cls] && hittable(get(view,@"upvoteButton"))) return view;
    id children=[view subviews];
    for (NSUInteger i=0;i<[children count];i++) {
        id found=repostControl([children objectAtIndex:i],depth+1);
        if (found) return found;
    }
    return nil;
}

static void resetMacro(void) {
    sourceList=nil;
    sourceNav=nil;
    sourceTop=nil;
    openingFront=nil;
    shareFront=nil;
    rowVideo=nil;
    playedModel=nil;
    macroRepostView=nil;
    openedCell=nil;
    triedThumbnail=NO;
    macroStage=0;
    rowsOpened=0;
    rowsSkipped=0;
}

static void returnToActivity(void) {
    id front=frontVC(currentRoot());
    if (!hittable(sourceList)) {
        if (shareFront && front==shareFront && [shareFront presentingViewController]) {
            [shareFront dismissViewControllerAnimated:YES completion:nil];
            shareFront=nil;
            return;
        }
        if (sourceNav && sourceTop && [sourceNav topViewController]!=sourceTop) {
            [sourceNav popToViewController:sourceTop animated:YES];
            macroStage=6;
            macroDeadline=now()+5;
            return;
        }
        if (openingFront && front==openingFront && [openingFront presentingViewController]) {
            [openingFront dismissViewControllerAnimated:YES completion:nil];
            openingFront=nil;
            macroStage=6;
            macroDeadline=now()+5;
            return;
        }
        stopEngine(@"The video closed the original Activity view. Return to Mentions to resume.");
        return;
    }
    rowVideo=nil;
    playedModel=nil;
    macroRepostView=nil;
    openingFront=nil;
    shareFront=nil;
    scanOpened=NO;
    macroStage=1;
    macroReadyAt=now()+1.5;
}

static void skipMacroRow(id detail) {
    rowsSkipped++;
    engineMessage=detail;
    macroStage=5;
}

static void activityStep(void) {
    double time=now();
    id front=frontVC(currentRoot());
    id window=keyWindow();
    if (macroStage==0) {
        int score=0;
        findActivity(window,0,&sourceList,&score);
        if (!sourceList) {
            if (time>=macroDeadline) stopEngine(@"Could not find visible TikTok notification rows. Open Inbox → Activity → Mentions and start there.");
            return;
        }
        id owner=viewOwner(sourceList);
        sourceNav=[owner navigationController] ?: [front navigationController];
        sourceTop=[sourceNav topViewController];
        macroStage=1;
        engineMessage=@"Found Activity. Looking for mention rows.";
    }
    if (macroStage==5) { returnToActivity(); return; }
    if (macroStage==6) {
        if (hittable(sourceList)) returnToActivity();
        else if (time>=macroDeadline) stopEngine(@"Could not return to the original Mentions list.");
        return;
    }
    if (macroStage==2) {
        if (!openingFront && !hittable(sourceList) && front!=controller) openingFront=front;
        if (!playedModel && openingFront) {
            id displayed=currentVideoModel(openingFront);
            if ([text(get(displayed,@"itemID")) isEqualToString:rowVideo]) playedModel=displayed;
        }
        if (playedModel && !hittable(sourceList) && time>=macroReadyAt) {
            if (!matchesModel(playedModel,sessionSettings)) { skipMacroRow(@"Skipped a mention because its sound did not match."); return; }
            id target=nil;
            id control=shareControl(window,0,&target);
            if (control) {
                BOOL opened=YES;
                if (target) [target onShareButtonClicked];
                else {
                    opened=[control accessibilityActivate];
                    if (!opened && [[[control allTargets] allObjects] count]) {
                        [control sendActionsForControlEvents:64];
                        opened=YES;
                    }
                }
                if (opened) {
                    macroStage=3;
                    macroDeadline=time+10;
                    engineMessage=@"Opened Share. Looking for TikTok's Repost button.";
                    return;
                }
            }
        }
        if (!triedThumbnail && time>=macroReadyAt+3 && hittable(sourceList)) {
            triedThumbnail=YES;
            id cell=openedCell;
            if (hittable(get(cell,@"videoCoverView")) && has(cell,"clickRightPicture") &&
                [videoForNotice(noticeForCell(cell)) isEqualToString:rowVideo])
                [cell clickRightPicture];
        }
        if (time>=macroDeadline) skipMacroRow(playedModel?@"Could not reach Share on this video.":@"Could not verify playback of the video linked to this mention.");
        return;
    }
    if (macroStage==3) {
        id control=repostControl(window,0);
        id dc=get(control,@"dataController");
        id video=text(get(dc,@"awemeId"));
        if (front!=openingFront && [front presentingViewController]) shareFront=front;
        if (control && [video isEqualToString:rowVideo] &&
            has(dc,"addObserver:") && has(dc,"refreshWithInsertId:completion:") &&
            has(dc,"haveMyVideoRepost") && has(dc,"findMyUpvote")) {
            if (time<nextWork) return;
            id account=accountIdentity(dc);
            if ([account length] && [ledger objectForKey:ledgerKey(account,rowVideo)]) {
                skipMacroRow(@"Skipped a video already handled by this account.");
                return;
            }
            macroRepostView=control;
            activeDC=dc;
            activeVideo=rowVideo;
            phase=1;
            phaseTime=time;
            [dc addObserver:controller];
            engineMessage=@"Checking the Repost button and existing note.";
            if (truth(get(dc,@"hadRequestedData")) && !truth(get(dc,@"publishRequesting")) &&
                [control upvoted]==[dc haveMyVideoRepost]) submitAfterRefresh();
            else [dc refreshWithInsertId:nil completion:nil];
            return;
        }
        if (time>=macroDeadline) skipMacroRow(@"Share opened, but TikTok did not show a Repost control for this video.");
        return;
    }
    if (!hittable(sourceList)) {
        stopEngine(@"Activity is no longer visible. Return to Mentions to resume.");
        return;
    }
    if (time<macroReadyAt) return;
    id cells=[sourceList visibleCells], chosen=nil, selectedPath=nil, selectedVideo=nil, noticeKey=nil;
    long best=0x7fffffff;
    for (NSUInteger i=0;i<[cells count];i++) {
        id cell=[cells objectAtIndex:i];
        if (!isMention(cell) || !visibleView(cell)) continue;
        id path=[sourceList indexPathForCell:cell];
        if (!path) continue;
        id notice=noticeForCell(cell), video=videoForNotice(notice);
        id key=text(get(notice,@"noticeID") ?: get(notice,@"nidStr") ?: get(notice,@"uniqueID"));
        if (![key length]) key=[NSString stringWithFormat:@"%ld:%ld:%@",[path section],[path row],video ?: @""];
        if ([activitySeen objectForKey:key]) continue;
        if (!video) {
            [activitySeen setObject:@"skipped" forKey:key];
            rowsSkipped++;
            continue;
        }
        long order=[path section]*100000+[path row];
        if (order<best) { best=order; chosen=cell; selectedPath=path; selectedVideo=video; noticeKey=key; }
    }
    if (chosen) {
        BOOL collection=isCollection(sourceList);
        id delegate=[sourceList delegate];
        const char *selector=collection?"collectionView:didSelectItemAtIndexPath:":"tableView:didSelectRowAtIndexPath:";
        [activitySeen setObject:@"opened" forKey:noticeKey];
        if (!has(delegate,selector) && !has(chosen,"didSelectCellAtIndex:")) {
            rowsSkipped++;
            engineMessage=@"Skipped a mention whose row has no supported tap action.";
            return;
        }
        rowVideo=selectedVideo;
        scanVideo=rowVideo;
        playedModel=nil;
        openedCell=chosen;
        triedThumbnail=NO;
        scanOpened=YES;
        macroStage=2;
        macroReadyAt=time+1;
        macroDeadline=time+16;
        rowsOpened++;
        engineMessage=@"Opening a mention and waiting for its video.";
        if (has(delegate,selector)) {
            if (collection) [delegate collectionView:sourceList didSelectItemAtIndexPath:selectedPath];
            else [delegate tableView:sourceList didSelectRowAtIndexPath:selectedPath];
        } else [chosen didSelectCellAtIndex:[selectedPath row]];
        return;
    }
    CGPoint offset=[sourceList contentOffset];
    CGSize content=[sourceList contentSize];
    CGRect bounds=[sourceList bounds];
    double bottom=content.height-bounds.size.height;
    if (bottom<0) bottom=0;
    if (offset.y>=bottom-2) {
        stopEngine([NSString stringWithFormat:@"End of Activity. Opened %lu mention(s), skipped %lu.",rowsOpened,rowsSkipped]);
        return;
    }
    double y=offset.y+bounds.size.height*0.65;
    if (y>bottom) y=bottom;
    [sourceList setContentOffset:(CGPoint){offset.x,y} animated:YES];
    macroReadyAt=time+2;
}
