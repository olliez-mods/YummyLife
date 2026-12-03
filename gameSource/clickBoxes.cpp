#include "clickBoxes.h"

#include "Button.h"

#include "minorGems/game/Font.h"
#include "minorGems/game/drawUtils.h"


extern Font *smallFont;



ClickBoxes::ClickBoxes()
        : mX( -10000 ),
          mY( -10000 ),
          mActive( true ) {
    }



void ClickBoxes::start( char inActive ) {
    mBoxes.clear();
    mActive = inActive;
    mHint = "";
    }



void ClickBoxes::pointerAt( float inX, float inY ) {
    mX = inX;
    mY = inY;
    }



char ClickBoxes::addBox( double inLeft, double inY, double inWide,
                         double inHigh, char inUsable, int inAction,
                         int inArg, const char *inHint ) {
    Box b = { inLeft, inY - inHigh / 2, inLeft + inWide, inY + inHigh / 2,
              inAction, inArg };

    char over = mActive && mX >= b.left && mX < b.right &&
        mY >= b.bottom && mY <= b.top;

    if( over && inHint != NULL ) {
        mHint = inHint;
        }
    if( mActive && inUsable ) {
        mBoxes.push_back( b );
        }
    return over && inUsable;
    }



// a filled rectangle with a one pixel edge
static void drawEdged( double inLeft, double inY, double inWide,
                       double inHigh, FloatColor inEdge, FloatColor inFill ) {
    double bottom = inY - inHigh / 2;
    double top = inY + inHigh / 2;

    setDrawColor( inEdge );
    drawRect( inLeft, bottom, inLeft + inWide, top );
    setDrawColor( inFill );
    drawRect( inLeft + 1, bottom + 1, inLeft + inWide - 1, top - 1 );
    }



static const FloatColor hoverEdge = { 1, 0.85, 0.3, 1 };
static const FloatColor plainEdge = { 0.55, 0.55, 0.55, 1 };
static const FloatColor plainFill = { 0.2, 0.2, 0.2, 1 };
static const FloatColor hoverFill = { 0.38, 0.38, 0.38, 1 };



void ClickBoxes::draw( double inLeft, double inY, double inWide,
                       double inHigh, const char *inLabel, int inStyle,
                       FloatColor inColor, int inAction, int inArg,
                       const char *inHint, char inAlignLeft ) {

    char over = addBox( inLeft, inY, inWide, inHigh,
                        inStyle != BOX_UNUSABLE, inAction, inArg, inHint );

    FloatColor edge = over ? hoverEdge : plainEdge;
    FloatColor fill = over ? hoverFill : plainFill;
    FloatColor text = inColor;

    if( inStyle == BOX_CHOSEN || inStyle == BOX_CALL ) {
        fill = inColor;
        edge = over ? hoverEdge : inColor;
        text.r = text.g = text.b = 0;

        if( over ) {
            // a white edge shows up against the fill
            edge.r = edge.g = edge.b = 1;
            }
        }
    else if( inStyle == BOX_UNUSABLE ) {
        edge.r = edge.g = edge.b = 0.22;
        fill.r = fill.g = fill.b = 0.08;
        text.r = text.g = text.b = 0.35;
        }

    drawEdged( inLeft, inY, inWide, inHigh, edge, fill );

    setDrawColor( text );
    doublePair pos = { inLeft + ( inAlignLeft ? 6 : inWide / 2 ), inY };
    smallFont->drawString( inLabel, pos,
                           inAlignLeft ? alignLeft : alignCenter );
    setDrawColor( 1, 1, 1, 1 );
    }



void ClickBoxes::drawRow( double inLeft, double inY, double inWide,
                          double inHigh, FloatColor inFill,
                          FloatColor inHoverFill, int inAction, int inArg,
                          const char *inHint ) {

    char over = addBox( inLeft, inY, inWide, inHigh, true,
                        inAction, inArg, inHint );

    setDrawColor( over ? inHoverFill : inFill );
    drawRect( inLeft, inY - inHigh / 2, inLeft + inWide, inY + inHigh / 2 );
    setDrawColor( 1, 1, 1, 1 );
    }



void ClickBoxes::drawTick( double inLeft, double inY, double inWide,
                           double inHigh, const char *inLabel, int inTick,
                           FloatColor inColor, int inAction, int inArg,
                           const char *inHint ) {

    char over = addBox( inLeft, inY, inWide, inHigh, true,
                        inAction, inArg, inHint );

    drawEdged( inLeft, inY, inWide, inHigh,
               over ? hoverEdge : plainEdge, over ? hoverFill : plainFill );

    doublePair box = { inLeft + 10, inY };
    setDrawColor( 0.8, 0.8, 0.8, 1 );
    drawRect( box, 6, 6 );
    setDrawColor( 0.1, 0.1, 0.1, 1 );
    drawRect( box, 4.5, 4.5 );

    if( inTick == 1 ) {
        setDrawColor( inColor );
        drawRect( box, 3, 3 );
        }
    else if( inTick == 2 ) {
        setDrawColor( 0.55, 0.75, 1, 1 );
        drawRect( box, 3, 1.5 );
        }
    setDrawColor( inColor );
    doublePair pos = { inLeft + 21, inY };
    smallFont->drawString( inLabel, pos, alignLeft );
    setDrawColor( 1, 1, 1, 1 );
    }



char ClickBoxes::click( float inX, float inY, int *outAction, int *outArg ) {
    // the last drawn is on top
    for( size_t i=mBoxes.size(); i-- > 0; ) {
        const Box &b = mBoxes[i];

        if( inX >= b.left && inX < b.right &&
            inY >= b.bottom && inY <= b.top ) {
            *outAction = b.action;
            *outArg = b.arg;
            return true;
            }
        }
    return false;
    }



void ClickBoxes::hintFor( Button &inButton, const char *inHint ) {
    if( inButton.isVisible() && inButton.isMouseOver() ) {
        mHint = inHint;
        }
    }



const char *ClickBoxes::getHint() {
    return mHint.size() > 0 ? mHint.c_str() : NULL;
    }
