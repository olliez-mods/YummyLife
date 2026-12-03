#include "EditorExportPage.h"

#include "minorGems/game/game.h"
#include "minorGems/game/Font.h"
#include "minorGems/game/drawUtils.h"

#include "minorGems/util/stringUtils.h"



#include "message.h"

#include "dataChanges.h"
#include "dataSync.h"

#include <stdio.h>

#include "minorGems/game/drawUtils.h"
#include "minorGems/util/stringUtils.h"
#include "exporter.h"
#include "importer.h"







extern Font *mainFont;
extern Font *smallFont;
extern Font *smallFontFixed;



#include "ObjectPickable.h"

static ObjectPickable objectPickable;


// the My Changes panel
#define NUM_CHANGE_ROWS 12
#define PANEL_LEFT 115
#define PANEL_RIGHT 630
#define PANEL_TOP 188
#define PANEL_ROW 25




static char unpickable( int inID ) {
    if( doesExportContain( inID ) ) {
        return true;
        }
    return false;
    }



EditorExportPage::EditorExportPage()
        : mObjectPicker( &objectPickable, +410, 90 ),
          mObjectEditorButton( mainFont, 0, 285, "Objects" ),
          mBundleImportButton( mainFont, -165, 285, "Import" ),
          mSyncButton( mainFont, 150, 285, "Sync" ),
          mChangesButton( mainFont, 450, 260, "My Changes" ),
          mRefreshButton( smallFont, 580, -146, "Refresh" ),
          mAllButton( smallFont, 170, -146, "Tick All" ),
          mNoneButton( smallFont, 290, -146, "Untick All" ),
          mPrevButton( smallFont, 410, -146, "Prev" ),
          mNextButton( smallFont, 490, -146, "Next" ),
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



int EditorExportPage::getNumRows() {
    return getCurrentExportList()->size() + changesGetNumLoose();
    }



void EditorExportPage::scrollToSelection() {
    mListScroll = 0;

    if( mSelectionIndex > 7 && getNumRows() > 12 ) {
        mListScroll = mSelectionIndex - 7;
        }
    }



int EditorExportPage::getRowAt( float inX, float inY ) {
    // the faded ends of a long list don't count
    if( inX < -200 || inX > 100 || inY < -200 || inY > 195 ) {
        return -1;
        }
    // first row is centered on 150, rows are 30 high
    float below = 165 + mListScroll * 30 - inY;

    if( below < 0 ) {
        return -1;
        }
    int row = (int)( below / 30 );

    if( row >= getNumRows() ) {
        return -1;
        }
    return row;
    }



