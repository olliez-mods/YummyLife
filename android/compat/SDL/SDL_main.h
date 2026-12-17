#ifndef ANDROID_COMPAT_SDL_MAIN_INCLUDED
#define ANDROID_COMPAT_SDL_MAIN_INCLUDED

// SDLActivity looks this up in libmain.so and calls it
extern "C" __attribute__(( visibility( "default" ) )) int SDL_main( int inArgCount, char **inArgs );
#define main SDL_main

#endif
