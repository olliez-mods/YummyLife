// YummyLife: this file is new in YummyLife (not part of OneLife, AHAP or
// 2HOL).  See DropDownSet.h.

#include "DropDownSet.h"

#include "minorGems/util/stringUtils.h"
#include "minorGems/game/drawUtils.h"
#include "minorGems/game/gameGraphics.h"
#include "minorGems/game/game.h"
#include "minorGems/graphics/openGL/KeyboardHandlerGL.h"

#include <math.h>


static const double textPadding = 12;
static const double arrowSpace = 36;

// distance from right edge of box to center of arrow (and selection marker)
static const double arrowInset = 28;


DropDownSet::DropDownSet( Font *inDisplayFont, double inX, double inY,
                          int inNumItems, const char **inItemNames,
                          double inWide )
        : PageComponent( inX, inY ),
          mDisplayFont( inDisplayFont ),
          mNumItems( inNumItems ),
          mItemNames( new char *[ inNumItems ] ),
          mWide( inWide ),
          mRowHigh( inDisplayFont->getFontHeight() * 1.5 ),
          mPixWidth( inDisplayFont->getFontHeight() / 8 ),
          mActive( true ),
          mOpen( false ),
          mSelectedItem( 0 ),
          mHighlightRow( -1 ),
          mHeaderHover( false ),
          mDeferListDraw( false ) {

    double widest = 0;

    for( int i=0; i<mNumItems; i++ ) {
        mItemNames[i] = stringDuplicate( inItemNames[i] );

        double w = mDisplayFont->measureString( mItemNames[i] );
        if( w > widest ) {
            widest = w;
            }
        }

    if( mWide <= 0 ) {
        mWide = widest + 2 * textPadding + arrowSpace;
        }
    }



DropDownSet::~DropDownSet() {
    for( int i=0; i<mNumItems; i++ ) {
        delete [] mItemNames[i];
        }
    delete [] mItemNames;
    }



void DropDownSet::setActive( char inActive ) {
    mActive = inActive;

    if( ! mActive ) {
        close();
        }
    }



char DropDownSet::isActive() {
    return mActive;
    }



void DropDownSet::setVisible( char inIsVible ) {
    PageComponent::setVisible( inIsVible );

    if( ! mVisible ) {
        close();
        }
    }



int DropDownSet::getSelectedItem() {
    return mSelectedItem;
    }



void DropDownSet::setSelectedItem( int inIndex ) {
    if( inIndex >= 0 && inIndex < mNumItems ) {
        mSelectedItem = inIndex;
        }
    }



const char *DropDownSet::getSelectedItemName() {
    if( mNumItems == 0 ) {
        return "";
        }
    return mItemNames[ mSelectedItem ];
    }



void DropDownSet::open() {
    if( mNumItems == 0 ) {
        return;
        }
    mOpen = true;
    mHighlightRow = mSelectedItem;

    // block all clicks from reaching siblings while open
    setHogMouseEvents( true );
    }



void DropDownSet::close() {
    if( mOpen ) {
        mOpen = false;
        mHighlightRow = -1;
        setHogMouseEvents( false );
        }
    }



void DropDownSet::choose( int inIndex ) {
    char changed = ( inIndex != mSelectedItem );

    mSelectedItem = inIndex;

    close();

    if( changed ) {
        fireActionPerformed( this );
        }
    }



void DropDownSet::clearState() {
    mHeaderHover = false;

    // base_clearState has already cleared our parent's hog pointer
    // if it was part of this clear, so just reset our own state
    mOpen = false;
    mHighlightRow = -1;
    }



double DropDownSet::getRowCenterY( int inIndex ) {
    // list hangs below the header, rows touching
    return - mRowHigh * ( inIndex + 1 );
    }



int DropDownSet::getRowAt( float inX, float inY ) {
    if( fabs( inX ) >= mWide / 2 ) {
        return -2;
        }

    if( fabs( inY ) < mRowHigh / 2 ) {
        return -1;
        }

    if( mOpen ) {
        for( int i=0; i<mNumItems; i++ ) {
            if( fabs( inY - getRowCenterY( i ) ) < mRowHigh / 2 ) {
                return i;
                }
            }
        }

    return -2;
    }



void DropDownSet::pointerMove( float inX, float inY ) {
    int row = getRowAt( inX, inY );

    mHeaderHover = ( row == -1 );

    if( mOpen ) {
        // only change highlight when pointer is actually on a row, so
        // keyboard highlight doesn't vanish when pointer is idle elsewhere
        if( row >= 0 ) {
            mHighlightRow = row;
            }
        }
    }



