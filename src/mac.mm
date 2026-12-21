#include "shell.h"
#import <Foundation/Foundation.h>

namespace {
bool isOurAlias(NSURL *file,NSURL *bundle){
    NSNumber *isAlias=nil;
    if(![file getResourceValue:&isAlias forKey:NSURLIsAliasFileKey error:nullptr]||!isAlias.boolValue)
        return false;
    NSURL *target=[NSURL URLByResolvingAliasFileAtURL:file
        options:(NSURLBookmarkResolutionWithoutUI|NSURLBookmarkResolutionWithoutMounting) error:nullptr];
    if(!target||![target.URLByResolvingSymlinksInPath.path isEqualToString:bundle.path])
        return false;
    return [[NSBundle bundleWithURL:target].bundleIdentifier
               isEqualToString:[NSBundle mainBundle].bundleIdentifier];
}

bool stableLocation(NSURL *app){
    NSString *path=app.path;
    if(![app.pathExtension isEqualToString:@"app"]||
       [path hasPrefix:@"/Volumes/"]||[path hasPrefix:@"/tmp/"]||[path hasPrefix:@"/private/tmp/"]||
       [path containsString:@"/AppTranslocation/"]||
       [path hasPrefix:NSTemporaryDirectory().stringByResolvingSymlinksInPath])
        return false;
    NSNumber *readOnly=nil;
    return [app getResourceValue:&readOnly forKey:NSURLVolumeIsReadOnlyKey error:nullptr]&&!readOnly.boolValue;
}
}

QString createDesktopIcon(){
    @autoreleasepool {
        NSURL *app=[NSBundle mainBundle].bundleURL.URLByResolvingSymlinksInPath;
        if(!stableLocation(app))
            return QStringLiteral("请将赛博拼豆拖入“应用程序”并从那里打开，再从设置中恢复桌面图标。");
        const auto failed=QStringLiteral("桌面图标未创建。请允许访问桌面后在设置中重试，也可以在访达中按住 ⌥ 和 ⌘，将应用拖到桌面。");
        NSFileManager *fm=[NSFileManager defaultManager];
        NSURL *desktop=[fm URLForDirectory:NSDesktopDirectory inDomain:NSUserDomainMask
                         appropriateForURL:nil create:NO error:nullptr];
        if(!desktop)return failed;
        NSURL *destination=nil;
        for(int i=1;i<=100;++i){
            NSString *name=i==1?@"赛博拼豆":[NSString stringWithFormat:@"赛博拼豆 (%d)",i];
            NSURL *file=[desktop URLByAppendingPathComponent:name isDirectory:NO];
            if([fm fileExistsAtPath:file.path]){
                if(isOurAlias(file,app))return {};
            }else if(!destination)destination=file;
        }
        if(!destination)return failed;
        NSData *bookmark=[app bookmarkDataWithOptions:NSURLBookmarkCreationSuitableForBookmarkFile
                           includingResourceValuesForKeys:nil relativeToURL:nil error:nullptr];
        if(!bookmark)return failed;
        NSString *name=[@".bead-" stringByAppendingString:[NSUUID UUID].UUIDString];
        NSURL *temp=[desktop URLByAppendingPathComponent:name isDirectory:NO];
        if(![NSURL writeBookmarkData:bookmark toURL:temp options:0 error:nullptr])return failed;
        // writeBookmarkData may replace a file. Publish only by a non-overwriting
        // move after confirming that the temporary Finder alias resolves.
        if(!isOurAlias(temp,app)||![fm moveItemAtURL:temp toURL:destination error:nullptr]){
            [fm removeItemAtURL:temp error:nullptr];
            return failed;
        }
        return isOurAlias(destination,app)?QString{}:failed;
    }
}
int installationCommand(){return -1;}
