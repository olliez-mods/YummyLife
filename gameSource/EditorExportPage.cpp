#include "EditorExportPage.h"

#include "minorGems/game/game.h"
#include "minorGems/game/Font.h"
#include "minorGems/game/drawUtils.h"

#include "minorGems/util/stringUtils.h"



#include "message.h"

#include "dataChanges.h"
#include "dataSync.h"
#include "importPreview.h"
#include "transView.h"

#include <stdio.h>

#include "minorGems/game/drawUtils.h"
#include "minorGems/util/stringUtils.h"
#include "exporter.h"
#include "importer.h"







extern Font *mainFont;
extern Font *smallFont;
extern Font *smallFontFixed;
extern Font *mediumFont;



#include "ObjectPickable.h"

static ObjectPickable objectPickable;


// the My Changes panel
#define NUM_CHANGE_ROWS 12
#define PANEL_LEFT 145
#define PANEL_RIGHT 635
// between the export list and the changes or object search
#define DIVIDER_X 126
#define PANEL_TOP 188
#define PANEL_ROW 25

// the export list
#define NUM_LIST_ROWS 11
#define LIST_TOP 150
#define LIST_ROW 30
#define LIST_LEFT -290
#define LIST_RIGHT 105
#define BOX_HIGH 20
#define NEW_WIDE 38
#define REPLACE_WIDE 68
#define ID_RIGHT -134
#define NAME_LEFT -122
#define NAME_WIDE 192
#define REMOVE_WIDE 24
#define LIST_PAGE_Y -190

// what a clicked box does
#define BOX_NEW 0
#define BOX_REPLACE 1
#define BOX_SELECT 2
#define BOX_REMOVE 3
#define BOX_PREV 4
#define BOX_NEXT 5
#define BOX_TICK 6

static const FloatColor newColor = { 0.5, 1, 0.5, 1 };
static const FloatColor replaceColor = { 1, 0.85, 0.3, 1 };
static const FloatColor goneColor = { 1, 0.4, 0.4, 1 };
static const FloatColor textColor = { 1, 1, 1, 1 };
static const FloatColor selectedColor = { 1, 1, 0, 1 };

// list rows alternate, the selected one is olive
static const FloatColor rowFills[2] = { { 0.25, 0.25, 0.25, 1 },
                                        { 0.35, 0.35, 0.35, 1 } };
static const FloatColor rowHover = { 0.45, 0.45, 0.45, 1 };
static const FloatColor selectedFill = { 0.35, 0.35, 0, 1 };
static const FloatColor selectedHover = { 0.45, 0.45, 0.05, 1 };

// fainter in the changes panel
static const FloatColor faintFills[2] = { { 0.12, 0.12, 0.12, 1 },
                                          { 0.17, 0.17, 0.17, 1 } };
static const FloatColor faintHover = { 0.3, 0.3, 0.3, 1 };




static char unpickable( int inID ) {
    if( doesExportContain( inID ) ) {
        return true;
        }
    return false;
    }



EditorExportPage::EditorExportPage()
        : mObjectPicker( &objectPickable, +470, 90 ),
          mObjectEditorButton( mainFont, 0, 285, "Objects" ),
          mBundleImportButton( mainFont, -165, 285, "Import" ),
          mSyncButton( mainFont, 150, 285, "Sync" ),
          mChangesButton( mediumFont, 465, 258, "Switch To My Changes" ),
          mRefreshButton( smallFont, 590, -146, "Refresh" ),
          mAllButton( smallFont, 192, -146, "Tick All" ),
          mNoneButton( smallFont, 308, -146, "Untick All" ),
          mPrevButton( smallFont, 418, -146, "Prev" ),
          mNextButton( smallFont, 492, -146, "Next" ),
          mExportButton( mainFont, 210, -205, "Export" ),
          mClearButton( mainFont, -450, -260, "Clear" ),
          mCopyIDListButton( smallFont, -300, -230, "Copy ID List" ),
          mPasteIDListButton( smallFont, -300, -290, "Paste ID List" ),
          mExportTitleField( mainFont,
                             40,  -260, 10,
                             false,
                             "Title",
                             "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
                             "abcdefghijklmnopqrstuvwxyz"
                             "0123456789 -_",
                             NULL ),
          mExportDescriptionField( smallFont,
                                   150,  -300, 28,
                                   false,
                                   "Description",
                                   NULL,
                                   NULL ),
          mSearchNeedsRedo( false ),
          mMessageGood( false ),
          mShowChanges( false ),
          mChangeScroll( 0 ),
          mChangeHover( -1 ),
          mCurrentErrorMessage( NULL ){
    
    mObjectPicker.addFilter( &unpickable );
    

    addComponent( &mObjectPicker );
    addComponent( &mObjectEditorButton );
    addComponent( &mBundleImportButton );
    addComponent( &mSyncButton );
    TextButton *panelButtons[6] = { &mChangesButton, &mRefreshButton,
                                    &mAllButton, &mNoneButton,
                                    &mPrevButton, &mNextButton };

    for( int i=0; i<6; i++ ) {
        addComponent( panelButtons[i] );
        panelButtons[i]->addActionListener( this );
        }
    
    addComponent( &mExportButton );
    addComponent( &mClearButton );
    addComponent( &mCopyIDListButton );
    addComponent( &mPasteIDListButton );
    
    addComponent( &mExportTitleField );
    addComponent( &mExportDescriptionField );

    mExportTitleField.setFireOnAnyTextChange( true );
    mExportTitleField.usePasteShortcut( true );
    mExportTitleField.setMaxLength( 40 );

    mExportDescriptionField.usePasteShortcut( true );
    mExportDescriptionField.setMaxLength( 200 );


    mObjectPicker.addActionListener( this );
    
    mObjectEditorButton.addActionListener( this );
    mBundleImportButton.addActionListener( this );
    mSyncButton.addActionListener( this );
    
    mExportButton.addActionListener( this );
    mClearButton.addActionListener( this );
    mCopyIDListButton.addActionListener( this );
    mPasteIDListButton.addActionListener( this );

    mExportTitleField.addActionListener( this );
    

    mSelectionIndex = 0;
    mListScroll = 0;
    mHoverIndex = -1;

    addKeyClassDescription( &mKeyLegend, "Up/Down", "Change selection" );
    addKeyClassDescription( &mKeyLegend, "Ctr/Shft", "Bigger jumps" );
    addKeyClassDescription( &mKeyLegend, "Bkspce", "Remv item" );
    
    
    updateVisible();
    }



