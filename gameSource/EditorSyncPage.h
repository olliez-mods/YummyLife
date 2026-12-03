#ifndef EDITOR_SYNC_PAGE_INCLUDED
#define EDITOR_SYNC_PAGE_INCLUDED


#include <string>

#include "minorGems/ui/event/ActionListener.h"

#include "minorGems/game/game.h"

#include "GamePage.h"
#include "TextButton.h"
#include "TextField.h"
#include "clickBoxes.h"


// Downloads a version of the game's data and replaces ours with it.
class EditorSyncPage : public GamePage, public ActionListener {

    public:
        EditorSyncPage();
        ~EditorSyncPage();

        virtual void actionPerformed( GUIComponent *inTarget );

        virtual void draw( doublePair inViewCenter,
                           double inViewSize );

        virtual void step();

        virtual void makeActive( char inFresh );

        virtual void pointerMove( float inX, float inY );
        virtual void pointerDrag( float inX, float inY );
        virtual void pointerUp( float inX, float inY );

        virtual void specialKeyDown( int inKeyCode );

    protected:

        TextButton mBackButton;
        TextButton mChangesButton;

        TextButton mOHOLButton;
        TextButton mAHAPButton;
        TextButton mCustomButton;

        TextField mRepoField;

        TextButton mFetchButton;
        TextButton mNewerButton;
        TextButton mOlderButton;

        TextButton mDownloadButton;
        TextButton mSavedButton;
        TextButton mReplaceButton;
        TextButton mCancelButton;
        TextButton mQuitButton;

        // the version rows, and the hint line
        ClickBoxes mBoxes;

        void drawVersionList();

        void drawHint();

        // -1 before the first visit
        int mSource;
        // source the version list came from
        int mListSource;

        int mSelected;
        int mScroll;

        char mHasMirror;
        int mMirrorSource;
        std::string mMirrorTag;
        int mLocalVersion;

        void readLocalInfo();

        void setSource( int inSource );

        // 0 when the list doesn't belong to the picked source
        int getNumVersions();

        void select( int inIndex );

        // the selected version is the one in the mirror
        char isSavedSelected();

        void updateVisible();

    };


#endif
