#include "downloadProcess.h"

#include "android/compat/androidApp.h"

#include <limits.h>
#include <string.h>
#include <unistd.h>


// the app doesn't share our working directory
static std::string absolutePath( const char *inPath ) {
    char cwd[ PATH_MAX ];
    if( inPath[0] == '/' || getcwd( cwd, sizeof( cwd ) ) == NULL ) return inPath;
    return std::string( cwd ) + "/" + inPath;
}


char downloadStart( const char *inURL, const char *inOutFile ) {
    downloadCancel();
    if( strncmp( inURL, "https://", 8 ) != 0 && strncmp( inURL, "http://", 7 ) != 0 ) return false;
    return androidDownloadStart( inURL, absolutePath( inOutFile ).c_str() );
}


int downloadPoll( int *outExitCode ) {
    int result = androidDownloadPoll();
    *outExitCode = result == DOWNLOAD_FAILED ? 1 : -1;
    return result;
}


void downloadCancel() {
    androidDownloadCancel();
}


std::string downloadErrorText( int inExitCode ) {
    return androidDownloadError();
}
