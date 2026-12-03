#include "EditorBundleImportPage.h"

#include <math.h>

#include "minorGems/game/game.h"
#include "minorGems/game/Font.h"
#include "minorGems/game/drawUtils.h"

#include "minorGems/util/stringUtils.h"

#include "message.h"

#include "importer.h"
#include "ObjectPickable.h"
#include "TextField.h"
#include "importPreview.h"
#include "objectBank.h"



extern Font *mainFont;
extern Font *smallFont;



#define ROW_TOP 205
#define ROW_HIGH 24
#define NUM_ROWS 5

// picture of the hovered object, under the bundle list
#define PREVIEW_TOP 68
#define PREVIEW_BOTTOM -102
#define SOUND_HEADING_Y -114
#define SOUND_BUTTON_Y -142

// the transition picture view uses the sound area too
#define TRANS_BOTTOM -165
#define CELL_WIDE 76
#define CELL_HIGH 56
#define CELL_STEP 96

#define LIST_LEFT -620
#define LIST_RIGHT -256

#define DETAIL_LEFT -216
#define DETAIL_RIGHT 625

#define OBJECT_ROW_HIGH 16
#define MAX_OBJECT_ROWS 12
#define OBJECT_ROWS_BOTTOM -170

// columns of an object row, from DETAIL_LEFT
#define COMPARE_COLUMN 370
#define NOTE_COLUMN 540
#define PICK_WIDE 120


static ObjectPickable targetPickable;



EditorBundleImportPage::EditorBundleImportPage()
        : mTargetPicker( &targetPickable, -440, 20 ),
          mCancelPickButton( smallFont, -440, -240, "Cancel" ),
          mPickObject( -1 ),
          mObjectEditorButton( mainFont, 0, 285, "Objects" ),
          mExportEditorButton( mainFont, -165, 285, "Export" ),
          mLoadButton( mainFont, 300, 260, "Load Imports" ),
          mModeButton( smallFont, -540, -240, "Mode: ADD" ),
          mSkipIdenticalButton( smallFont, 480, -240, "Skip Identical" ),
          mTransButton( smallFont, 270, -240, "Show Transitions" ),
          mShowTrans( false ),
          mStartButton( smallFont, -370, -240, "Start Import" ),
          mRemoveButton( smallFont, -200, -240, "Remove Import" ),
          mDeleteButton( smallFont, -30, -240, "Delete Import" ),
          mUndoButton( smallFont, -540, -184, "Undo Last Import" ),
          mCreateSoundButton( smallFont, -575, SOUND_BUTTON_Y, "Create" ),
          mUseSoundButton( smallFont, -483, SOUND_BUTTON_Y, "Use" ),
          mEatSoundButton( smallFont, -391, SOUND_BUTTON_Y, "Eat" ),
          mDecaySoundButton( smallFont, -299, SOUND_BUTTON_Y, "Decay" ),
          mPreviewObject( -1 ),
          mPreviewTrans( 0 ),
          mHoverSlot( -1 ),
          mHoverLocal( false ),
          mLocalCellsY( -10000 ),
          mBundleCellsY( -10000 ),
          mSelected( -1 ),
          mScroll( 0 ),
          mObjectScroll( 0 ),
          mObjectRowTop( 0 ),
          mObjectRowCount( 0 ),
          mObjectPageSize( 1 ),
          mMoreAboveY( -10000 ),
          mMoreBelowY( -10000 ),
          mModeReplace( false ),
          mImporting( false ),
          mProgress( 0 ),
          mDeleteArmed( false ),
          mUndoArmed( false ),
          mRestartNeeded( false ),
          mMessage( NULL ),
          mUndoDescription( NULL ) {

    addComponent( &mTargetPicker );
    mTargetPicker.addActionListener( this );
    addComponent( &mCancelPickButton );
    mCancelPickButton.addActionListener( this );

    addComponent( &mObjectEditorButton );
    addComponent( &mExportEditorButton );
    addComponent( &mLoadButton );
    addComponent( &mModeButton );
    addComponent( &mSkipIdenticalButton );
    addComponent( &mTransButton );
    addComponent( &mStartButton );
    addComponent( &mRemoveButton );
    addComponent( &mDeleteButton );
    addComponent( &mUndoButton );

    // packed left to right, each sized for its longest label
    TextButton *row[4] = { &mModeButton, &mStartButton,
                           &mRemoveButton, &mDeleteButton };
    const char *widest[4] = { "Mode: REPLACE", "Start Import",
                              "Remove Import", "Really Delete?" };
    const char *initial[4] = { "Mode: ADD", "Start Import",
                               "Remove Import", "Delete Import" };
    double left = LIST_LEFT;

    for( int i=0; i<4; i++ ) {
        row[i]->setLabelText( widest[i] );
        double wide = row[i]->getWidth();
        row[i]->setLabelText( initial[i] );

        row[i]->setPosition( left + wide / 2, -240 );
        left += wide + 8;
        }

    mObjectEditorButton.addActionListener( this );
    mExportEditorButton.addActionListener( this );
    mLoadButton.addActionListener( this );
    mModeButton.addActionListener( this );
    mSkipIdenticalButton.addActionListener( this );
    mTransButton.addActionListener( this );
    mStartButton.addActionListener( this );
    mRemoveButton.addActionListener( this );
    mDeleteButton.addActionListener( this );
    mUndoButton.addActionListener( this );

    TextButton *soundButtons[4] = { &mCreateSoundButton, &mUseSoundButton,
                                    &mEatSoundButton, &mDecaySoundButton };
    for( int i=0; i<4; i++ ) {
        addComponent( soundButtons[i] );
        soundButtons[i]->addActionListener( this );
        }

    updateVisible();
    }



EditorBundleImportPage::~EditorBundleImportPage() {
    if( mMessage != NULL ) {
        delete [] mMessage;
        }
    if( mUndoDescription != NULL ) {
        delete [] mUndoDescription;
        }
    }



void EditorBundleImportPage::setMessage( const char *inMessage ) {
    if( mMessage != NULL ) {
        delete [] mMessage;
        mMessage = NULL;
        }

    if( inMessage != NULL ) {
        mMessage = stringDuplicate( inMessage );
        }
    }



void EditorBundleImportPage::updateVisible() {
    ImportFileInfo *info = NULL;

    if( mSelected >= 0 ) {
        info = importGetFileInfo( mSelected );
        }

    char canAct = ( info != NULL && ! mImporting );
    char canImport = ( canAct && info->mScanned );

    mObjectEditorButton.setVisible( ! mImporting );
    mExportEditorButton.setVisible( ! mImporting );
    mLoadButton.setVisible( ! mImporting );

    mModeButton.setVisible( canImport );

    char anyIdentical = false;

    if( canImport ) {
        for( int i=0; i<info->mObjectStates.size(); i++ ) {
            if( info->mObjectStates.getElementDirect( i ) ==
                IMPORT_STATE_IDENTICAL ) {
                anyIdentical = true;
                break;
                }
            }
        }
    char anyTrans = ( canImport && info->mTransRows.size() > 0 );

    if( ! anyTrans ) {
        mShowTrans = false;
        }
    mTransButton.setVisible( anyTrans );
    mTransButton.setLabelText( mShowTrans ?
                               "Show Objects" : "Show Transitions" );

    mSkipIdenticalButton.setVisible( anyIdentical && ! mShowTrans );
    mStartButton.setVisible( canImport );
    mRemoveButton.setVisible( canAct );
    mDeleteButton.setVisible( canAct );

    if( mUndoDescription != NULL ) {
        delete [] mUndoDescription;
        }
    mUndoDescription = importGetUndoDescription();

    mUndoButton.setVisible( mUndoDescription != NULL && ! mImporting );

    char picking = ( mPickObject != -1 );

    mTargetPicker.setVisible( picking );
    mCancelPickButton.setVisible( picking );

    if( picking ) {
        TextButton *hidden[7] = { &mLoadButton, &mModeButton, &mStartButton,
                                  &mRemoveButton, &mDeleteButton,
                                  &mSkipIdenticalButton, &mTransButton };
        for( int i=0; i<7; i++ ) {
            hidden[i]->setVisible( false );
            }
        mUndoButton.setVisible( false );
        }

    updateSoundButtons();
    }



