#ifndef ANDROID_COMPAT_SDL_INCLUDED
#define ANDROID_COMPAT_SDL_INCLUDED

#include "../sdl12.h"

#define SDL_Rect SDL12_Rect
#define SDL_Surface SDL12_Surface
#define SDL_Cursor SDL12_Cursor
#define SDL_VideoInfo SDL12_VideoInfo
#define SDL_Event SDL12_Event
#define SDL_AudioSpec SDL12_AudioSpec
typedef int SDLMod;
typedef int SDLKey;

#define SDL_Init SDL12_Init
#define SDL_Quit SDL12_Quit
#define SDL_GetError SDL12_GetError
#define SDL_Delay SDL12_Delay
#define SDL_GetVideoInfo SDL12_GetVideoInfo
#define SDL_ListModes SDL12_ListModes
#define SDL_SetVideoMode SDL12_SetVideoMode
#define SDL_GL_SetAttribute SDL12_GL_SetAttribute
#define SDL_GL_GetAttribute SDL12_GL_GetAttribute
#define SDL_GL_SwapBuffers SDL12_GL_SwapBuffers
#define SDL_PollEvent SDL12_PollEvent
#define SDL_GetModState SDL12_GetModState
#define SDL_GetMouseState SDL12_GetMouseState
#define SDL_GetAppState SDL12_GetAppState
#define SDL_OpenAudio SDL12_OpenAudio
#define SDL_CloseAudio SDL12_CloseAudio
#define SDL_PauseAudio SDL12_PauseAudio
#define SDL_LockAudio SDL12_LockAudio
#define SDL_UnlockAudio SDL12_UnlockAudio

// nothing to do for these on a phone
#define SDL_WM_SetCaption( inTitle, inIcon )
#define SDL_WM_IconifyWindow()
#define SDL_WM_GrabInput( inMode ) ( SDL_GRAB_OFF )
#define SDL_EnableKeyRepeat( inDelay, inInterval )
#define SDL_EnableUNICODE( inOn )
#define SDL_ShowCursor( inOn )
#define SDL_WarpMouse( inX, inY )
#define SDL_CreateCursor( inData, inMask, inW, inH, inHotX, inHotY ) ( NULL )
#define SDL_SetCursor( inCursor )
#define SDL_FreeCursor( inCursor )
#define SDL_putenv( inString )

enum { SDL_GRAB_QUERY = -1, SDL_GRAB_OFF = 0, SDL_GRAB_ON = 1 };
enum { SDL_DISABLE = 0, SDL_ENABLE = 1 };
enum { SDL_RELEASED = 0, SDL_PRESSED = 1 };

#define SDL_INIT_AUDIO 0x10
#define SDL_INIT_VIDEO 0x20
#define SDL_INIT_NOPARACHUTE 0x100000

#define SDL_OPENGL 0x2
#define SDL_RESIZABLE 0x10
#define SDL_NOFRAME 0x20
#define SDL_FULLSCREEN 0x80000000

#define SDL_APPMOUSEFOCUS 1
#define SDL_APPINPUTFOCUS 2
#define SDL_APPACTIVE 4

#define SDL_ACTIVEEVENT SDL12_ACTIVEEVENT
#define SDL_KEYDOWN SDL12_KEYDOWN
#define SDL_KEYUP SDL12_KEYUP
#define SDL_MOUSEMOTION SDL12_MOUSEMOTION
#define SDL_MOUSEBUTTONDOWN SDL12_MOUSEBUTTONDOWN
#define SDL_MOUSEBUTTONUP SDL12_MOUSEBUTTONUP
#define SDL_QUIT SDL12_QUIT
#define SDL_VIDEORESIZE SDL12_VIDEORESIZE

#define SDL_BUTTON( inButton ) ( 1 << ( ( inButton ) - 1 ) )
#define SDL_BUTTON_LEFT 1
#define SDL_BUTTON_MIDDLE 2
#define SDL_BUTTON_RIGHT 3
#define SDL_BUTTON_WHEELUP 4
#define SDL_BUTTON_WHEELDOWN 5

