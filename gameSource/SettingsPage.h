#include "GamePage.h"

#include "TextButton.h"
#include "CheckboxButton.h"
#include "RadioButtonSet.h"
#include "DropDownSet.h"
#include "ValueSlider.h"
#include "SoundUsage.h"


#include "minorGems/ui/event/ActionListener.h"




class SettingsPage : public GamePage, public ActionListener {
        
    public:
        
        SettingsPage();
        ~SettingsPage();
        

        virtual void draw( doublePair inViewCenter, 
                           double inViewSize );

        virtual void step();

        virtual void actionPerformed( GUIComponent *inTarget );

        
        virtual void makeActive( char inFresh );
        virtual void makeNotActive();

    protected:
        
        int mOldFullscreenSetting;
        int mOldBorderlessSetting;
        
        SoundUsage mTestSound;

        double mMusicStartTime;


        TextButton mBackButton;
        TextButton mEditAccountButton;
        TextButton mRestartButton;
        TextButton mRedetectButton;

        // YummyLife
        TextButton mDeleteCacheButton;
        TextButton mGenerateCredsButton;
        TextButton mTouchHelpButton;

        CheckboxButton mVsyncBox;
        CheckboxButton mFullscreenBox;
        CheckboxButton mBorderlessBox;

        TextField mTargetFrameRateField;


        ValueSlider mMusicLoudnessSlider;
        ValueSlider mSoundEffectsLoudnessSlider;


        CheckboxButton mUseCustomServerBox;
        
        TextField mCustomServerAddressField;
        TextField mCustomServerPortField;

        TextButton mCopyButton;
        TextButton mPasteButton;


        RadioButtonSet *mCursorModeSet;
        
        ValueSlider mCursorScaleSlider;

        //YummyLife
        CheckboxButton mFilterSpritesBox;


        // YummyLife: drop-down of common servers, sits above the custom
        // server address field.  Picking one fills in the address and port.
        // Which servers are listed depends on the game mode.
        DropDownSet *mServerDropDown;

        // parallel to the drop-down's items.  Section headers have a
        // NULL address.  Addresses are string literals, not owned.
        static const int kMaxServerChoices = 32;
        const char *mServerChoiceName[ kMaxServerChoices ];
        char mServerChoiceIsHeader[ kMaxServerChoices ];
        const char *mServerChoiceAddress[ kMaxServerChoices ];
        int mServerChoicePort[ kMaxServerChoices ];
        int mNumServerChoices;

        void addServerHeader( const char *inName );
        void addServerChoice( const char *inAddress, int inPort );
        void buildServerDropDown();

        // selects the drop-down item matching the address and port
        // fields, or nothing if none match
        void syncServerDropDown();
        

        void checkRestartButtonVisibility();
        
    };