void EditorBundleImportPage::updateSoundButtons() {
    TextButton *buttons[4] = { &mCreateSoundButton, &mUseSoundButton,
                               &mEatSoundButton, &mDecaySoundButton };
    const char *names[4] = { "Create", "Use", "Eat", "Decay" };

    ImportFileInfo *info = NULL;

    if( mSelected >= 0 ) {
        info = importGetFileInfo( mSelected );
        }

    for( int i=0; i<4; i++ ) {
        int state = 0;

        if( info != NULL && ! mImporting && ! mShowTrans &&
            mPickObject == -1 && mPreviewObject >= 0 ) {
            state = importPreviewSoundState( info, mPreviewObject, i );
            }

        if( state != 0 ) {
            // + marks a sound we don't have yet
            char *label = autoSprintf( "%s%s", names[i],
                                       state == 2 ? " +" : "" );
            buttons[i]->setLabelText( label );
            delete [] label;
            }
        buttons[i]->setVisible( state != 0 );
        }
    }



void EditorBundleImportPage::setPreviewObject( int inIndex ) {
    if( inIndex != mPreviewObject ) {
        mPreviewObject = inIndex;
        updateSoundButtons();
        }
    }



// the object list shows what was exported, then a heading, then the objects
// that are only there for the transitions
// returns the object index for a row, or -1 for the heading
static int getRowObject( ImportFileInfo *inInfo, int inRow ) {
    int row = 0;

    for( int pass=0; pass<2; pass++ ) {
        char headingDone = false;

        for( int i=0; i<inInfo->mObjectFlags.size(); i++ ) {
            char isRef = ( inInfo->mObjectFlags.getElementDirect( i ) ==
                           IMPORT_FLAG_REF );

            if( isRef != ( pass == 1 ) ) {
                continue;
                }
            if( isRef && ! headingDone ) {
                if( row == inRow ) {
                    return -1;
                    }
                row++;
                headingDone = true;
                }
            if( row == inRow ) {
                return i;
                }
            row++;
            }
        }
    return -1;
    }



static int getNumNeeded( ImportFileInfo *inInfo ) {
    int num = 0;

    for( int i=0; i<inInfo->mObjectFlags.size(); i++ ) {
        if( inInfo->mObjectFlags.getElementDirect( i ) == IMPORT_FLAG_REF ) {
            num++;
            }
        }
    return num;
    }



// for a needed object, skipping usually means ours is used instead
static const char *getNeededActionName( int inAction, int inState ) {
    if( inAction == IMPORT_ACTION_REPLACE ) {
        return "REPLACE";
        }
    if( inAction == IMPORT_ACTION_ADD ) {
        return "ADD";
        }
    if( inState == IMPORT_STATE_IDENTICAL ) {
        return "HAVE";
        }
    if( inState == IMPORT_STATE_SAME_NAME ) {
        return "YOURS";
        }
    return "SKIP";
    }



void EditorBundleImportPage::select( int inIndex ) {
    mSelected = inIndex;
    mObjectScroll = 0;

    clearImportPreview();

    mPreviewTrans = 0;
    mHoverSlot = -1;
    mPreviewObject = -1;
    ImportFileInfo *selected = importGetFileInfo( mSelected );

    if( selected != NULL && selected->mObjectIDs.size() > 0 ) {
        mPreviewObject = getRowObject( selected, 0 );

        if( mPreviewObject == -1 ) {
            mPreviewObject = getRowObject( selected, 1 );
            }
        }
    mShowTrans = false;
    mPickObject = -1;

    mDeleteArmed = false;
    mDeleteButton.setLabelText( "Delete Import" );

    mUndoArmed = false;
    mUndoButton.setLabelText( "Undo Last Import" );

    ImportFileInfo *info = importGetFileInfo( mSelected );

    if( info != NULL ) {
        mModeReplace = false;

        if( mModeReplace ) {
            mModeButton.setLabelText( "Mode: REPLACE" );
            }
        else {
            mModeButton.setLabelText( "Mode: ADD" );
            }

        if( mSelected < mScroll ) {
            mScroll = mSelected;
            }
        if( mSelected >= mScroll + NUM_ROWS ) {
            mScroll = mSelected - NUM_ROWS + 1;
            }
        }

    updateVisible();
    }



// cuts long text to fit, ending in .. so it is clear that it was cut
// destroyed by caller
static char *fitText( const char *inText, int inMaxChars ) {
    int length = (int)strlen( inText );

    if( length <= inMaxChars ) {
        return stringDuplicate( inText );
        }

    char *cut = new char[ inMaxChars + 1 ];

    memcpy( cut, inText, inMaxChars - 2 );
    cut[ inMaxChars - 2 ] = '.';
    cut[ inMaxChars - 1 ] = '.';
    cut[ inMaxChars ] = '\0';

    return cut;
    }



static void drawSmall( const char *inText, double inX, double inY );

static double drawWrapped( const char *inText, double inX, double inY,
                           int inPerLine, int inMaxLines );



static void drawTransRow( ImportTransRow *inRow, double inY ) {
    const char *label = "SKIP";

    setDrawColor( 0.6, 0.6, 0.6, 1 );

    if( inRow->kind == IMPORT_TRANS_IDENTICAL ) {
        label = "SAME";
        }
    else if( inRow->kind == IMPORT_TRANS_UNRESOLVED ) {
        label = "NO OBJ";
        setDrawColor( 1, 0.4, 0.4, 1 );
        }
    else if( inRow->kind == IMPORT_TRANS_REMOVE ) {
        label = "KEEP";

        if( inRow->enabled ) {
            label = "REMOVE";
            setDrawColor( 1, 0.4, 0.4, 1 );
            }
        }
    else if( inRow->enabled ) {
        if( inRow->kind == IMPORT_TRANS_DIFFERS ) {
            label = "REPLACE";
            setDrawColor( 1, 0.85, 0.3, 1 );
            }
        else {
            label = "ADD";
            setDrawColor( 0.5, 1, 0.5, 1 );
            }
        }

    drawSmall( label, DETAIL_LEFT, inY );

    if( inRow->kind == IMPORT_TRANS_REMOVE && inRow->outsideBundle ) {
        // may be someone else's work
        setDrawColor( 1, 0.85, 0.3, 1 );
        }
    else {
        setDrawColor( 1, 1, 1, 1 );
        }
    drawSmall( inRow->text, DETAIL_LEFT + 80, inY );

    setDrawColor( 1, 1, 1, 1 );
    }



int EditorBundleImportPage::getListSize( ImportFileInfo *inInfo ) {
    if( mShowTrans ) {
        return inInfo->mTransRows.size();
        }
    return inInfo->mObjectIDs.size() +
        ( getNumNeeded( inInfo ) > 0 ? 1 : 0 );
    }



// short names, so the notes at the right edge of a row fit
static const char *getShortActionName( int inAction ) {
    if( inAction == IMPORT_ACTION_REPLACE ) {
        return "REPL";
        }
    if( inAction == IMPORT_ACTION_SKIP ) {
        return "SKIP";
        }
    return "ADD";
    }



void EditorBundleImportPage::scrollObjects( int inPages ) {
    ImportFileInfo *info = importGetFileInfo( mSelected );

    if( info == NULL ) {
        return;
        }

    int page = mObjectPageSize;

    if( page < 1 ) {
        page = 1;
        }

    mObjectScroll += inPages * page;

    int maxScroll = getListSize( info ) - page;

    if( mObjectScroll > maxScroll ) {
        mObjectScroll = maxScroll;
        }
    if( mObjectScroll < 0 ) {
        mObjectScroll = 0;
        }
    }



// keeps the selection valid after a file leaves the list
static int clampSelection( int inSelected ) {
    int n = importGetNumFiles();

    if( n == 0 ) {
        return -1;
        }
    if( inSelected >= n ) {
        return n - 1;
        }
    return inSelected;
    }



static char anyObjectNamed( const char *inSearch ) {
    int numResults = 0;
    int numRemaining = 0;

    ObjectRecord **results =
        searchObjects( inSearch, 0, 1, &numResults, &numRemaining );

    if( results != NULL ) {
        delete [] results;
        }
    return numResults > 0;
    }



void EditorBundleImportPage::startPicking( int inObject ) {
    ImportFileInfo *info = importGetFileInfo( mSelected );

    if( info == NULL ) {
        return;
        }
    mPickObject = inObject;
    setPreviewObject( inObject );
    setMessage( NULL );

    // starts on objects named like it, dropping words until some match
    std::string name = info->mObjectNames.getElementDirect( inObject );
    name = name.substr( 0, name.find( '#' ) );

    while( name.size() > 0 && ! anyObjectNamed( name.c_str() ) ) {
        size_t space = name.rfind( ' ' );
        name = ( space == std::string::npos ) ? "" : name.substr( 0, space );
        }

    mTargetPicker.setSearchField( name.c_str() );
    mTargetPicker.unselectObject();
    updateVisible();
    mTargetPicker.redoSearch( true );
    }



