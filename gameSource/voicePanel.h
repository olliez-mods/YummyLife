#ifndef VOICEPANEL_INCLUDED
#define VOICEPANEL_INCLUDED

#include <string>

// The window behind the VC button: on/off, your standing, and vouching,
// reporting and muting. Coordinates are map coordinates.
namespace VoicePanel {

    void toggle();
    void close();
    bool isOpen();

    void draw();
    // each true if the panel used it
    bool mouseDown( float inX, float inY );
    bool mouseUp();
    bool scroll( int inDirection );
    bool keyDown( unsigned char inASCII );

    // a line from the voice service
    void onMessage( const std::string &inLine );
    // the connection is gone, so is what it told us
    void forget();
}

#endif
