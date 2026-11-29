#include "LoadingPage.h"

#include "message.h"
#include "minorGems/game/drawUtils.h"
#include "minorGems/game/Font.h"

extern Font *smallFont;


void LoadingPage::setCurrentPhase( const char *inPhaseName ) {
    mPhaseName = inPhaseName;
    }


        
void LoadingPage::setCurrentProgress( float inProgress ) {
    mProgress = inProgress;
    }

        

void LoadingPage::draw( doublePair inViewCenter, 
                        double inViewSize ) {

    doublePair labelPos = { 0, 0 };

    drawMessage( "LOADING", labelPos, false );

    labelPos.y = -100;
    
    drawMessage( mPhaseName, labelPos, false );


    if( mShowProgress ) {
        
        // border
        setDrawColor( 1, 1, 1, 1 );
        
        drawRect( -100, -220, 
                  100, -200 );
        
        // inner black
        setDrawColor( 0, 0, 0, 1 );
        
        drawRect( -98, -218, 
                  98, -202 );
        
        
        // progress
        setDrawColor( .8, .8, .8, 1 );
        drawRect( -98, -218, 
                  -98 + mProgress * ( 98 * 2 ), -202 );
        }
    
    }



void LoadingPage::drawBar( doublePair inCenter, double inWidth,
                           double inHeight, char inShowPhaseName,
                           float inFade ) {
    double left = inCenter.x - inWidth / 2;
    double right = left + inWidth;
    double bottom = inCenter.y - inHeight / 2;
    double top = bottom + inHeight;

    // same look as the loading screen

    // border
    setDrawColor( 1, 1, 1, inFade );
    drawRect( left, bottom, right, top );

    // inner black
    setDrawColor( 0, 0, 0, inFade );
    drawRect( left + 2, bottom + 2, right - 2, top - 2 );

    // progress
    setDrawColor( .8, .8, .8, inFade );
    drawRect( left + 2, bottom + 2,
              left + 2 + mProgress * ( inWidth - 4 ), top - 2 );

    if( inShowPhaseName && mPhaseName != NULL ) {
        doublePair pos = { inCenter.x, top + 14 };

        setDrawColor( 1, 1, 1, inFade );
        smallFont->drawString( mPhaseName, pos, alignCenter );
        }

    setDrawColor( 1, 1, 1, 1 );
    }