void EditorBundleImportPage::stopPicking() {
    mPickObject = -1;
    TextField::unfocusAll();
    updateVisible();
    }



void EditorBundleImportPage::applyTarget( int inObject, int inTargetID ) {
    std::string error;

    if( importSetTarget( mSelected, inObject, inTargetID, &error ) ) {
        setMessage( NULL );
        }
    else {
        setMessage( error.c_str() );
        }
    importUpdateTransRows( mSelected );
    updateVisible();
    }



// objects that are ours already need no picking
static char canPickTarget( ImportFileInfo *inInfo, int inObject ) {
    int state = inInfo->mObjectStates.getElementDirect( inObject );

    return inInfo->mTargetIDs.getElementDirect( inObject ) > 0 ||
        state == IMPORT_STATE_NEW || state == IMPORT_STATE_DIFFERENT;
    }



char EditorBundleImportPage::clickedTarget( ImportFileInfo *inInfo,
                                            int inObject, float inX ) {
    if( ! canPickTarget( inInfo, inObject ) ) {
        return false;
        }
    int target = inInfo->mTargetIDs.getElementDirect( inObject );

    if( inX >= DETAIL_RIGHT - PICK_WIDE ) {
        if( target > 0 ) {
            importClearTarget( mSelected, inObject );
            setMessage( NULL );
            importUpdateTransRows( mSelected );
            updateVisible();
            }
        else {
            startPicking( inObject );
            }
        return true;
        }
    int suggested = inInfo->mSuggestedIDs.getElementDirect( inObject );

    if( target == 0 && suggested > 0 &&
        inX >= DETAIL_LEFT + COMPARE_COLUMN &&
        inX < DETAIL_LEFT + NOTE_COLUMN ) {
        applyTarget( inObject, suggested );
        return true;
        }
    return false;
    }



void EditorBundleImportPage::actionPerformed( GUIComponent *inTarget ) {

    if( inTarget == &mTargetPicker ) {
        int picked = mTargetPicker.getSelectedObject();

        if( picked > 0 && mPickObject != -1 ) {
            int object = mPickObject;
            stopPicking();
            applyTarget( object, picked );
            }
        }
    else if( inTarget == &mCancelPickButton ) {
        stopPicking();
        }
    else if( inTarget == &mObjectEditorButton ) {
        setSignal( "objectEditor" );
        }
    else if( inTarget == &mExportEditorButton ) {
        setSignal( "exportEditor" );
        }
    else if( inTarget == &mLoadButton ) {
        int n = importScanFolders();

        mScroll = 0;
        mSelected = -1;

        char *message = autoSprintf( "Found %d bundle(s)", n );
        setMessage( message );
        delete [] message;

        if( n > 0 ) {
            select( 0 );
            }
        else {
            select( -1 );
            }
        }
    else if( inTarget == &mTransButton ) {
        mShowTrans = ! mShowTrans;
        mObjectScroll = 0;
        updateVisible();
        }
    else if( inTarget == &mSkipIdenticalButton ) {
        ImportFileInfo *info = importGetFileInfo( mSelected );

        if( info != NULL ) {
            for( int i=0; i<info->mObjectStates.size(); i++ ) {
                if( info->mObjectStates.getElementDirect( i ) ==
                    IMPORT_STATE_IDENTICAL ) {
                    *( info->mObjectActions.getElement( i ) ) =
                        IMPORT_ACTION_SKIP;
                    }
                }
            importUpdateTransRows( mSelected );
            updateVisible();
            }
        }
    else if( inTarget == &mModeButton ) {
        mModeReplace = ! mModeReplace;

        if( mModeReplace ) {
            mModeButton.setLabelText( "Mode: REPLACE" );
            }
        else {
            mModeButton.setLabelText( "Mode: ADD" );
            }
        importSetAllActions( mSelected, mModeReplace );
        importUpdateTransRows( mSelected );
        updateVisible();
        }
    else if( inTarget == &mStartButton &&
             importGetTargetClash( mSelected ).size() > 0 ) {
        setMessage( importGetTargetClash( mSelected ).c_str() );
        }
    else if( inTarget == &mStartButton ) {
        mImporting = true;
        mProgress = 0;
        setMessage( NULL );

        importStartFile( mSelected, mModeReplace );

        updateVisible();
        }
    else if( inTarget == &mRemoveButton ) {
        ImportFileInfo *info = importGetFileInfo( mSelected );

        if( info != NULL ) {
            char *name = stringDuplicate( info->mFileName );

            if( importMoveFileToImported( mSelected ) ) {
                char *message = autoSprintf( "Moved %s to imported", name );
                setMessage( message );
                delete [] message;
                }
            else {
                setMessage( "Remove failed" );
                }
            delete [] name;

            select( clampSelection( mSelected ) );
            }
        }
    else if( inTarget == &mDeleteButton ) {
        if( ! mDeleteArmed ) {
            mDeleteArmed = true;
            mDeleteButton.setLabelText( "Really Delete?" );
            }
        else {
            if( importDeleteFile( mSelected ) ) {
                setMessage( "File deleted" );
                }
            else {
                setMessage( "Delete failed" );
                }
            select( clampSelection( mSelected ) );
            }
        }
    else if( inTarget == &mCreateSoundButton ||
             inTarget == &mUseSoundButton ||
             inTarget == &mEatSoundButton ||
             inTarget == &mDecaySoundButton ) {

        ImportFileInfo *info = importGetFileInfo( mSelected );

        if( info != NULL && mPreviewObject >= 0 ) {
            int slot = PREVIEW_SOUND_CREATE;

            if( inTarget == &mUseSoundButton ) {
                slot = PREVIEW_SOUND_USE;
                }
            else if( inTarget == &mEatSoundButton ) {
                slot = PREVIEW_SOUND_EAT;
                }
            else if( inTarget == &mDecaySoundButton ) {
                slot = PREVIEW_SOUND_DECAY;
                }
            playImportPreviewSound( info, mPreviewObject, slot );
            }
        }
    else if( inTarget == &mUndoButton ) {
        if( ! mUndoArmed ) {
            mUndoArmed = true;
            mUndoButton.setLabelText( "Really Undo?" );
            }
        else {
            if( importUndoLast() ) {
                setMessage( "Undid the last import" );
                mRestartNeeded = true;
                }
            else {
                setMessage( "Undo failed" );
                }
            select( mSelected );
            }
        }
    }



void EditorBundleImportPage::step() {
    if( ! mImporting ) {
        return;
        }

    for( int i=0; i<10; i++ ) {
        mProgress = importStepFile();

        if( mProgress >= 1.0f ) {
            importFinishFile();

            mImporting = false;
            mRestartNeeded = true;

            int numAdded = 0;
            int numReplaced = 0;
            int numSkipped = 0;

            for( int r=0; r<importGetNumReportLines(); r++ ) {
                const char *line = importGetReportLine( r );

                if( strstr( line, "ADD" ) == line ) {
                    numAdded++;
                    }
                else if( strstr( line, "REPLACE" ) == line ) {
                    numReplaced++;
                    }
                else if( strstr( line, "SKIP" ) == line ) {
                    numSkipped++;
                    }
                }

            ImportFileInfo *info = importGetFileInfo( mSelected );

            char *name = NULL;

            if( info != NULL ) {
                name = stringDuplicate( info->mFileName );
                }

            // goes to imported so it can't be imported twice by accident
            char moved = ( name != NULL &&
                           importMoveFileToImported( mSelected ) );

            const char *backupName = importGetBackupName();

            if( backupName == NULL ) {
                backupName = "";
                }

            char *message = autoSprintf(
                "Imported %s: %d added, %d replaced, %d skipped, "
                "%d trans. written, %d removed, %d categories.  "
                "importBackups/%s%s",
                name != NULL ? name : "",
                numAdded, numReplaced, numSkipped,
                importGetNumTransWritten(), importGetNumTransRemoved(),
                importGetNumCategoriesWritten(), backupName,
                moved ? "" : "  (file could not be moved)" );
            setMessage( message );
            delete [] message;

            if( name != NULL ) {
                delete [] name;
                }

            select( clampSelection( mSelected ) );
            break;
            }
        }
    }



