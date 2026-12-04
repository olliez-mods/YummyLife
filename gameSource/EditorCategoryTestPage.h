#ifndef EDITOR_CATEGORY_TEST_PAGE_INCLUDED
#define EDITOR_CATEGORY_TEST_PAGE_INCLUDED


#include "minorGems/ui/event/ActionListener.h"
#include "minorGems/util/SimpleVector.h"

#include "GamePage.h"
#include "TextButton.h"
#include "Picker.h"
#include "TextField.h"

#include "transitionBank.h"

#include <string>
#include <vector>
#include <unordered_map>
#include <stdint.h>


// YummyLife:  shows what the game will build from categories, using the
// same expansion the game runs at startup


typedef struct CatTestRow {
        int ids[4];
        int kind;
        // into mSteps, -1 for rows that aren't generated
        int step;
        std::string names;
        std::string reason;
        // shown under the list while hovered
        std::string detail;
    } CatTestRow;


typedef struct CatTestWarning {
        char serious;
        std::string text;
        // categories and objects it is about
        std::vector<int> ids;
    } CatTestWarning;



class EditorCategoryTestPage : public GamePage, public ActionListener {

    public:

        EditorCategoryTestPage();
        ~EditorCategoryTestPage();

        // what to show, -1 for none
        void setSubject( int inCategoryID, int inObjectID );

        virtual void actionPerformed( GUIComponent *inTarget );

        virtual void draw( doublePair inViewCenter,
                           double inViewSize );

        virtual void makeActive( char inFresh );

        virtual void pointerMove( float inX, float inY );
        virtual void pointerDown( float inX, float inY );

        virtual void keyDown( unsigned char inASCII );
        virtual void specialKeyDown( int inKeyCode );

    protected:

        Picker mObjectPicker;

        TextButton mBackButton;

        TextButton mResultsTabButton;
        TextButton mTryTabButton;
        TextButton mWarningsTabButton;

        TextButton mFilterButton;
        TextField mSearchField;
        TextButton mAllWarningsButton;
        TextButton mPrevButton;
        TextButton mNextButton;

        TextButton mEmptyHandButton;
        TextButton mTimeButton;
        TextButton mSwapButton;
        TextButton mClearButton;

        int mTab;

        int mCategoryID;
        int mObjectID;

        SimpleVector<CategoryGenStep> mSteps;

        // pair key to the last step that wrote it, blocked steps left out
        std::unordered_map<uint64_t, int> mMadeByKey;

        // pair key to every blocked step for it
        std::unordered_map<uint64_t, std::vector<int> > mBlockedByKey;

        std::string mSummary;
        std::vector<CatTestRow> mAllRows;
        std::vector<CatTestRow> mRows;
        int mFilter;

        std::vector<CatTestWarning> mWarnings;
        std::vector<int> mShownWarnings;
        char mShowAllWarnings;

        int mScroll;
        int mHoverRow;

        int mTryActor;
        int mTryTarget;
        // 0 actor, 1 target
        int mTrySlot;

        void rebuild();
        void buildRows();
        void buildWarnings();
        void applyFilter();
        void updateVisible();

        int getNumListed();
        int getRowsPerPage();
        void scrollBy( int inAmount );

        void drawResults();
        void drawWarnings();
        void drawTry();
    };


#endif
