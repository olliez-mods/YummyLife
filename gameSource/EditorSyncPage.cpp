#include "EditorSyncPage.h"

#include "minorGems/game/Font.h"
#include "minorGems/game/drawUtils.h"
#include "minorGems/util/stringUtils.h"

#include "dataSync.h"

#include <stdio.h>
#include <time.h>


extern Font *mainFont;
extern Font *smallFont;


#define NUM_ROWS 8
#define ROW_TOP -20
#define ROW_HEIGHT 28
#define ROW_X -450
#define ROW_HALF_WIDTH 150
#define TEXT_X -250
#define HINT_Y -340

static const FloatColor rowFills[2] = { { 0.25, 0.25, 0.25, 1 },
                                        { 0.35, 0.35, 0.35, 1 } };
static const FloatColor rowHover = { 0.45, 0.45, 0.45, 1 };
static const FloatColor selectedFill = { 0.35, 0.35, 0, 1 };
static const FloatColor selectedHover = { 0.45, 0.45, 0.05, 1 };


EditorSyncPage::EditorSyncPage()
        : mBackButton( mainFont, -540, 300, "Back" ),
          mChangesButton( mainFont, 150, -270, "Export My Changes" ),
          mOHOLButton( mainFont, -480, 220, "OHOL" ),
          mAHAPButton( mainFont, -330, 220, "AHAP" ),
          mCustomButton( mainFont, -160, 220, "Custom" ),
          mRepoField( smallFont, 150, 160, 40, false, "Repository",
                      NULL, " \"" ),
          mFetchButton( smallFont, ROW_X, 30, "Get Version List" ),
          mNewerButton( smallFont, -520, -265, "Newer" ),
          mOlderButton( smallFont, -380, -265, "Older" ),
          mDownloadButton( mainFont, 100, -180, "Download" ),
          mSavedButton( smallFont, 200, 85, "Sync To Saved Copy" ),
          mReplaceButton( mainFont, 0, -180, "Replace My Data" ),
          mCancelButton( mainFont, 360, -180, "Cancel" ),
          mQuitButton( mainFont, 100, -180, "Quit Editor" ),
          mSource( -1 ),
          mListSource( -1 ),
          mSelected( 0 ),
          mScroll( 0 ),
          mHasMirror( false ),
          mMirrorSource( 0 ),
          mLocalVersion( -1 ) {

    TextButton *buttons[13] = { &mSavedButton, &mBackButton, &mChangesButton,
                                &mOHOLButton, &mAHAPButton, &mCustomButton,
                                &mFetchButton, &mNewerButton, &mOlderButton,
                                &mDownloadButton, &mReplaceButton,
                                &mCancelButton, &mQuitButton };

    for( int i=0; i<13; i++ ) {
        addComponent( buttons[i] );
        buttons[i]->addActionListener( this );
        }
    addComponent( &mRepoField );
    mRepoField.addActionListener( this );
    mRepoField.setFireOnAnyTextChange( true );
    mRepoField.usePasteShortcut( true );
    mRepoField.setMaxLength( 200 );
    }



EditorSyncPage::~EditorSyncPage() {
    syncCancel();
    }



void EditorSyncPage::readLocalInfo() {
    mHasMirror = syncGetMirrorInfo( &mMirrorSource, &mMirrorTag );
    mLocalVersion = syncGetLocalVersion();
    }



void EditorSyncPage::makeActive( char inFresh ) {
    if( ! inFresh ) {
        return;
        }
    readLocalInfo();
    syncRecheckPlan();

    if( mSource == -1 ) {
        mSource = syncDetectSource();
        std::string repo = syncGetCustomRepo();
        mRepoField.setText( repo.c_str() );
        }
    updateVisible();
    }



int EditorSyncPage::getNumVersions() {
    if( mListSource != mSource ) {
        return 0;
        }
    return (int)syncGetVersions().size();
    }



