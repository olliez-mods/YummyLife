#include "EditorExportPage.h"

#include "minorGems/game/game.h"
#include "minorGems/game/Font.h"
#include "minorGems/game/drawUtils.h"

#include "minorGems/util/stringUtils.h"



#include "message.h"

#include "exporter.h"
#include "importer.h"







extern Font *mainFont;
extern Font *smallFont;
extern Font *smallFontFixed;



#include "ObjectPickable.h"

static ObjectPickable objectPickable;




static char unpickable( int inID ) {
    if( doesExportContain( inID ) ) {
        return true;
        }
    return false;
    }



EditorExportPage::EditorExportPage()
        : mObjectPicker( &objectPickable, +410, 90 ),
          mObjectEditorButton( mainFont, 0, 260, "Objects" ),
          mBundleImportButton( mainFont, -210, 260, "Import" ),
          mExportButton( mainFont, 210, -205, "Export" ),
          mClearButton( mainFont, -450, -260, "Clear" ),
          mCopyHashButton( smallFont, 540, -290, "Copy Hash" ),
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
          mCurrentHash( NULL ),
          mCurrentErrorMessage( NULL ){
    
    mObjectPicker.addFilter( &unpickable );
    

    addComponent( &mObjectPicker );
    addComponent( &mObjectEditorButton );
    addComponent( &mBundleImportButton );
    
    addComponent( &mExportButton );
    addComponent( &mClearButton );
    addComponent( &mCopyHashButton );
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
    
    mExportButton.addActionListener( this );
    mClearButton.addActionListener( this );
    mCopyHashButton.addActionListener( this );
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
    if( mCurrentHash != NULL ) {
        delete [] mCurrentHash;
        }
    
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



void EditorExportPage::scrollToSelection() {
    mListScroll = 0;

    if( mSelectionIndex > 7 && getCurrentExportList()->size() > 12 ) {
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

    if( row >= getCurrentExportList()->size() ) {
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
    else if( inTarget == &mExportButton ) {
        char *titleText = mExportTitleField.getText();
        char *descriptionText = mExportDescriptionField.getText();

        char succuess = finalizeExportBundle( titleText, descriptionText );

        delete [] titleText;
        delete [] descriptionText;
        
        clearErrorMessage();
        
        if( ! succuess ) {
            setErrorMessage( "Export failed." );
            }

        mObjectPicker.redoSearch( false );
        
        updateVisible();
        }
    else if( inTarget == &mClearButton ) {
        clearExportBundle();
        mSelectionIndex = 0;
        mListScroll = 0;
        
        clearErrorMessage();
        
        mObjectPicker.redoSearch( false );
        
        updateVisible();
        }
    else if( inTarget == &mExportTitleField ) {
        updateVisible();
        }
    else if( inTarget == &mCopyHashButton ) {
        if( mCurrentHash != NULL ) {
            setClipboardText( mCurrentHash );
            }
        clearErrorMessage();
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
    char listNotEmpty = ( getCurrentExportList()->size() > 0 );
    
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

    if( mCurrentHash != NULL ) {
        delete [] mCurrentHash;
        mCurrentHash = NULL;
        }
    
    mCopyHashButton.setVisible( false );
    mCopyIDListButton.setVisible( false );
    mPasteIDListButton.setVisible( false );

    if( listNotEmpty ) {
        mCurrentHash = getCurrentBundleHash();
    
        if( mCurrentHash != NULL ) {
            
            if( isClipboardSupported() ) {
                mCopyHashButton.setVisible( true );
                }
            }
        
        if( isClipboardSupported() ) {
            mCopyIDListButton.setVisible( true );
            }
        }
    
    if( isClipboardSupported() ) {
        mPasteIDListButton.setVisible( true );
        }
    }



static void drawObjectList( SimpleVector<int> *inList,
                            int inSelectionIndex, int inScroll ) {

    int num = inList->size();
        
    FloatColor boxColor = { 0.25f, 0.25f, 0.25f, 1.0f };
    
    FloatColor altBoxColor = { 0.35f, 0.35f, 0.35f, 1.0f };
    
    FloatColor selBoxColor = { 0.35f, 0.35f, 0.0f, 1.0f };

    doublePair pos;
    
    pos.x = -50;
    pos.y = 150;
        
    double spacing = 30;

    pos.y += inScroll * spacing;
        

    for( int i=0; i<num; i++ ) {
            
        int objID = inList->getElementDirect( i );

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


   

     
void EditorExportPage::draw( doublePair inViewCenter, 
                             double inViewSize ) {
    
    SimpleVector<int> *currentList = getCurrentExportList();
    
    if( currentList->size() > 0 ) {
        
        
        // draw object under other stuff
        
        int shownIndex = mSelectionIndex;

        if( mHoverIndex >= 0 && mHoverIndex < currentList->size() ) {
            shownIndex = mHoverIndex;
            }
        int selectedID = currentList->getElementDirect( shownIndex );
        
        doublePair objDisplayPos = mClearButton.getPosition();
        
        objDisplayPos.y += 300;
        
        setDrawColor( 0.75, 0.75, 0.75, 1 );
        
        drawRect( objDisplayPos, 150, 200 );

        objDisplayPos.y -= 200;
        objDisplayPos.y += 64;

        ObjectRecord *o = getObject( selectedID );
        
        drawObject( o, 2,
                    objDisplayPos, 
                    0, false, false, 20,
                    // 1 for front arm, -1 for back arm, 0 for no hiding
                    0,
                    false,
                    false,
                    getEmptyClothingSet() );

        

        doublePair legendPos = mObjectEditorButton.getPosition();
        
        legendPos.x = -350;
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
    
        if( mCurrentHash != NULL ) {
            // between the export list and the object picker
            doublePair hashPos = { 120, -50 };
        
            char *hashString = autoSprintf( "Hash: %s", mCurrentHash );
        
            setDrawColor( 1, 1, 1, 1 );

            smallFontFixed->drawString( hashString, hashPos, alignLeft );
        
            delete [] hashString;

            char *formatString = autoSprintf( "Format: v%d",
                                              YUMMY_EXPORT_FORMAT_VERSION );
            hashPos.y -= 18;

            smallFontFixed->drawString( formatString, hashPos, alignLeft );

            delete [] formatString;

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
            hashPos.y -= 18;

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

    if( mCurrentErrorMessage != NULL ) {
        doublePair messagePos = { 0, -330 };
        drawMessage( mCurrentErrorMessage, messagePos, true );
        }
    }




void EditorExportPage::step() {
    if( mSearchNeedsRedo ) {
        mObjectPicker.redoSearch( false );
        
        mSearchNeedsRedo = false;
        }
    }




void EditorExportPage::makeActive( char inFresh ) {
    // transitions may have been edited since the last visit
    refreshExportExtras();
    
    if( !inFresh ) {
        return;
        }
    
    mObjectPicker.redoSearch( false );
    }



void EditorExportPage::pointerMove( float inX, float inY ) {
    mHoverIndex = getRowAt( inX, inY );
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

    int row = getRowAt( inX, inY );

    if( row != -1 ) {
        int id = getCurrentExportList()->getElementDirect( row );

        setExportObjectReplace( id, ! isExportObjectReplace( id ) );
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
        
        if( currentList->size() > 0 ) {
            // delete object from export
            
            char lastElement = false;
            
            if( mSelectionIndex == currentList->size() - 1 ) {
                lastElement = true;
                }

            int id = currentList->getElementDirect( mSelectionIndex );
            
            removeExportObject( id );
            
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
            
            int max = getCurrentExportList()->size() - 1;
            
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

