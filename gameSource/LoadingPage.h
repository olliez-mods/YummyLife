#include "GamePage.h"

#include "minorGems/ui/event/ActionListener.h"


class LoadingPage : public GamePage {
        
    public:
        

        LoadingPage() 
                : mShowProgress( true ) {
            }
        

        void setCurrentPhase( const char *inPhaseName );
        
        void setCurrentProgress( float inProgress );
        
        // on by default
        void showProgress( char inShow ) {
            mShowProgress = inShow;
            }
        

        virtual void draw( doublePair inViewCenter,
                           double inViewSize );


        // the loading screen's progress bar, drawn at any spot and size so it
        // can sit on top of another page while loading continues behind it
        void drawBar( doublePair inCenter, double inWidth, double inHeight,
                      char inShowPhaseName, float inFade );
        

    private:
        const char *mPhaseName;
        float mProgress;

        char mShowProgress;
    };
