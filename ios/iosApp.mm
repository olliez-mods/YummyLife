#include "ios/iosApp.h"
#include "android/compat/androidApp.h"
#include "gameSource/downloadProcess.h"

#import <AVFoundation/AVFoundation.h>
#import <Foundation/Foundation.h>
#import <Network/Network.h>
#include <SDL3/SDL.h>

#include <atomic>
#include <mutex>
#include <stdio.h>
#include <stdlib.h>
#include <sys/statvfs.h>


// --- our own files, see ios/build.sh

// 2HOL's settings go first, and settings never replace the player's own
bool iosPrepareFolders( const char *inStorage ) {
    @autoreleasepool {
        NSFileManager *fm = [NSFileManager defaultManager];
        NSString *root = [NSString stringWithUTF8String:inStorage];
        NSString *bundle = [[[NSBundle mainBundle] resourcePath] stringByAppendingPathComponent:@"client"];
        NSDate *built = [[fm attributesOfItemAtPath:[[NSBundle mainBundle] executablePath] error:nil]
                            fileModificationDate];
        NSString *stamp = [NSString stringWithFormat:@"%.0f", [built timeIntervalSince1970]];

        NSMutableArray *files = [NSMutableArray array];
        NSMutableArray *rest = [NSMutableArray array];
        for( NSString *path in [fm subpathsOfDirectoryAtPath:bundle error:nil] ) {
            BOOL isDir = NO;
            [fm fileExistsAtPath:[bundle stringByAppendingPathComponent:path] isDirectory:&isDir];
            if( isDir ) continue;
            [( [path hasPrefix:@"settings2hol/"] ? files : rest ) addObject:path];
        }
        [files addObjectsFromArray:rest];

        for( NSString *name in @[ @"base", @"ohol", @"ahap", @"2hol" ] ) {
            NSString *folder = [root stringByAppendingPathComponent:name];
            BOOL isDir = NO;
            if( ! [name isEqualToString:@"base"] &&
                ! ( [fm fileExistsAtPath:folder isDirectory:&isDir] && isDir ) ) continue;

            NSString *stampFile = [folder stringByAppendingPathComponent:@".clientFiles"];
            NSString *old = [NSString stringWithContentsOfFile:stampFile encoding:NSUTF8StringEncoding error:nil];
            NSCharacterSet *space = [NSCharacterSet whitespaceAndNewlineCharacterSet];
            if( [[old stringByTrimmingCharactersInSet:space] isEqualToString:stamp] ) continue;

            bool thol = [name isEqualToString:@"2hol"];
            for( NSString *path in files ) {
                NSString *to = path;
                if( [path hasPrefix:@"settings2hol/"] ) {
                    if( ! thol ) continue;
                    to = [@"settings/" stringByAppendingString:[path substringFromIndex:13]];
                }
                NSString *dest = [folder stringByAppendingPathComponent:to];
                if( [to hasPrefix:@"settings/"] && [fm fileExistsAtPath:dest] ) continue;

                NSError *error = nil;
                [fm createDirectoryAtPath:[dest stringByDeletingLastPathComponent]
                    withIntermediateDirectories:YES attributes:nil error:nil];
                [fm removeItemAtPath:dest error:nil];
                if( ! [fm copyItemAtPath:[bundle stringByAppendingPathComponent:path] toPath:dest error:&error] ) {
                    NSString *text = [NSString stringWithFormat:
                        @"Is there 1.5 GB of free space? Open the app to try again.\n\n%@",
                        error.localizedDescription];
                    SDL_ShowSimpleMessageBox( SDL_MESSAGEBOX_ERROR, "Can't get the game ready",
                                              text.UTF8String, NULL );
                    return false;
                }
            }
            [[stamp stringByAppendingString:@"\n"] writeToFile:stampFile atomically:YES
                                                      encoding:NSUTF8StringEncoding error:nil];
        }
    }
    return true;
}


void iosRestart() {
    SDL_ShowSimpleMessageBox( SDL_MESSAGEBOX_INFORMATION, "YummyLife",
                              "Open YummyLife again to carry on.", NULL );
    exit( 0 );
}


// --- in the background iOS freezes the game, so there is nothing to keep alive

void androidStayAlive( bool ) {}
void androidAliveStatus( const char * ) {}
void androidAlert( const char *inText ) { SDL_Log( "Alert: %s", inText ); }


long long androidFreeBytes() {
    struct statvfs s;
    NSString *home = NSHomeDirectory();
    if( statvfs( home.UTF8String, &s ) != 0 ) return -1;
    return (long long)s.f_bavail * s.f_frsize;
}


bool androidMicAllowed() {
    return [AVAudioSession sharedInstance].recordPermission == AVAudioSessionRecordPermissionGranted;
}


void androidAskMic() {
    [[AVAudioSession sharedInstance] requestRecordPermission:^( BOOL ) {}];
}


static std::atomic<bool> expensive( false );