EditorExportPage::~EditorExportPage() {
    clearErrorMessage();
    }



void EditorExportPage::updateSelection( SimpleVector<int> *inOldList ) {
    int newIndex = -1;
    
    SimpleVector<int> *newList = getCurrentExportList();
    
    for( int i=0; i< newList->size(); i++ ) {
        if( inOldList->getElementIndex( newList->getElementDirect( i ) ) 
            == -1 ) {
            
            // new id not found in old list
            newIndex = i;
            }
        }
    
    if( newIndex != -1 ) {
        mSelectionIndex = newIndex;
        scrollToSelection();
        }
    }



int EditorExportPage::getNumPicked() {
    return getCurrentExportList()->size() + changesGetNumLoose();
    }



int EditorExportPage::getHeadingRow() {
    return mAlong.size() > 0 ? getNumPicked() : -1;
    }



int EditorExportPage::getNumRows() {
    int num = getNumPicked();

    if( mAlong.size() > 0 ) {
        num += 1 + (int)mAlong.size();
        }
    return num;
    }



void EditorExportPage::updateAlong() {
    mAlong.clear();

    if( changesAreReady() ) {
        changesGetAlong( &mAlong );
        }
    }



void EditorExportPage::skipHeading( int inDirection ) {
    if( mSelectionIndex != getHeadingRow() ) {
        return;
        }
    mSelectionIndex += inDirection;

    if( mSelectionIndex < 0 || mSelectionIndex >= getNumRows() ) {
        mSelectionIndex -= 2 * inDirection;
        }
    }



void EditorExportPage::scrollToSelection() {
    if( mSelectionIndex < mListScroll ) {
        mListScroll = mSelectionIndex;
        }
    if( mSelectionIndex >= mListScroll + NUM_LIST_ROWS ) {
        mListScroll = mSelectionIndex - NUM_LIST_ROWS + 1;
        }
    scrollList( 0 );
    }



void EditorExportPage::scrollList( int inBy ) {
    mListScroll += inBy;

    if( mListScroll > getNumRows() - NUM_LIST_ROWS ) {
        mListScroll = getNumRows() - NUM_LIST_ROWS;
        }
    if( mListScroll < 0 ) {
        mListScroll = 0;
        }
    mHoverIndex = -1;
    }



int EditorExportPage::getRowAt( float inX, float inY ) {
    if( inX < LIST_LEFT || inX > LIST_RIGHT ) {
        return -1;
        }
    double below = LIST_TOP + LIST_ROW / 2.0 - inY;

    if( below < 0 || below >= NUM_LIST_ROWS * LIST_ROW ) {
        return -1;
        }
    int row = mListScroll + (int)( below / LIST_ROW );

    return row < getNumRows() ? row : -1;
    }



void EditorExportPage::removeRow( int inRow ) {
    SimpleVector<int> *currentList = getCurrentExportList();

    if( inRow < 0 || inRow >= getNumRows() || inRow == getHeadingRow() ) {
        return;
        }
    std::string note;

    if( inRow < currentList->size() ) {
        removeExportObject( currentList->getElementDirect( inRow ) );
        }
    else if( inRow < getNumPicked() ) {
        changesRemoveLoose( inRow - currentList->size() );
        }
    else {
        int index = mAlong[ inRow - getHeadingRow() - 1 ];

        if( changesGetState( index ) == LINE_IN ) {
            changesToggle( index, &note );
            }
        else {
            note = "Something in the export needs it.";
            }
        }
    changesRefreshState();
    updateAlong();

    // the selection stays on the same line where it can
    if( mSelectionIndex > inRow ||
        ( mSelectionIndex > 0 && mSelectionIndex >= getNumRows() ) ) {
        mSelectionIndex--;
        }
    skipHeading( 1 );
    mHoverIndex = -1;
    scrollList( 0 );

    mObjectPicker.redoSearch( false );

    updateVisible();

    if( note.size() > 0 ) {
        setErrorMessage( note.c_str() );
        mMessageGood = true;
        }
    }



void EditorExportPage::boxClicked( int inAction, int inArg ) {
    clearErrorMessage();

    if( inAction == BOX_NEW || inAction == BOX_REPLACE ) {
        if( inArg < getCurrentExportList()->size() ) {
            setExportObjectReplace(
                getCurrentExportList()->getElementDirect( inArg ),
                inAction == BOX_REPLACE );
            changesRefreshState();
            mSelectionIndex = inArg;
            }
        }
    else if( inAction == BOX_SELECT ) {
        mSelectionIndex = inArg;
        }
    else if( inAction == BOX_REMOVE ) {
        removeRow( inArg );
        }
    else if( inAction == BOX_PREV || inAction == BOX_NEXT ) {
        scrollList( inAction == BOX_NEXT ? NUM_LIST_ROWS : -NUM_LIST_ROWS );
        mSelectionIndex = mListScroll;
        skipHeading( 1 );
        }
    else if( inAction == BOX_TICK ) {
        if( inArg < getNumChanges() ) {
            std::string note;
            changesToggle( inArg, &note );
            selectionChanged();

            if( note.size() > 0 ) {
                setErrorMessage( note.c_str() );
                mMessageGood = true;
                }
            }
        }
    }



