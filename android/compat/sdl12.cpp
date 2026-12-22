#include "sdl12.h"
#include "androidApp.h"

#include <SDL3/SDL.h>
#ifdef __ANDROID__
#include <EGL/egl.h>
#include <GLES/gl.h>
#include <jni.h>
#else
#include "ios/iosApp.h"
#include <OpenGLES/ES1/gl.h>
// SDL starts iOS apps, and then calls the game's main, which SDL/SDL_main.h renamed
#include <SDL3/SDL_main.h>
#endif

#include <algorithm>
#include <deque>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>


static SDL_Window *window = NULL;
static SDL_GLContext glContext = NULL;
static SDL12_Event queued;
static bool hasQueued = false;
static std::deque<SDL12_Event> pressedKeys;

static bool away = false;
static Uint64 returnTime = 0;
#ifdef __ANDROID__
static EGLSurface hiddenSurface = EGL_NO_SURFACE;
#endif


static bool watchAway( void *, SDL_Event *inEvent ) {
    if( inEvent->type == SDL_EVENT_DID_ENTER_BACKGROUND ) {
        SDL_Log( "Player left" );
        away = true;
    }
    else if( inEvent->type == SDL_EVENT_DID_ENTER_FOREGROUND ) {
        SDL_Log( "Player is back" );
        away = false;
        returnTime = SDL_GetTicks();
#ifdef __ANDROID__
        // SDL is drawing to the window again
        if( hiddenSurface != EGL_NO_SURFACE ) {
            eglDestroySurface( eglGetDisplay( EGL_DEFAULT_DISPLAY ), hiddenSurface );
            hiddenSurface = EGL_NO_SURFACE;
        }
#endif
    }
    return true;
}


#ifdef __ANDROID__
// textures loaded while away need something to be drawn to
static void drawHidden() {
    if( ! away || hiddenSurface != EGL_NO_SURFACE || glContext == NULL ) return;
    EGLDisplay display = eglGetDisplay( EGL_DEFAULT_DISPLAY );
    EGLContext context = (EGLContext)glContext;
    EGLint id = 0, count = 0;
    EGLConfig config;
    eglQueryContext( display, context, EGL_CONFIG_ID, &id );
    EGLint wanted[] = { EGL_CONFIG_ID, id, EGL_NONE };
    EGLint size[] = { EGL_WIDTH, 16, EGL_HEIGHT, 16, EGL_NONE };
    if( eglChooseConfig( display, wanted, &config, 1, &count ) && count == 1 ) {
        hiddenSurface = eglCreatePbufferSurface( display, config, size );
    }
    if( ! eglMakeCurrent( display, hiddenSurface, hiddenSurface, context ) ) {
        SDL_Log( "Can't draw while away: 0x%x", eglGetError() );
    }
}
#else
// iOS kills an app that draws in the background, and soon freezes it anyway
static void drawHidden() {
    while( away ) {
        SDL_PumpEvents();
        SDL_Delay( 50 );
    }
}
#endif


