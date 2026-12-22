#include "SettingsPage.h"
#include "touchControls.h"


#include "minorGems/game/game.h"
#include "minorGems/game/Font.h"

#include "minorGems/util/SettingsManager.h"
#include "minorGems/util/stringUtils.h"

#include "yummyLife.h"

#include "minorGems/game/game.h"
#include "minorGems/system/Time.h"

#include "musicPlayer.h"
#include "soundBank.h"
#include "objectBank.h"
#include "buttonStyle.h"

#include "hetuwmod.h"

#include "steamCredentials.h"
#include "ExistingAccountPage.h"

#include "minorGems/io/file/File.h"


extern Font *mainFont;
extern char gameLoadingFinished();

extern ExistingAccountPage *existingAccountPage;

extern float musicLoudness;

extern int targetFramesPerSecond;

// YummyLife: game mode, decides which servers the drop-down lists
extern char isAHAP;
extern char tholCompat;



SettingsPage::SettingsPage()
        : mBackButton( mainFont, -542, -280, translate( "backButton" ) ),
          mEditAccountButton( mainFont, -463, 200, translate( "editAccount" ) ),
          mRestartButton( mainFont, 128, 128, translate( "restartButton" ) ),
          mRedetectButton( mainFont, 173, 249, translate( "redetectButton" ) ),
          mDeleteCacheButton( mainFont, -495, 30, translateWithDefault( "deleteCacheButton", "Delete Cache" ) ),
          mGenerateCredsButton( mainFont, -476, 110, translateWithDefault( "yummyLifeGenerateCredsButton", "Generate Creds" ) ),
          mTouchHelpButton( mainFont, -530, 300, "Touch Help" ),
          mVsyncBox( 0, 208, 4 ),
          mFullscreenBox( 0, 128, 4 ),
          mBorderlessBox( 0, 168, 4 ),
          mTargetFrameRateField( mainFont, 22, 268, 3, false, 
                                 "", // no label
                                 "0123456789",
                                 NULL ),
          mMusicLoudnessSlider( mainFont, 0, 40, 4, 200, 30,
                                0.0, 1.0, 
                                translate( "musicLoudness" ) ),
          mSoundEffectsLoudnessSlider( mainFont, 0, -28, 4, 200, 30,
                                       0.0, 1.0, 
                                       translate( "soundLoudness" ) ),
          mUseCustomServerBox( -168, -148, 4 ),
          mCustomServerAddressField( mainFont, 306, -150, 14, false, 
                                     translate( "address" ),
                                     NULL,
                                     // forbid spaces
                                     " " ),
          mCustomServerPortField( mainFont, 84, -208, 4, false, 
                                  translate( "port" ),
                                  "0123456789", NULL ),
          mCopyButton( mainFont, 381, -216, translate( "copy" ) ),
          mPasteButton( mainFont, 518, -216, translate( "paste" ) ),
          mCursorScaleSlider( mainFont, 297, 155, 4, 200, 30,
                                       1.0, 10.0, 
                                       translate( "scale" ) ),
          mFilterSpritesBox( -168, -195, 4)  {
                            

    
    const char *choiceList[3] = { translate( "system" ),
                                  translate( "drawn" ),
                                  translate( "both" ) };
    
    mCursorModeSet = 
        new RadioButtonSet( mainFont, 561, 275,
                            3, choiceList,
                            false, 4 );
    addComponent( mCursorModeSet );
    mCursorModeSet->addActionListener( this );

    addComponent( &mCursorScaleSlider );
    mCursorScaleSlider.addActionListener( this );

    mCursorScaleSlider.toggleField( false );


    setButtonStyle( &mBackButton );
    setButtonStyle( &mEditAccountButton );
    setButtonStyle( &mRestartButton );
    setButtonStyle( &mRedetectButton );
    setButtonStyle( &mDeleteCacheButton );
    setButtonStyle( &mGenerateCredsButton );
    setButtonStyle( &mCopyButton );
    setButtonStyle( &mPasteButton );
    setButtonStyle( &mFilterSpritesBox );
    setButtonStyle( &mTouchHelpButton );
    addComponent( &mTouchHelpButton );
    mTouchHelpButton.addActionListener( this );

    addComponent( &mBackButton );
    mBackButton.addActionListener( this );

    addComponent( &mEditAccountButton );
    mEditAccountButton.addActionListener( this );

    addComponent( &mVsyncBox );
    mVsyncBox.addActionListener( this );

    addComponent( &mFullscreenBox );
    mFullscreenBox.addActionListener( this );

    addComponent( &mBorderlessBox );
    mBorderlessBox.addActionListener( this );

    addComponent( &mTargetFrameRateField );
    mTargetFrameRateField.addActionListener( this );
    
    mTargetFrameRateField.setFireOnAnyTextChange( true );

    addComponent( &mRestartButton );
    mRestartButton.addActionListener( this );
    
    addComponent( &mRedetectButton );
    mRedetectButton.addActionListener( this );

    addComponent( &mDeleteCacheButton );
    mDeleteCacheButton.addActionListener( this );

    addComponent( &mGenerateCredsButton );
    mGenerateCredsButton.addActionListener( this );

    mGenerateCredsButton.setMouseOverTip(
        translateWithDefault( "yummyLifeGenerateCredsTip",
                              "This will replace current details" ) );

    addComponent( &mFilterSpritesBox );
    mFilterSpritesBox.addActionListener( this );
#ifdef MOBILE
    mFilterSpritesBox.setVisible( false );
#endif

    addComponent( &mUseCustomServerBox );
    addComponent( &mCustomServerAddressField );
    addComponent( &mCustomServerPortField );
    
    addComponent( &mCopyButton );
    addComponent( &mPasteButton );
    
    mCopyButton.addActionListener( this );
    mPasteButton.addActionListener( this );
    
    if( ! isClipboardSupported() ) {
        mCopyButton.setVisible( false );
        mPasteButton.setVisible( false );
        }

    // YummyLife: server drop-down, directly above the address field and
    // as wide as it.  Added last so it draws over its neighbors.
    mServerDropDown = new DropDownSet( mainFont, 306, -101, 0, NULL, 540 );
    mServerDropDown->setRowHeight( 34 );
    mServerDropDown->setOpenUpward( true );
    mServerDropDown->setDeferListDraw( true );
    mServerDropDown->setClosedLabel( "Select preset" );
    addComponent( mServerDropDown );
    mServerDropDown->addActionListener( this );

    // typing a known server by hand selects it in the drop-down
    mCustomServerAddressField.addActionListener( this );
    mCustomServerAddressField.setFireOnAnyTextChange( true );
    mCustomServerPortField.addActionListener( this );
    mCustomServerPortField.setFireOnAnyTextChange( true );

    mNumServerChoices = 0;

    mRestartButton.setVisible( false );
    
    mOldFullscreenSetting = 
        SettingsManager::getIntSetting( "fullscreen", 1 );
    
    mTestSound = blankSoundUsage;

    mMusicStartTime = 0;

    
    mVsyncBox.setToggled( getCountingOnVsync() );

    mFullscreenBox.setToggled( mOldFullscreenSetting );

    mBorderlessBox.setVisible( mOldFullscreenSetting );


    mOldBorderlessSetting = 
        SettingsManager::getIntSetting( "borderless", 0 );

    mBorderlessBox.setToggled( mOldBorderlessSetting );
    
    

    addComponent( &mMusicLoudnessSlider );
    addComponent( &mSoundEffectsLoudnessSlider );
    
    mMusicLoudnessSlider.addActionListener( this );
    mSoundEffectsLoudnessSlider.addActionListener( this );


    mTargetFrameRateField.setInt( targetFramesPerSecond );

    if( getCountingOnVsync() ) {
        mTargetFrameRateField.setVisible( false );
        }

    if( HetuwMod::filterSprites ) {
        mFilterSpritesBox.setToggled( true );
        }
    }



