#include "TouchHelpPage.h"

#include "buttonStyle.h"
#include "touchControls.h"

#include "minorGems/game/Font.h"


extern Font *mainFont;


TouchHelpPage::TouchHelpPage()
        : mCloseButton( mainFont, TouchControls::HELP_CLOSE_X, TouchControls::HELP_CLOSE_Y, "CLOSE" ) {
    setButtonStyle( &mCloseButton );
    addComponent( &mCloseButton );
    mCloseButton.addActionListener( this );
    }


void TouchHelpPage::actionPerformed( GUIComponent *inTarget ) {
    if( inTarget == &mCloseButton ) {
        setSignal( "back" );
        }
    }


void TouchHelpPage::draw( doublePair inViewCenter, double inViewSize ) {
    TouchControls::drawHelpPage();
    }
