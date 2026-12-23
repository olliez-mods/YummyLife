#ifndef TOUCHCONTROLS_INCLUDED
#define TOUCHCONTROLS_INCLUDED

// Plays the game with fingers, the left side of the screen walks and the right side acts.
// On a computer the mouse is one finger and secondFingerKey rests another one on the
// other side. Coordinates are world coordinates.
namespace TouchControls {

    extern bool enabled;
    extern bool debug;                  // name the gestures, write touchLog.txt
    extern unsigned char secondFingerKey;
    extern int tapSlop, swipeDistance;  // pixels of a 1280 wide screen
    extern int swipeMs, holdMs, menuMs, restMs;
    extern int straightDegrees;
    extern int steerTiles, aimPercent;
    extern bool helpSeen;               // the help shows on the first life

    // only walks to a chosen target go on along a road by themselves
    bool allowsRoadRun();

    // each true if the event was used up
    bool pointerDown( float inX, float inY );
    bool pointerUp( float inX, float inY );
    bool keyDown( unsigned char inASCII );
    bool keyUp( unsigned char inASCII );

    void pointerDrag( float inX, float inY );
    void step();
    void draw();
    void reset();

    // while it is, gestures are only practice
    bool helpIsOpen();

    // the help on a page of its own, which brings its own close button there
    void drawHelpPage();
    // top right, clear of the home bar and the camera cutout
    const double HELP_CLOSE_X = 520, HELP_CLOSE_Y = 300, HELP_CLOSE_W = 180, HELP_CLOSE_H = 70;
}

#endif
