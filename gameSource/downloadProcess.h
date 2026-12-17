#ifndef DOWNLOAD_PROCESS_INCLUDED
#define DOWNLOAD_PROCESS_INCLUDED


#include <string>

#define DOWNLOAD_RUNNING 0
#define DOWNLOAD_DONE 1
#define DOWNLOAD_FAILED 2


// Downloads in the background, so the game keeps drawing: the system's curl,
// or on Android the app (downloadProcessAndroid.cpp).
// Only one download at a time.
// false if it couldn't be started
char downloadStart( const char *inURL, const char *inOutFile );

// DOWNLOAD_*, outExitCode set on failure
int downloadPoll( int *outExitCode );

void downloadCancel();

// what went wrong, from downloadPoll's exit code
std::string downloadErrorText( int inExitCode );


#endif
