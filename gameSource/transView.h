#ifndef TRANS_VIEW_INCLUDED
#define TRANS_VIEW_INCLUDED


#include "minorGems/game/gameGraphics.h"
#include "minorGems/game/doublePair.h"


// Drawing shared by the pages that show a recipe as four framed pictures,
// actor + target = new actor + new target, with its settings below.


typedef struct TransStrip {
        // of the first picture
        double left;
        double wide, high;
        // from one picture to the next
        double step;
    } TransStrip;


const char *getTransSlotTitle( int inSlot );


// the frame of one picture and the sign after it, returns its middle
doublePair drawTransFrame( const TransStrip &inStrip, int inSlot, double inY,
                           FloatColor inEdge );


// for a slot without an object, such as an empty hand
void drawTransWord( const TransStrip &inStrip, const char *inWord,
                    doublePair inCenter );


// returns the y below the last line drawn
double drawWrappedText( const char *inText, double inX, double inY,
                        int inPerLine, int inMaxLines );


// Settings that differ come first, lit, then the others that aren't the
// default.  The texts are transition file contents.  inWas goes before the
// old value.  inFooter may be NULL.  Returns how many differ.
int drawTransSettings( const char *inOldText, const char *inNewText,
                       char inShowOld, char inShowNew, const char *inWas,
                       double inLeft, double inY, double inBottom,
                       const char *inFooter );


#endif