bool androidMeteredNetwork() {
    static nw_path_monitor_t monitor = NULL;
    if( monitor == NULL ) {
        monitor = nw_path_monitor_create();
        nw_path_monitor_set_queue( monitor, dispatch_get_global_queue( QOS_CLASS_UTILITY, 0 ) );
        nw_path_monitor_set_update_handler( monitor, ^( nw_path_t inPath ) {
            expensive = nw_path_is_expensive( inPath );
        } );
        nw_path_monitor_start( monitor );
    }
    return expensive;
}


// --- one download at a time, written straight to its file so its size shows progress

static std::atomic<int> downloadState( DOWNLOAD_DONE );
static std::mutex downloadLock;
static std::string downloadError;
static NSURLSession *session = nil;
static NSURLSessionDataTask *task = nil;
static dispatch_semaphore_t finished = nil;

@interface YLDownload : NSObject <NSURLSessionDataDelegate> {
@public
    FILE *file;
    std::string path;
    std::string failure;
}
@end

@implementation YLDownload

- (void)URLSession:(NSURLSession *)inSession dataTask:(NSURLSessionDataTask *)inTask
    didReceiveResponse:(NSURLResponse *)inResponse
    completionHandler:(void (^)(NSURLSessionResponseDisposition))inHandler {
    NSInteger code = ( (NSHTTPURLResponse *)inResponse ).statusCode;
    if( code == 404 ) failure = "Download failed: the server doesn't have that address.";
    else if( code != 200 ) failure = "Download failed: the server answered " + std::to_string( (long)code ) + ".";
    else {
        file = fopen( path.c_str(), "wb" );
        if( file == NULL ) failure = "Download failed: can't write the file.";
    }
    inHandler( failure.empty() ? NSURLSessionResponseAllow : NSURLSessionResponseCancel );
}

- (void)URLSession:(NSURLSession *)inSession dataTask:(NSURLSessionDataTask *)inTask
    didReceiveData:(NSData *)inData {
    [inData enumerateByteRangesUsingBlock:^( const void *inBytes, NSRange inRange, BOOL *outStop ) {
        if( file != NULL && fwrite( inBytes, 1, inRange.length, file ) != inRange.length ) {
            failure = "Download failed: can't write the file.";
            *outStop = YES;
            [inTask cancel];
        }
    }];
}

- (void)URLSession:(NSURLSession *)inSession task:(NSURLSessionTask *)inTask
    didCompleteWithError:(NSError *)inError {
    if( file != NULL ) fclose( file );
    file = NULL;
    if( failure.empty() && inError != nil ) {
        switch( inError.code ) {
            case NSURLErrorNotConnectedToInternet:
            case NSURLErrorCannotFindHost:
                failure = "No internet connection.";
                break;
            case NSURLErrorTimedOut:
                failure = "The download timed out.";
                break;
            case NSURLErrorCancelled:
                failure = "Download failed: cancelled.";
                break;
            default:
                failure = std::string( "Download failed: " ) + inError.localizedDescription.UTF8String;
        }
    }
    if( ! failure.empty() ) {
        remove( path.c_str() );
        std::lock_guard<std::mutex> lock( downloadLock );
        downloadError = failure;
        downloadState = DOWNLOAD_FAILED;
    }
    else downloadState = DOWNLOAD_DONE;
    dispatch_semaphore_signal( finished );
}

@end


bool androidDownloadStart( const char *inURL, const char *inPath ) {
    if( downloadState == DOWNLOAD_RUNNING ) return false;
    NSURL *url = [NSURL URLWithString:[NSString stringWithUTF8String:inURL]];
    if( url == nil ) return false;

    YLDownload *d = [[YLDownload alloc] init];
    d->file = NULL;
    d->path = inPath;
    NSURLSessionConfiguration *config = [NSURLSessionConfiguration defaultSessionConfiguration];
    config.timeoutIntervalForRequest = 30;
    config.HTTPAdditionalHeaders = @{ @"User-Agent": @"YummyLife" };
    NSOperationQueue *queue = [[NSOperationQueue alloc] init];
    queue.maxConcurrentOperationCount = 1;
    session = [NSURLSession sessionWithConfiguration:config delegate:d delegateQueue:queue];

    finished = dispatch_semaphore_create( 0 );
    downloadState = DOWNLOAD_RUNNING;
    task = [session dataTaskWithURL:url];
    [task resume];
    [session finishTasksAndInvalidate];
    return true;
}


int androidDownloadPoll() {
    return downloadState;
}


std::string androidDownloadError() {
    std::lock_guard<std::mutex> lock( downloadLock );
    return downloadError;
}


// like Android, waits for the download to stop, so its file is gone
void androidDownloadCancel() {
    if( downloadState != DOWNLOAD_RUNNING || task == nil ) return;
    [task cancel];
    dispatch_semaphore_wait( finished, dispatch_time( DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC ) );
}
