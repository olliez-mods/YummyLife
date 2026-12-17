#ifndef SDL12_INCLUDED
#define SDL12_INCLUDED

// The part of SDL 1.2 that minorGems uses, implemented on SDL3 by sdl12.cpp.
// Everything is called SDL12_ here, since SDL3 exports many of the same names.
// Game code includes SDL/SDL.h, which maps the real names onto these.

#include <stdint.h>
#include <stddef.h>

typedef uint8_t Uint8;
typedef uint16_t Uint16;
typedef int16_t Sint16;
typedef uint32_t Uint32;

struct SDL12_Rect { Sint16 x, y; Uint16 w, h; };
struct SDL12_Surface { int w, h; };
struct SDL12_Cursor;
struct SDL12_VideoInfo { int current_w, current_h; };

struct SDL12_keysym {
    Uint8 scancode;
    int sym;
    int mod;
    Uint16 unicode;
};

struct SDL12_ActiveEvent { Uint8 type, gain, state; };
struct SDL12_KeyboardEvent { Uint8 type, state; SDL12_keysym keysym; };
struct SDL12_MouseMotionEvent { Uint8 type, state; int x, y; };
struct SDL12_MouseButtonEvent { Uint8 type, button, state; int x, y; };
struct SDL12_ResizeEvent { Uint8 type; int w, h; };

union SDL12_Event {
    Uint8 type;
    SDL12_ActiveEvent active;
    SDL12_KeyboardEvent key;
    SDL12_MouseMotionEvent motion;
    SDL12_MouseButtonEvent button;
    SDL12_ResizeEvent resize;
};

enum {
    SDL12_ACTIVEEVENT = 1, SDL12_KEYDOWN = 2, SDL12_KEYUP = 3, SDL12_MOUSEMOTION = 4,
    SDL12_MOUSEBUTTONDOWN = 5, SDL12_MOUSEBUTTONUP = 6, SDL12_QUIT = 12,
    SDL12_VIDEORESIZE = 16
};

struct SDL12_AudioSpec {
    int freq;
    Uint16 format;
    Uint8 channels;
    Uint16 samples;
    void ( *callback )( void *inUserData, Uint8 *inStream, int inLength );
    void *userdata;
};

int SDL12_Init( Uint32 inFlags );
void SDL12_Quit();
const char *SDL12_GetError();
void SDL12_Delay( Uint32 inMS );

const SDL12_VideoInfo *SDL12_GetVideoInfo();
SDL12_Rect **SDL12_ListModes( void *inFormat, Uint32 inFlags );
SDL12_Surface *SDL12_SetVideoMode( int inW, int inH, int inBPP, Uint32 inFlags );
int SDL12_GL_SetAttribute( int inAttribute, int inValue );
int SDL12_GL_GetAttribute( int inAttribute, int *outValue );
void SDL12_GL_SwapBuffers();

int SDL12_PollEvent( SDL12_Event *outEvent );
int SDL12_GetModState();
Uint8 SDL12_GetMouseState( int *outX, int *outY );
Uint8 SDL12_GetAppState();

int SDL12_OpenAudio( SDL12_AudioSpec *inDesired, SDL12_AudioSpec *outObtained );
void SDL12_CloseAudio();
void SDL12_PauseAudio( int inPause );
void SDL12_LockAudio();
void SDL12_UnlockAudio();

#endif