void EditorSyncPage::select( int inIndex ) {
    int num = getNumVersions();

    if( num == 0 || syncGetState() == SYNC_DOWNLOADING ||
        syncGetState() == SYNC_UNPACKING ||
        syncGetState() == SYNC_COMPARING ) {
        return;
        }
    if( inIndex < 0 ) {
        inIndex = 0;
        }
    if( inIndex >= num ) {
        inIndex = num - 1;
        }
    if( inIndex != mSelected &&
        ( syncGetState() == SYNC_PLAN_READY ||
          syncGetState() == SYNC_FAILED ) ) {
        // the plan was for another version
        syncCancel();
        }
    mSelected = inIndex;

    if( mSelected < mScroll ) {
        mScroll = mSelected;
        }
    if( mSelected >= mScroll + NUM_ROWS ) {
        mScroll = mSelected - NUM_ROWS + 1;
        }
    }



char EditorSyncPage::isSavedSelected() {
    // a custom address may have changed since it was saved
    return mHasMirror && mSelected < getNumVersions() &&
        mListSource == mMirrorSource && mListSource != SYNC_SOURCE_CUSTOM &&
        syncGetVersions()[ mSelected ].tag == mMirrorTag;
    }



void EditorSyncPage::setSource( int inSource ) {
    if( inSource == mSource ) {
        return;
        }
    syncCancel();
    mSource = inSource;
    mSelected = 0;
    mScroll = 0;
    }



void EditorSyncPage::updateVisible() {
    int state = syncGetState();
    char replaced = syncWasDataReplaced();

    char working = ( state == SYNC_FETCHING || state == SYNC_DOWNLOADING ||
                     state == SYNC_UNPACKING || state == SYNC_COMPARING ||
                     state == SYNC_REPLACING || state == SYNC_CLEANING );

    // once the data changed, the loaded banks are stale
    char idle = ( ! working && ! replaced );

    mBackButton.setVisible( idle );
    mChangesButton.setVisible( idle && state == SYNC_PLAN_READY &&
                               syncGetPlanYours() > 0 );
    mOHOLButton.setVisible( idle );
    mAHAPButton.setVisible( idle );
    mCustomButton.setVisible( idle );
    mRepoField.setVisible( idle && mSource == SYNC_SOURCE_CUSTOM );
    mFetchButton.setVisible( idle );

    int num = getNumVersions();

    mNewerButton.setVisible( idle && num > NUM_ROWS );
    mOlderButton.setVisible( idle && num > NUM_ROWS );

    mDownloadButton.setVisible( idle && num > 0 &&
                                state != SYNC_PLAN_READY );
    mDownloadButton.setLabelText( isSavedSelected() ? "Use Saved Copy"
                                                    : "Download" );
    mSavedButton.setVisible( idle && mHasMirror &&
                             state != SYNC_PLAN_READY );
    mReplaceButton.setVisible( idle && state == SYNC_PLAN_READY );
    mCancelButton.setVisible(
        ! replaced && ( state == SYNC_PLAN_READY ||
                        state == SYNC_FETCHING ||
                        state == SYNC_DOWNLOADING ||
                        state == SYNC_UNPACKING ||
                        state == SYNC_COMPARING ||
                        ( state == SYNC_CLEANING && ! replaced ) ) );
    mQuitButton.setVisible( replaced &&
                            ( state == SYNC_DONE || state == SYNC_FAILED ) );
    }