SettingsPage::~SettingsPage() {
    clearSoundUsage( &mTestSound );

    delete mCursorModeSet;
    delete mServerDropDown;
    }



// YummyLife: server drop-down

static char equalsIgnoreCase( const char *inA, const char *inB ) {
    while( *inA != '\0' && *inB != '\0' ) {
        char a = *inA;
        char b = *inB;
        if( a >= 'A' && a <= 'Z' ) {
            a += 'a' - 'A';
            }
        if( b >= 'A' && b <= 'Z' ) {
            b += 'a' - 'A';
            }
        if( a != b ) {
            return false;
            }
        inA++;
        inB++;
        }
    return *inA == *inB;
    }



void SettingsPage::addServerHeader( const char *inName ) {
    if( mNumServerChoices >= kMaxServerChoices ) {
        return;
        }
    mServerChoiceName[ mNumServerChoices ] = inName;
    mServerChoiceIsHeader[ mNumServerChoices ] = true;
    mServerChoiceAddress[ mNumServerChoices ] = NULL;
    mServerChoicePort[ mNumServerChoices ] = 0;
    mNumServerChoices++;
    }



void SettingsPage::addServerChoice( const char *inAddress, int inPort ) {
    if( mNumServerChoices >= kMaxServerChoices ) {
        return;
        }
    // listed by its address
    mServerChoiceName[ mNumServerChoices ] = inAddress;
    mServerChoiceIsHeader[ mNumServerChoices ] = false;
    mServerChoiceAddress[ mNumServerChoices ] = inAddress;
    mServerChoicePort[ mNumServerChoices ] = inPort;
    mNumServerChoices++;
    }