int SDL12_Init( Uint32 inFlags ) {
    SDL_SetHint( SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight" );
    SDL_SetHint( SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1" );
    SDL_SetHint( SDL_HINT_ANDROID_BLOCK_ON_PAUSE, "0" );
    SDL_InitFlags flags = SDL_INIT_VIDEO;
    if( inFlags & 0x10 ) flags |= SDL_INIT_AUDIO;
    if( ! SDL_Init( flags ) ) return -1;
    SDL_AddEventWatch( watchAway, NULL );
    return 0;
}


void SDL12_Quit() {
    SDL_Quit();
}


const char *SDL12_GetError() {
    return SDL_GetError();
}


void SDL12_Delay( Uint32 inMS ) {
    SDL_Delay( inMS );
}


static void openWindow() {
    if( window != NULL ) return;

    // the renderer is fixed-function, which is what GLES 1.1 is
    SDL_GL_SetAttribute( SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES );
    SDL_GL_SetAttribute( SDL_GL_CONTEXT_MAJOR_VERSION, 1 );
    SDL_GL_SetAttribute( SDL_GL_CONTEXT_MINOR_VERSION, 1 );
    SDL_GL_SetAttribute( SDL_GL_RED_SIZE, 8 );
    SDL_GL_SetAttribute( SDL_GL_GREEN_SIZE, 8 );
    SDL_GL_SetAttribute( SDL_GL_BLUE_SIZE, 8 );
    SDL_GL_SetAttribute( SDL_GL_STENCIL_SIZE, 8 );
    SDL_GL_SetAttribute( SDL_GL_DEPTH_SIZE, 16 );

    // without high density iOS draws at a third of the screen's pixels and
    // blows that up; Android has the full pixels either way
    window = SDL_CreateWindow( "YummyLife", 1280, 720,
                               SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN | SDL_WINDOW_HIGH_PIXEL_DENSITY );
    if( window == NULL ) {
        SDL_Log( "No window: %s", SDL_GetError() );
        return;
    }
    glContext = SDL_GL_CreateContext( window );
    if( glContext == NULL ) SDL_Log( "No GL context: %s", SDL_GetError() );
    SDL_GL_SetSwapInterval( 1 );

    // the phone may still be turning to landscape
    for( int i = 0; i < 100; i++ ) {
        int w = 0, h = 0;
        SDL_PumpEvents();
        SDL_GetWindowSizeInPixels( window, &w, &h );
        if( w > h || ( w > 0 && h < w * 1.5 ) ) break;
        SDL_Delay( 20 );
    }
}


const SDL12_VideoInfo *SDL12_GetVideoInfo() {
    static SDL12_VideoInfo info = { 1280, 720 };
    openWindow();
    if( window != NULL ) {
        SDL_GetWindowSizeInPixels( window, &info.current_w, &info.current_h );
    }
    return &info;
}


SDL12_Rect **SDL12_ListModes( void *, Uint32 ) {
    return (SDL12_Rect **)-1; // any size will do
}


static SDL12_Surface surface;

SDL12_Surface *SDL12_SetVideoMode( int inW, int inH, int, Uint32 ) {
    openWindow();
    if( glContext == NULL ) return NULL;
    surface.w = inW;
    surface.h = inH;
    return &surface;
}


int SDL12_GL_SetAttribute( int, int ) {
    return 0; // openWindow picks them all
}


int SDL12_GL_GetAttribute( int inAttribute, int *outValue ) {
    *outValue = 0;
    if( inAttribute == 7 ) SDL_GL_GetAttribute( SDL_GL_STENCIL_SIZE, outValue );
    return 0;
}


void SDL12_GL_SwapBuffers() {
    if( away ) glFlush();
    else if( window != NULL ) SDL_GL_SwapWindow( window );
    // the emulator leaves an error behind here, which the engine would report as its own
    glGetError();
}


static int mapMods( SDL_Keymod inMods ) {
    int mods = 0;
    if( inMods & SDL_KMOD_LSHIFT ) mods |= 0x1;
    if( inMods & SDL_KMOD_RSHIFT ) mods |= 0x2;
    if( inMods & SDL_KMOD_LCTRL ) mods |= 0x40;
    if( inMods & SDL_KMOD_RCTRL ) mods |= 0x80;
    if( inMods & SDL_KMOD_LALT ) mods |= 0x100;
    if( inMods & SDL_KMOD_RALT ) mods |= 0x200;
    if( inMods & SDL_KMOD_LGUI ) mods |= 0x400;
    if( inMods & SDL_KMOD_RGUI ) mods |= 0x800;
    return mods;
}


static int mapKey( SDL_Keycode inKey ) {
    if( inKey >= SDLK_F1 && inKey <= SDLK_F12 ) return 282 + ( inKey - SDLK_F1 );
    switch( inKey ) {
        case SDLK_AC_BACK: return 27; // the back button is escape
        case SDLK_KP_ENTER: return 13;
        case SDLK_UP: return 273;
        case SDLK_DOWN: return 274;
        case SDLK_RIGHT: return 275;
        case SDLK_LEFT: return 276;
        case SDLK_INSERT: return 277;
        case SDLK_HOME: return 278;
        case SDLK_END: return 279;
        case SDLK_PAGEUP: return 280;
        case SDLK_PAGEDOWN: return 281;
        case SDLK_RSHIFT: return 303;
        case SDLK_LSHIFT: return 304;
        case SDLK_RCTRL: return 305;
        case SDLK_LCTRL: return 306;
        case SDLK_RALT: return 307;
        case SDLK_LALT: return 308;
        case SDLK_RGUI: return 309;
        case SDLK_LGUI: return 310;
    }
    return inKey < 128 ? (int)inKey : 0;
}


static Uint8 mapButtons( SDL_MouseButtonFlags inButtons ) {
    return inButtons & 0x7; // left, middle and right are the same bits
}


int SDL12_GetModState() {
    return mapMods( SDL_GetModState() );
}


Uint8 SDL12_GetMouseState( int *outX, int *outY ) {
    float x, y;
    SDL_MouseButtonFlags buttons = SDL_GetMouseState( &x, &y );
    if( outX != NULL ) *outX = (int)x;
    if( outY != NULL ) *outY = (int)y;
    return mapButtons( buttons );
}


Uint8 SDL12_GetAppState() {
    if( window == NULL ) return 0;
    if( away ) return 7; // or the game would pause
    SDL_WindowFlags flags = SDL_GetWindowFlags( window );
    Uint8 state = 1;
    if( flags & SDL_WINDOW_INPUT_FOCUS ) state |= 2;
    if( ! ( flags & ( SDL_WINDOW_MINIMIZED | SDL_WINDOW_HIDDEN ) ) ) state |= 4;
    return state;
}


static std::deque<SDL_TouchFingerEvent> touches;
static std::deque<bool> touchIsMouse;
static std::deque<int> touchPress;
static int mousePresses = 0;
static SDL_FingerID mouseFinger = 0;

static void queueTouch( const SDL_TouchFingerEvent &inTouch ) {
    // the same choice SDL makes when it turns a finger into the mouse
    if( inTouch.type == SDL_EVENT_FINGER_DOWN && mouseFinger == 0 ) mouseFinger = inTouch.fingerID;
    touches.push_back( inTouch );
    touchIsMouse.push_back( inTouch.fingerID == mouseFinger );
    touchPress.push_back( mousePresses );
    if( inTouch.fingerID == mouseFinger && ( inTouch.type == SDL_EVENT_FINGER_UP ||
                                             inTouch.type == SDL_EVENT_FINGER_CANCELED ) ) mouseFinger = 0;
    // nobody reads them outside of a life
    while( touches.size() > 500 ) {
        touches.pop_front();
        touchIsMouse.pop_front();
        touchPress.pop_front();
    }
}


int androidMousePress() {
    return mousePresses;
}


bool androidNextTouch( AndroidTouch *outTouch ) {
    if( touches.empty() ) return false;
    SDL_TouchFingerEvent t = touches.front();
    int w = 0, h = 0;
    SDL_GetWindowSizeInPixels( window, &w, &h );

    outTouch->type = t.type == SDL_EVENT_FINGER_DOWN ? AndroidTouch::DOWN :
        t.type == SDL_EVENT_FINGER_MOTION ? AndroidTouch::MOVE :
        t.type == SDL_EVENT_FINGER_UP ? AndroidTouch::UP : AndroidTouch::CANCEL;
    outTouch->finger = (int)t.fingerID;
    outTouch->x = (int)( t.x * w );
    outTouch->y = (int)( t.y * h );
    outTouch->secondsAgo = ( SDL_GetTicksNS() - t.timestamp ) / 1e9;
    outTouch->isMouse = touchIsMouse.front();
    outTouch->press = touchPress.front();
    touches.pop_front();
    touchIsMouse.pop_front();
    touchPress.pop_front();
    return true;
}


int SDL12_PollEvent( SDL12_Event *outEvent ) {
    if( hasQueued ) {
        hasQueued = false;
        *outEvent = queued;
        return 1;
    }
    if( ! pressedKeys.empty() ) {
        *outEvent = pressedKeys.front();
        pressedKeys.pop_front();
        return 1;
    }

    SDL_Event e;
    while( SDL_PollEvent( &e ) ) {
        SDL12_Event out;
        memset( &out, 0, sizeof( out ) );

        switch( e.type ) {
            case SDL_EVENT_QUIT:
                out.type = SDL12_QUIT;
                break;
            case SDL_EVENT_KEY_DOWN:
            case SDL_EVENT_KEY_UP: {
                // the game asks SDL 1.2 not to repeat keys
                bool typing = SDL_TextInputActive( window );
                if( e.key.repeat && ! typing ) continue;

                bool isDown = e.type == SDL_EVENT_KEY_DOWN;
                out.type = isDown ? SDL12_KEYDOWN : SDL12_KEYUP;
                out.key.state = isDown ? 1 : 0;
                out.key.keysym.scancode =
                    e.key.scancode < 256 ? (Uint8)e.key.scancode : 0;
                out.key.keysym.sym = mapKey( e.key.key );
                out.key.keysym.mod = mapMods( e.key.mod );
                // the character typed, with shift applied
                int c = mapKey( SDL_GetKeyFromScancode(
                    e.key.scancode, e.key.mod & ( SDL_KMOD_SHIFT | SDL_KMOD_CAPS ), false ) );
                if( c == 0 || c > 127 ) c = out.key.keysym.sym;
                out.key.keysym.unicode = c < 128 ? c : 0;
                if( isDown && typing ) {
                    // the text box may keep the release to itself
                    queued = out;
                    queued.type = SDL12_KEYUP;
                    queued.key.state = 0;
                    hasQueued = true;
                }
                break;
            }
            case SDL_EVENT_FINGER_DOWN:
            case SDL_EVENT_FINGER_MOTION:
            case SDL_EVENT_FINGER_UP:
            case SDL_EVENT_FINGER_CANCELED:
                queueTouch( e.tfinger );
                continue;
            case SDL_EVENT_MOUSE_MOTION:
                out.type = SDL12_MOUSEMOTION;
                out.motion.state = mapButtons( e.motion.state );
                out.motion.x = (int)( e.motion.x * SDL_GetWindowPixelDensity( window ) );
                out.motion.y = (int)( e.motion.y * SDL_GetWindowPixelDensity( window ) );
                break;
            case SDL_EVENT_MOUSE_BUTTON_DOWN:
            case SDL_EVENT_MOUSE_BUTTON_UP:
                if( e.button.button > 3 ) continue;
                if( e.button.down ) mousePresses++;
                out.type = e.button.down ? SDL12_MOUSEBUTTONDOWN : SDL12_MOUSEBUTTONUP;
                out.button.button = e.button.button;
                out.button.state = e.button.down ? 1 : 0;
                out.button.x = (int)( e.button.x * SDL_GetWindowPixelDensity( window ) );
                out.button.y = (int)( e.button.y * SDL_GetWindowPixelDensity( window ) );
                break;
            case SDL_EVENT_MOUSE_WHEEL:
                if( e.wheel.y == 0 ) continue;
                // SDL 1.2 has the wheel as buttons 4 and 5
                out.type = SDL12_MOUSEBUTTONDOWN;
                out.button.button = e.wheel.y > 0 ? 4 : 5;
                out.button.state = 1;
                out.button.x = (int)( e.wheel.mouse_x * SDL_GetWindowPixelDensity( window ) );
                out.button.y = (int)( e.wheel.mouse_y * SDL_GetWindowPixelDensity( window ) );
                queued = out;
                queued.type = SDL12_MOUSEBUTTONUP;
                queued.button.state = 0;
                hasQueued = true;
                break;
            default:
                continue;
        }
        *outEvent = out;
        return 1;
    }

    drawHidden();
    if( away ) return 0;

    // the system bars went away, or the phone was unfolded
    int w = 0, h = 0;
    if( window != NULL ) SDL_GetWindowSizeInPixels( window, &w, &h );
    if( w > 0 && h > 0 && ( w != surface.w || h != surface.h ) ) {
        memset( outEvent, 0, sizeof( *outEvent ) );
        outEvent->type = SDL12_VIDEORESIZE;
        outEvent->resize.w = surface.w = w;
        outEvent->resize.h = surface.h = h;
        return 1;
    }
    return 0;
}


static SDL_AudioStream *audioStream = NULL;
static SDL12_AudioSpec audioSpec;
static std::vector<Uint8> audioBuffer;

static SDL_Mutex *audioLock() {
    static SDL_Mutex *lock = SDL_CreateMutex();
    return lock;
}


static void feedAudio( void *, SDL_AudioStream *inStream, int inNeeded, int ) {
    // the game mixes into buffers of exactly the size it asked for
    while( inNeeded > 0 ) {
        SDL_LockMutex( audioLock() );
        audioSpec.callback( audioSpec.userdata, audioBuffer.data(), (int)audioBuffer.size() );
        SDL_UnlockMutex( audioLock() );
        if( away ) memset( audioBuffer.data(), 0, audioBuffer.size() );
        SDL_PutAudioStreamData( inStream, audioBuffer.data(), (int)audioBuffer.size() );
        inNeeded -= (int)audioBuffer.size();
    }
}


int SDL12_OpenAudio( SDL12_AudioSpec *inDesired, SDL12_AudioSpec *outObtained ) {
    audioSpec = *inDesired;
    audioBuffer.assign( audioSpec.samples * audioSpec.channels * 2, 0 );

    SDL_AudioSpec spec = { SDL_AUDIO_S16, audioSpec.channels, audioSpec.freq };
    audioStream = SDL_OpenAudioDeviceStream( SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec,
                                             feedAudio, NULL );
    if( audioStream == NULL ) return -1;
    if( outObtained != NULL ) *outObtained = audioSpec;
    return 0;
}


void SDL12_CloseAudio() {
    SDL_DestroyAudioStream( audioStream );
    audioStream = NULL;
}


void SDL12_PauseAudio( int inPause ) {
    if( audioStream == NULL ) return;
    if( inPause ) SDL_PauseAudioStreamDevice( audioStream );
    else SDL_ResumeAudioStreamDevice( audioStream );
}


void SDL12_LockAudio() {
    SDL_LockMutex( audioLock() );
}


void SDL12_UnlockAudio() {
    SDL_UnlockMutex( audioLock() );
}


#ifdef __ANDROID__
static void callActivity( const char *inMethod, const char *inSignature, jvalue inArgument );
#endif

// each game has a folder there, and base has only our own files, for picking
static std::string storage;
static bool picking = false;


static bool exists( const std::string &inPath ) {
    struct stat s;
    return stat( inPath.c_str(), &s ) == 0;
}


static std::string readLine( const std::string &inPath ) {
    char line[64] = "";
    FILE *f = fopen( inPath.c_str(), "r" );
    if( f == NULL ) return "";
    if( fgets( line, sizeof( line ), f ) == NULL ) line[0] = '\0';
    fclose( f );
    line[ strcspn( line, "\r\n" ) ] = '\0';
    return line;
}


bool androidEnterGameFolder() {
#ifdef __ANDROID__
    const char *folder = SDL_GetAndroidExternalStoragePath();
#else
    const char *folder = SDL_GetUserFolder( SDL_FOLDER_DOCUMENTS );
#endif
    if( folder == NULL ) {
        SDL_Log( "No storage folder: %s", SDL_GetError() );
        return false;
    }
    storage = folder;
#ifndef __ANDROID__
    if( ! iosPrepareFolders( storage.c_str() ) ) return false;
#endif
    std::string game = readLine( storage + "/game.txt" );
    picking = ! androidGameIsReady( game.c_str() ) || exists( storage + "/pick.flag" );
    std::string path = storage + "/" + ( picking ? "base" : game );
    SDL_Log( "Game folder: %s", path.c_str() );
    // OpenSSL finds no certificates on Android by itself, httplib reads this
    setenv( "SSL_CERT_FILE", ( path + "/cacert.pem" ).c_str(), 1 );
    return chdir( path.c_str() ) == 0;
}


bool androidPickingGame() {
    return picking;
}


bool androidGameIsReady( const char *inName ) {
    if( strcmp( inName, "ohol" ) != 0 && strcmp( inName, "ahap" ) != 0 &&
        strcmp( inName, "2hol" ) != 0 ) return false;
    return exists( storage + "/" + inName + "/dataVersionNumber.txt" );
}


std::string androidCurrentGame() {
    return picking ? "" : readLine( storage + "/game.txt" );
}


static void callRestart() {
#ifdef __ANDROID__
    jvalue none;
    none.j = 0;
    callActivity( "restart", "()V", none );
#else
    iosRestart();
#endif
}


void androidPlayGame( const char *inName ) {
    FILE *f = fopen( ( storage + "/game.txt" ).c_str(), "w" );
    if( f != NULL ) {
        fprintf( f, "%s\n", inName );
        fclose( f );
    }
    remove( ( storage + "/pick.flag" ).c_str() );
    callRestart();
}


void androidChangeGame() {
    FILE *f = fopen( ( storage + "/pick.flag" ).c_str(), "w" );
    if( f != NULL ) fclose( f );
    callRestart();
}


void androidShowMessage( const char *inTitle, const char *inMessage ) {
    SDL_Log( "%s: %s", inTitle, inMessage );
    SDL_ShowSimpleMessageBox( SDL_MESSAGEBOX_INFORMATION, inTitle, inMessage, window );
}


bool androidKeyboardIsShown() {
    return window != NULL && SDL_TextInputActive( window ) && SDL_ScreenKeyboardShown( window );
}


void androidShowKeyboard( bool inShow, bool inForKeys ) {
    if( window == NULL ) return;
    if( ! inShow ) {
        if( SDL_TextInputActive( window ) ) SDL_StopTextInput( window );
        return;
    }
    if( SDL_TextInputActive( window ) ) {
        if( SDL_ScreenKeyboardShown( window ) ) return;
        SDL_StopTextInput( window ); // the player closed it, and SDL thinks it is still there
    }
    SDL_PropertiesID props = SDL_CreateProperties();
    // a capital letter would be shift and that key
    SDL_SetNumberProperty( props, SDL_PROP_TEXTINPUT_CAPITALIZATION_NUMBER, SDL_CAPITALIZE_NONE );
    // autocorrect swaps in whole words, which the game only sees as more typing
    SDL_SetBooleanProperty( props, SDL_PROP_TEXTINPUT_AUTOCORRECT_BOOLEAN, false );
    SDL_StartTextInputWithProperties( window, props );
    SDL_DestroyProperties( props );
}


void androidPressKey( int inKey ) {
    SDL12_Event e;
    memset( &e, 0, sizeof( e ) );
    e.type = SDL12_KEYDOWN;
    e.key.state = 1;
    e.key.keysym.sym = inKey;
    e.key.keysym.unicode = inKey;
    pressedKeys.push_back( e );
    e.type = SDL12_KEYUP;
    e.key.state = 0;
    pressedKeys.push_back( e );
}


void androidOpenURL( const char *inURL ) {
    SDL_OpenURL( inURL );
}


char *androidGetClipboard() {
    char *text = SDL_GetClipboardText();
    char *copy = new char[ strlen( text ) + 1 ];
    strcpy( copy, text );
    SDL_free( text );
    return copy;
}


void androidSetClipboard( const char *inText ) {
    SDL_SetClipboardText( inText );
}


bool androidIsAway() {
    return away;
}


double androidSecondsSinceReturn() {
    return ( SDL_GetTicks() - returnTime ) / 1000.0;
}


// the rest is in ios/iosApp.mm for iOS
#ifdef __ANDROID__

static void callActivity( const char *inMethod, const char *inSignature, jvalue inArgument ) {
    JNIEnv *env = (JNIEnv *)SDL_GetAndroidJNIEnv();
    jobject activity = (jobject)SDL_GetAndroidActivity();
    if( env == NULL || activity == NULL ) return;
    jclass c = env->GetObjectClass( activity );
    env->CallVoidMethodA( activity, env->GetMethodID( c, inMethod, inSignature ), &inArgument );
    env->DeleteLocalRef( c );
    env->DeleteLocalRef( activity );
}


void androidStayAlive( bool inAlive ) {
    jvalue v;
    v.z = inAlive;
    callActivity( "stayAlive", "(Z)V", v );
}


void androidAliveStatus( const char *inText ) {
    JNIEnv *env = (JNIEnv *)SDL_GetAndroidJNIEnv();
    jvalue v;
    v.l = env->NewStringUTF( inText );
    callActivity( "aliveStatus", "(Ljava/lang/String;)V", v );
    env->DeleteLocalRef( v.l );
}


void androidAlert( const char *inText ) {
    JNIEnv *env = (JNIEnv *)SDL_GetAndroidJNIEnv();
    jvalue v;
    v.l = env->NewStringUTF( inText );
    callActivity( "alert", "(Ljava/lang/String;)V", v );
    env->DeleteLocalRef( v.l );
}


// --- calls that answer

template <typename T, typename F>
static T askActivity( const char *inMethod, const char *inSignature, T inFallback, F inCall ) {
    JNIEnv *env = (JNIEnv *)SDL_GetAndroidJNIEnv();
    jobject activity = (jobject)SDL_GetAndroidActivity();
    if( env == NULL || activity == NULL ) return inFallback;
    jclass c = env->GetObjectClass( activity );
    T result = inCall( env, activity, env->GetMethodID( c, inMethod, inSignature ) );
    env->DeleteLocalRef( c );
    env->DeleteLocalRef( activity );
    return result;
}


long long androidFreeBytes() {
    return askActivity<long long>( "freeBytes", "()J", -1,
        []( JNIEnv *e, jobject a, jmethodID m ) { return (long long)e->CallLongMethod( a, m ); } );
}


bool androidMicAllowed() {
    return askActivity<bool>( "micAllowed", "()Z", false,
        []( JNIEnv *e, jobject a, jmethodID m ) { return (bool)e->CallBooleanMethod( a, m ); } );
}


void androidAskMic() {
    jvalue none;
    callActivity( "askMic", "()V", none );
}


bool androidMeteredNetwork() {
    return askActivity<bool>( "meteredNetwork", "()Z", false,
        []( JNIEnv *e, jobject a, jmethodID m ) { return (bool)e->CallBooleanMethod( a, m ); } );
}


bool androidDownloadStart( const char *inURL, const char *inPath ) {
    return askActivity<bool>( "downloadStart", "(Ljava/lang/String;Ljava/lang/String;)Z", false,
        [&]( JNIEnv *e, jobject a, jmethodID m ) {
            jstring url = e->NewStringUTF( inURL );
            jstring path = e->NewStringUTF( inPath );
            bool started = e->CallBooleanMethod( a, m, url, path );
            e->DeleteLocalRef( url );
            e->DeleteLocalRef( path );
            return started;
        } );
}


int androidDownloadPoll() {
    return askActivity<int>( "downloadPoll", "()I", 2,
        []( JNIEnv *e, jobject a, jmethodID m ) { return (int)e->CallIntMethod( a, m ); } );
}


std::string androidDownloadError() {
    return askActivity<std::string>( "downloadError", "()Ljava/lang/String;", "Download failed.",
        []( JNIEnv *e, jobject a, jmethodID m ) {
            jstring s = (jstring)e->CallObjectMethod( a, m );
            const char *chars = e->GetStringUTFChars( s, NULL );
            std::string text = chars;
            e->ReleaseStringUTFChars( s, chars );
            e->DeleteLocalRef( s );
            return text;
        } );
}


void androidDownloadCancel() {
    jvalue none;
    none.j = 0;
    callActivity( "downloadCancel", "()V", none );
}

#endif