void EditorSyncPage::actionPerformed( GUIComponent *inTarget ) {
    if( inTarget == &mBackButton ) {
        setSignal( "exportEditor" );
        }
    else if( inTarget == &mChangesButton ) {
        setSignal( "dataChanges" );
        }
    else if( inTarget == &mOHOLButton ) {
        setSource( SYNC_SOURCE_OHOL );
        }
    else if( inTarget == &mAHAPButton ) {
        setSource( SYNC_SOURCE_AHAP );
        }
    else if( inTarget == &mCustomButton ) {
        setSource( SYNC_SOURCE_CUSTOM );
        }
    else if( inTarget == &mRepoField ) {
        char *text = mRepoField.getText();
        syncSetCustomRepo( text );
        delete [] text;

        if( mListSource == SYNC_SOURCE_CUSTOM ) {
            // the list was for the old address
            syncCancel();
            mListSource = -1;
            }
        }
    else if( inTarget == &mFetchButton ) {
        TextField::unfocusAll();
        mListSource = mSource;
        mSelected = 0;
        mScroll = 0;
        syncStartFetchVersions( mSource );
        }
    else if( inTarget == &mNewerButton ) {
        select( mSelected - NUM_ROWS );
        }
    else if( inTarget == &mOlderButton ) {
        select( mSelected + NUM_ROWS );
        }
    else if( inTarget == &mDownloadButton ) {
        if( isSavedSelected() ) {
            syncStartFromMirror();
            }
        else {
            syncStartDownload( mSelected );
            }
        }
    else if( inTarget == &mSavedButton ) {
        TextField::unfocusAll();
        syncStartFromMirror();
        }
    else if( inTarget == &mReplaceButton ) {
        syncStartReplace();
        }
    else if( inTarget == &mCancelButton ) {
        syncCancel();
        }
    else if( inTarget == &mQuitButton ) {
        quitGame();
        }
    updateVisible();
    }



void EditorSyncPage::step() {
    int before = syncGetState();

    if( syncStep() == SYNC_DONE && before != SYNC_DONE ) {
        readLocalInfo();
        }
    if( getNumVersions() > 0 ) {
        syncStepDates( mScroll, NUM_ROWS );
        }
    updateVisible();
    }



void EditorSyncPage::pointerMove( float inX, float inY ) {
    mBoxes.pointerAt( inX, inY );
    }



void EditorSyncPage::pointerDrag( float inX, float inY ) {
    pointerMove( inX, inY );
    }



void EditorSyncPage::pointerUp( float inX, float inY ) {
    int action, index;

    if( mBoxes.click( inX, inY, &action, &index ) &&
        index < getNumVersions() ) {
        select( index );
        updateVisible();
        }
    }



void EditorSyncPage::specialKeyDown( int inKeyCode ) {
    if( syncWasDataReplaced() || mRepoField.isFocused() ) {
        return;
        }
    if( inKeyCode == MG_KEY_UP ) {
        select( mSelected - 1 );
        }
    else if( inKeyCode == MG_KEY_DOWN ) {
        select( mSelected + 1 );
        }
    updateVisible();
    }



static void drawLine( const char *inText, double inY ) {
    doublePair pos = { TEXT_X, inY };
    smallFont->drawString( inText, pos, alignLeft );
    }



static std::string describeAge( double inTime ) {
    double seconds = difftime( time( NULL ), 0 ) - inTime;

    const char *units[6] = { "year", "month", "day", "hour", "minute", NULL };
    double sizes[5] = { 365 * 86400.0, 30 * 86400.0, 86400, 3600, 60 };

    for( int i=0; units[i] != NULL; i++ ) {
        int count = (int)( seconds / sizes[i] );

        if( count >= 1 ) {
            char text[40];
            snprintf( text, sizeof( text ), "%d %s%s ago", count, units[i],
                      count == 1 ? "" : "s" );
            return text;
            }
        }
    return "just now";
    }