void EditorExportPage::actionPerformed( GUIComponent *inTarget ) {
    
    if( inTarget == &mObjectPicker ) {
        int obj = mObjectPicker.getSelectedObject();
            
        if( obj != -1 ) {
            
            SimpleVector<int> oldList;
            oldList.push_back_other( getCurrentExportList() );
            
            addExportObject( obj );
            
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
    mChangesButton.setLabelText( mShowChanges ? "Pick Objects"
                                              : "My Changes" );

    if( isClipboardSupported() ) {
        mPasteIDListButton.setVisible( true );
        }
    }



static void drawObjectList( SimpleVector<int> *inList,
                            int inSelectionIndex, int inScroll ) {

    int numObjects = inList->size();
    int num = numObjects + changesGetNumLoose();

    FloatColor boxColor = { 0.25f, 0.25f, 0.25f, 1.0f };
    
    FloatColor altBoxColor = { 0.35f, 0.35f, 0.35f, 1.0f };
    
    FloatColor selBoxColor = { 0.35f, 0.35f, 0.0f, 1.0f };

    doublePair pos;
    
    pos.x = -50;
    pos.y = 150;
        
    double spacing = 30;

    pos.y += inScroll * spacing;
        

    for( int i=0; i<num; i++ ) {
            
        int objID = i < numObjects ? inList->getElementDirect( i ) : 0;

        if( inSelectionIndex == i ) {
            setDrawColor( selBoxColor );
            }
        else {

            setDrawColor( boxColor );
            }

        float fade = 1;
            
        if( num > 12 && pos.y < -130 ) {
            fade = 1 - ( -130 - pos.y ) / 95;
                
            if( fade < 0 ) {
                fade = 0;
                }
            }

        if( pos.y > 130 ) {
            fade = 1 - ( pos.y - 130 ) / 95;
                
            if( fade < 0 ) {
                fade = 0;
                }
            }
            
            
        setDrawFade( fade );
        drawRect( pos, 150, spacing / 2  );


            
        FloatColor tempColor = boxColor;
        boxColor = altBoxColor;
            
        altBoxColor = tempColor;
            

        if( inSelectionIndex == i ) {
            setDrawColor( 1, 1, 0, 1 );
            }
        else {
            setDrawColor( 1, 1, 1, 1 );
            }
            
        doublePair textPos = pos;
        textPos.x -= 140;

        setDrawFade( fade );

        if( i >= numObjects ) {
            // a single transition or category
            const DataChange *c = changesGetLoose( i - numObjects );

            std::string label = c->label;
            std::string cut = label;

            while( label.size() > 0 &&
                   smallFont->measureString( cut.c_str() ) > 200 ) {
                label.erase( label.size() - 1 );
                cut = label + "..";
                }
            smallFont->drawString( cut.c_str(), textPos, alignLeft );

            doublePair kindPos = textPos;
            kindPos.x -= 17;
            smallFont->drawString(
                c->kind == CHANGE_TRANSITION ? "trans" : "cat",
                kindPos, alignRight );

            setDrawColor( 0.55, 0.75, 1, 1 );
            setDrawFade( fade );

            doublePair endPos = pos;
            endPos.x += 145;
            smallFont->drawString( c->status == DIFF_REMOVED ?
                                   "REMOVE" : "EDIT", endPos, alignRight );
            pos.y -= spacing;
            continue;
            }

        char *name = stringDuplicate( getObject( objID )->description );

        // leaves room for the mode on the right
        int length = strlen( name );

        while( length > 2 && smallFont->measureString( name ) > 215 ) {
            length--;
            name[ length ] = '\0';
            name[ length - 1 ] = '.';
            name[ length - 2 ] = '.';
            }
        smallFont->drawString( name, textPos, alignLeft );
        delete [] name;

        char replaceMode = isExportObjectReplace( objID );

        if( replaceMode ) {
            setDrawColor( 1, 0.85, 0.3, 1 );
            }
        else {
            setDrawColor( 0.5, 1, 0.5, 1 );
            }
        setDrawFade( fade );

        doublePair tagPos = pos;
        tagPos.x += 145;

        smallFont->drawString( replaceMode ? "REPLACE" : "NEW",
                               tagPos, alignRight );

        // back to the row color for the ID
        if( inSelectionIndex == i ) {
            setDrawColor( 1, 1, 0, 1 );
            }
        else {
            setDrawColor( 1, 1, 1, 1 );
            }
        setDrawFade( fade );
        

        doublePair idPos = textPos;
        
        idPos.x -= 17;
        
        char *idString = autoSprintf( "%d", objID );
        
        smallFontFixed->drawString( idString, idPos, alignRight );
        
        delete [] idString;
        
        
        pos.y -= spacing;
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



static void drawChangePreview( int inIndex ) {
    const DataChange &c = changesGet()[ inIndex ];

    int ids[4] = { c.id, 0, 0, 0 };
    int num = 1;

    if( c.kind == CHANGE_TRANSITION && c.status != DIFF_REMOVED ) {
        std::string data;
        syncReadFile( "transitions/" + c.name + ".txt", &data );

        sscanf( c.name.c_str(), "%d_%d", &( ids[0] ), &( ids[1] ) );
        sscanf( data.c_str(), "%d %d", &( ids[2] ), &( ids[3] ) );
        num = 4;
        }
    else if( ids[0] <= 0 ) {
        return;
        }

    doublePair center = { -450, 40 };

    // covers the selected row's preview
    setDrawColor( 0.75, 0.75, 0.75, 1 );
    drawRect( center, 160, 200 );

    setDrawColor( 1, 1, 1, 1 );

    if( num == 1 ) {
        doublePair pos = { center.x, center.y - 60 };
        drawSmallObject( ids[0], 1.0, pos );
        return;
        }
    // actor and target on top, results below
    for( int i=0; i<4; i++ ) {
        doublePair pos = { center.x + ( i % 2 ? 75 : -75 ),
                           center.y + ( i < 2 ? 40 : -140 ) };
        drawSmallObject( ids[i], 0.8, pos );
        }
    setDrawColor( 0, 0, 0, 1 );
    smallFont->drawString( "=", center, alignCenter );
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

        if( index == mChangeHover ) {
            setDrawColor( 0.35, 0.35, 0, 1 );
            }
        else if( index % 2 ) {
            setDrawColor( 0.35, 0.35, 0.35, 1 );
            }
        else {
            setDrawColor( 0.25, 0.25, 0.25, 1 );
            }
        drawRect( pos, half, PANEL_ROW / 2.0 );

        doublePair textPos = { PANEL_LEFT + 8, pos.y };

        if( c.carried ) {
            doublePair box = { textPos.x + 6, pos.y };
            setDrawColor( 0.8, 0.8, 0.8, 1 );
            drawRect( box, 8, 8 );
            setDrawColor( 0.1, 0.1, 0.1, 1 );
            drawRect( box, 6, 6 );

            if( state == LINE_IN ) {
                setDrawColor( 1, 0.85, 0.3, 1 );
                drawRect( box, 4, 4 );
                }
            else if( state == LINE_NEEDED ) {
                setDrawColor( 0.55, 0.75, 1, 1 );
                drawRect( box, 4, 1.5 );
                }
            }
        textPos.x += 22;

        const char *status = "EDIT";
        setDrawColor( 1, 0.85, 0.3, 1 );

        if( c.status == DIFF_ADDED ) {
            status = "NEW";
            setDrawColor( 0.5, 1, 0.5, 1 );
            }
        else if( c.status == DIFF_REMOVED ) {
            status = "GONE";
            setDrawColor( 1, 0.4, 0.4, 1 );
            }
        smallFont->drawString( status, textPos, alignLeft );

        setDrawColor( 0.7, 0.7, 0.7, 1 );
        textPos.x += 52;
        smallFont->drawString( kinds[ c.kind ], textPos, alignLeft );

        textPos.x += 52;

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

        drawChangePreview( mChangeHover );
        }
    setDrawColor( 1, 1, 1, 1 );
    }



void EditorExportPage::draw( doublePair inViewCenter,
                             double inViewSize ) {

    SimpleVector<int> *currentList = getCurrentExportList();
    
    if( getNumRows() > 0 ) {

        if( mSelectionIndex >= getNumRows() ) {
            mSelectionIndex = getNumRows() - 1;
            }

        // draw object under other stuff
        
        int shownIndex = mSelectionIndex;

        if( mHoverIndex >= 0 && mHoverIndex < getNumRows() ) {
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
        
        drawObjectList( getCurrentExportList(), mSelectionIndex, mListScroll );

        setDrawColor( 0.7, 0.7, 0.7, 1 );
        doublePair hintPos = { -50, 185 };

        if( mListScroll == 0 ) {
            smallFont->drawString( "Click a line: NEW / REPLACE", hintPos,
                                   alignCenter );
            }
    
        if( ! mShowChanges ) {
            // between the export list and the object picker
            doublePair hashPos = { 120, -50 };
        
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
                doublePair refPos = { 115, 205 };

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

    if( mCurrentErrorMessage != NULL ) {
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
    // transitions may have been edited since the last visit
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
    mHoverIndex = getRowAt( inX, inY );
    mChangeHover = getChangeRowAt( inX, inY );
    }


void EditorExportPage::pointerDown( float inX, float inY ) {

    }




void EditorExportPage::pointerDrag( float inX, float inY ) {
    //doublePair pos = {inX, inY};
    }



void EditorExportPage::pointerUp( float inX, float inY ) {
    
    if( inX > -200 && inX < 100 &&
        inY > -225 && inY < 225 ) {
        // click on list, make keyboard active on list again
        
        TextField::unfocusAll();
        }

    int change = getChangeRowAt( inX, inY );

    if( change != -1 ) {
        std::string note;

        if( changesGet()[ change ].carried ) {
            changesToggle( change, &note );
            }
        else {
            note = "A bundle can't hold that one.";
            }
        clearErrorMessage();
        selectionChanged();

        if( note.size() > 0 ) {
            setErrorMessage( note.c_str() );
            mMessageGood = changesGet()[ change ].carried;
            }
        return;
        }

    int row = getRowAt( inX, inY );

    if( row != -1 ) {
        if( row < getCurrentExportList()->size() ) {
            int id = getCurrentExportList()->getElementDirect( row );

            setExportObjectReplace( id, ! isExportObjectReplace( id ) );
            changesRefreshState();
            }
        mSelectionIndex = row;
        }
    }



void EditorExportPage::keyDown( unsigned char inASCII ) {
    if( TextField::isAnyFocused() ) {
        return;
        }
    
    if( inASCII == 8 ) {
        // backspace
        
        SimpleVector<int> *currentList = getCurrentExportList();

        if( getNumRows() > 0 ) {
            // delete line from export

            char lastElement = false;

            if( mSelectionIndex == getNumRows() - 1 ) {
                lastElement = true;
                }

            if( mSelectionIndex < currentList->size() ) {
                removeExportObject(
                    currentList->getElementDirect( mSelectionIndex ) );
                }
            else {
                changesRemoveLoose( mSelectionIndex - currentList->size() );
                }
            changesRefreshState();
            
            if( mSelectionIndex > 0 && lastElement ) {
                mSelectionIndex--;
                }
            mHoverIndex = -1;
            scrollToSelection();
            
            mObjectPicker.redoSearch( false );
            
            updateVisible();
            }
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