void EditorExportPage::actionPerformed( GUIComponent *inTarget ) {
    
    if( inTarget == &mObjectPicker ) {
        int obj = mObjectPicker.getSelectedObject();
            
        if( obj != -1 ) {
            
            SimpleVector<int> oldList;
            oldList.push_back_other( getCurrentExportList() );
            
            addExportObject( obj );
            changesRefreshState();
            updateAlong();
                        
            updateSelection( &oldList );

            mSearchNeedsRedo = true;
            clearErrorMessage();
            }
        updateVisible();
        }
    else if( inTarget == &mObjectEditorButton ) {
        clearErrorMessage();
        setSignal( "objectEditor" );
        }
    else if( inTarget == &mBundleImportButton ) {
        clearErrorMessage();
        setSignal( "bundleImport" );
        }
    else if( inTarget == &mSyncButton ) {
        clearErrorMessage();
        setSignal( "dataSync" );
        }
    else if( inTarget == &mChangesButton ) {
        clearErrorMessage();

        if( mShowChanges ) {
            mShowChanges = false;
            updateVisible();
            }
        else {
            showChanges();
            }
        }
    else if( inTarget == &mRefreshButton ) {
        clearErrorMessage();
        startCompare();
        updateVisible();
        }
    else if( inTarget == &mAllButton || inTarget == &mNoneButton ) {
        clearErrorMessage();
        changesSetAll( inTarget == &mAllButton );
        selectionChanged();
        }
    else if( inTarget == &mPrevButton ) {
        scrollChanges( -NUM_CHANGE_ROWS );
        }
    else if( inTarget == &mNextButton ) {
        scrollChanges( NUM_CHANGE_ROWS );
        }
    else if( inTarget == &mExportButton ) {
        char *titleText = mExportTitleField.getText();
        char *descriptionText = mExportDescriptionField.getText();

        std::string message;
        char success = changesExport( titleText, descriptionText, &message );

        delete [] titleText;
        delete [] descriptionText;

        setErrorMessage( message.c_str() );
        mMessageGood = success;

        mObjectPicker.redoSearch( false );
        
        updateVisible();
        }
    else if( inTarget == &mClearButton ) {
        clearExportBundle();
        changesClearSelection();
        mSelectionIndex = 0;
        mListScroll = 0;
        
        clearErrorMessage();
        
        mObjectPicker.redoSearch( false );
        
        updateVisible();
        }
    else if( inTarget == &mExportTitleField ) {
        updateVisible();
        }
    else if( inTarget == &mCopyIDListButton ) {
        SimpleVector<char> listTextWorking;
        
        SimpleVector<int> *currentList = getCurrentExportList();
        
        for( int i=0; i< currentList->size(); i++ ) {
            
            if( i > 0 ) {
                listTextWorking.push_back( '\n' );
                }
            
            char *idString = autoSprintf( "%d", 
                                          currentList->getElementDirect( i ) );
            
            listTextWorking.appendElementString( idString );
            delete [] idString;
            }
        char *listText = listTextWorking.getElementString();
        
        setClipboardText( listText );
        
        delete [] listText;
        
        clearErrorMessage();
        }
    else if( inTarget == &mPasteIDListButton ) {
        clearErrorMessage();
        
        char *listText = getClipboardText();

        char someNotFound = false;
        char oneScanSuccess = false;
        
        
        if( listText != NULL ) {
            SimpleVector<int> oldList;
            oldList.push_back_other( getCurrentExportList() );
            
            char success;
            char *nextIntToScan = listText;
            
            int scannedInt = scanIntAndSkip( &nextIntToScan, &success );
            
            while( success ) {
                oneScanSuccess = true;
                
                ObjectRecord *o = getObject( scannedInt, true );
                
                if( o != NULL ) {
                    addExportObject( scannedInt );
                    }
                else {
                    someNotFound = true;
                    }
                
                scannedInt = scanIntAndSkip( &nextIntToScan, &success );
                }
            
            delete [] listText;

            changesRefreshState();
            updateAlong();

            int oldSelection = mSelectionIndex;
            
            updateSelection( &oldList );
            
            
            mObjectPicker.redoSearch( false );
                
            updateVisible();
            

            if( someNotFound ) {
                setErrorMessage( "Some pasted object IDs not found." );
                }
            else if( ! oneScanSuccess ) {
                setErrorMessage( "No object IDs found in clipboard text." );
                }
            else if( mSelectionIndex == oldSelection ) {
                setErrorMessage( "Pasted text added no additional object IDs." );
                }
            }
        else {
            setErrorMessage( "Failed to get clipboard text." );
            }
        }
    }



void EditorExportPage::updateVisible() {
    updateAlong();

    char listNotEmpty = ( getNumRows() > 0 );
    
    mExportTitleField.setVisible( listNotEmpty );
    mExportDescriptionField.setVisible( listNotEmpty );
    mClearButton.setVisible( listNotEmpty );

    char titleNotEmpty = false;

    char *titleText = mExportTitleField.getText();

    if( strlen( titleText ) != 0 ) {
        titleNotEmpty = true;
        }

    delete [] titleText;

    mExportButton.setVisible( titleNotEmpty && listNotEmpty );

    mCopyIDListButton.setVisible(
        isClipboardSupported() && getCurrentExportList()->size() > 0 );
    mPasteIDListButton.setVisible( false );

    int numChanges = mShowChanges ? getNumChanges() : 0;

    mRefreshButton.setVisible( mShowChanges );
    mAllButton.setVisible( numChanges > 0 );
    mNoneButton.setVisible( numChanges > 0 );
    mPrevButton.setVisible( numChanges > NUM_CHANGE_ROWS );
    mNextButton.setVisible( numChanges > NUM_CHANGE_ROWS );
    mObjectPicker.setVisible( ! mShowChanges );
    mChangesButton.setLabelText( mShowChanges ? "Switch To Pick Objects"
                                              : "Switch To My Changes" );

    if( isClipboardSupported() ) {
        mPasteIDListButton.setVisible( true );
        }
    }



// cut off with .. if wider than inWidth
static void drawCut( const std::string &inText, doublePair inPos,
                     double inWidth ) {
    std::string text = inText;
    std::string cut = text;

    while( text.size() > 0 &&
           smallFont->measureString( cut.c_str() ) > inWidth ) {
        text.erase( text.size() - 1 );
        cut = text + "..";
        }
    smallFont->drawString( cut.c_str(), inPos, alignLeft );
    }



