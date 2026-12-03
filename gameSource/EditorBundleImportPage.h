#ifndef EDITOR_BUNDLE_IMPORT_PAGE_INCLUDED
#define EDITOR_BUNDLE_IMPORT_PAGE_INCLUDED


#include "minorGems/ui/event/ActionListener.h"

#include "minorGems/game/game.h"

#include "GamePage.h"
#include "TextButton.h"
#include "Picker.h"
#include "clickBoxes.h"



// Lists the .oxz bundles waiting in the import folder.
// Nothing is imported until the user asks for it.
class ImportFileInfo;


class EditorBundleImportPage : public GamePage, public ActionListener {

    public:
        EditorBundleImportPage();
        ~EditorBundleImportPage();

        virtual void actionPerformed( GUIComponent *inTarget );

        virtual void draw( doublePair inViewCenter,
                           double inViewSize );

        virtual void step();

        virtual void makeActive( char inFresh );

        virtual void pointerDown( float inX, float inY );

        virtual void pointerMove( float inX, float inY );

        virtual void pointerDrag( float inX, float inY );

        virtual void specialKeyDown( int inKeyCode );

    protected:

        // for choosing which of ours a bundle object stands for
        Picker mTargetPicker;
        TextButton mCancelPickButton;

        // bundle object being picked for, -1 for none
        int mPickObject;

        void startPicking( int inObject );
        void stopPicking();

        // the clickable things in the lists
        ClickBoxes mBoxes;

        void boxClicked( int inAction, int inArg );

        void drawObjectRow( ImportFileInfo *inInfo, int inObject,
                            double inY );

        void drawTransRow( ImportFileInfo *inInfo, int inRow, double inY );

        void applyTarget( int inObject, int inTargetID );

        TextButton mObjectEditorButton;
        TextButton mExportEditorButton;
        TextButton mLoadButton;

        TextButton mModeButton;
        TextButton mSkipIdenticalButton;
        TextButton mTransButton;

        // the list shows transitions instead of objects
        char mShowTrans;
        TextButton mStartButton;
        TextButton mRemoveButton;
        TextButton mDeleteButton;
        TextButton mUndoButton;

        TextButton mCreateSoundButton;
        TextButton mUseSoundButton;
        TextButton mEatSoundButton;
        TextButton mDecaySoundButton;

        // object row last hovered, -1 for none
        int mPreviewObject;

        // transition row last hovered
        int mPreviewTrans;

        // picture under the pointer, -1 for none
        int mHoverSlot;
        char mHoverLocal;

        // middle of each row of transition pictures, as last drawn
        // far off screen when not shown
        double mLocalCellsY;
        double mBundleCellsY;

        int mSelected;
        int mScroll;

        int mObjectScroll;

        // where the object rows were drawn, for clicks
        double mObjectRowTop;
        int mObjectRowCount;

        // rows that fit, even when the last page shows fewer
        int mObjectPageSize;

        // true if the selected file will import in replace mode
        char mModeReplace;

        char mImporting;
        float mProgress;

        // first Delete or Undo click arms it, second one does it
        char mDeleteArmed;
        char mUndoArmed;

        // imported objects and animations only load on the next start
        char mRestartNeeded;

        char *mMessage;

        // what Undo would undo, NULL if nothing
        char *mUndoDescription;

        void select( int inIndex );
        
        // moves the object list by pages
        void scrollObjects( int inPages );
        
        // rows in the list being shown
        int getListSize( ImportFileInfo *inInfo );

        void setMessage( const char *inMessage );

        void updateVisible();

        void setPreviewObject( int inIndex );

        // shows the sound buttons that the previewed object has
        void updateSoundButtons();

        void drawPreview( ImportFileInfo *inInfo );

        void drawTransPreview( ImportFileInfo *inInfo );

    };



#endif
