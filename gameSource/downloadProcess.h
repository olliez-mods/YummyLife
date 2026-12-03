#ifndef DOWNLOAD_PROCESS_INCLUDED
#define DOWNLOAD_PROCESS_INCLUDED


#define DOWNLOAD_RUNNING 0
#define DOWNLOAD_DONE 1
#define DOWNLOAD_FAILED 2


// Runs the system's curl in the background, so the editor keeps drawing.
// Only one download at a time.
// false if it couldn't be started
char downloadStart( const char *inURL, const char *inOutFile );

// DOWNLOAD_*, outExitCode set on failure
int downloadPoll( int *outExitCode );

void downloadCancel();


#endif
