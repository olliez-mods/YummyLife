#ifndef GAME_PICKER_PAGE_INCLUDED
#define GAME_PICKER_PAGE_INCLUDED

#include "GamePage.h"
#include "TextButton.h"

#include "minorGems/ui/event/ActionListener.h"

#include <string>


// Android: picks OHOL, AHAP or 2HOL before anything loads, and downloads their
// data. Each game has its own folder next to this one, see androidApp.h.
class GamePickerPage : public GamePage, public ActionListener {

    public:

        GamePickerPage();
        ~GamePickerPage();

        virtual void draw( doublePair inViewCenter, double inViewSize );
        virtual void step();
        virtual void actionPerformed( GUIComponent *inTarget );
        virtual void makeActive( char inFresh );

    protected:

        static const int NUM_GAMES = 3;

        TextButton *mPlayButtons[ NUM_GAMES ];
        TextButton *mDownloadButtons[ NUM_GAMES ];
        TextButton *mDeleteButtons[ NUM_GAMES ];
        TextButton mCancelButton;

        int mBusy;          // the game downloading or being removed, -1 if none
        char mRemoving;
        int mConfirmDelete; // asked to confirm removing its data, -1 if not
        int mConfirm;       // asked to confirm a download on mobile data, -1 if not
        std::string mMessage;
        char mMessageIsError;
        int mVersions[ NUM_GAMES ];  // -1 if not downloaded

        void refresh();
        void startDownload( int inGame );
        void startRemove( int inGame );
    };

#endif