void EditorBundleImportPage::makeActive( char inFresh ) {
    mPickObject = -1;
    updateVisible();
    }



void EditorBundleImportPage::pointerDown( float inX, float inY ) {
    if( mImporting || mPickObject != -1 ) {
        return;
        }

    if( inX >= LIST_LEFT && inX <= LIST_RIGHT ) {
        int row = (int)floor( ( ROW_TOP + ROW_HIGH / 2 - inY ) / ROW_HIGH );

        if( row >= 0 && row < NUM_ROWS ) {
            int index = mScroll + row;

            if( index < importGetNumFiles() ) {
                select( index );
                }
            }
        }
    else if( inX >= DETAIL_LEFT + 330 && inX <= DETAIL_RIGHT &&
             mMoreAboveY > -9999 && fabs( inY - mMoreAboveY ) < 9 ) {
        scrollObjects( -1 );
        }
    else if( inX >= DETAIL_LEFT && inX <= DETAIL_RIGHT &&
             mMoreBelowY > -9999 && fabs( inY - mMoreBelowY ) < 9 ) {
        scrollObjects( 1 );
        }
    else if( inX >= DETAIL_LEFT && inX <= DETAIL_RIGHT &&
             mObjectRowCount > 0 ) {

        ImportFileInfo *info = importGetFileInfo( mSelected );

        if( info == NULL || ! info->mScanned ) {
            return;
            }

        int row = (int)floor( ( mObjectRowTop + OBJECT_ROW_HIGH / 2 - inY ) /
                              OBJECT_ROW_HIGH );

        int o = mObjectScroll + row;

        if( row >= 0 && row < mObjectRowCount &&
            o < getListSize( info ) ) {

            if( mShowTrans ) {
                importToggleTransRow( mSelected, o );
                updateVisible();
                return;
                }

            o = getRowObject( info, o );

            if( o == -1 ) {
                return;
                }

            if( clickedTarget( info, o, inX ) ) {
                return;
                }

            // add -> replace -> skip
            int action = info->mObjectActions.getElementDirect( o );
            int next = ( action + 1 ) % 3;

            char haveLocal =
                ( info->mLocalNames.getElementDirect( o )[0] != '\0' ||
                  info->mTargetIDs.getElementDirect( o ) > 0 );

            if( next == IMPORT_ACTION_REPLACE && ! haveLocal ) {
                next = IMPORT_ACTION_SKIP;
                }
            *( info->mObjectActions.getElement( o ) ) = next;
            
            importUpdateTransRows( mSelected );
            updateVisible();
            }
        }
    }



void EditorBundleImportPage::pointerMove( float inX, float inY ) {
    mHoverSlot = -1;

    if( mShowTrans && inX >= LIST_LEFT && inX <= LIST_RIGHT ) {
        double rows[2] = { mLocalCellsY, mBundleCellsY };

        for( int r=0; r<2; r++ ) {
            if( fabs( inY - rows[r] ) <= CELL_HIGH / 2 ) {
                int slot = (int)( ( inX - LIST_LEFT ) / CELL_STEP );
                double within = inX - LIST_LEFT - slot * CELL_STEP;

                if( slot < 4 && within <= CELL_WIDE ) {
                    mHoverSlot = slot;
                    mHoverLocal = ( r == 0 );
                    }
                }
            }
        }

    if( mImporting || mPickObject != -1 || mObjectRowCount == 0 ||
        inX < DETAIL_LEFT || inX > DETAIL_RIGHT ) {
        // keeps the last one, so the sound buttons can be reached
        return;
        }

    ImportFileInfo *info = importGetFileInfo( mSelected );

    if( info == NULL || ! info->mScanned ) {
        return;
        }

    int row = (int)floor( ( mObjectRowTop + OBJECT_ROW_HIGH / 2 - inY ) /
                          OBJECT_ROW_HIGH );

    if( row >= 0 && row < mObjectRowCount &&
        mObjectScroll + row < getListSize( info ) ) {

        if( mShowTrans ) {
            mPreviewTrans = mObjectScroll + row;
            }
        else {
            int object = getRowObject( info, mObjectScroll + row );

            if( object != -1 ) {
                setPreviewObject( object );
                }
            }
        }
    }



static const char *slotNames[4] =
    { "Actor", "Target", "New actor", "New target" };


// full name of an object in a transition slot, destroyed by caller
static char *getSlotName( ImportFileInfo *inInfo, ImportTransRow *inRow,
                          int inSlot, char inLocal ) {
    int *ids = inLocal ? inRow->localIDs : inRow->bundleIDs;
    int id = ids[ inSlot ];

    if( id <= 0 ) {
        return stringDuplicate(
            importGetTransSlotWord( id, inSlot, ids[3] ) );
        }

    if( ! inLocal ) {
        int index = inInfo->mObjectIDs.getElementIndex( id );

        if( index != -1 ) {
            return autoSprintf(
                "%s (%d)",
                inInfo->mObjectNames.getElementDirect( index ), id );
            }
        }

    ObjectRecord *o = getObject( id, true );

    if( o != NULL && o->description != NULL ) {
        return autoSprintf( "%s (%d)", o->description, id );
        }
    return autoSprintf( "missing object (%d)", id );
    }



static void drawTransCells( ImportFileInfo *inInfo, ImportTransRow *inRow,
                            char inLocal, double inY ) {
    int *ids = inLocal ? inRow->localIDs : inRow->bundleIDs;

    for( int k=0; k<4; k++ ) {
        double left = LIST_LEFT + k * CELL_STEP;
        doublePair center = { left + CELL_WIDE / 2, inY };

        int id = ids[k];

        int index = -1;

        if( ! inLocal && id > 0 ) {
            index = inInfo->mObjectIDs.getElementIndex( id );
            }

        // where this object comes from, and whether it will be there
        char fromBundle = false;
        char missing = false;

        if( index != -1 ) {
            int action = inInfo->mObjectActions.getElementDirect( index );
            int state = inInfo->mObjectStates.getElementDirect( index );

            if( action != IMPORT_ACTION_SKIP ) {
                fromBundle = true;
                }
            else if( inInfo->mTargetIDs.getElementDirect( index ) > 0 ) {
                id = inInfo->mTargetIDs.getElementDirect( index );
                }
            else if( state != IMPORT_STATE_IDENTICAL &&
                     state != IMPORT_STATE_SAME_NAME ) {
                fromBundle = true;
                missing = true;
                }
            }
        else if( id > 0 && getObject( id, true ) == NULL ) {
            missing = true;
            }

        if( missing ) {
            setDrawColor( 1, 0.3, 0.3, 1 );
            }
        else if( ! inLocal && inRow->changed[k] ) {
            setDrawColor( 1, 0.85, 0.3, 1 );
            }
        else {
            setDrawColor( 0.5, 0.5, 0.5, 1 );
            }
        drawRect( left, inY - CELL_HIGH / 2,
                  left + CELL_WIDE, inY + CELL_HIGH / 2 );

        setDrawColor( 0.5, 0.5, 0.5, 1 );
        drawRect( left + 3, inY - CELL_HIGH / 2 + 3,
                  left + CELL_WIDE - 3, inY + CELL_HIGH / 2 - 3 );

        if( id <= 0 ) {
            setDrawColor( 0, 0, 0, 1 );
            smallFont->drawString(
                importGetTransSlotWord( id, k, ids[3] ), center,
                alignCenter );
            }
        else if( fromBundle ) {
            drawImportPreviewObject( inInfo, index, center,
                                     CELL_WIDE - 10, CELL_HIGH - 10 );
            }
        else {
            drawLocalPreviewObject( id, center,
                                    CELL_WIDE - 10, CELL_HIGH - 10 );
            }

        if( k < 3 ) {
            setDrawColor( 1, 1, 1, 1 );
            doublePair sign = { left + CELL_WIDE + 10, inY };
            smallFont->drawString( k == 1 ? "=" : "+", sign, alignCenter );
            }
        }

    setDrawColor( 1, 1, 1, 1 );
    }



#define NUM_TRANS_SETTINGS 9

// the numbers after the two results on a transition's first line
static void readTransSettings( const char *inText, double *outValues ) {
    double defaults[ NUM_TRANS_SETTINGS ] = { 0, 0, 0, 0, 0, 0, 1, 0, 0 };

    memcpy( outValues, defaults, sizeof( defaults ) );

    if( inText != NULL ) {
        sscanf( inText, "%*d %*d %lf %lf %lf %lf %lf %lf %lf %lf %lf",
                &( outValues[0] ), &( outValues[1] ), &( outValues[2] ),
                &( outValues[3] ), &( outValues[4] ), &( outValues[5] ),
                &( outValues[6] ), &( outValues[7] ), &( outValues[8] ) );
        }
    }



