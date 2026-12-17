#include "GamePickerPage.h"

#include "dataSync.h"

#include "android/compat/androidApp.h"

#include "minorGems/game/Font.h"
#include "minorGems/game/game.h"
#include "minorGems/game/drawUtils.h"

#include <stdio.h>


extern Font *mainFont;
extern Font *smallFont;

static const char *names[] = { "ohol", "ahap", "2hol" };
static const char *titles[] = { "ONE HOUR ONE LIFE", "ANOTHER HOUR ANOTHER PLANET",
                                 "TWO HOURS ONE LIFE" };
static const int sources[] = { SYNC_SOURCE_OHOL, SYNC_SOURCE_AHAP, SYNC_SOURCE_2HOL };

// unpacked data, the download and the caches built on the first start
static const long long NEEDED_BYTES = 1536LL * 1024 * 1024;

static const double ROW_TOP = 160;
static const double ROW_GAP = 120;


GamePickerPage::GamePickerPage()
        : mCancelButton( mainFont, 0, -290, "CANCEL" ),
          mBusy( -1 ), mRemoving( false ), mConfirmDelete( -1 ), mConfirm( -1 ),
          mMessageIsError( false ) {
    for( int i = 0; i < NUM_GAMES; i++ ) {
        double y = ROW_TOP - i * ROW_GAP;
        mPlayButtons[i] = new TextButton( mainFont, 420, y, "PLAY" );
        mDownloadButtons[i] = new TextButton( mainFont, 420, y, "DOWNLOAD" );
        mDeleteButtons[i] = new TextButton( mainFont, 250, y, "DELETE" );
        for( TextButton *b : { mPlayButtons[i], mDownloadButtons[i], mDeleteButtons[i] } ) {
            addComponent( b );
            b->addActionListener( this );
        }
        mVersions[i] = -1;
    }
    addComponent( &mCancelButton );
    mCancelButton.addActionListener( this );
}


GamePickerPage::~GamePickerPage() {
    for( int i = 0; i < NUM_GAMES; i++ ) {
        delete mPlayButtons[i];
        delete mDownloadButtons[i];
        delete mDeleteButtons[i];
    }
}


void GamePickerPage::refresh() {
    for( int i = 0; i < NUM_GAMES; i++ ) {
        mVersions[i] = -1;
        if( androidGameIsReady( names[i] ) ) {
            char path[64];
            snprintf( path, sizeof( path ), "../%s/dataVersionNumber.txt", names[i] );
            FILE *f = fopen( path, "r" );
            if( f != NULL ) {
                if( fscanf( f, "%d", &mVersions[i] ) != 1 ) mVersions[i] = 0;
                fclose( f );
            }
        }
        mPlayButtons[i]->setVisible( mBusy == -1 && mVersions[i] >= 0 );
        mDownloadButtons[i]->setVisible( mBusy == -1 && mVersions[i] < 0 );
        mDeleteButtons[i]->setVisible( mBusy == -1 && mVersions[i] >= 0 );
    }
    // a removal can't be stopped halfway
    mCancelButton.setVisible( mBusy != -1 && ! mRemoving );
}


void GamePickerPage::makeActive( char inFresh ) {
    refresh();
}


void GamePickerPage::startDownload( int inGame ) {
    long long free = androidFreeBytes();
    if( free >= 0 && free < NEEDED_BYTES ) {
        char text[128];
        snprintf( text, sizeof( text ), "Not enough space: it needs about 1.5 GB free, there is %lld MB.",
                  free / ( 1024 * 1024 ) );
        mMessage = text;
        mMessageIsError = true;
        return;
    }
    if( androidMeteredNetwork() && mConfirm != inGame ) {
        mConfirm = inGame;
        mMessage = "You're on mobile data, this downloads several hundred MB. Tap DOWNLOAD again to go ahead.";
        mMessageIsError = false;
        return;
    }
    mConfirm = -1;
    char dir[16];
    snprintf( dir, sizeof( dir ), "../%s", names[ inGame ] );
    if( ! syncStartInstall( sources[ inGame ], dir ) ) {
        mMessage = syncGetStatus();
        mMessageIsError = true;
        return;
    }
    mBusy = inGame;
    mMessage = "";
    refresh();
}