static void drawSmallObject( int inID, double inScale, doublePair inPos ) {
    if( inID <= 0 ) {
        return;
        }
    ObjectRecord *o = getObject( inID, true );

    if( o == NULL ) {
        return;
        }
    drawObject( o, 2, inPos, 0, false, false, 20, 0, false, false,
                getEmptyClothingSet(), inScale );
    }



// the left side, where the preview goes
static const TransStrip recipeStrip = { -625, 70, 56, 84 };
#define RECIPE_TOP 240
#define RECIPE_BOTTOM -200
#define RECIPE_CHARS 40



// "name (id)" or the word for an empty slot, from the mirror for an
// object that is gone here
static std::string describeSlot( const int inIDs[4], int inSlot ) {
    int id = inIDs[ inSlot ];

    if( id <= 0 ) {
        return importGetTransSlotWord( id, inSlot, inIDs[3] );
        }
    std::string name = "missing object";
    ObjectRecord *o = getObject( id, true );

    if( o != NULL && o->description != NULL ) {
        name = o->description;
        }
    else {
        char *path = autoSprintf( SYNC_MIRROR_DIR "/objects/%d.txt", id );
        std::string data;

        if( syncReadFile( path, &data ) ) {
            size_t start = data.find( '\n' );

            if( start != std::string::npos ) {
                size_t end = data.find_first_of( "\r\n", start + 1 );
                name = data.substr( start + 1, end - start - 1 );
                }
            }
        delete [] path;
        }
    char *text = autoSprintf( "%s (%d)", name.c_str(), id );
    std::string result = text;
    delete [] text;
    return result;
    }



// inOther is the version to light differences from, or NULL
static void drawRecipeCells( const int inIDs[4], const int *inOther,
                             double inY ) {
    for( int k=0; k<4; k++ ) {
        int id = inIDs[k];

        FloatColor edge = { 0.5, 0.5, 0.5, 1 };

        if( id > 0 && getObject( id, true ) == NULL ) {
            edge.r = 1;
            edge.g = 0.3;
            edge.b = 0.3;
            }
        else if( inOther != NULL && inOther[k] != id ) {
            edge.r = 1;
            edge.g = 0.85;
            edge.b = 0.3;
            }
        doublePair center = drawTransFrame( recipeStrip, k, inY, edge );

        if( id <= 0 ) {
            drawTransWord( recipeStrip,
                           importGetTransSlotWord( id, k, inIDs[3] ),
                           center );
            }
        else {
            drawLocalPreviewObject( id, center, recipeStrip.wide - 10,
                                    recipeStrip.high - 10 );
            }
        }
    }



static void drawRecipePreview( const DataChange &c ) {
    char showOld = ( c.status != DIFF_ADDED );
    char showNew = ( c.status != DIFF_REMOVED );

    std::string file = "transitions/" + c.name + ".txt";
    std::string oldText, newText;

    if( showOld ) {
        syncReadFile( std::string( SYNC_MIRROR_DIR ) + "/" + file, &oldText );
        }
    if( showNew ) {
        syncReadFile( file, &newText );
        }

    int oldIDs[4] = { 0, 0, 0, 0 };
    int newIDs[4] = { 0, 0, 0, 0 };

    sscanf( c.name.c_str(), "%d_%d", &( oldIDs[0] ), &( oldIDs[1] ) );
    newIDs[0] = oldIDs[0];
    newIDs[1] = oldIDs[1];
    sscanf( oldText.c_str(), "%d %d", &( oldIDs[2] ), &( oldIDs[3] ) );
    sscanf( newText.c_str(), "%d %d", &( newIDs[2] ), &( newIDs[3] ) );

    setDrawColor( 0.15, 0.15, 0.15, 1 );
    drawRect( recipeStrip.left - 7, RECIPE_BOTTOM, -298, RECIPE_TOP );
    setDrawColor( 1, 1, 1, 1 );

    double y = RECIPE_TOP - 12;

    if( showOld ) {
        doublePair pos = { recipeStrip.left, y };
        smallFont->drawString( showNew ? "saved copy" :
                               "saved copy, will be removed",
                               pos, alignLeft );
        drawRecipeCells( oldIDs, NULL, y - 8 - recipeStrip.high / 2 );
        y -= recipeStrip.high + 26;
        }
    if( showNew ) {
        doublePair pos = { recipeStrip.left, y };
        setDrawColor( 1, 1, 1, 1 );
        smallFont->drawString( showOld ? "yours" : "yours, new",
                               pos, alignLeft );
        drawRecipeCells( newIDs, showOld ? oldIDs : NULL,
                         y - 8 - recipeStrip.high / 2 );
        y -= recipeStrip.high + 26;
        }

    const int *ids = showNew ? newIDs : oldIDs;
    int numChanged = 0;

    for( int k=0; k<4; k++ ) {
        char changed = showOld && showNew && oldIDs[k] != newIDs[k];

        std::string line = std::string( getTransSlotTitle( k ) ) + ": " +
            describeSlot( ids, k );

        if( changed ) {
            numChanged++;
            setDrawColor( 1, 0.85, 0.3, 1 );
            }
        else {
            setDrawColor( 0.85, 0.85, 0.85, 1 );
            }
        y = drawWrappedText( line.c_str(), recipeStrip.left, y,
                             RECIPE_CHARS, 2 );

        if( changed ) {
            line = "was: " + describeSlot( oldIDs, k );
            setDrawColor( 0.6, 0.6, 0.6, 1 );
            y = drawWrappedText( line.c_str(), recipeStrip.left + 16, y,
                                 RECIPE_CHARS - 2, 2 );
            }
        }
    setDrawColor( 1, 1, 1, 1 );
    y -= 8;

    numChanged += drawTransSettings( oldText.c_str(), newText.c_str(),
                                     showOld, showNew, "was",
                                     recipeStrip.left, y, RECIPE_BOTTOM + 8,
                                     NULL );

    if( showOld && showNew && numChanged == 0 ) {
        setDrawColor( 0.6, 0.6, 0.6, 1 );
        doublePair pos = { recipeStrip.left, RECIPE_BOTTOM + 14 };
        smallFont->drawString( "Same objects and settings", pos, alignLeft );
        setDrawColor( 1, 1, 1, 1 );
        }
    }