// destroyed by caller
static char *describeSetting( int inIndex, double inValue ) {
    const char *names[ NUM_TRANS_SETTINGS ] =
        { "Decay", "Actor min use", "Target min use",
          "Actor use reversed", "Target use reversed",
          "Move type", "Move distance",
          "Actor use kept", "Target use kept" };

    if( inIndex == 0 ) {
        if( inValue < 0 ) {
            return autoSprintf( "Decay: %d epochs", (int)( -inValue ) );
            }
        return autoSprintf( "Decay: %d sec", (int)inValue );
        }
    if( inIndex == 1 || inIndex == 2 ) {
        return autoSprintf( "%s: %.2f", names[ inIndex ], inValue );
        }
    if( inIndex == 5 || inIndex == 6 ) {
        return autoSprintf( "%s: %d", names[ inIndex ], (int)inValue );
        }
    return autoSprintf( "%s: %s", names[ inIndex ],
                        inValue != 0 ? "yes" : "no" );
    }



// one object picture in a frame, with the bundle's copy if that's what
// will be there
static void drawCategoryCell( ImportFileInfo *inInfo, int inID,
                              char inFromBundle, double inLeft, double inY ) {
    doublePair center = { inLeft + CELL_WIDE / 2, inY };

    setDrawColor( 0.5, 0.5, 0.5, 1 );
    drawRect( inLeft, inY - CELL_HIGH / 2,
              inLeft + CELL_WIDE, inY + CELL_HIGH / 2 );
    setDrawColor( 1, 1, 1, 1 );

    int index = -1;

    if( inFromBundle ) {
        index = inInfo->mObjectIDs.getElementIndex( inID );
        }
    if( index != -1 &&
        inInfo->mObjectActions.getElementDirect( index ) !=
        IMPORT_ACTION_SKIP ) {
        drawImportPreviewObject( inInfo, index, center,
                                 CELL_WIDE - 10, CELL_HIGH - 10 );
        }
    else {
        if( index != -1 && inInfo->mTargetIDs.getElementDirect( index ) > 0 ) {
            inID = inInfo->mTargetIDs.getElementDirect( index );
            }
        drawLocalPreviewObject( inID, center,
                                CELL_WIDE - 10, CELL_HIGH - 10 );
        }
    setDrawColor( 1, 1, 1, 1 );
    }



// a member list, one name per line, cut to fit its column
static void drawMemberList( const char *inLabel, const char *inList,
                            double inX, double inY ) {
    drawSmall( inLabel, inX, inY );
    inY -= 18;

    int numLines = 0;
    char **lines = split( inList, "\n", &numLines );

    int fit = (int)( ( inY - TRANS_BOTTOM ) / 15 );
    int total = numLines - 1;

    for( int i=0; i<total; i++ ) {
        if( i >= fit - 1 && total > fit ) {
            char *more = autoSprintf( "+ %d more", total - i );
            drawSmall( more, inX, inY );
            delete [] more;
            break;
            }
        if( strlen( lines[i] ) > 20 ) {
            strcpy( &( lines[i][18] ), ".." );
            }
        drawSmall( lines[i], inX, inY );
        inY -= 15;
        }

    for( int i=0; i<numLines; i++ ) {
        delete [] lines[i];
        }
    delete [] lines;
    }



static void drawCategoryPreview( ImportFileInfo *inInfo,
                                 ImportTransRow *inRow ) {
    char removal = ( inRow->kind == IMPORT_TRANS_REMOVE );

    const char *label = "category change";

    if( removal ) {
        label = inRow->enabled ? "will be taken OUT of the category" :
                                 "stays in the category";
        }
    else if( inRow->kind == IMPORT_TRANS_IDENTICAL ) {
        label = "same as yours";
        }
    else if( inRow->kind == IMPORT_TRANS_UNRESOLVED ) {
        label = "can't apply, objects are missing";
        }
    else if( inRow->category == IMPORT_CAT_MEMBER ) {
        label = inRow->enabled ? "will join the category" : "won't be added";
        }
    else if( inRow->kind == IMPORT_TRANS_NEW ) {
        label = inRow->enabled ? "category you don't have yet" :
                                 "won't be added";
        }
    else {
        label = inRow->enabled ? "your list will be rewritten" :
                                 "your list is kept";
        }

    double y = PREVIEW_TOP - 8;
    drawSmall( label, LIST_LEFT, y );
    y -= 8 + CELL_HIGH / 2;

    // the member, if this is about one, then the category's own object
    int member = removal ? inRow->localIDs[1] : inRow->bundleIDs[1];
    int parent = removal ? inRow->localIDs[0] : inRow->bundleIDs[0];

    double left = LIST_LEFT;

    if( member > 0 ) {
        drawCategoryCell( inInfo, member, ! removal, left, y );

        doublePair sign = { left + CELL_WIDE + 14, y };
        smallFont->drawString( "in", sign, alignCenter );
        left += CELL_WIDE + 28;
        }
    if( parent > 0 ) {
        drawCategoryCell( inInfo, parent, ! removal, left, y );
        }
    y -= CELL_HIGH / 2 + 16;

    y = drawWrapped( inRow->text, LIST_LEFT, y, 44, 2 ) - 6;

    if( inRow->localText != NULL ) {
        drawMemberList( "yours:", inRow->localText, LIST_LEFT, y );
        }
    if( inRow->bundleText != NULL ) {
        drawMemberList( "bundle:", inRow->bundleText, LIST_LEFT + 190, y );
        }
    }



void EditorBundleImportPage::drawTransPreview( ImportFileInfo *inInfo ) {
    mLocalCellsY = -10000;
    mBundleCellsY = -10000;

    if( mImporting || inInfo->mTransRows.size() == 0 ) {
        return;
        }

    if( mPreviewTrans >= inInfo->mTransRows.size() ) {
        mPreviewTrans = inInfo->mTransRows.size() - 1;
        }
    ImportTransRow *row = inInfo->mTransRows.getElement( mPreviewTrans );

    setDrawColor( 0.15, 0.15, 0.15, 1 );
    drawRect( LIST_LEFT - 4, TRANS_BOTTOM, LIST_RIGHT + 4, PREVIEW_TOP + 4 );
    setDrawColor( 1, 1, 1, 1 );

    if( row->category != IMPORT_CAT_NONE ) {
        drawCategoryPreview( inInfo, row );
        return;
        }

    char showLocal = row->hasLocal;
    char showBundle = row->hasBundle;

    const char *localLabel = "yours";
    const char *bundleLabel = "bundle";

    if( row->kind == IMPORT_TRANS_REMOVE ) {
        localLabel = row->enabled ? "yours, will be REMOVED" : "yours, kept";
        }
    else if( row->kind == IMPORT_TRANS_NEW ) {
        bundleLabel = "bundle, new to you";
        }
    else if( row->kind == IMPORT_TRANS_IDENTICAL ) {
        bundleLabel = "bundle, same as yours";
        showLocal = false;
        }
    else if( row->kind == IMPORT_TRANS_UNRESOLVED ) {
        bundleLabel = "bundle, red object won't be here";
        }

    double y = PREVIEW_TOP - 8;

    if( showLocal ) {
        drawSmall( localLabel, LIST_LEFT, y );
        mLocalCellsY = y - 8 - CELL_HIGH / 2;
        drawTransCells( inInfo, row, true, mLocalCellsY );
        y -= CELL_HIGH + 26;
        }
    if( showBundle ) {
        drawSmall( bundleLabel, LIST_LEFT, y );
        mBundleCellsY = y - 8 - CELL_HIGH / 2;
        drawTransCells( inInfo, row, false, mBundleCellsY );
        y -= CELL_HIGH + 26;
        }

    if( mHoverSlot != -1 &&
        ( mHoverLocal ? showLocal : showBundle ) ) {

        char *name = getSlotName( inInfo, row, mHoverSlot, mHoverLocal );
        char *full = autoSprintf( "%s: %s", slotNames[ mHoverSlot ], name );
        drawWrapped( full, LIST_LEFT, y, 44, 3 );
        delete [] full;
        delete [] name;
        return;
        }

    double local[ NUM_TRANS_SETTINGS ];
    double bundle[ NUM_TRANS_SETTINGS ];
    double defaults[ NUM_TRANS_SETTINGS ];

    readTransSettings( row->localText, local );
    readTransSettings( row->bundleText, bundle );
    readTransSettings( NULL, defaults );

    char both = ( showLocal && showBundle );
    double *main = showBundle ? bundle : local;

    int linesLeft = (int)( ( y - TRANS_BOTTOM ) / 15 );
    int numHidden = 0;
    int numShown = 0;

    // differences first, then the other settings that aren't the default
    for( int pass=0; pass<2; pass++ ) {
        for( int i=0; i<NUM_TRANS_SETTINGS; i++ ) {
            char differs = ( both && local[i] != bundle[i] );

            if( differs != ( pass == 0 ) ||
                ( ! differs && main[i] == defaults[i] ) ) {
                continue;
                }
            if( linesLeft <= 1 ) {
                numHidden++;
                continue;
                }

            char *line = describeSetting( i, main[i] );

            if( differs ) {
                char *was = describeSetting( i, local[i] );
                const char *value = strstr( was, ": " );

                char *longLine = autoSprintf(
                    "%s  (yours %s)", line,
                    value != NULL ? value + 2 : was );
                delete [] line;
                delete [] was;
                line = longLine;

                setDrawColor( 1, 0.85, 0.3, 1 );
                }
            drawSmall( line, LIST_LEFT, y );
            delete [] line;
            setDrawColor( 1, 1, 1, 1 );

            y -= 15;
            linesLeft--;
            numShown++;
            }
        }

    setDrawColor( 0.6, 0.6, 0.6, 1 );

    if( numHidden > 0 ) {
        char *more = autoSprintf( "+ %d more settings..", numHidden );
        drawSmall( more, LIST_LEFT, y );
        delete [] more;
        }
    else if( linesLeft > 0 ) {
        drawSmall( "Hover a picture for its name", LIST_LEFT, y );
        }
    setDrawColor( 1, 1, 1, 1 );
    }