void EditorSyncPage::drawVersionList() {
    int num = getNumVersions();

    for( int i=0; i<NUM_ROWS && mScroll + i < num && ! syncWasDataReplaced();
         i++ ) {
        int index = mScroll + i;
        const SyncVersion &v = syncGetVersions()[ index ];

        doublePair pos = { ROW_X, (double)( ROW_TOP - i * ROW_HEIGHT ) };

        char selected = ( index == mSelected );
        char synced = ( mHasMirror && v.tag == mMirrorTag );

        mBoxes.drawRow( ROW_X - ROW_HALF_WIDTH, pos.y, 2 * ROW_HALF_WIDTH,
                        ROW_HEIGHT,
                        selected ? selectedFill : rowFills[ index % 2 ],
                        selected ? selectedHover : rowHover, 0, index,
                        synced ? "The version you last synced, kept on disk" :
                        ( selected ?
                          "Selected, press Download to see what changes" :
                          "Click to select this version" ) );

        doublePair textPos = { pos.x - ROW_HALF_WIDTH + 10, pos.y };

        char *label = autoSprintf( "v%d%s", v.number,
                                   index == 0 ? "   latest" : "" );
        smallFont->drawString( label, textPos, alignLeft );
        delete [] label;

        if( synced ) {
            setDrawColor( 0.5, 1, 0.5, 1 );
            doublePair tagPos = { pos.x - 30, pos.y };
            smallFont->drawString( "synced", tagPos, alignLeft );
            }
        if( v.time > 0 ) {
            setDrawColor( 0.7, 0.7, 0.7, 1 );
            doublePair agePos = { pos.x + ROW_HALF_WIDTH - 10, pos.y };
            std::string age = describeAge( v.time );
            smallFont->drawString( age.c_str(), agePos, alignRight );
            }
        }

    if( num > NUM_ROWS && ! syncWasDataReplaced() ) {
        int last = mScroll + NUM_ROWS;

        if( last > num ) {
            last = num;
            }
        char *count = autoSprintf( "%d - %d of %d", mScroll + 1, last, num );
        setDrawColor( 1, 0.85, 0.3, 1 );
        doublePair countPos = { ROW_X, -298 };
        smallFont->drawString( count, countPos, alignCenter );
        delete [] count;
        }
    setDrawColor( 1, 1, 1, 1 );
    }



void EditorSyncPage::drawHint() {
    mBoxes.hintFor( mBackButton, "Back to the Export page" );
    mBoxes.hintFor( mOHOLButton, "Versions of One Hour One Life's data" );
    mBoxes.hintFor( mAHAPButton,
                    "Versions of Another Hour Another Planet's data" );
    mBoxes.hintFor( mCustomButton, "Use a repository address of your own" );
    mBoxes.hintFor( mFetchButton,
                    "List the versions that can be downloaded" );
    mBoxes.hintFor( mNewerButton, "Move to newer versions" );
    mBoxes.hintFor( mOlderButton, "Move to older versions" );
    mBoxes.hintFor( mDownloadButton, isSavedSelected() ?
                    "See what going back to it would change, no download" :
                    "Download it and see what would change, "
                    "nothing is replaced yet" );
    mBoxes.hintFor( mSavedButton,
                    "Go back to the version you last synced, "
                    "without downloading" );
    mBoxes.hintFor( mReplaceButton,
                    "Overwrite your data, replaced files are backed up first" );
    mBoxes.hintFor( mCancelButton, "Stop here, your data is left alone" );
    mBoxes.hintFor( mChangesButton,
                    "Export your changes before they are replaced" );
    mBoxes.hintFor( mQuitButton, "The new data loads the next time you start" );

    if( mBoxes.getHint() != NULL ) {
        setDrawColor( 1, 0.9, 0.6, 1 );
        doublePair pos = { 0, HINT_Y };
        smallFont->drawString( mBoxes.getHint(), pos, alignCenter );
        setDrawColor( 1, 1, 1, 1 );
        }
    }



