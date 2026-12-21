#ifndef IOSAPP_INCLUDED
#define IOSAPP_INCLUDED

// What android/compat/sdl12.cpp asks of iOS, besides the android*() calls in iosApp.mm

// puts our own files from the app in base and each game folder, after every update
bool iosPrepareFolders( const char *inStorage );

// an iOS app can't start itself again, so it closes and the player opens it
void iosRestart();

#endif