void SettingsPage::buildServerDropDown() {
    mNumServerChoices = 0;

    const int port = 8005;

    addServerChoice( "localhost", port );

    if( tholCompat ) {
        // 2HOL: no public servers listed, just localhost
        }
    else if( isAHAP ) {
        addServerHeader( "Official AHAP" );
        addServerChoice( "ahap1.onehouronelife.com", port );
        addServerChoice( "ahap2.onehouronelife.com", port );
        }
    else {
        addServerHeader( "Official OHOL" );
        addServerChoice( "bigserver2.onehouronelife.com", port );
        addServerChoice( "friends.onehouronelife.com", port );
        addServerChoice( "oneday.onehouronelife.com", port );
        addServerChoice( "server1.onehouronelife.com", port );
        addServerChoice( "server2.onehouronelife.com", port );
        addServerChoice( "server7.onehouronelife.com", port );
        addServerChoice( "server12.onehouronelife.com", port );

        addServerHeader( "Non official OHOL" );
        addServerChoice( "vog.antinoid.com", port );
        addServerChoice( "openlifereborn.com", port );
        }

    mServerDropDown->setItems( mNumServerChoices, mServerChoiceName,
                               mServerChoiceIsHeader );
    }



void SettingsPage::syncServerDropDown() {
    char *address = mCustomServerAddressField.getText();
    int port = mCustomServerPortField.getInt();

    int match = -1;

    for( int i=0; i<mNumServerChoices; i++ ) {
        if( mServerChoiceAddress[i] != NULL &&
            mServerChoicePort[i] == port &&
            equalsIgnoreCase( mServerChoiceAddress[i], address ) ) {
            match = i;
            break;
            }
        }
    delete [] address;

    mServerDropDown->setSelectedItem( match );
    }



void SettingsPage::checkRestartButtonVisibility() {
    int newVsyncSetting = 
        SettingsManager::getIntSetting( "countingOnVsync", -1 );
    
    int newFullscreenSetting =
        SettingsManager::getIntSetting( "fullscreen", 1 );
    
    int newBorderlessSetting =
        SettingsManager::getIntSetting( "borderless", 0 );

    if( getCountingOnVsync() != newVsyncSetting
        ||
        mOldFullscreenSetting != newFullscreenSetting
        ||
        mOldBorderlessSetting != newBorderlessSetting 
        ||
        ( mTargetFrameRateField.isVisible() && 
          mTargetFrameRateField.getInt() != targetFramesPerSecond ) ) {

        mRestartButton.setVisible( true );
        }
    else {
        mRestartButton.setVisible( false );
        }
    }




