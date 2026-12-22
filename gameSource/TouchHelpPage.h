#include "GamePage.h"
#include "TextButton.h"

#include "minorGems/ui/event/ActionListener.h"


// the touch controls help, from the settings and config pages
class TouchHelpPage : public GamePage, public ActionListener {

    public:

        TouchHelpPage();

        virtual void actionPerformed( GUIComponent *inTarget );

        virtual void draw( doublePair inViewCenter, double inViewSize );

    protected:
        TextButton mCloseButton;
    };
