#ifndef CLICK_BOXES_INCLUDED
#define CLICK_BOXES_INCLUDED


#include <string>
#include <vector>

#include "minorGems/game/gameGraphics.h"


// a button
#define BOX_PLAIN 0
// the chosen one, filled with the colour
#define BOX_CHOSEN 1
// can't be used right now, only its hint works
#define BOX_UNUSABLE 2
// filled, to be noticed
#define BOX_CALL 3


class Button;


// Clickable things made while drawing, such as in list rows.  Each is
// drawn, lit on hover and hit tested from one call, so anything that can
// be clicked looks it.
class ClickBoxes {

    public:
        ClickBoxes();

        // forgets the last frame's boxes, call before drawing
        // nothing lights up or takes clicks if not active
        void start( char inActive );

        void pointerAt( float inX, float inY );

        // the colour is the text's, or the fill's for chosen and call
        void draw( double inLeft, double inY, double inWide, double inHigh,
                   const char *inLabel, int inStyle, FloatColor inColor,
                   int inAction, int inArg, const char *inHint,
                   char inAlignLeft = false );

        // the background of a list row that can be clicked, boxes drawn on
        // it afterwards take their own clicks
        void drawRow( double inLeft, double inY, double inWide, double inHigh,
                      FloatColor inFill, FloatColor inHoverFill,
                      int inAction, int inArg, const char *inHint );

        // a button with a tick box before its label
        // inTick is 0 for empty, 1 for ticked, 2 for a dash
        void drawTick( double inLeft, double inY, double inWide,
                       double inHigh, const char *inLabel, int inTick,
                       FloatColor inColor, int inAction, int inArg,
                       const char *inHint );

        // false if nothing usable is there
        char click( float inX, float inY, int *outAction, int *outArg );

        // gives a real button a hint while the pointer is on it, call after
        // start
        void hintFor( Button &inButton, const char *inHint );

        // for the box or button under the pointer, NULL if none
        const char *getHint();

    protected:

        typedef struct Box {
                double left, bottom, right, top;
                int action, arg;
            } Box;

        std::vector<Box> mBoxes;

        float mX, mY;
        char mActive;

        std::string mHint;

        // remembers the box, true if the pointer is on a usable one
        char addBox( double inLeft, double inY, double inWide, double inHigh,
                     char inUsable, int inAction, int inArg,
                     const char *inHint );

    };


#endif