void SettingsPage::actionPerformed( GUIComponent *inTarget ) {
    if( inTarget == &mBackButton ) {
        
        int useCustomServer = 0;
        if( mUseCustomServerBox.getToggled() ) {
            useCustomServer = 1;
            }
        
        SettingsManager::setSetting( "useCustomServer", useCustomServer );
        char *address = mCustomServerAddressField.getText();
        
        SettingsManager::setSetting( "customServerAddress", address );
        delete [] address;
        
        SettingsManager::setSetting( "customServerPort",
                                     mCustomServerPortField.getInt() );
        
        setSignal( "back" );
        setMusicLoudness( 0 );
        }
    else if( inTarget == &mEditAccountButton ) {
        
        setSignal( "editAccount" );
        setMusicLoudness( 0 );
        }
    else if( inTarget == &mTargetFrameRateField ) {
        
        int newValue = mTargetFrameRateField.getInt();
        
        if( newValue > 0 ) {
            
            // if we're manually manipulating target frame rate
            // any tweaked halfFrameRate setting should be cleared
            SettingsManager::setSetting( "halfFrameRate", 0 );

            SettingsManager::setSetting( "targetFrameRate", newValue );

            checkRestartButtonVisibility();
            }
        }
    else if( inTarget == &mVsyncBox ) {
        int newSetting = mVsyncBox.getToggled();
        
        SettingsManager::setSetting( "countingOnVsync", newSetting );
        
        checkRestartButtonVisibility();

        if( ! newSetting ) {
            mTargetFrameRateField.setVisible( true );
            mTargetFrameRateField.setInt( targetFramesPerSecond );
            }
        else {
            mTargetFrameRateField.setVisible( false );
            
            // if we're manually manipulating target frame rate
            // any tweaked halfFrameRate setting should be cleared
            SettingsManager::setSetting( "halfFrameRate", 0 );
            SettingsManager::setSetting( "targetFramesPerSecond",
                                         targetFramesPerSecond );
            }
        }
    else if( inTarget == &mFullscreenBox ) {
        int newSetting = mFullscreenBox.getToggled();
        
        SettingsManager::setSetting( "fullscreen", newSetting );
        
        if( ! newSetting ) {
            // can't be borderless if not fullscreen
            SettingsManager::setSetting( "borderless", 0 );
            mBorderlessBox.setToggled( false );
            }
        
            
        checkRestartButtonVisibility();
        
        mBorderlessBox.setVisible( newSetting );
        }
    else if( inTarget == &mBorderlessBox ) {
        int newSetting = mBorderlessBox.getToggled();
        
        SettingsManager::setSetting( "borderless", newSetting );
        
        checkRestartButtonVisibility();
        }
    else if( inTarget == &mRedetectButton ) {
        // redetect means start from scratch, detect vsync, etc.
        SettingsManager::setSetting( "targetFrameRate", -1 );
        SettingsManager::setSetting( "countingOnVsync", -1 );
        
        char relaunched = relaunchGame();
        
        if( !relaunched ) {
            printf( "Relaunch failed\n" );
            setSignal( "relaunchFailed" );
            }
        else {
            printf( "Relaunched... but did not exit?\n" );
            setSignal( "relaunchFailed" );
            }
        }
    else if( inTarget == &mDeleteCacheButton && ! gameLoadingFinished() ) {
        // the banks are still reading these files in the background
        }
    else if( inTarget == &mDeleteCacheButton ) {
        const char *cacheDirs[] = {
            "animations", "objects", "categories",
            "sounds", "sprites", "transitions"
        };
        int numDirs = 6;

        int numDeleted = 0;
        printf( "YummyLife: Deleting cache files...\n" );
        
        for( int d = 0; d < numDirs; d++ ) {
            File dir( NULL, cacheDirs[d] );

            int numFiles = 0;
            File **children = dir.getChildFiles( &numFiles );

            bool anyDeleted = false;

            if( children != NULL ) {
                for( int i = 0; i < numFiles; i++ ) {
                    char *name = children[i]->getFileName();

                    int nameLen = strlen( name );
                    int suffixLen = strlen( "cache.fcz" );

                    if( nameLen >= suffixLen &&
                        strcmp( name + nameLen - suffixLen, "cache.fcz" ) == 0 ) {

                        char *fullName = children[i]->getFullFileName();
                        printf( "Deleting cache file: %s\n", fullName );
                        delete [] fullName;
                        
                        children[i]->remove();
                        anyDeleted = true;
                        numDeleted++;
                    }
                    
                    delete [] name;
                    delete children[i];
                }
                delete [] children;
            }
            if( ! anyDeleted ) printf( "No cache files found in %s\n", cacheDirs[d] );
        }
        printf( "YummyLife: Deleted %d cache files\n", numDeleted );
    }
    else if( inTarget == &mGenerateCredsButton ) {
        // Asks Steam who this is and trades that for an account
        if( fetchSteamCredentials() ) {
            char *email = SettingsManager::getStringSetting( "email", "" );
            char *key = SettingsManager::getStringSetting( "accountKey", "" );

            // fetchSteamCredentials has already saved these, this is to apply globaly without a restart
            existingAccountPage->updateLoginInfo( email, key );

            delete [] email;
            delete [] key;

            displayTipMessage( "New account details generated from Steam.", "green", 5000 );
            }
        else {
            displayTipMessage( "Could not reach Steam. See gameLog.txt.", "red", 5000 );
            }
        }
    else if( inTarget == &mRestartButton ) {
             
        int newVsyncSetting = 
            SettingsManager::getIntSetting( "countingOnVsync", -1 );
        
        int newFullscreenSetting =
            SettingsManager::getIntSetting( "fullscreen", 1 );
        
        int newBorderlessSetting =
            SettingsManager::getIntSetting( "borderless", 0 );
        

        if( ( newVsyncSetting == 1 && ! getCountingOnVsync() )
            ||
            ( newVsyncSetting == 1 && 
              newFullscreenSetting != mOldFullscreenSetting )
            ||
            ( newVsyncSetting == 1 && 
              newBorderlessSetting != mOldBorderlessSetting ) ) {
            
            // re-measure frame rate after relaunch
            // but only if counting on vsync AND if one of these things changed
            
            // 1.  We weren't counting on vsync before
            // 2.  We've toggled fullscreen mode
            // 3.  We've toggled borderless mode
            
            // if we're not counting on vsync, we shouldn't re-measure
            // because measuring is only sensible if we're trying to detect
            // our vsync-enforced frame rate
            SettingsManager::setSetting( "targetFrameRate", -1 );
            }
        

        // now that end-user can toggle vsync here, never clear
        // the vsync setting when we re-launch


        char relaunched = relaunchGame();
        
        if( !relaunched ) {
            printf( "Relaunch failed\n" );
            setSignal( "relaunchFailed" );
            }
        else {
            printf( "Relaunched... but did not exit?\n" );
            setSignal( "relaunchFailed" );
            }
        }
    else if( inTarget == &mSoundEffectsLoudnessSlider ) {
        setMusicLoudness( 0 );
        mMusicStartTime = 0;
        
        if( ! mSoundEffectsLoudnessSlider.isPointerDown() ) {
            
            setSoundEffectsLoudness( 
                mSoundEffectsLoudnessSlider.getValue() );
        
            if( mTestSound.numSubSounds > 0 ) {
                doublePair pos = { 0, 0 };
                
                playSound( mTestSound, pos );
                }
            }
        }    
    else if( inTarget == &mMusicLoudnessSlider ) {
            

        if( ! mSoundEffectsLoudnessSlider.isPointerDown() ) {
            musicLoudness = mMusicLoudnessSlider.getValue();
            SettingsManager::setSetting( "musicLoudness", musicLoudness );
            }
            
        
        if( Time::getCurrentTime() - mMusicStartTime > 25 ) {

            instantStopMusic();
            

            restartMusic( 9.0, 1.0/60.0, true );
            
            setMusicLoudness( mMusicLoudnessSlider.getValue(), true );


            mMusicStartTime = Time::getCurrentTime();
            }
        else {
            setMusicLoudness( mMusicLoudnessSlider.getValue(), true );
            }
        }
    else if( inTarget == mServerDropDown ) {
        int choice = mServerDropDown->getSelectedItem();

        if( choice >= 0 && choice < mNumServerChoices &&
            mServerChoiceAddress[ choice ] != NULL ) {

            mCustomServerAddressField.setText(
                mServerChoiceAddress[ choice ] );
            mCustomServerPortField.setInt( mServerChoicePort[ choice ] );

            // picking a server means we want to use it
            mUseCustomServerBox.setToggled( true );
            }
        }
    else if( inTarget == &mCustomServerAddressField ||
             inTarget == &mCustomServerPortField ) {
        syncServerDropDown();
        }
    else if( inTarget == &mCopyButton ) {
        char *address = mCustomServerAddressField.getText();
        
        char *fullAddress = autoSprintf( "%s:%d", address,
                                         mCustomServerPortField.getInt() );
        delete [] address;
        
        setClipboardText( fullAddress );
        
        delete [] fullAddress;
        }
    else if( inTarget == &mPasteButton ) {
        char *text = getClipboardText();

        char *trimmed = trimWhitespace( text );
        
        delete [] text;
        

        char setWithPort = false;
        
        if( strstr( trimmed, ":" ) != NULL ) {
            char addressBuff[100];
            int port = 0;
            
            int numRead = sscanf( trimmed, "%99[^:]:%d", addressBuff, &port );
            
            if( numRead == 2 ) {
                setWithPort = true;
                
                char *trimmedAddr = trimWhitespace( addressBuff );
                
                // terminate at first space, if any
                char *spacePos = strstr( trimmedAddr, " " );
                if( spacePos != NULL ) {
                    spacePos[0] = '\0';
                    }

                mCustomServerAddressField.setText( trimmedAddr );

                delete [] trimmedAddr;
                
                mCustomServerPortField.setInt( port );
                }
            }
        
        if( ! setWithPort ) {
            // treat the whole thing as an address
            
            // terminate at first space, if any
            char *spacePos = strstr( trimmed, " " );
            
            if( spacePos != NULL ) {
                spacePos[0] = '\0';
                }
            mCustomServerAddressField.setText( trimmed );
            }
        delete [] trimmed;

        syncServerDropDown();
        }
    else if( inTarget == mCursorModeSet ) {
        setCursorMode( mCursorModeSet->getSelectedItem() );
        
        int mode = getCursorMode();
        
        mCursorScaleSlider.setVisible( mode > 0 );
        
        mCursorScaleSlider.setValue( getEmulatedCursorScale() );
        }
    else if( inTarget == &mCursorScaleSlider ) {
        setEmulatedCursorScale( mCursorScaleSlider.getValue() );
        }
    else if( inTarget == &mFilterSpritesBox ) {
        HetuwMod::filterSprites = mFilterSpritesBox.getToggled();
        }
    else if( inTarget == &mTouchHelpButton ) {
        setSignal( "touchHelp" );
        }
    
    
    }