static void drawChangePreview( const DataChange &c ) {
    if( c.kind == CHANGE_TRANSITION ) {
        drawRecipePreview( c );
        return;
        }
    if( c.id <= 0 ) {
        return;
        }

    doublePair center = { -450, 40 };

    // covers the selected row's preview
    setDrawColor( 0.75, 0.75, 0.75, 1 );
    drawRect( center, 150, 200 );

    setDrawColor( 1, 1, 1, 1 );

    doublePair pos = { center.x, center.y - 60 };
    drawSmallObject( c.id, 1.0, pos );
    }



void EditorExportPage::drawChangesPanel() {
    double middle = ( PANEL_LEFT + PANEL_RIGHT ) / 2.0;
    double half = ( PANEL_RIGHT - PANEL_LEFT ) / 2.0;

    doublePair summaryPos = { PANEL_LEFT, 215 };
    setDrawColor( 1, 1, 1, 1 );

    if( mListTag.size() == 0 ) {
        smallFont->drawString( "Press Sync and sync once first.",
                               summaryPos, alignLeft );
        summaryPos.y -= 18;
        smallFont->drawString( "Your changes are compared with that copy.",
                               summaryPos, alignLeft );
        return;
        }
    if( ! changesAreReady() ) {
        char *text = autoSprintf( "Comparing with %s..  %d%%",
                                  mListTag.c_str(),
                                  (int)( 100 * changesGetProgress() ) );
        smallFont->drawString( text, summaryPos, alignLeft );
        delete [] text;
        return;
        }

    int num = getNumChanges();

    char *summary = autoSprintf( "%d changes, %d in export", num,
                                 changesGetNumInExport() );
    smallFont->drawString( summary, summaryPos, alignLeft );
    delete [] summary;

    const char *kinds[4] = { "obj", "trans", "cat", "files" };

    for( int i=0; i<NUM_CHANGE_ROWS && mChangeScroll + i < num; i++ ) {
        int index = mChangeScroll + i;
        const DataChange &c = changesGet()[ index ];
        int state = changesGetState( index );

        doublePair pos = { middle, (double)( PANEL_TOP - i * PANEL_ROW ) };

        const char *status = "EDIT";
        FloatColor color = replaceColor;

        if( c.status == DIFF_ADDED ) {
            status = "NEW";
            color = newColor;
            }
        else if( c.status == DIFF_REMOVED ) {
            status = "GONE";
            color = goneColor;
            }

        if( c.carried ) {
            const char *hint = state == LINE_IN ?
                "Click to take it out of the export" :
                ( state == LINE_NEEDED ?
                  "Comes along because something in the export uses it" :
                  "Click to put it in the export" );

            // the whole line ticks it
            mBoxes.drawRow( PANEL_LEFT - 4, pos.y,
                            PANEL_RIGHT - PANEL_LEFT + 4, PANEL_ROW,
                            faintFills[ index % 2 ], faintHover,
                            BOX_TICK, index, hint );

            mBoxes.drawTick( PANEL_LEFT, pos.y, 78, BOX_HIGH, status,
                             state == LINE_IN ? 1 :
                             ( state == LINE_NEEDED ? 2 : 0 ),
                             color, BOX_TICK, index, hint );
            }
        else {
            setDrawColor( faintFills[ index % 2 ] );
            drawRect( pos, half + 2, PANEL_ROW / 2.0 );

            setDrawColor( color );
            doublePair statusPos = { PANEL_LEFT + 21, pos.y };
            smallFont->drawString( status, statusPos, alignLeft );
            }

        doublePair textPos = { PANEL_LEFT + 86, pos.y };

        setDrawColor( 0.7, 0.7, 0.7, 1 );
        smallFont->drawString( kinds[ c.kind ], textPos, alignLeft );

        textPos.x += 46;

        const char *note = ! c.carried ? "not exported" :
            ( state == LINE_NEEDED ? "needed" : NULL );

        if( state != LINE_OUT ) {
            setDrawColor( 1, 1, 1, 1 );
            }
        else {
            setDrawColor( 0.6, 0.6, 0.6, 1 );
            }
        double room = PANEL_RIGHT - 8 - textPos.x;

        if( note != NULL ) {
            room -= smallFont->measureString( note ) + 10;
            }
        drawCut( c.label, textPos, room );

        if( note != NULL ) {
            setDrawColor( 0.55, 0.75, 1, 1 );
            doublePair notePos = { PANEL_RIGHT - 8, pos.y };
            smallFont->drawString( note, notePos, alignRight );
            }
        }

    if( mChangeHover >= 0 && mChangeHover < num ) {
        const DataChange &c = changesGet()[ mChangeHover ];

        setDrawColor( 0.8, 0.8, 0.8, 1 );
        doublePair detailPos = { PANEL_LEFT, -117 };
        drawCut( c.detail, detailPos, PANEL_RIGHT - PANEL_LEFT );

        drawChangePreview( changesGet()[ mChangeHover ] );
        }
    setDrawColor( 1, 1, 1, 1 );
    }