enum { SDL_GL_DOUBLEBUFFER = 5, SDL_GL_STENCIL_SIZE = 7, SDL_GL_SWAP_CONTROL = 16 };

#define AUDIO_S16 0x8010

enum {
    KMOD_LSHIFT = 0x1, KMOD_RSHIFT = 0x2, KMOD_LCTRL = 0x40, KMOD_RCTRL = 0x80,
    KMOD_LALT = 0x100, KMOD_RALT = 0x200, KMOD_LMETA = 0x400, KMOD_RMETA = 0x800
};
#define KMOD_SHIFT ( KMOD_LSHIFT | KMOD_RSHIFT )
#define KMOD_CTRL ( KMOD_LCTRL | KMOD_RCTRL )
#define KMOD_ALT ( KMOD_LALT | KMOD_RALT )
#define KMOD_META ( KMOD_LMETA | KMOD_RMETA )

enum {
    SDLK_UNKNOWN = 0, SDLK_BACKSPACE = 8, SDLK_TAB = 9, SDLK_CLEAR = 12,
    SDLK_RETURN = 13, SDLK_PAUSE = 19, SDLK_ESCAPE = 27, SDLK_SPACE = ' ',
    SDLK_EXCLAIM = '!', SDLK_QUOTEDBL = '"', SDLK_HASH = '#', SDLK_DOLLAR = '$',
    SDLK_AMPERSAND = '&', SDLK_QUOTE = '\'', SDLK_LEFTPAREN = '(', SDLK_RIGHTPAREN = ')',
    SDLK_ASTERISK = '*', SDLK_PLUS = '+', SDLK_COMMA = ',', SDLK_MINUS = '-',
    SDLK_PERIOD = '.', SDLK_SLASH = '/',
    SDLK_0 = '0', SDLK_1, SDLK_2, SDLK_3, SDLK_4, SDLK_5, SDLK_6, SDLK_7, SDLK_8, SDLK_9,
    SDLK_COLON = ':', SDLK_SEMICOLON = ';', SDLK_LESS = '<', SDLK_EQUALS = '=',
    SDLK_GREATER = '>', SDLK_QUESTION = '?', SDLK_AT = '@', SDLK_LEFTBRACKET = '[',
    SDLK_BACKSLASH = '\\', SDLK_RIGHTBRACKET = ']', SDLK_CARET = '^',
    SDLK_UNDERSCORE = '_', SDLK_BACKQUOTE = '`',
    SDLK_a = 'a', SDLK_b, SDLK_c, SDLK_d, SDLK_e, SDLK_f, SDLK_g, SDLK_h, SDLK_i, SDLK_j,
    SDLK_k, SDLK_l, SDLK_m, SDLK_n, SDLK_o, SDLK_p, SDLK_q, SDLK_r, SDLK_s, SDLK_t,
    SDLK_u, SDLK_v, SDLK_w, SDLK_x, SDLK_y, SDLK_z,
    SDLK_DELETE = 127, SDLK_WORLD_0 = 160,
    SDLK_UP = 273, SDLK_DOWN, SDLK_RIGHT, SDLK_LEFT, SDLK_INSERT, SDLK_HOME, SDLK_END,
    SDLK_PAGEUP, SDLK_PAGEDOWN,
    SDLK_F1 = 282, SDLK_F2, SDLK_F3, SDLK_F4, SDLK_F5, SDLK_F6, SDLK_F7, SDLK_F8, SDLK_F9,
    SDLK_F10, SDLK_F11, SDLK_F12,
    SDLK_RSHIFT = 303, SDLK_LSHIFT, SDLK_RCTRL, SDLK_LCTRL, SDLK_RALT, SDLK_LALT,
    SDLK_RMETA, SDLK_LMETA
};

#endif