void SettingsPage::draw( doublePair inViewCenter, 
                         double inViewSize ) {
    setDrawColor( 1, 1, 1, 1 );

    
    doublePair pos = mVsyncBox.getPosition();
    
    pos.x -= 24;
    pos.y -= 2;
    
    mainFont->drawString( translate( "vsyncOn" ), pos, alignRight );

    
    
    pos = mFullscreenBox.getPosition();
    
    pos.x -= 24;
    pos.y -= 2;
    
    mainFont->drawString( translate( "fullscreen" ), pos, alignRight );


    pos = mUseCustomServerBox.getPosition();
    
    pos.x -= 24;
    pos.y -= 2;
    
    mainFont->drawString( translate( "useCustomServer" ), pos, alignRight );


    if( mFilterSpritesBox.isVisible() ) {
        pos = mFilterSpritesBox.getPosition();

        pos.x -= 24;
        pos.y -= 2;

        mainFont->drawString( "FILTER SPRITE ID'S", pos, alignRight );
        }
    

    if( mBorderlessBox.isVisible() ) {
        pos = mBorderlessBox.getPosition();
    
        pos.x -= 24;
        pos.y -= 2;
        
        mainFont->drawString( translate( "borderless" ), pos, alignRight );
        }
    

    pos = mFullscreenBox.getPosition();
    
    pos.y += 96;
    pos.x -= 8;
    
    pos.y += 44;


    if( ! mTargetFrameRateField.isVisible() ) {
        char *fpsString = autoSprintf( "%d", targetFramesPerSecond );
        
        mainFont->drawString( fpsString, pos, alignLeft );
        delete [] fpsString;
        }
    

    pos.y += 44;

    char *currentFPSString = autoSprintf( "%.2f", getRecentFrameRate() );
    
    mainFont->drawString( currentFPSString, pos, alignLeft );
    delete [] currentFPSString;
    

    pos = mFullscreenBox.getPosition();
    pos.x -= 24;

    pos.y += 96;

    pos.y += 44;
    mainFont->drawString( translate( "targetFPS" ), pos, alignRight );
    pos.y += 44;
    mainFont->drawString( translate( "currentFPS" ), pos, alignRight );


    pos = mCursorModeSet->getPosition();
    
    pos.y += 37;
    mainFont->drawString( translate( "cursor"), pos, alignRight );
    
    if( mCursorScaleSlider.isVisible() ) {
        
        pos = mCursorScaleSlider.getPosition();
        
        pos.x += 72;
        pos.y -= 2;
        
        mainFont->drawString( translate( "scale"), pos, alignRight );
        }
    
    // YummyLife: last, so the open server list is on top of our labels
    mServerDropDown->drawOpenList();
    }



