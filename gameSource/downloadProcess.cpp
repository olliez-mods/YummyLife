#include "downloadProcess.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>

#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/wait.h>
#endif



// nothing that could break out of a quoted argument
static char isSafeArgument( const char *inText ) {
    for( const char *c = inText; *c != '\0'; c++ ) {
        if( *c == '"' || *c == '\\' || (unsigned char)*c <= ' ' ) {
            return false;
            }
        }
    return true;
    }



static char isSafeDownload( const char *inURL, const char *inOutFile ) {
    return ( strncmp( inURL, "https://", 8 ) == 0 ||
             strncmp( inURL, "http://", 7 ) == 0 ) &&
        isSafeArgument( inURL ) && isSafeArgument( inOutFile );
    }



#ifdef _WIN32


static HANDLE downloadHandle = NULL;


char downloadStart( const char *inURL, const char *inOutFile ) {
    downloadCancel();

    if( ! isSafeDownload( inURL, inOutFile ) ) {
        return false;
        }

    // full path, so a curl.exe sitting in the data folder is never run
    char systemDir[ MAX_PATH ];

    if( GetSystemDirectoryA( systemDir, MAX_PATH ) == 0 ) {
        return false;
        }
    std::string curl = std::string( systemDir ) + "\\curl.exe";

    std::string command =
        "\"" + curl + "\" -f -L -s --connect-timeout 20"
        " --speed-limit 1000 --speed-time 60"
        " -o \"" + inOutFile + "\" \"" + inURL + "\"";

    STARTUPINFOA startup;
    memset( &startup, 0, sizeof( startup ) );
    startup.cb = sizeof( startup );

    PROCESS_INFORMATION process;
    memset( &process, 0, sizeof( process ) );

    char *commandCopy = strdup( command.c_str() );

    BOOL started = CreateProcessA( curl.c_str(), commandCopy, NULL, NULL,
                                   FALSE, CREATE_NO_WINDOW, NULL, NULL,
                                   &startup, &process );
    free( commandCopy );

    if( ! started ) {
        return false;
        }
    CloseHandle( process.hThread );
    downloadHandle = process.hProcess;
    return true;
    }



int downloadPoll( int *outExitCode ) {
    *outExitCode = -1;

    if( downloadHandle == NULL ) {
        return DOWNLOAD_FAILED;
        }
    if( WaitForSingleObject( downloadHandle, 0 ) == WAIT_TIMEOUT ) {
        return DOWNLOAD_RUNNING;
        }
    DWORD code = 1;
    GetExitCodeProcess( downloadHandle, &code );
    CloseHandle( downloadHandle );
    downloadHandle = NULL;

    *outExitCode = (int)code;
    return code == 0 ? DOWNLOAD_DONE : DOWNLOAD_FAILED;
    }



void downloadCancel() {
    if( downloadHandle != NULL ) {
        TerminateProcess( downloadHandle, 1 );
        WaitForSingleObject( downloadHandle, 2000 );
        CloseHandle( downloadHandle );
        downloadHandle = NULL;
        }
    }


#else


static pid_t downloadPID = -1;


char downloadStart( const char *inURL, const char *inOutFile ) {
    downloadCancel();

    if( ! isSafeDownload( inURL, inOutFile ) ) {
        return false;
        }

    pid_t pid = fork();

    if( pid == -1 ) {
        return false;
        }
    if( pid == 0 ) {
        execlp( "curl", "curl", "-f", "-L", "-s",
                "--connect-timeout", "20",
                "--speed-limit", "1000", "--speed-time", "60",
                "-o", inOutFile, inURL, (char*)NULL );
        _exit( 127 );
        }
    downloadPID = pid;
    return true;
    }



int downloadPoll( int *outExitCode ) {
    *outExitCode = -1;

    if( downloadPID == -1 ) {
        return DOWNLOAD_FAILED;
        }
    int status = 0;
    pid_t result = waitpid( downloadPID, &status, WNOHANG );

    if( result == 0 ) {
        return DOWNLOAD_RUNNING;
        }
    downloadPID = -1;

    if( result == -1 || ! WIFEXITED( status ) ) {
        return DOWNLOAD_FAILED;
        }
    *outExitCode = WEXITSTATUS( status );

    return *outExitCode == 0 ? DOWNLOAD_DONE : DOWNLOAD_FAILED;
    }



void downloadCancel() {
    if( downloadPID != -1 ) {
        kill( downloadPID, SIGKILL );
        int status = 0;
        waitpid( downloadPID, &status, 0 );
        downloadPID = -1;
        }
    }


#endif



std::string downloadErrorText( int inCode ) {
    if( inCode == 127 ) {
        return "Download failed:  curl is not installed.";
        }
    if( inCode == 22 ) {
        return "Download failed:  the server doesn't have that address.";
        }
    if( inCode == 6 || inCode == 7 ) {
        return "Download failed:  could not reach the server.";
        }
    if( inCode == 28 ) {
        return "Download failed:  timed out.";
        }
    char text[64];
    snprintf( text, sizeof( text ), "Download failed (curl error %d).", inCode );
    return text;
    }