void EditorExportPage::drawAlongRow( int inRow, int inIndex, double inY ) {
    const DataChange &c = changesGet()[ inIndex ];

    char needed = ( changesGetState( inIndex ) != LINE_IN );
    char selected = ( inRow == mSelectionIndex );

    mBoxes.drawRow( LIST_LEFT - 6, inY, LIST_RIGHT - LIST_LEFT + 10, LIST_ROW,
                    selected ? selectedFill : faintFills[ inRow % 2 ],
                    selected ? selectedHover : faintHover,
                    BOX_SELECT, inRow, NULL );

    const char *status = "EDIT";
    FloatColor color = replaceColor;

    if( c.status == DIFF_ADDED ) {
        status = "NEW";
        color = newColor;
        }
    else if( c.status == DIFF_REMOVED ) {
        status = "GONE";
        color = goneColor;
        }
    // dimmer than what was picked
    setDrawColor( 0.75 * color.r, 0.75 * color.g, 0.75 * color.b, 1 );
    doublePair statusPos = { LIST_LEFT + 6, inY };
    smallFont->drawString( status, statusPos, alignLeft );

    const char *kinds[4] = { "obj", "trans", "cat", "files" };

    setDrawColor( 0.55, 0.55, 0.55, 1 );
    doublePair kindPos = { ID_RIGHT, inY };
    smallFont->drawString( kinds[ c.kind ], kindPos, alignRight );

    if( selected ) {
        setDrawColor( selectedColor );
        }
    else {
        setDrawColor( 0.75, 0.75, 0.75, 1 );
        }
    doublePair namePos = { NAME_LEFT, inY };
    drawCut( c.label, namePos, needed ? NAME_WIDE - 28 : NAME_WIDE );

    if( needed ) {
        setDrawColor( 0.55, 0.75, 1, 1 );
        doublePair notePos = { LIST_RIGHT, inY };
        smallFont->drawString( "needed", notePos, alignRight );
        }
    else {
        mBoxes.draw( LIST_RIGHT - REMOVE_WIDE, inY, REMOVE_WIDE, BOX_HIGH,
                     "X", BOX_PLAIN, goneColor, BOX_REMOVE, inRow,
                     "Leave it out, My Changes can tick it again" );
        }
    }



void EditorExportPage::drawExportList() {
    SimpleVector<int> *list = getCurrentExportList();

    int numObjects = list->size();
    int num = getNumRows();

    for( int r=0; r<NUM_LIST_ROWS && mListScroll + r < num; r++ ) {
        int i = mListScroll + r;
        double y = LIST_TOP - r * LIST_ROW;

        if( i == getHeadingRow() ) {
            setDrawColor( 0.55, 0.75, 1, 1 );
            doublePair headPos = { LIST_LEFT + 6, y - 4 };
            smallFont->drawString( "Comes along with these:", headPos,
                                   alignLeft );
            continue;
            }
        if( i > getNumPicked() ) {
            drawAlongRow( i, mAlong[ i - getHeadingRow() - 1 ], y );
            continue;
            }

        std::string name;
        char *idText;

        char selected = ( i == mSelectionIndex );
        FloatColor rowText = selected ? selectedColor : textColor;
        FloatColor idColor = rowText;

        mBoxes.drawRow( LIST_LEFT - 6, y, LIST_RIGHT - LIST_LEFT + 10,
                        LIST_ROW,
                        selected ? selectedFill : rowFills[ i % 2 ],
                        selected ? selectedHover : rowHover,
                        BOX_SELECT, i, NULL );

        if( i < numObjects ) {
            int id = list->getElementDirect( i );
            name = getObject( id )->description;
            idText = autoSprintf( "%d", id );

            char replace = isExportObjectReplace( id );

            char *newHint = autoSprintf( "Importers add %d as a new object",
                                         id );
            char *replaceHint = autoSprintf( "Importers overwrite their %d",
                                             id );

            mBoxes.draw( LIST_LEFT, y, NEW_WIDE, BOX_HIGH, "NEW",
                         replace ? BOX_PLAIN : BOX_CHOSEN,
                         replace ? textColor : newColor,
                         BOX_NEW, i, newHint );
            mBoxes.draw( LIST_LEFT + NEW_WIDE + 1, y, REPLACE_WIDE, BOX_HIGH,
                         "REPLACE", replace ? BOX_CHOSEN : BOX_PLAIN,
                         replace ? replaceColor : textColor,
                         BOX_REPLACE, i, replaceHint );
            delete [] newHint;
            delete [] replaceHint;
            }
        else {
            // a single transition or category
            const DataChange *c = changesGetLoose( i - numObjects );

            name = c->label;
            idText = stringDuplicate(
                c->kind == CHANGE_TRANSITION ? "trans" : "cat" );
            idColor.r = idColor.g = idColor.b = 0.8;

            const char *status = "EDIT";
            FloatColor color = replaceColor;

            if( c->status == DIFF_ADDED ) {
                status = "NEW";
                color = newColor;
                }
            else if( c->status == DIFF_REMOVED ) {
                status = "GONE";
                color = goneColor;
                }
            setDrawColor( color );
            doublePair statusPos = { LIST_LEFT + 6, y };
            smallFont->drawString( status, statusPos, alignLeft );
            }

        setDrawColor( idColor );
        doublePair idPos = { ID_RIGHT, y };
        ( i < numObjects ? smallFontFixed : smallFont )->
            drawString( idText, idPos, alignRight );
        delete [] idText;

        setDrawColor( rowText );
        doublePair namePos = { NAME_LEFT, y };
        drawCut( name, namePos, NAME_WIDE );

        mBoxes.draw( LIST_RIGHT - REMOVE_WIDE, y, REMOVE_WIDE, BOX_HIGH, "X",
                     BOX_PLAIN, goneColor, BOX_REMOVE, i,
                     "Take it out of the export  (or Backspace)" );
        }

    if( num > NUM_LIST_ROWS ) {
        int last = mListScroll + NUM_LIST_ROWS;

        if( last > num ) {
            last = num;
            }
        mBoxes.draw( LIST_LEFT, LIST_PAGE_Y, 56, BOX_HIGH, "Prev",
                     mListScroll > 0 ? BOX_PLAIN : BOX_UNUSABLE, textColor,
                     BOX_PREV, 0, "Show the lines above" );
        mBoxes.draw( LIST_LEFT + 62, LIST_PAGE_Y, 56, BOX_HIGH, "Next",
                     last < num ? BOX_PLAIN : BOX_UNUSABLE, textColor,
                     BOX_NEXT, 0, "Show the lines below" );

        // the heading isn't a line
        int heading = getHeadingRow();
        char headed = heading >= 0;

        char *count = autoSprintf(
            "%d - %d of %d",
            mListScroll + 1 - ( headed && mListScroll > heading ),
            last - ( headed && last > heading ),
            num - headed );
        setDrawColor( 1, 0.85, 0.3, 1 );
        doublePair countPos = { LIST_LEFT + 132, LIST_PAGE_Y };
        smallFont->drawString( count, countPos, alignLeft );
        delete [] count;
        }

    setDrawColor( 1, 1, 1, 1 );
    }