// the settings and login stay, for when it's downloaded again
void GamePickerPage::startRemove( int inGame ) {
    if( mConfirmDelete != inGame ) {
        mConfirmDelete = inGame;
        mMessage = std::string( "Tap DELETE again to remove the " ) + titles[ inGame ] +
                   " data. Your settings and login stay.";
        mMessageIsError = false;
        return;
    }
    mConfirmDelete = -1;
    char dir[16];
    snprintf( dir, sizeof( dir ), "../%s", names[ inGame ] );
    if( ! syncStartRemove( dir ) ) {
        mMessage = "Can't remove it right now.";
        mMessageIsError = true;
        return;
    }
    mBusy = inGame;
    mRemoving = true;
    mMessage = "";
    refresh();
}


void GamePickerPage::actionPerformed( GUIComponent *inTarget ) {
    if( inTarget == &mCancelButton ) {
        syncCancel();
        mBusy = -1;
        mMessage = "Cancelled.";
        mMessageIsError = false;
        refresh();
        return;
    }
    for( int i = 0; i < NUM_GAMES; i++ ) {
        if( inTarget != mDeleteButtons[i] && mConfirmDelete == i ) {
            mConfirmDelete = -1;
            mMessage = "";
        }
        if( inTarget == mPlayButtons[i] ) androidPlayGame( names[i] );
        else if( inTarget == mDownloadButtons[i] ) startDownload( i );
        else if( inTarget == mDeleteButtons[i] ) startRemove( i );
    }
}


void GamePickerPage::step() {
    if( mBusy == -1 ) return;

    int state = syncStep();
    if( state == SYNC_DONE && mRemoving ) {
        mMessage = std::string( "Removed the " ) + titles[ mBusy ] + " data.";
        mMessageIsError = false;
        mBusy = -1;
        mRemoving = false;
        refresh();
    }
    else if( state == SYNC_DONE ) {
        androidPlayGame( names[ mBusy ] );
    }
    else if( state == SYNC_FAILED || state == SYNC_IDLE ) {
        mMessage = syncGetStatus();
        if( mMessage.empty() ) mMessage = "The download stopped.";
        mMessageIsError = true;
        mBusy = -1;
        mRemoving = false;
        refresh();
    }
}


void GamePickerPage::draw( doublePair inViewCenter, double inViewSize ) {
    std::string last;
    FILE *f = fopen( "../game.txt", "r" );
    if( f != NULL ) {
        char line[16] = "";
        if( fscanf( f, "%15s", line ) == 1 ) last = line;
        fclose( f );
    }

    setDrawColor( 1, 1, 1, 1 );
    doublePair pos = { 0, 290 };
    mainFont->drawString( "CHOOSE A GAME", pos, alignCenter );

    for( int i = 0; i < NUM_GAMES; i++ ) {
        double y = ROW_TOP - i * ROW_GAP;
        setDrawColor( 0, 0, 0, 0.35 );
        drawRect( 0 - 560, y - 50, 560, y + 45 );

        setDrawColor( 1, 1, 1, mBusy == -1 || mBusy == i ? 1 : 0.4 );
        pos.x = -530;
        pos.y = y + 14;
        mainFont->drawString( titles[i], pos, alignLeft );

        char text[96];
        if( mBusy == i ) snprintf( text, sizeof( text ), mRemoving ? "Removing..." : "Downloading..." );
        else if( mVersions[i] >= 0 ) {
            snprintf( text, sizeof( text ), "Ready, version %d%s", mVersions[i],
                      last == names[i] ? "  -  played last" : "" );
        }
        else snprintf( text, sizeof( text ), "Not downloaded" );
        setDrawColor( 0.8, 0.8, 0.8, 1 );
        pos.y = y - 24;
        smallFont->drawString( text, pos, alignLeft );
    }

    std::string status = mBusy != -1 ? syncGetStatus() : mMessage;
    if( ! status.empty() ) {
        if( mBusy == -1 && mMessageIsError ) setDrawColor( 1, 0.45, 0.35, 1 );
        else setDrawColor( 1, 0.85, 0.3, 1 );
        pos.x = 0;
        pos.y = -190;
        smallFont->drawString( status.c_str(), pos, alignCenter );
    }

    float progress = mBusy != -1 ? syncGetProgress() : -1;
    if( progress >= 0 ) {
        setDrawColor( 1, 1, 1, 0.2 );
        drawRect( -400, -232, 400, -218 );
        setDrawColor( 1, 0.85, 0.3, 1 );
        drawRect( -400, -232, -400 + 800 * progress, -218 );
    }
}
