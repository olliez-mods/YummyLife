#ifndef ANDROIDAPP_INCLUDED
#define ANDROIDAPP_INCLUDED

#include <string>

// What the game asks of Android directly, rather than through SDL 1.2

// makes the chosen game's folder the working directory, true on success
bool androidEnterGameFolder();

// Each game (ohol, ahap, 2hol) has its own folder. Without a usable one, or after
// androidChangeGame, the game starts in a folder with only our own files, to pick.
bool androidPickingGame();
bool androidGameIsReady( const char *inName );
// "" while picking
std::string androidCurrentGame();
// both start the app again
void androidPlayGame( const char *inName );
void androidChangeGame();

long long androidFreeBytes();       // -1 if unknown
bool androidMeteredNetwork();       // mobile data, or a hotspot
bool androidMicAllowed();
void androidAskMic();               // Android's own prompt, answered later

// for downloadProcessAndroid.cpp, the path is absolute
bool androidDownloadStart( const char *inURL, const char *inPath );
int androidDownloadPoll();          // DOWNLOAD_*
std::string androidDownloadError();
void androidDownloadCancel();
void androidShowMessage( const char *inTitle, const char *inMessage );
// the on-screen keyboard, inForKeys when its letters are used as keys and not as text
void androidShowKeyboard( bool inShow, bool inForKeys = false );
bool androidKeyboardIsShown();
// as if it was pressed and released on a real keyboard
void androidPressKey( int inKey );
void androidOpenURL( const char *inURL );
// caller deletes with delete []
char *androidGetClipboard();
void androidSetClipboard( const char *inText );

// Fingers, since SDL 1.2 only knows a mouse. The first finger is also the mouse,
// and its mouse press is always delivered before it shows up here.
struct AndroidTouch {
    enum Type { DOWN, MOVE, UP, CANCEL };
    Type type;
    int finger;
    int x, y;           // same as mouse coordinates
    double secondsAgo;
    bool isMouse;
    int press;       // androidMousePress() of its mouse press
};
// the next one since the last call, false if there are no more
bool androidNextTouch( AndroidTouch *outTouch );
// counts mouse presses, up to the one being handled
int androidMousePress();

// The game goes on while another app is open, unseen and unheard.
bool androidIsAway();
double androidSecondsSinceReturn();
// without this Android freezes the game soon after the player leaves
void androidStayAlive( bool inAlive );
// a notification that buzzes
void androidAlert( const char *inText );

// the ongoing notification's title and text, split by a newline
void androidAliveStatus( const char *inText );

#endif
