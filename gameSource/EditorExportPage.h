#ifndef EDITOR_EXPORT_PAGE_INCLUDED
#define EDITOR_EXPORT_PAGE_INCLUDED




#include <string>

#include "minorGems/ui/event/ActionListener.h"
#include "minorGems/util/SimpleVector.h"

#include "minorGems/game/game.h"


#include "GamePage.h"
#include "TextButton.h"
#include "TextField.h"

#include "Picker.h"
#include "clickBoxes.h"

#include <vector>

#include "objectBank.h"

#include "keyLegend.h"


#define NUM_TREE_TRANS_TO_SHOW 1



class EditorExportPage : public GamePage, public ActionListener {
        
    public:
        EditorExportPage();
        ~EditorExportPage();

        virtual void actionPerformed( GUIComponent *inTarget );
        
        virtual void draw( doublePair inViewCenter, 
                           double inViewSize );
        
        virtual void step();
  
        virtual void makeActive( char inFresh );

        // opens the My Changes panel
        void showChanges();
                

        virtual void pointerMove( float inX, float inY );
        virtual void pointerDown( float inX, float inY );
        virtual void pointerDrag( float inX, float inY );
        virtual void pointerUp( float inX, float inY );
        
        virtual void keyDown( unsigned char inASCII );
        virtual void specialKeyDown( int inKeyCode );
        
    protected:
        
        Picker mObjectPicker;

        TextButton mObjectEditorButton;
        TextButton mBundleImportButton;
        TextButton mSyncButton;
        TextButton mChangesButton;
        TextButton mRefreshButton;
        TextButton mAllButton;
        TextButton mNoneButton;
        TextButton mPrevButton;
        TextButton mNextButton;
        
        TextButton mExportButton;
        TextButton mClearButton;
        
        TextButton mCopyIDListButton;
        TextButton mPasteIDListButton;
        

        TextField mExportTitleField;
        TextField mExportDescriptionField;

        int mSelectionIndex;

        // the clickable things in the lists
        ClickBoxes mBoxes;

        void boxClicked( int inAction, int inArg );

        void drawExportList();
        void drawAlongRow( int inRow, int inIndex, double inY );

        // changes listed under the picked lines, because they come along
        std::vector<int> mAlong;

        void updateAlong();

        // the picked objects and single lines
        int getNumPicked();

        // the heading above the come-along lines, -1 if there are none
        int getHeadingRow();

        // moves the selection off the heading
        void skipHeading( int inDirection );

        // rows the list is scrolled by, and the row under the mouse or -1
        int mListScroll;
        int mHoverIndex;

        KeyLegend mKeyLegend;

        char mSearchNeedsRedo;
        
        char mMessageGood;

        // the panel takes the place of the object search
        char mShowChanges;
        // mirror the list was made against, empty before the first compare
        std::string mListTag;
        int mChangeScroll;
        int mChangeHover;

        void startCompare();

        int getNumChanges();

        // -1 if there is no panel row there
        int getChangeRowAt( float inX, float inY );

        void scrollChanges( int inBy );

        void drawChangesPanel();

        // picked objects or ticks changed
        void selectionChanged();

        // picked objects, then the single lines ticked in My Changes
        int getNumRows();
        
        
        char *mCurrentErrorMessage;
        

        void updateVisible();

        // scrolls the list so the selected row is in view
        void scrollToSelection();

        // -1 if there is no row there
        int getRowAt( float inX, float inY );

        void scrollList( int inBy );

        void removeRow( int inRow );

        void setErrorMessage( const char *inMessage );
        
        void clearErrorMessage();
        

        // updates mSelectionIndex based on the last new object 
        // in getCurrentExportList() that is not in inOldList
        void updateSelection( SimpleVector<int> *inOldList );
        
    };



#endif