void EditorExportPage::draw( doublePair inViewCenter,
                             double inViewSize ) {

    SimpleVector<int> *currentList = getCurrentExportList();

    mBoxes.start( true );
    updateAlong();

    setDrawColor( 0.3, 0.3, 0.3, 1 );
    drawRect( DIVIDER_X - 1, -165, DIVIDER_X + 1, 225 );
    setDrawColor( 1, 1, 1, 1 );

    if( getNumRows() > 0 ) {

        if( mSelectionIndex >= getNumRows() ) {
            mSelectionIndex = getNumRows() - 1;
            }

        // draw object under other stuff
        
        int shownIndex = mSelectionIndex;

        if( mHoverIndex >= 0 && mHoverIndex < getNumRows() &&
            mHoverIndex != getHeadingRow() ) {
            shownIndex = mHoverIndex;
            }
        int selectedID = shownIndex < currentList->size() ?
            currentList->getElementDirect( shownIndex ) : -1;
        
        doublePair objDisplayPos = mClearButton.getPosition();
        
        objDisplayPos.y += 300;
        
        setDrawColor( 0.75, 0.75, 0.75, 1 );
        
        drawRect( objDisplayPos, 150, 200 );

        objDisplayPos.y -= 200;
        objDisplayPos.y += 64;

        if( selectedID != -1 ) {
            drawObject( getObject( selectedID ), 2,
                        objDisplayPos,
                        0, false, false, 20,
                        // 1 for front arm, -1 for back arm, 0 for no hiding
                        0,
                        false,
                        false,
                        getEmptyClothingSet() );
            }

        

        doublePair legendPos = mObjectEditorButton.getPosition();
        
        // left of the tabs
        legendPos.x = -620;
        legendPos.y += 50;

        
        if( ! TextField::isAnyFocused() ) {
            drawKeyLegend( &mKeyLegend, legendPos );
            }
        
        drawExportList();

        // single lines and come-along ones
        if( ! mShowChanges || mChangeHover < 0 ) {
            if( mAlong.size() > 0 && shownIndex > getHeadingRow() ) {
                drawChangePreview(
                    changesGet()[ mAlong[ shownIndex -
                                          getHeadingRow() - 1 ] ] );
                }
            else if( shownIndex >= currentList->size() &&
                     shownIndex < getNumPicked() ) {
                drawChangePreview(
                    *changesGetLoose( shownIndex - currentList->size() ) );
                }
            }

        if( ! mShowChanges ) {
            // between the export list and the object picker
            doublePair hashPos = { PANEL_LEFT + 5, -50 };
        
            SimpleVector<int> *exportList = getCurrentExportList();
            int numReplace = 0;

            for( int i=0; i<exportList->size(); i++ ) {
                if( isExportObjectReplace(
                        exportList->getElementDirect( i ) ) ) {
                    numReplace++;
                    }
                }

            char *modeString = autoSprintf( "%d new, %d replace",
                                            exportList->size() - numReplace,
                                            numReplace );
            smallFontFixed->drawString( modeString, hashPos, alignLeft );

            delete [] modeString;

            SimpleVector<int> *refObjects = getExportReferenceObjects();

            char *needString = autoSprintf( "needs: %d objects",
                                            refObjects->size() );
            hashPos.y -= 18;

            smallFontFixed->drawString( needString, hashPos, alignLeft );

            delete [] needString;

            char *transString = autoSprintf( "transitions: %d",
                                             getExportTransitionCount() );
            hashPos.y -= 18;

            smallFontFixed->drawString( transString, hashPos, alignLeft );

            delete [] transString;

            int numCategories = getExportCategoryCount();

            if( numCategories > 0 ) {
                char *categoryString =
                    autoSprintf( "categories: %d", numCategories );
                hashPos.y -= 18;

                smallFontFixed->drawString( categoryString, hashPos, alignLeft );

                delete [] categoryString;
                }

            if( refObjects->size() > 0 ) {
                // their own section, these aren't being edited
                doublePair refPos = { PANEL_LEFT, 205 };

                setDrawColor( 0.7, 0.7, 0.7, 1 );

                char *refHeader = autoSprintf( "Needed objects (%d):",
                                               refObjects->size() );
                smallFont->drawString( refHeader, refPos, alignLeft );
                delete [] refHeader;

                int maxShown = 12;

                for( int r=0; r<refObjects->size() && r<maxShown; r++ ) {
                    int refID = refObjects->getElementDirect( r );
                    ObjectRecord *refObject = getObject( refID, true );

                    const char *refName = "";

                    if( refObject != NULL && refObject->description != NULL ) {
                        refName = refObject->description;
                        }

                    char *refLine;

                    if( strlen( refName ) > 18 ) {
                        refLine = autoSprintf( "%d  %.16s..", refID, refName );
                        }
                    else {
                        refLine = autoSprintf( "%d  %s", refID, refName );
                        }

                    refPos.y -= 16;
                    smallFont->drawString( refLine, refPos, alignLeft );
                    delete [] refLine;
                    }

                if( refObjects->size() > maxShown ) {
                    char *moreLine = autoSprintf( "+ %d more",
                                                  refObjects->size() - maxShown );
                    refPos.y -= 16;
                    smallFont->drawString( moreLine, refPos, alignLeft );
                    delete [] moreLine;
                    }

                setDrawColor( 1, 1, 1, 1 );
                }
            }
        }

    if( mShowChanges ) {
        drawChangesPanel();
        }

    if( mBoxes.getHint() != NULL ) {
        doublePair hintPos = { 0, -343 };
        setDrawColor( 1, 0.9, 0.6, 1 );
        smallFont->drawString( mBoxes.getHint(), hintPos, alignCenter );
        setDrawColor( 1, 1, 1, 1 );
        }
    else if( mCurrentErrorMessage != NULL ) {
        doublePair messagePos = { 0, -343 };
        if( mMessageGood ) {
            setDrawColor( 0.5, 1, 0.5, 1 );
            smallFont->drawString( mCurrentErrorMessage, messagePos,
                                   alignCenter );
            }
        else {
            drawMessage( mCurrentErrorMessage, messagePos, true );
            }
        }
    }




