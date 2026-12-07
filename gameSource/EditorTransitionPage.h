#ifndef EDITOR_TRANSITION_PAGE_INCLUDED
#define EDITOR_TRANSITION_PAGE_INCLUDED


#include <string>


#include "minorGems/ui/event/ActionListener.h"
#include "minorGems/util/SimpleVector.h"

#include "minorGems/game/game.h"


#include "GamePage.h"
#include "TextButton.h"
#include "TextField.h"
#include "SpriteButton.h"

#include "CheckboxButton.h"

#include "Picker.h"

#include "clickBoxes.h"

#include "transitionBank.h"
#include "objectBank.h"



// rows in each of the two transition lists
#define NUM_TRANS_ROWS 5



// what tells one saved transition from another
typedef struct TransKey {
        int actor, target;
        char lastUseActor, lastUseTarget;
    } TransKey;


// what Save would write for what is on screen
typedef struct TransValues {
        TransKey key;
        int newActor, newTarget;
        char reverseUseActor, reverseUseTarget;
        char noUseActor, noUseTarget;
        int decay, move, moveDist;
        float actorFraction, targetFraction;
        std::string comment;
    } TransValues;


// enough to put the screen back
typedef struct TransSnapshot {
        TransKey bankKey;
        TransRecord screen;
        TransValues values;
    } TransSnapshot;


typedef struct TransList {
        // as shown, with blanks and people filled in
        TransRecord records[NUM_TRANS_ROWS];
        TransKey keys[NUM_TRANS_ROWS];
        // 0 for normal, 1 for category-based, 2 for pattern-based
        int types[NUM_TRANS_ROWS];
        int num, skip, total;
    } TransList;



class EditorTransitionPage : public GamePage, public ActionListener {

    public:
        EditorTransitionPage();
        ~EditorTransitionPage();

        void clearUseOfObject( int inObjectID );


        virtual void actionPerformed( GUIComponent *inTarget );

        virtual void draw( doublePair inViewCenter,
                           double inViewSize );

        virtual void step();

        virtual void makeActive( char inFresh );


        virtual void pointerMove( float inX, float inY );
        virtual void pointerDown( float inX, float inY );
        virtual void pointerDrag( float inX, float inY );

    protected:

        TextField mAutoDecayTimeField;

        CheckboxButton mLastUseActorCheckbox;
        CheckboxButton mLastUseTargetCheckbox;

        CheckboxButton mReverseUseActorCheckbox;
        CheckboxButton mReverseUseTargetCheckbox;

        CheckboxButton mNoUseActorCheckbox;
        CheckboxButton mNoUseTargetCheckbox;

        TextField mDesiredMoveDistField;

        TextField mActorMinUseFractionField, mTargetMinUseFractionField;

        Picker mObjectPicker;

        Picker mObjectPickerAlt;

        TextButton mObjectEditorButton;
        TextButton mCategoryEditorButton;

        SpriteButton mSwapActorButton;
        SpriteButton mSwapTargetButton;

        SpriteButton mSwapTopButton;
        SpriteButton mSwapBottomButton;

        TextField mCommentField;

        Button *mPickButtons[4];

        TextButton *mClearButtons[4];

        ClickBoxes mBoxes;

        float mMouseX, mMouseY;

        // for the list picture under the pointer, empty if none
        std::string mHoverName;
        doublePair mHoverPos;


        TransRecord mCurrentTransition;

        int mCurrentlyReplacing;

        // object the two lists are about
        int mLastSearchID;

        // makes it, then uses it
        TransList mLists[2];


        // the saved transition being worked on
        char mLoaded;
        TransSnapshot mLoadedSnapshot;

        // action waiting for a second click, -1 for none
        int mConfirm;


        // after Save, the use settings are cleared when an object changes
        char mClearUseOnChange;
        int mSavedSlots[4];
        float mSavedFractions[2];

        const char *mNote;
        char *mCommentCopy;

        void holdComment( const char *inComment );
        void readFields();
        void clearUseIfNewRecipe();

        void checkIfSaveVisible();
        void updateUseVisible();

        void redoTransSearches( int inObjectID, char inClearSkip );
        void fillList( int inWhich, char inJumpToLoaded );

        char isComplete();
        void getValues( TransValues *outValues );
        TransKey getKeyToWrite( const TransValues &inValues );
        int getState( const TransValues &inValues );

        void takeSnapshot( TransSnapshot *outSnapshot, TransKey inBankKey );
        void showSnapshot( const TransSnapshot &inSnapshot );
        void loadRecord( const TransRecord &inShown, TransKey inBankKey );

        void save( TransKey inKey );
        void deleteLoaded();
        void blank();

        void doBoxAction( int inAction, int inArg );

        void drawRecipe();
        void drawList( int inWhich, double inTop );
        void drawStatus();
        void drawHoverName();

    };



#endif