void DropDownSet::pointerDown( float inX, float inY ) {
    int row = getRowAt( inX, inY );

    if( ! mOpen ) {
        if( row == -1 ) {
            open();
            }
        return;
        }

    // open:  we are hogging events, so every click arrives here
    if( row >= 0 ) {
        choose( row );
        }
    else {
        // header again, or click outside
        close();
        }
    }



void DropDownSet::keyDown( unsigned char inASCII ) {
    if( ! mOpen ) {
        return;
        }

    if( inASCII == 27 ) {
        // escape
        close();
        }
    else if( inASCII == 13 || inASCII == 10 ) {
        // enter
        if( mHighlightRow >= 0 ) {
            choose( mHighlightRow );
            }
        else {
            close();
            }
        }
    }



void DropDownSet::specialKeyDown( int inKeyCode ) {
    if( ! mOpen ) {
        return;
        }

    if( inKeyCode == MG_KEY_DOWN ) {
        if( mHighlightRow < mNumItems - 1 ) {
            mHighlightRow++;
            }
        }
    else if( inKeyCode == MG_KEY_UP ) {
        if( mHighlightRow > 0 ) {
            mHighlightRow--;
            }
        }
    }



static void drawFramedRect( double inLeft, double inBottom,
                            double inRight, double inTop,
                            double inBorder ) {
    setDrawColor( 1, 1, 1, 1 );
    drawRect( inLeft, inBottom, inRight, inTop );

    setDrawColor( 0, 0, 0, 1 );
    drawRect( inLeft + inBorder, inBottom + inBorder,
              inRight - inBorder, inTop - inBorder );
    }



void DropDownSet::draw() {

    // closed box (also the header while open)
    drawFramedRect( - mWide / 2, - mRowHigh / 2,
                    mWide / 2, mRowHigh / 2,
                    mPixWidth );

    if( mHeaderHover || mOpen ) {
        // brighter inner outline on hover
        setDrawColor( 1, 1, 1, 0.25 );
        drawRect( - mWide / 2 + mPixWidth, - mRowHigh / 2 + mPixWidth,
                  mWide / 2 - mPixWidth, mRowHigh / 2 - mPixWidth );
        }

    setDrawColor( 1, 1, 1, 1 );

    doublePair textPos = { - mWide / 2 + textPadding, -2 };

    mDisplayFont->drawString( getSelectedItemName(), textPos, alignLeft );


    // down arrow (up arrow while open), built from stacked rects
    {
        double arrowCenterX = mWide / 2 - arrowInset;
        double step = mPixWidth * 0.7;
        int rows = 4;

        for( int r=0; r<rows; r++ ) {
            // widest row at the "back" of the arrow, 1 pixel at the point
            int rowFromPoint = mOpen ? ( rows - 1 - r ) : r;

            double halfWide = ( rows - 1 - rowFromPoint + 0.5 ) * step;

            double y = ( r - rows / 2.0 ) * step;

            drawRect( arrowCenterX - halfWide, y,
                      arrowCenterX + halfWide, y + step );
            }
    }


    if( mOpen && ! mDeferListDraw ) {
        drawList();
        }
    }



void DropDownSet::drawOpenList() {
    if( ! mOpen || ! isVisible() ) {
        return;
        }

    // we are called from the parent's draw(), where the view is centered
    // on the parent, so shift to our own center like base_draw does
    doublePair oldViewCenter = getViewCenterPosition();

    setViewCenterPosition( oldViewCenter.x - mX,
                           oldViewCenter.y - mY );

    drawList();

    setViewCenterPosition( oldViewCenter.x, oldViewCenter.y );
    }



void DropDownSet::drawList() {
    // list panel
    drawFramedRect( - mWide / 2, getRowCenterY( mNumItems - 1 ) - mRowHigh / 2,
                    mWide / 2, - mRowHigh / 2,
                    mPixWidth );

    for( int i=0; i<mNumItems; i++ ) {
        double y = getRowCenterY( i );

        char highlighted = ( i == mHighlightRow );

        if( highlighted ) {
            setDrawColor( 1, 1, 1, 1 );
            drawRect( - mWide / 2 + mPixWidth, y - mRowHigh / 2 + mPixWidth,
                      mWide / 2 - mPixWidth, y + mRowHigh / 2 - mPixWidth );
            setDrawColor( 0, 0, 0, 1 );
            }
        else {
            setDrawColor( 1, 1, 1, 1 );
            }

        doublePair pos = { - mWide / 2 + textPadding, y - 2 };

        mDisplayFont->drawString( mItemNames[i], pos, alignLeft );

        if( i == mSelectedItem ) {
            // small square marker on the right for the current choice
            double markerX = mWide / 2 - arrowInset;
            drawRect( markerX - mPixWidth, y - mPixWidth,
                      markerX + mPixWidth, y + mPixWidth );
            }
        }
    }