void EditorExportPage::step() {
    if( mShowChanges && mListTag.size() > 0 && ! changesAreReady() ) {
        if( changesStep() ) {
            updateVisible();
            }
        }

    if( mSearchNeedsRedo ) {
        mObjectPicker.redoSearch( false );
        
        mSearchNeedsRedo = false;
        }
    }




void EditorExportPage::makeActive( char inFresh ) {
    // objects and transitions may have been edited since the last visit
    clearImportPreview();
    changesRefreshState();
    updateVisible();

    if( !inFresh ) {
        return;
        }

    mObjectPicker.redoSearch( false );
    }



void EditorExportPage::showChanges() {
    mShowChanges = true;
    mChangeHover = -1;

    int source;
    std::string tag;

    // the list is kept until Refresh, unless the synced copy changed
    if( ! syncGetMirrorInfo( &source, &tag ) || tag != mListTag ) {
        startCompare();
        }
    changesRefreshState();
    updateVisible();
    }



void EditorExportPage::startCompare() {
    int source;
    std::string tag;

    mListTag = syncGetMirrorInfo( &source, &tag ) ? tag : "";
    mChangeScroll = 0;
    mChangeHover = -1;
    changesStart();
    }



int EditorExportPage::getNumChanges() {
    if( mListTag.size() == 0 || ! changesAreReady() ) {
        return 0;
        }
    return (int)changesGet().size();
    }



int EditorExportPage::getChangeRowAt( float inX, float inY ) {
    if( ! mShowChanges || inX < PANEL_LEFT || inX > PANEL_RIGHT ) {
        return -1;
        }
    double below = PANEL_TOP + PANEL_ROW / 2.0 - inY;

    if( below < 0 || below >= NUM_CHANGE_ROWS * PANEL_ROW ) {
        return -1;
        }
    int index = mChangeScroll + (int)( below / PANEL_ROW );

    return index < getNumChanges() ? index : -1;
    }



void EditorExportPage::scrollChanges( int inBy ) {
    mChangeScroll += inBy;

    if( mChangeScroll > getNumChanges() - NUM_CHANGE_ROWS ) {
        mChangeScroll = getNumChanges() - NUM_CHANGE_ROWS;
        }
    if( mChangeScroll < 0 ) {
        mChangeScroll = 0;
        }
    mChangeHover = -1;
    }



void EditorExportPage::selectionChanged() {
    changesRefreshState();

    if( mSelectionIndex >= getNumRows() ) {
        mSelectionIndex = getNumRows() > 0 ? getNumRows() - 1 : 0;
        }
    scrollToSelection();
    mHoverIndex = -1;
    mSearchNeedsRedo = true;
    updateVisible();
    }



void EditorExportPage::pointerMove( float inX, float inY ) {
    mBoxes.pointerAt( inX, inY );
    mHoverIndex = getRowAt( inX, inY );
    mChangeHover = getChangeRowAt( inX, inY );
    }


void EditorExportPage::pointerDown( float inX, float inY ) {

    }




void EditorExportPage::pointerDrag( float inX, float inY ) {
    pointerMove( inX, inY );
    }



void EditorExportPage::pointerUp( float inX, float inY ) {

    if( inX > LIST_LEFT && inX < LIST_RIGHT &&
        inY > -225 && inY < 225 ) {
        // click on list, make keyboard active on list again

        TextField::unfocusAll();
        }

    int action, arg;

    if( mBoxes.click( inX, inY, &action, &arg ) ) {
        boxClicked( action, arg );
        }
    }



void EditorExportPage::keyDown( unsigned char inASCII ) {
    if( TextField::isAnyFocused() ) {
        return;
        }
    
    if( inASCII == 8 ) {
        // backspace
        removeRow( mSelectionIndex );
        }
    }



void EditorExportPage::specialKeyDown( int inKeyCode ) {
    if( TextField::isAnyFocused() ) {
        return;
        }

    int offset = 1;
    
    if( isCommandKeyDown() ) {
        offset = 5;
        }
    if( isShiftKeyDown() ) {
        offset = 10;
        }
    if( isCommandKeyDown() && isShiftKeyDown() ) {
        offset = 20;
        }
    

    switch( inKeyCode ) {
        case MG_KEY_DOWN: {
            
            mSelectionIndex += offset;
            
            int max = getNumRows() - 1;
            
            if( mSelectionIndex > max ) {
                mSelectionIndex = max;
                
                if( mSelectionIndex > max  || mSelectionIndex < 0 ) {
                    mSelectionIndex = 0;
                    }
                }

            break;
            }
        case MG_KEY_UP: {
            mSelectionIndex -= offset;
            
            if( mSelectionIndex < 0 ) {
                mSelectionIndex = 0;
                }
            break;
            }
        }

    if( inKeyCode == MG_KEY_UP || inKeyCode == MG_KEY_DOWN ) {
        skipHeading( inKeyCode == MG_KEY_DOWN ? 1 : -1 );
        mHoverIndex = -1;
        scrollToSelection();
        }
            
    }



void EditorExportPage::clearErrorMessage() {
    if( mCurrentErrorMessage != NULL ) {
        delete [] mCurrentErrorMessage;
        }
    mCurrentErrorMessage = NULL;
    }



void EditorExportPage::setErrorMessage( const char *inMessage ) {
    clearErrorMessage();
    mCurrentErrorMessage = stringDuplicate( inMessage );
    }