void EditorBundleImportPage::drawPreview( ImportFileInfo *inInfo ) {
    if( mShowTrans ) {
        drawTransPreview( inInfo );
        return;
        }
    if( mImporting || mPreviewObject < 0 ||
        mPreviewObject >= inInfo->mObjectIDs.size() ) {
        return;
        }

    double middle = ( LIST_LEFT + LIST_RIGHT ) / 2.0;
    double wide = LIST_RIGHT - LIST_LEFT;

    setDrawColor( 0.5, 0.5, 0.5, 1 );
    drawRect( LIST_LEFT, PREVIEW_BOTTOM, LIST_RIGHT, PREVIEW_TOP );

    int state = inInfo->mObjectStates.getElementDirect( mPreviewObject );

    // side by side only when ours is different
    int target = inInfo->mTargetIDs.getElementDirect( mPreviewObject );

    char compare = ( state == IMPORT_STATE_SAME_NAME ||
                     state == IMPORT_STATE_DIFFERENT || target > 0 );

    char *name = fitText(
        inInfo->mObjectNames.getElementDirect( mPreviewObject ), 36 );

    setDrawColor( 0, 0, 0, 1 );
    drawSmall( name, LIST_LEFT + 6, PREVIEW_TOP - 12 );
    delete [] name;

    double pictureHigh = PREVIEW_TOP - PREVIEW_BOTTOM - 48;
    double pictureY = PREVIEW_BOTTOM + 8 + pictureHigh / 2;

    if( compare ) {
        setDrawColor( 0, 0, 0, 1 );
        drawSmall( "yours", LIST_LEFT + 6, PREVIEW_TOP - 28 );
        drawSmall( "bundle", middle + 6, PREVIEW_TOP - 28 );
        drawRect( middle - 1, PREVIEW_BOTTOM, middle + 1, PREVIEW_TOP - 22 );

        doublePair left = { middle - wide / 4, pictureY };
        drawLocalPreviewObject(
            target > 0 ? target :
            inInfo->mObjectIDs.getElementDirect( mPreviewObject ),
            left, wide / 2 - 16, pictureHigh );

        doublePair right = { middle + wide / 4, pictureY };
        drawImportPreviewObject( inInfo, mPreviewObject, right,
                                 wide / 2 - 16, pictureHigh );
        }
    else {
        doublePair center = { middle, pictureY };
        drawImportPreviewObject( inInfo, mPreviewObject, center,
                                 wide - 16, pictureHigh );
        }

    setDrawColor( 1, 1, 1, 1 );

    char anySound = false;

    for( int i=0; i<PREVIEW_NUM_SOUND_SLOTS; i++ ) {
        if( importPreviewSoundState( inInfo, mPreviewObject, i ) != 0 ) {
            anySound = true;
            }
        }

    drawSmall( anySound ? "Play its sounds  (+ = new to you):" :
                          "This object has no sounds.",
               LIST_LEFT + 6, SOUND_HEADING_Y );
    }



void EditorBundleImportPage::specialKeyDown( int inKeyCode ) {
    if( mImporting || mPickObject != -1 ) {
        return;
        }

    int n = importGetNumFiles();

    if( n == 0 ) {
        return;
        }

    if( inKeyCode == MG_KEY_DOWN && mSelected < n - 1 ) {
        select( mSelected + 1 );
        }
    else if( inKeyCode == MG_KEY_UP && mSelected > 0 ) {
        select( mSelected - 1 );
        }
    else if( inKeyCode == MG_KEY_PAGE_DOWN || inKeyCode == MG_KEY_RIGHT ) {
        scrollObjects( 1 );
        }
    else if( inKeyCode == MG_KEY_PAGE_UP || inKeyCode == MG_KEY_LEFT ) {
        scrollObjects( -1 );
        }
    }



// draws text in lines of up to inPerLine characters, breaking at spaces
// where it can, returns the new y
static double drawWrapped( const char *inText, double inX, double inY,
                           int inPerLine, int inMaxLines ) {
    const char *next = inText;

    for( int line=0; line<inMaxLines && next[0] != '\0'; line++ ) {
        int length = (int)strlen( next );

        if( length > inPerLine ) {
            length = inPerLine;

            int space = inPerLine;
            while( space > 0 && next[ space ] != ' ' ) {
                space--;
                }
            if( space > inPerLine / 2 ) {
                length = space;
                }
            }

        char *part = stringDuplicate( next );
        part[ length ] = '\0';

        doublePair pos = { inX, inY };
        smallFont->drawString( part, pos, alignLeft );
        delete [] part;

        next += length;

        while( next[0] == ' ' ) {
            next++;
            }
        inY -= 16;
        }
    return inY;
    }



static void drawSmall( const char *inText, double inX, double inY ) {
    doublePair pos = { inX, inY };
    smallFont->drawString( inText, pos, alignLeft );
    }