void EditorSyncPage::draw( doublePair inViewCenter,
                           double inViewSize ) {
    int state = syncGetState();
    char replaced = syncWasDataReplaced();

    setDrawColor( 1, 1, 1, 1 );

    doublePair titlePos = { 0, 300 };
    mainFont->drawString( "Sync Data", titlePos, alignCenter );

    if( ! replaced ) {
        TextButton *sources[3] = { &mOHOLButton, &mAHAPButton,
                                   &mCustomButton };
        doublePair mark = sources[ mSource < 0 ? 0 : mSource ]->getPosition();
        mark.y -= 30;
        setDrawColor( 1, 0.85, 0.3, 1 );
        drawRect( mark, 40, 3 );
        }

    setDrawColor( 1, 1, 1, 1 );

    char *line;

    if( mLocalVersion >= 0 ) {
        line = autoSprintf( "Your data:  version %d", mLocalVersion );
        }
    else {
        line = stringDuplicate( "Your data:  unknown version" );
        }
    drawLine( line, 110 );
    delete [] line;

    if( mHasMirror ) {
        line = autoSprintf( "Last sync:  %s  %s",
                            syncGetSourceName( mMirrorSource ),
                            mMirrorTag.c_str() );
        }
    else {
        line = stringDuplicate( "Last sync:  never" );
        }
    drawLine( line, 85 );
    delete [] line;

    // rows take no clicks while a version is being worked on
    mBoxes.start( ! replaced && state != SYNC_DOWNLOADING &&
                  state != SYNC_UNPACKING && state != SYNC_COMPARING );

    drawVersionList();
    drawHint();

    setDrawColor( 1, 1, 1, 1 );

    if( state == SYNC_PLAN_READY ) {
        line = autoSprintf( "Replace your data with %s %s:",
                            syncGetSourceName( syncGetPlanSource() ),
                            syncGetPlanTag().c_str() );
        drawLine( line, 40 );
        delete [] line;

        line = autoSprintf( "%d files change,  %d are added,  %d are removed",
                            syncGetPlanUpdated(), syncGetPlanAdded(),
                            syncGetPlanRemoved() );
        drawLine( line, 12 );
        delete [] line;

        int yours = syncGetPlanYours();

        if( yours > 0 ) {
            setDrawColor( 1, 0.4, 0.4, 1 );
            line = autoSprintf( "You have %d files changed since the last sync.",
                                yours );
            drawLine( line, -30 );
            delete [] line;
            drawLine( "Export them first to keep them.", -55 );
            }
        else if( yours == 0 ) {
            setDrawColor( 0.5, 1, 0.5, 1 );
            drawLine( "You have no changes since the last sync.", -30 );
            }
        else {
            setDrawColor( 1, 0.85, 0.3, 1 );
            drawLine( "There is no earlier sync, so your own changes", -30 );
            drawLine( "can't be told apart.  Export what you need first.",
                      -55 );
            }

        if( mHasMirror && mMirrorSource != syncGetPlanSource() ) {
            setDrawColor( 1, 0.4, 0.4, 1 );
            drawLine( "This switches to a different game's data.", -85 );
            }
        setDrawColor( 0.6, 0.6, 0.6, 1 );
        drawLine( "Replaced and removed files are copied to sync/backups",
                  -115 );
        }
    else if( replaced && state == SYNC_DONE ) {
        setDrawColor( 0.5, 1, 0.5, 1 );
        line = autoSprintf( "Your data is now %s %s.",
                            syncGetSourceName( syncGetPlanSource() ),
                            syncGetPlanTag().c_str() );
        drawLine( line, 20 );
        delete [] line;
        setDrawColor( 1, 1, 1, 1 );
        drawLine( "Quit and start the editor again to load it.", -10 );
        line = autoSprintf( "Old files:  %s", syncGetBackupDir().c_str() );
        setDrawColor( 0.6, 0.6, 0.6, 1 );
        drawLine( line, -50 );
        delete [] line;
        }
    else {
        if( state == SYNC_FAILED ) {
            setDrawColor( 1, 0.4, 0.4, 1 );
            }
        std::string text = syncGetStatus();
        drawLine( text.c_str(), 20 );
        }

    float progress = syncGetProgress();

    if( progress >= 0 ) {
        if( progress > 1 ) {
            progress = 1;
            }
        doublePair barPos = { TEXT_X + 300, -20 };
        setDrawColor( 0.25, 0.25, 0.25, 1 );
        drawRect( barPos, 300, 8 );

        doublePair fillPos = { TEXT_X + 300 * progress, -20 };
        setDrawColor( 1, 0.85, 0.3, 1 );
        drawRect( fillPos, 300 * progress, 8 );
        }
    }