void SettingsPage::step() {
    if( mTestSound.numSubSounds > 0 ) {
        markSoundUsageLive( mTestSound );
        }
    stepMusicPlayer();
    }





void SettingsPage::makeActive( char inFresh ) {
    // back from the touch help, its signal would send us straight there again
    clearSignal();
    mTouchHelpButton.setVisible( TouchControls::enabled );
    if( inFresh ) {        
        setSoundLoudness( 1.0 );
        resumePlayingSoundSprites();

        int mode = getCursorMode();
        
        mCursorModeSet->setSelectedItem( mode );
        
        mCursorScaleSlider.setVisible( mode > 0 );
        
        mCursorScaleSlider.setValue( getEmulatedCursorScale() );


        int useCustomServer = 
            SettingsManager::getIntSetting( "useCustomServer", 0 );
        
        mUseCustomServerBox.setToggled( useCustomServer );


        mFilterSpritesBox.setToggled( HetuwMod::filterSprites );
        

        char *address = 
            SettingsManager::getStringSetting( "customServerAddress",
                                               "localhost" );
        
        int port = SettingsManager::getIntSetting( "customServerPort", 8005 );
        
        mCustomServerAddressField.setText( address );
        mCustomServerPortField.setInt( port );
        
        delete [] address;

        // game mode may have changed what servers we list
        buildServerDropDown();
        syncServerDropDown();
        


        mMusicLoudnessSlider.setValue( musicLoudness );
        mSoundEffectsLoudnessSlider.setValue( getSoundEffectsLoudness() );
        setMusicLoudness( 0 );
        mMusicStartTime = 0;
        
        int tryCount = 0;
        
        // no test sound if the objects are still loading in the background
        while( mTestSound.numSubSounds == 0 && tryCount < 10 &&
               gameLoadingFinished() ) {

            int oID = getRandomPersonObject();

            if( oID > 0 ) {
                ObjectRecord *r = getObject( oID );
                if( r->usingSound.numSubSounds >= 1 ) {
                    mTestSound = copyUsage( r->usingSound );
                    // constrain to only first subsound                    
                    mTestSound.numSubSounds = 1;
                    // play it at full volume
                    mTestSound.volumes[0] = 1.0;
                    }
                }
            tryCount ++;
            }
        
        if( SettingsManager::getIntSetting( "useSteamUpdate", 0 ) ) {
            mEditAccountButton.setVisible( true );
            }
        else {
            mEditAccountButton.setVisible( false );
            }

        }
    }



void SettingsPage::makeNotActive() {
    }