void EditorBundleImportPage::draw( doublePair inViewCenter,
                                   double inViewSize ) {

    int numFiles = importGetNumFiles();

    // list of bundles
    for( int r=0; r<NUM_ROWS; r++ ) {
        int i = mScroll + r;

        if( i >= numFiles ) {
            break;
            }

        ImportFileInfo *info = importGetFileInfo( i );

        if( mPickObject != -1 ) {
            break;
            }

        double y = ROW_TOP - r * ROW_HIGH;

        if( i == mSelected ) {
            setDrawColor( 1, 1, 1, 0.25 );
            drawRect( LIST_LEFT, y - ROW_HIGH / 2,
                      LIST_RIGHT, y + ROW_HIGH / 2 );
            }

        if( info->mScanned ) {
            setDrawColor( 1, 1, 1, 1 );
            }
        else {
            setDrawColor( 1, 0.4, 0.4, 1 );
            }

        const char *name = info->mFileName;

        if( info->mTitle != NULL && info->mTitle[0] != '\0' ) {
            name = info->mTitle;
            }

        char *fitName = fitText( name, 36 );
        drawSmall( fitName, LIST_LEFT + 6, y );
        delete [] fitName;
        }

    setDrawColor( 1, 1, 1, 1 );

    if( numFiles == 0 ) {
        drawSmall( "No bundles loaded.", LIST_LEFT + 6, ROW_TOP );
        drawSmall( "Put .oxz files in the import",
                   LIST_LEFT + 6, ROW_TOP - 20 );
        drawSmall( "folder, then press Load Imports.",
                   LIST_LEFT + 6, ROW_TOP - 36 );
        }
    else if( numFiles > NUM_ROWS && mPickObject == -1 ) {
        char *more = autoSprintf( "%d bundles, use up/down to scroll",
                                  numFiles );
        drawSmall( more, LIST_LEFT + 6, ROW_TOP - NUM_ROWS * ROW_HIGH );
        delete [] more;
        }

    if( mUndoDescription != NULL && ! mImporting && mPickObject == -1 ) {
        char *fitLast = fitText( mUndoDescription, 36 );
        char *last = autoSprintf( "Last: %s", fitLast );
        drawSmall( last, LIST_LEFT + 6, -210 );
        delete [] last;
        delete [] fitLast;
        }


    // details of the selected bundle
    ImportFileInfo *info = NULL;

    if( mSelected >= 0 && importGetFileInfo( mSelected ) != NULL &&
        mPickObject == -1 ) {
        drawPreview( importGetFileInfo( mSelected ) );
        }

    mObjectRowCount = 0;
    mMoreAboveY = -10000;
    mMoreBelowY = -10000;

    if( mSelected >= 0 ) {
        info = importGetFileInfo( mSelected );
        }

    if( info != NULL ) {
        double y = ROW_TOP;

        const char *title = "(no title)";

        if( info->mTitle != NULL && info->mTitle[0] != '\0' ) {
            title = info->mTitle;
            }

        doublePair titlePos = { DETAIL_LEFT, y };
        mainFont->drawString( title, titlePos, alignLeft );
        y -= 30;

        drawSmall( info->mFileName, DETAIL_LEFT, y );
        y -= 20;

        if( info->mDescription != NULL && info->mDescription[0] != '\0' ) {
            y = drawWrapped( info->mDescription, DETAIL_LEFT, y, 62, 3 );
            y -= 4;
            }

        if( info->mFormatVersion > 0 ) {
            char *format = autoSprintf( "Format v%d", info->mFormatVersion );
            drawSmall( format, DETAIL_LEFT, y );
            delete [] format;
            }
        else {
            drawSmall( "No meta block (vanilla or older bundle)",
                       DETAIL_LEFT, y );
            }
        if( info->mTransRows.size() > 0 ) {
            // [0] transitions, [1] categories
            int numWrite[2] = { 0, 0 };
            int numRemove[2] = { 0, 0 };
            int numCategoryRows = 0;

            for( int i=0; i<info->mTransRows.size(); i++ ) {
                ImportTransRow *row = info->mTransRows.getElement( i );

                int c = ( row->category != IMPORT_CAT_NONE );
                numCategoryRows += c;

                if( row->enabled ) {
                    if( row->kind == IMPORT_TRANS_REMOVE ) {
                        numRemove[c]++;
                        }
                    else {
                        numWrite[c]++;
                        }
                    }
                }
            if( numRemove[0] + numRemove[1] > 0 ) {
                setDrawColor( 1, 0.4, 0.4, 1 );
                }
            char *summary;

            if( numCategoryRows > 0 ) {
                summary = autoSprintf(
                    "Trans: %d write, %d REMOVE   Categories: %d change, "
                    "%d REMOVE",
                    numWrite[0], numRemove[0], numWrite[1], numRemove[1] );
                drawSmall( summary, DETAIL_LEFT + 270, y );
                }
            else {
                summary = autoSprintf(
                    "Transitions: %d to write, %d to REMOVE",
                    numWrite[0], numRemove[0] );
                drawSmall( summary, DETAIL_LEFT + 330, y );
                }
            delete [] summary;
            setDrawColor( 1, 1, 1, 1 );
            }
        y -= 18;

        if( ! info->mScanned ) {
            setDrawColor( 1, 0.4, 0.4, 1 );
            drawSmall( "Unreadable, or the hash in the file name",
                       DETAIL_LEFT, y );
            drawSmall( "does not match the objects inside.",
                       DETAIL_LEFT, y - 16 );
            setDrawColor( 1, 1, 1, 1 );
            }
        else {
            char *line = autoSprintf(
                "Sprites: %d (%d present)   Sounds: %d (%d present)   "
                "Animations: %d",
                info->mNumSprites, info->mNumSpritesPresent,
                info->mNumSounds, info->mNumSoundsPresent,
                info->mNumAnimations );
            drawSmall( line, DETAIL_LEFT, y );
            delete [] line;
            y -= 18;

            if( mShowTrans ) {
                int numCategoryRows = 0;

                for( int i=0; i<info->mTransRows.size(); i++ ) {
                    if( info->mTransRows.getElement( i )->category !=
                        IMPORT_CAT_NONE ) {
                        numCategoryRows++;
                        }
                    }
                if( numCategoryRows > 0 ) {
                    line = autoSprintf(
                        "Category changes: %d, transitions: %d   "
                        "(click to toggle)",
                        numCategoryRows,
                        info->mTransRows.size() - numCategoryRows );
                    }
                else {
                    line = autoSprintf( "Transitions: %d   (click to toggle)",
                                        info->mTransRows.size() );
                    }
                }
            else if( getNumNeeded( info ) > 0 ) {
                line = autoSprintf(
                    "%d exported, %d needed   (* = edited)",
                    info->mObjectIDs.size() - getNumNeeded( info ),
                    getNumNeeded( info ) );
                }
            else {
                line = autoSprintf(
                    "Objects: %d   (click to change, * = edited)",
                    info->mObjectIDs.size() );
                }
            drawSmall( line, DETAIL_LEFT, y );
            delete [] line;

            double headerY = y;

            y -= 20;

            mObjectRowTop = y;

            // one line is kept free for the "more below" note
            mObjectRowCount = (int)( ( y - OBJECT_ROWS_BOTTOM ) /
                                     OBJECT_ROW_HIGH ) - 1;

            if( mObjectRowCount > MAX_OBJECT_ROWS ) {
                mObjectRowCount = MAX_OBJECT_ROWS;
                }
            if( mObjectRowCount < 1 ) {
                mObjectRowCount = 1;
                }
            mObjectPageSize = mObjectRowCount;

            int numObjects = getListSize( info );

            if( mObjectScroll > numObjects - mObjectPageSize ) {
                mObjectScroll = numObjects - mObjectPageSize;
                }
            if( mObjectScroll < 0 ) {
                mObjectScroll = 0;
                }

            setDrawColor( 1, 0.85, 0.3, 1 );

            if( mObjectScroll > 0 ) {
                line = autoSprintf( "+ %d more above  (PageUp or Left)",
                                    mObjectScroll );
                drawSmall( line, DETAIL_LEFT + 330, headerY );
                delete [] line;

                mMoreAboveY = headerY;
                }

            int numBelow = numObjects - ( mObjectScroll + mObjectRowCount );

            if( numBelow > 0 ) {
                double belowY = mObjectRowTop - mObjectRowCount * OBJECT_ROW_HIGH;

                line = autoSprintf(
                    "+ %d more below  (PageDown, Right, or click here)",
                    numBelow );
                drawSmall( line, DETAIL_LEFT, belowY );
                delete [] line;

                mMoreBelowY = belowY;
                }
            setDrawColor( 1, 1, 1, 1 );

            for( int r=0; r<mObjectRowCount; r++ ) {
                int o = mObjectScroll + r;

                if( o >= numObjects ) {
                    mObjectRowCount = r;
                    break;
                    }

                if( mShowTrans ) {
                    drawTransRow( info->mTransRows.getElement( o ),
                                  mObjectRowTop - r * OBJECT_ROW_HIGH );
                    continue;
                    }

                o = getRowObject( info, o );

                if( o == -1 ) {
                    setDrawColor( 0.55, 0.75, 1, 1 );
                    drawSmall( "Needed by transitions or categories, not exported:",
                               DETAIL_LEFT,
                               mObjectRowTop - r * OBJECT_ROW_HIGH );
                    setDrawColor( 1, 1, 1, 1 );
                    continue;
                    }

                int action = info->mObjectActions.getElementDirect( o );
                const char *name = info->mObjectNames.getElementDirect( o );
                const char *local = info->mLocalNames.getElementDirect( o );
                int state = info->mObjectStates.getElementDirect( o );

                const char *actionLabel = "ADD";

                if( action == IMPORT_ACTION_REPLACE ) {
                    int picked = info->mTargetIDs.getElementDirect( o );
                    ObjectRecord *mine =
                        picked > 0 ? getObject( picked, true ) : NULL;

                    if( mine != NULL ?
                        strcmp( mine->description, name ) != 0 :
                        state == IMPORT_STATE_DIFFERENT ) {
                        // overwrites an object with a different name
                        setDrawColor( 1, 0.4, 0.4, 1 );
                        }
                    else {
                        setDrawColor( 1, 0.85, 0.3, 1 );
                        }
                    actionLabel = "REPLACE";
                    }
                else if( action == IMPORT_ACTION_SKIP ) {
                    setDrawColor( 0.6, 0.6, 0.6, 1 );
                    actionLabel = "SKIP";
                    }
                else {
                    setDrawColor( 0.5, 1, 0.5, 1 );
                    }

                double rowY = mObjectRowTop - r * OBJECT_ROW_HIGH;

                char needed = ( info->mObjectFlags.getElementDirect( o ) ==
                                IMPORT_FLAG_REF );
                if( needed ) {
                    actionLabel = getNeededActionName( action, state );

                    if( action == IMPORT_ACTION_SKIP &&
                        info->mTargetIDs.getElementDirect( o ) > 0 ) {
                        actionLabel = "USE";
                        setDrawColor( 0.55, 0.75, 1, 1 );
                        }
                    else if( action == IMPORT_ACTION_SKIP &&
                        state != IMPORT_STATE_IDENTICAL &&
                        state != IMPORT_STATE_SAME_NAME ) {
                        // the transitions have nothing to use
                        setDrawColor( 1, 0.4, 0.4, 1 );
                        }
                    else if( action == IMPORT_ACTION_SKIP ) {
                        setDrawColor( 0.55, 0.75, 1, 1 );
                        }
                    }

                drawSmall( actionLabel, DETAIL_LEFT, rowY );

                // what the exporter asked for, and what the importer picked
                int defaultAction =
                    info->mObjectDefaultActions.getElementDirect( o );
                int exportFlag = info->mObjectFlags.getElementDirect( o );

                int exportAction = -1;

                if( exportFlag == IMPORT_FLAG_NEW ) {
                    exportAction = IMPORT_ACTION_ADD;
                    }
                else if( exportFlag == IMPORT_FLAG_REPLACE ) {
                    exportAction = IMPORT_ACTION_REPLACE;
                    }

                char edited = ( defaultAction != action );
                char overridden = ( exportAction != -1 &&
                                    exportAction != defaultAction );

                if( edited ) {
                    setDrawColor( 0.4, 0.8, 1, 1 );
                    drawSmall( "*", DETAIL_LEFT - 12, rowY );
                    }

                if( edited || overridden ) {
                    char *noteText;

                    if( overridden ) {
                        noteText = autoSprintf(
                            "exp %s  imp %s",
                            getShortActionName( exportAction ),
                            getShortActionName( defaultAction ) );
                        }
                    else if( needed ) {
                        noteText = autoSprintf(
                            "was %s",
                            getNeededActionName( defaultAction, state ) );
                        }
                    else if( exportAction != -1 ) {
                        noteText = autoSprintf(
                            "exp %s", getShortActionName( defaultAction ) );
                        }
                    else {
                        // old bundle, it has no mode
                        noteText = autoSprintf(
                            "was %s",
                            getShortActionName( defaultAction ) );
                        }

                    if( edited ) {
                        setDrawColor( 0.4, 0.8, 1, 1 );
                        }
                    else {
                        setDrawColor( 1, 0.7, 0.4, 1 );
                        }
                    drawSmall( noteText, DETAIL_LEFT + NOTE_COLUMN, rowY );
                    delete [] noteText;
                    }

                setDrawColor( 1, 1, 1, 1 );

                char *text = autoSprintf( "%d",
                                          info->mObjectIDs.
                                          getElementDirect( o ) );
                drawSmall( text, DETAIL_LEFT + 80, rowY );
                delete [] text;

                text = fitText( name, 28 );
                drawSmall( text, DETAIL_LEFT + 130, rowY );
                delete [] text;

                int target = info->mTargetIDs.getElementDirect( o );
                int suggested = info->mSuggestedIDs.getElementDirect( o );

                if( canPickTarget( info, o ) ) {
                    setDrawColor( 0.55, 0.75, 1, 1 );
                    doublePair pickPos = { DETAIL_RIGHT, rowY };
                    smallFont->drawString(
                        target > 0 ? "Undo Pick" :
                        ( needed ? "Use Which?" : "Replace Which?" ),
                        pickPos, alignRight );
                    }

                // how it compares to the live object with the same ID
                if( target > 0 ) {
                    ObjectRecord *mine = getObject( target, true );
                    char *fitMine = fitText(
                        mine != NULL ? mine->description : "?", 10 );
                    if( action == IMPORT_ACTION_ADD ) {
                        setDrawColor( 0.6, 0.6, 0.6, 1 );
                        text = stringDuplicate( "adds a copy" );
                        }
                    else {
                        setDrawColor( 0.55, 0.75, 1, 1 );
                        text = autoSprintf( "my %d %s", target, fitMine );
                        }
                    drawSmall( text, DETAIL_LEFT + COMPARE_COLUMN, rowY );
                    delete [] text;
                    delete [] fitMine;
                    }
                else if( suggested > 0 ) {
                    // stands out, a missed one makes a duplicate
                    setDrawColor( 1, 0.7, 0.2, 1 );
                    drawRect( DETAIL_LEFT + COMPARE_COLUMN - 4, rowY - 7,
                              DETAIL_LEFT + NOTE_COLUMN - 8, rowY + 7 );
                    setDrawColor( 0, 0, 0, 1 );
                    text = autoSprintf( "use my %d?", suggested );
                    drawSmall( text, DETAIL_LEFT + COMPARE_COLUMN, rowY );
                    delete [] text;
                    }
                else if( state == IMPORT_STATE_IDENTICAL ) {
                    setDrawColor( 0.6, 0.6, 0.6, 1 );
                    drawSmall( "identical locally", DETAIL_LEFT + COMPARE_COLUMN, rowY );
                    }
                else if( state == IMPORT_STATE_SAME_NAME ) {
                    setDrawColor( 1, 0.85, 0.3, 1 );
                    drawSmall( info->mAnimsDiffer.getElementDirect( o ) ?
                               "animations differ" : "differs from local",
                               DETAIL_LEFT + COMPARE_COLUMN, rowY );
                    }
                else if( state == IMPORT_STATE_DIFFERENT ) {
                    setDrawColor( 1, 0.4, 0.4, 1 );
                    char *fitLocal = fitText( local, 14 );
                    text = autoSprintf( "CONFLICT %s", fitLocal );
                    drawSmall( text, DETAIL_LEFT + COMPARE_COLUMN, rowY );
                    delete [] text;
                    delete [] fitLocal;
                    }
                setDrawColor( 1, 1, 1, 1 );
                }
            }
        }

    setDrawColor( 1, 1, 1, 1 );

    if( mPickObject != -1 && info != NULL ) {
        drawSmall( "Click yours that stands for:", LIST_LEFT + 6, 215 );

        char *fitName = fitText(
            info->mObjectNames.getElementDirect( mPickObject ), 36 );
        drawSmall( fitName, LIST_LEFT + 6, 197 );
        delete [] fitName;
        }
    else if( info != NULL && info->mScanned && ! mImporting && ! mShowTrans ) {
        int unused = 0;

        for( int i=0; i<info->mSuggestedIDs.size(); i++ ) {
            if( info->mSuggestedIDs.getElementDirect( i ) > 0 &&
                info->mTargetIDs.getElementDirect( i ) == 0 ) {
                unused++;
                }
            }
        if( unused > 0 ) {
            setDrawColor( 1, 0.7, 0.2, 1 );
            char *warning = autoSprintf(
                "Same name as one of yours, under another ID: %d  "
                "(click \"use my\" to pick it)", unused );
            drawSmall( warning, DETAIL_LEFT, -205 );
            delete [] warning;
            setDrawColor( 1, 1, 1, 1 );
            }
        }

    if( mImporting ) {
        char *progress = autoSprintf( "Importing...  %d%%",
                                      (int)( mProgress * 100 ) );
        doublePair pos = { 0, -230 };
        mainFont->drawString( progress, pos, alignCenter );
        delete [] progress;
        }

    if( mMessage != NULL ) {
        doublePair pos = { 0, -280 };
        smallFont->drawString( mMessage, pos, alignCenter );
        }

    if( mRestartNeeded ) {
        doublePair messagePos = { 0, -330 };
        drawMessage( "Restart the editor to load imported objects "
                     "and animations.", messagePos, true );
        }
    }
