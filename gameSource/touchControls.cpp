#include "touchControls.h"

#include "emotion.h"
#include "gestureRecognizer.h"
#include "groundSprites.h"
#include "hetuwmod.h"
#include "LivingLifePage.h"
#include "minitech.h"
#include "objectBank.h"
#include "phex.h"
#include "yummyBow.h"
#include "yumConfig.h"

#include <algorithm>
#include <deque>
#include <string>
#include <vector>
#include <set>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>

#include "minorGems/game/game.h"
#include "minorGems/game/gameGraphics.h"
#include "minorGems/game/drawUtils.h"
#include "minorGems/game/Font.h"

#ifdef MOBILE
#include "android/compat/androidApp.h"
#endif

extern doublePair lastScreenViewCenter;
extern Font *handwritingFont;

namespace TouchControls {

#ifdef MOBILE
bool enabled = true;
#else
bool enabled = false;
#endif
bool debug = true;
unsigned char secondFingerKey = 'f';
int tapSlop = 25;
int swipeDistance = 60;
int swipeMs = 250;
int holdMs = 350;
int menuMs = 250;
int restMs = 150;
int steerTiles = 3;
int straightDegrees = 20;
int aimPercent = 200;
bool helpSeen = false;

typedef GestureRecognizer::Gesture Gesture;
typedef GestureRecognizer::Finger Finger;
static const GestureRecognizer::Side LEFT = GestureRecognizer::LEFT;
static const GestureRecognizer::Side RIGHT = GestureRecognizer::RIGHT;

// not used by real fingers
static const int MOUSE_FINGER = 1000;
static const int KEY_FINGER = 1001;

static const double LABEL_SECONDS = 2;
static const double ARMED_SECONDS = 6;
static const double STEER_INTERVAL = 0.25;

static GestureRecognizer recognizer;
static char label[128] = "";
static double labelTime = 0;
static double noticeTime = -10; // a label that shows without debug
static FILE *logFile = NULL;

static GridPos steerTarget = { 0, 0 };
static double steerTime = 0;
static bool roadRun = true;
static bool stepping = false;

// walking straight along a row or column until the finger clearly leaves it
enum Straight { FREE, ROW, COLUMN };
static const double STRAIGHT_EXTRA_DEGREES = 8;
static Straight straight = FREE;
static int straightLine = 0;
static double straightFingerStart = 0;

static int aimFinger = -1;
static doublePair aimStart = { 0, 0 };
static doublePair aimPos = { 0, 0 };

enum Armed { NOTHING, ALT, ATTACK };
static Armed armed = NOTHING;
static double armedTime = 0;

static bool helpShown = false;

// what the help ticks off while it is open
enum Practice { P_WALK, P_LET_GO, P_STEP, P_STOP, P_USE, P_USE_HERE, P_SPECIAL,
                P_CURSOR_WALK, P_CURSOR_USE, P_MENU, P_ZOOM, PRACTICE_COUNT };
static bool practiced[PRACTICE_COUNT];
static bool practiceSteering = false;

static bool overHelpClose( double inX, double inY );

static bool mouseIsOurs = false;
static std::set<int> freePresses;
static bool pressingKey = false;
static bool keyboardShown = false;


// fingers are tracked on the screen, so that the camera moving is not a swipe
static doublePair toScreen( double inX, double inY ) {
    doublePair p = { ( inX - lastScreenViewCenter.x ) / HetuwMod::zoomScale,
                     ( inY - lastScreenViewCenter.y ) / HetuwMod::zoomScale };
    return p;
}


static doublePair toWorld( double inX, double inY ) {
    doublePair p = { inX * HetuwMod::zoomScale + lastScreenViewCenter.x,
                     inY * HetuwMod::zoomScale + lastScreenViewCenter.y };
    return p;
}


// half the size of the screen, in the same pixels
static double halfWidth() {
    return HetuwMod::viewWidth / HetuwMod::zoomScale / 2;
}


static double halfHeight() {
    return HetuwMod::viewHeight / HetuwMod::zoomScale / 2;
}


static doublePair keepOnScreen( doublePair inPos ) {
    doublePair p = { std::max( 10 - halfWidth(), std::min( halfWidth() - 10, inPos.x ) ),
                     std::max( 90 - halfHeight(), std::min( halfHeight() - 10, inPos.y ) ) };
    return p;
}


bool allowsRoadRun() {
    return ! enabled || roadRun;
}


static void stopWalking() {
    roadRun = false;
    HetuwMod::livingLifePage->touchStop();
}


static void logTouch( const char *inEvent, int inFinger, doublePair inPos, double inTime ) {
    if( ! debug ) return;
    if( logFile == NULL ) logFile = fopen( "touchLog.txt", "w" );
    if( logFile == NULL ) return;
    fprintf( logFile, "%.3f %s %d %.0f %.0f\n", inTime, inEvent, inFinger, inPos.x, inPos.y );
    fflush( logFile );
}


static void show( const char *inText ) {
    snprintf( label, sizeof( label ), "%s", inText );
    labelTime = game_getCurrentTime();

    if( debug && logFile != NULL ) {
        fprintf( logFile, "# %s\n", label );
        fflush( logFile );
    }
}


static void arm( Armed inWhat, const char *inText ) {
    armed = armed == inWhat ? NOTHING : inWhat;
    armedTime = game_getCurrentTime();
    show( armed == NOTHING ? "CANCELLED" : inText );
}


// --- the menu

static void pressKey( unsigned char inKey ) {
    pressingKey = true;
    HetuwMod::livingLifePage->keyDown( inKey );
    pressingKey = false;
}


// for the ones that are on while held, depending on the player's settings
static void toggleKey( unsigned char inKey, bool inHoldDown, bool inIsOn ) {
    if( inHoldDown && inIsOn ) HetuwMod::livingLifeKeyUp( inKey );
    else pressKey( inKey );
}


static void typeAfter( unsigned char inKey ) {
    pressKey( inKey );
#ifdef MOBILE
    androidShowKeyboard( true );
    keyboardShown = true;
#endif
}


static void toggleKeyboard() {
#ifdef MOBILE
    androidShowKeyboard( ! androidKeyboardIsShown(), true );
    keyboardShown = false;
#endif
}


static void pressEscape() {
#ifdef MOBILE
    androidPressKey( 27 );
#else
    pressKey( 27 );
#endif
}


static bool holding() {
    return HetuwMod::ourLiveObject->holdingID > 0;
}


static bool holdingWeapon() {
    return holding() && getObject( HetuwMod::ourLiveObject->holdingID )->deadlyDistance > 0;
}


static void usePack( bool inSwap ) {
    if( HetuwMod::weAreWearingABackpack() ) HetuwMod::useBackpack( inSwap );
    else if( HetuwMod::weAreWearingPantsWithPocket() ) HetuwMod::usePantsPocket();
    else if( HetuwMod::weAreWearingShirtWithPocket() ) HetuwMod::useApronPocket();
}


// with an empty hand this puts the piece of clothing in it, like clicking it on yourself
static void takeOff( int inSlot ) {
    int x, y;
    HetuwMod::setOurSendPosXY( x, y );
    char msg[32];
    snprintf( msg, sizeof( msg ), "SELF %d %d %d#", x, y, inSlot );
    HetuwMod::livingLifePage->hetuwSetNextActionMessage( msg, x, y );
}


static ObjectRecord *worn( int inSlot ) {
    return holding() ? NULL : clothingByIndex( HetuwMod::ourLiveObject->clothing, inSlot );
}


static bool wearingAnything() {
    for( int i = 0; i < 6; i++ ) if( worn( i ) != NULL ) return true;
    return false;
}


static bool hasPack() {
    return HetuwMod::weAreWearingABackpack() || HetuwMod::weAreWearingPantsWithPocket() ||
        HetuwMod::weAreWearingShirtWithPocket();
}


struct Button {
    const char *name;
    void (*press)();
    bool (*works)(); // NULL if it always does
};

static const int ROWS = 8;
static const int BUTTONS_PER_PAGE = ROWS * 2;
static const double EDGE_SHARE = 0.04;   // of the screen's height, along the bottom
static const double BUTTON_W = 150;
static const double BUTTON_H = 70;
static const double BUTTON_GAP = 6;
static const double MENU_MARGIN = 20;
static const double MENU_TAP_SECONDS = 1.5;

static int menuPage = 0;
static bool menuShown = false;
static GestureRecognizer::Side menuSide = LEFT;


// it ends the life, so it takes a second press
static void changeGame() {
    static double askedTime = -10;
    double now = game_getCurrentTime();
    if( now - askedTime > 3 ) {
        askedTime = now;
        show( "TAP AGAIN TO LEAVE THIS LIFE" );
        noticeTime = now;
        return;
    }
#ifdef MOBILE
    androidChangeGame();
#endif
}


static void showHelp();


typedef HetuwMod H;

// the emote pages are made from the game's own emotes, after the fixed pages
static const int EMOTE_PAGE = 4;
static const int EMOTES_PER_PAGE = BUTTONS_PER_PAGE - 2; // slots 6 and 7 are BACK and MORE
static const int EMOTE_BACK = -1, EMOTE_MORE = -2, EMOTE_NONE = -3;


// the ones with a /word, numbered as the number keys and the list on screen number them
static std::vector<int> emotes() {
    std::vector<int> list;
    for( int i = 0; getEmotion( i ) != NULL; i++ ) {
        if( strchr( getEmotion( i )->triggerWord, '/' ) != NULL ) list.push_back( i );
    }
    return list;
}


static int emotePages() {
    return std::max( 1, ( (int)emotes().size() + EMOTES_PER_PAGE - 1 ) / EMOTES_PER_PAGE );
}


// an emote's index, or EMOTE_BACK, EMOTE_MORE or EMOTE_NONE
static int emoteAt( int inSlot ) {
    if( inSlot == 6 ) return EMOTE_BACK;
    if( inSlot == 7 ) return emotePages() > 1 ? EMOTE_MORE : EMOTE_NONE;
    std::vector<int> list = emotes();
    size_t k = ( menuPage - EMOTE_PAGE ) * EMOTES_PER_PAGE + ( inSlot < 6 ? inSlot : inSlot - 2 );
    return k < list.size() ? list[ k ] : EMOTE_NONE;
}


static std::string emoteLabel( int inSlot ) {
    int e = emoteAt( inSlot );
    if( e == EMOTE_BACK ) return "BACK";
    if( e == EMOTE_MORE ) return "MORE EMOTES";
    if( e == EMOTE_NONE ) return "";
    std::string word = strchr( getEmotion( e )->triggerWord, '/' ) + 1;
    word = word.substr( 0, word.find( ' ' ) );
    for( char &c : word ) c = toupper( c );
    return word;
}


static void pressEmote( int inSlot ) {
    int e = emoteAt( inSlot );
    if( e == EMOTE_BACK ) menuPage = 2;
    else if( e == EMOTE_MORE ) menuPage = EMOTE_PAGE + ( menuPage - EMOTE_PAGE + 1 ) % emotePages();
    else if( e != EMOTE_NONE ) {
        show( emoteLabel( inSlot ).c_str() );
        H::sendEmote( e );
    }
}

// the outer column first, then the inner one, top to bottom
static const Button buttons[][BUTTONS_PER_PAGE] = { {
    { "EAT / WEAR", [](){ H::useOnSelf(); }, holding },
    { "BACKPACK", [](){ usePack( false ); }, hasPack },
    { "PACK SWAP", [](){ usePack( true ); }, hasPack },
    { "BABY", [](){ H::pickUpBabyInRange(); }, NULL },
    { "ALT USE", [](){ arm( ALT, "ALT USE: SWIPE OR TAP" ); }, NULL },
    { "CHAT", [](){ pressKey( 13 ); }, NULL },
    { "MORE", [](){ menuPage = 1; }, NULL },
    { "KEYBOARD", toggleKeyboard, NULL },
    { "QUICK BOW", [](){ QuickBow::press(); }, [](){ return QuickBow::enabled; } },
    { "ATTACK", [](){ arm( ATTACK, "ATTACK: TAP YOUR TARGET" ); }, holdingWeapon },
    { "SHORTS", [](){ H::usePantsPocket(); }, [](){ return H::weAreWearingPantsWithPocket(); } },
    { "APRON", [](){ H::useApronPocket(); }, [](){ return H::weAreWearingShirtWithPocket(); } },
    { "SEARCH", [](){ typeAfter( H::charKey_Search ); }, NULL },
    { "PHEX", [](){ pressKey( H::charKey_Phex ); }, NULL },
    { "GUIDE", [](){ pressKey( H::charKey_Minitech ); }, NULL },
    { "ESCAPE", pressEscape, NULL },
}, {
    { "CHANGE GAME", changeGame, NULL },
    { "FIND YUM", [](){ toggleKey( H::charKey_FindYum, H::bHoldDownTo_FindYum, H::bDrawYum ); }, NULL },
    { "X-RAY", [](){ toggleKey( H::charKey_xRay, H::bHoldDownTo_XRay, H::bxRay ); }, NULL },
    { "MAP", [](){ H::toggleMap(); }, NULL },
    { "LOCK CAMERA", [](){ H::livingLifePage->hetuwToggleFixCamera(); }, NULL },
    { "TAKE OFF", [](){ menuPage = 3; }, wearingAnything },
    { "MORE", [](){ menuPage = 2; }, NULL },
    { "UNDO SEARCH", [](){ H::removeSearches( true ); }, [](){ return H::hasSearches(); } },
    { "NAMES", [](){ pressKey( H::charKey_ShowNames ); }, NULL },
    { "CHAT LOG", [](){ pressKey( H::charKey_ShowChatLog ); }, NULL },
    { "COORDS", [](){ pressKey( H::charKey_ShowCords ); }, NULL },
    { "HOME", [](){ pressKey( H::charKey_ShowHomeCords ); }, NULL },
    { "PLAYERS", [](){ pressKey( H::charKey_ShowPlayersInRange ); }, NULL },
    { "HOSTILE", [](){ pressKey( H::charKey_ShowHostileTiles ); }, NULL },
    { "TOUCH HELP", showHelp, NULL },
    { "CLEAR SEARCH", [](){ H::removeSearches( false ); }, [](){ return H::hasSearches(); } },
}, {
    { "NEXT HINT", [](){ pressKey( 9 ); }, NULL },
    { "SAVE SPOT", [](){ typeAfter( H::charKey_CreateHome ); }, NULL },
    { "ZERO COORDS", [](){
        H::cordOffset.x = -H::ourLiveObject->xd;
        H::cordOffset.y = -H::ourLiveObject->yd; }, NULL },
    { "TIMERS", [](){ pressKey( H::charKey_TeachLanguage ); }, NULL },
    { "ZOOM OUT", [](){ H::zoomIncrease(); }, NULL },
    { "GRID", [](){ toggleKey( H::charKey_ShowGrid, H::bHoldDownTo_ShowGrid, H::gridIsShown() ); }, NULL },
    { "BACK", [](){ menuPage = 0; }, NULL },
    { "EMOTES", [](){ menuPage = EMOTE_PAGE; }, NULL },
    {}, {}, {}, {}, {}, {}, {}, {},
}, {
    { "HAT", [](){ takeOff( 0 ); }, [](){ return worn( 0 ) != NULL; } },
    { "TOP", [](){ takeOff( 1 ); }, [](){ return worn( 1 ) != NULL; } },
    { "BOTTOM", [](){ takeOff( 4 ); }, [](){ return worn( 4 ) != NULL; } },
    { "FRONT SHOE", [](){ takeOff( 2 ); }, [](){ return worn( 2 ) != NULL; } },
    { "BACK SHOE", [](){ takeOff( 3 ); }, [](){ return worn( 3 ) != NULL; } },
    { "BACKPACK", [](){ takeOff( 5 ); }, [](){ return worn( 5 ) != NULL; } },
    { "BACK", [](){ menuPage = 1; }, NULL },
    {}, {}, {}, {}, {}, {}, {}, {}, {},
} };


// on the screen
static doublePair buttonCenter( int inIndex ) {
    double fromEdge = BUTTON_GAP + BUTTON_W / 2 + ( inIndex / ROWS ) * ( BUTTON_W + BUTTON_GAP );
    doublePair p = { menuSide == LEFT ? fromEdge - halfWidth() : halfWidth() - fromEdge,
                     310 - ( inIndex % ROWS ) * ( BUTTON_H + BUTTON_GAP ) };
    return p;
}


// -1 if it isn't on the menu
static int menuSlotAt( const Gesture &inGesture ) {
    if( ! menuShown || inGesture.side != menuSide ) return -1;

    doublePair first = buttonCenter( 0 );
    double column = fabs( inGesture.x - first.x ) / ( BUTTON_W + BUTTON_GAP );
    if( fabs( inGesture.x ) > fabs( first.x ) ) column = 0;
    double row = ( first.y - inGesture.y ) / ( BUTTON_H + BUTTON_GAP );
    if( column > 1.5 + MENU_MARGIN / BUTTON_W || row > ROWS - 0.5 + MENU_MARGIN / BUTTON_H ) return -1;

    // between two buttons is the nearest one, never the world behind them
    int c = std::min( 1, (int)lrint( column ) );
    int r = std::max( 0, std::min( ROWS - 1, (int)lrint( row ) ) );
    return c * ROWS + r;
}


static bool pressMenu( const Gesture &inGesture ) {
    int slot = menuSlotAt( inGesture );
    if( slot == -1 ) return false;
    if( menuPage >= EMOTE_PAGE ) {
        pressEmote( slot );
        return true;
    }
    const Button &b = buttons[ menuPage ][ slot ];
    if( b.name == NULL ) return true;
    if( b.works != NULL && ! b.works() ) show( "CAN'T DO THAT NOW" );
    else {
        show( b.name );
        b.press();
    }
    return true;
}


static void stepMenu( double inTime ) {
    const Finger *left = recognizer.get( LEFT );
    const Finger *right = recognizer.get( RIGHT );
    bool walking = left != NULL && ( left->role == GestureRecognizer::STEER ||
                                     left->role == GestureRecognizer::AIM );

    // it stays up while it is being used
    if( menuShown ) {
        menuShown = ! walking &&
            recognizer.isResting( menuSide == LEFT ? right : left, inTime, 0 );
    }
    else if( ! walking && ( left == NULL || right == NULL ) ) {
        for( const Finger *f : { left, right } ) {
            // a finger that made something special is done until it lifts
            if( ! recognizer.isResting( f, inTime, 0 ) || f->idleSince > f->startTime ) continue;
            if( inTime - f->startTime < menuMs / 1000.0 ) continue;
            menuShown = true;
            menuSide = f->side == LEFT ? RIGHT : LEFT;
            menuPage = 0;
            recognizer.hold( f->side );
        }
    }
}


// --- playing

static void act( const Gesture &inGesture ) {
    LivingLifePage *page = HetuwMod::livingLifePage;

    if( HetuwMod::ourLiveObject->heldByAdultID != -1 ) {
        // any click jumps out of their arms
        page->touchClick( lastScreenViewCenter.x, lastScreenViewCenter.y );
        show( "JUMP" );
        return;
    }

    // the joystick aims far ahead, but any other walk is finished first
    const Finger *left = recognizer.get( LEFT );
    if( left != NULL && left->role == GestureRecognizer::STEER ) stopWalking();
    char text[64];
    const char *name = "USE";
    if( armed == ALT ) {
        // swapping keeps its own message, anything else is a right click
        if( holding() ) {
            HetuwMod::actionGammaRelativeToMe( inGesture.dirX, inGesture.dirY );
            name = "SWAP";
        }
        else {
            page->touchClick( ( HetuwMod::ourLiveObject->xd + inGesture.dirX ) * CELL_D,
                              ( HetuwMod::ourLiveObject->yd + inGesture.dirY ) * CELL_D,
                              false, true );
            name = "ALT USE";
        }
        armed = NOTHING;
    }
    else if( inGesture.special ) {
        HetuwMod::actionBetaRelativeToMe( inGesture.dirX, inGesture.dirY );
        name = "SPECIAL";
    }
    else HetuwMod::actionAlphaRelativeToMe( inGesture.dirX, inGesture.dirY );

    snprintf( text, sizeof( text ), "%s %s", name,
              inGesture.dirX > 0 ? "RIGHT" : inGesture.dirX < 0 ? "LEFT" :
              inGesture.dirY > 0 ? "UP" : inGesture.dirY < 0 ? "DOWN" : "HERE" );
    show( text );
}


// gestures made while an action is finishing wait their turn
struct Waiting {
    Gesture gesture;
    doublePair at;  // in the world
};
static const int MAX_WAITING = 3;
static std::deque<Waiting> waiting;


static void showHelp() {
    helpShown = true;
    menuShown = false;
    practiceSteering = false;
    std::fill( practiced, practiced + PRACTICE_COUNT, false );
    waiting.clear();
    recognizer.reset(); // the thumbs that opened it aren't practicing
}


static void play( const Waiting &inWaiting ) {
    LivingLifePage *page = HetuwMod::livingLifePage;
    const Gesture &g = inWaiting.gesture;
    doublePair at = inWaiting.at;

    bool wasStepping = stepping;
    stepping = false;
    if( g.type == GestureRecognizer::AIM_WALK ) {
        roadRun = true;
        page->hetuwClickMove( lrint( at.x / CELL_D ) * CELL_D, lrint( at.y / CELL_D ) * CELL_D );
        show( "WALK TO CURSOR" );
    }
    else if( g.type == GestureRecognizer::AIM_USE ) {
        page->touchClick( at.x, at.y, armed == ATTACK, armed == ALT );
        show( armed == ATTACK ? "ATTACK AT CURSOR" : armed == ALT ? "ALT USE AT CURSOR" : "USE AT CURSOR" );
        armed = NOTHING;
    }
    else if( g.type == GestureRecognizer::TAP && armed == ATTACK ) {
        page->touchClick( at.x, at.y, true );
        show( "ATTACK" );
        armed = NOTHING;
    }
    else if( g.side == RIGHT ) act( g );
    else if( g.type == GestureRecognizer::SWIPE ) {
        // quick swipes add up, but one during a longer walk ends it
        GridPos from = page->touchTile();
        if( wasStepping ) {
            from.x = HetuwMod::ourLiveObject->xd;
            from.y = HetuwMod::ourLiveObject->yd;
        }
        roadRun = false;
        static const int dirs[3][3] = { { 7, 8, 1 }, { 6, 0, 2 }, { 5, 4, 3 } };
        int x = from.x, y = from.y;
        int how = HetuwMod::stepFrom( x, y, dirs[ g.dirX + 1 ][ g.dirY + 1 ] );
        if( how == 0 ) show( "BLOCKED" );
        else if( how == 2 ) show( "OPEN DOOR" );
        else {
            stepping = true;
            page->hetuwClickMove( x * CELL_D, y * CELL_D );
            show( "STEP" );
        }
    }
}


static void runGestures() {
    if( helpShown ) return; // they are practice
    LivingLifePage *page = HetuwMod::livingLifePage;

    for( const Gesture &g : recognizer.take() ) {
        doublePair p = toWorld( g.x, g.y );
        bool tap = g.type == GestureRecognizer::TAP;

        // like a map: together zooms out
        if( g.type == GestureRecognizer::PINCH ) {
            if( g.dirX > 0 ) HetuwMod::zoomDecrease();
            else HetuwMod::zoomIncrease();
            show( g.dirX > 0 ? "ZOOM IN" : "ZOOM OUT" );
            continue;
        }

        if( tap && pressMenu( g ) ) continue;
        if( tap && ( minitech::isPosOverPanel( p.x, p.y ) ||
                     Phex::isPointOverPanel( p.x, p.y ) ) ) {
            page->touchClick( p.x, p.y );
            continue;
        }
        if( tap && g.side == LEFT && armed != ATTACK ) {
            waiting.clear();
            stopWalking();
            show( "STOP" );
            continue;
        }
        bool aimed = g.type == GestureRecognizer::AIM_WALK || g.type == GestureRecognizer::AIM_USE;
        if( waiting.size() >= MAX_WAITING ) waiting.pop_back();
        waiting.push_back( { g, aimed ? aimPos : p } );
    }

    while( ! waiting.empty() && ! page->touchIsBusy() ) {
        Waiting next = waiting.front();
        waiting.pop_front();
        play( next );
    }
}


static void updateStraight( const Finger &inFinger ) {
    if( inFinger.startTime != straightFingerStart ) straight = FREE;
    straightFingerStart = inFinger.startTime;

    double dx = fabs( inFinger.x - inFinger.startX );
    double dy = fabs( inFinger.y - inFinger.startY );
    double offRow = atan2( dy, dx ) * 180 / M_PI;
    double offColumn = 90 - offRow;

    if( straight != FREE ) {
        double off = straight == ROW ? offRow : offColumn;
        if( off <= straightDegrees + STRAIGHT_EXTRA_DEGREES ) return;
        straight = FREE;
    }
    doublePair pos = HetuwMod::ourLiveObject->currentPos;
    if( offRow < straightDegrees ) {
        straight = ROW;
        straightLine = (int)lrint( pos.y );
    }
    else if( offColumn < straightDegrees ) {
        straight = COLUMN;
        straightLine = (int)lrint( pos.x );
    }
}


static void steer( const Finger &inFinger, double inTime ) {
    LiveObject *o = HetuwMod::ourLiveObject;
    // it would cancel an action, so wait for it and go on after
    if( HetuwMod::livingLifePage->touchIsBusy() || inTime - steerTime < STEER_INTERVAL ) return;

    // the finger only gives the direction
    double dx = inFinger.x - inFinger.startX;
    double dy = inFinger.y - inFinger.startY;
    double moved = sqrt( dx * dx + dy * dy );
    if( moved < 1 ) return;
    GridPos target = { (int)lrint( o->currentPos.x + dx / moved * steerTiles ),
                       (int)lrint( o->currentPos.y + dy / moved * steerTiles ) };

    updateStraight( inFinger );
    if( straight == ROW ) target.y = straightLine;
    else if( straight == COLUMN ) target.x = straightLine;

    if( o->inMotion && target.x == steerTarget.x && target.y == steerTarget.y ) return;
    if( target.x == o->xd && target.y == o->yd ) return;

    steerTarget = target;
    steerTime = inTime;
    roadRun = false;
    stepping = false;
    HetuwMod::livingLifePage->hetuwClickMove( target.x * CELL_D, target.y * CELL_D );
}


// letting go of the joystick stops, unless an action is waiting on the walk
static void stopSteering( int inFinger ) {
    const Finger *f = recognizer.get( LEFT );
    if( f == NULL || f->id != inFinger || f->role != GestureRecognizer::STEER ||
        HetuwMod::ourLiveObject == NULL || HetuwMod::livingLifePage->touchIsBusy() ) return;
    stopWalking();
}


static void updateAim() {
    const Finger *f = recognizer.get( LEFT );
    if( f == NULL || f->role != GestureRecognizer::AIM ) {
        if( aimFinger != -1 ) HetuwMod::livingLifePage->touchEndHover();
        aimFinger = -1;
        return;
    }
    if( aimFinger != f->id ) {
        aimFinger = f->id;
        // in the world, so that walking doesn't move it
        if( f->aimedWalking && ! helpShown ) {
            doublePair p = keepOnScreen( toScreen( steerTarget.x * CELL_D, steerTarget.y * CELL_D ) );
            aimStart = toWorld( p.x, p.y );
        }
        else aimStart = mult( HetuwMod::ourLiveObject->currentPos, CELL_D );
    }

    double scale = aimPercent / 100.0 * HetuwMod::zoomScale;
    doublePair p = toScreen( aimStart.x + ( f->x - f->anchorX ) * scale,
                             aimStart.y + ( f->y - f->anchorY ) * scale );
    p = keepOnScreen( p );
    aimPos = toWorld( p.x, p.y );
}


// --- the help

// ticks off what was tried, without doing it in the game
static void stepPractice( double inTime ) {
    for( const Gesture &g : recognizer.take() ) {
        bool tap = g.type == GestureRecognizer::TAP;
        if( g.type == GestureRecognizer::PINCH ) practiced[ P_ZOOM ] = true;
        else if( g.type == GestureRecognizer::AIM_WALK ) practiced[ P_CURSOR_WALK ] = true;
        else if( g.type == GestureRecognizer::AIM_USE ) practiced[ P_CURSOR_USE ] = true;
        else if( tap && menuSlotAt( g ) != -1 ) practiced[ P_MENU ] = true;
        else if( tap && overHelpClose( g.x, g.y ) ) {
            helpShown = false;
            menuShown = false;
            recognizer.reset();
            updateAim();
            return;
        }
        else if( g.side == LEFT ) practiced[ tap ? P_STOP : P_STEP ] = true;
        else if( g.special ) practiced[ P_SPECIAL ] = true;
        else practiced[ tap ? P_USE_HERE : P_USE ] = true;
    }

    const Finger *left = recognizer.get( LEFT );
    bool steering = left != NULL && left->role == GestureRecognizer::STEER;
    if( steering ) practiced[ P_WALK ] = true;
    else if( practiceSteering && left == NULL ) practiced[ P_LET_GO ] = true;
    practiceSteering = steering;

    updateAim();
    stepMenu( inTime );
}


// --- events

static void fingerDown( int inFinger, doublePair inPos, double inTime ) {
    logTouch( "down", inFinger, inPos, inTime );
    recognizer.down( inFinger, inPos.x, inPos.y, inTime );
}


static void fingerMove( int inFinger, doublePair inPos, double inTime ) {
    if( ! recognizer.isDown( inFinger ) ) return;
    logTouch( "move", inFinger, inPos, inTime );
    recognizer.move( inFinger, inPos.x, inPos.y, inTime );
    updateAim();
}


static void fingerUp( int inFinger, doublePair inPos, double inTime ) {
    if( ! recognizer.isDown( inFinger ) ) return;
    fingerMove( inFinger, inPos, inTime );
    logTouch( "up", inFinger, inPos, inTime );
    stopSteering( inFinger );
    recognizer.up( inFinger, inPos.x, inPos.y, inTime );
    if( HetuwMod::ourLiveObject != NULL ) runGestures();
    updateAim();
}


static void readFingers() {
#ifdef MOBILE
    // a swipe up from the bottom edge leaves the app, so it isn't ours
    static std::set<int> edgeFingers;
    AndroidTouch t;
    while( androidNextTouch( &t ) ) {
        float x, y;
        screenToWorld( t.x, t.y, &x, &y );
        doublePair p = toScreen( x, y );
        double time = game_getCurrentTime() - t.secondsAgo;

        if( t.type == AndroidTouch::DOWN && p.y < -halfHeight() * ( 1 - 2 * EDGE_SHARE ) ) {
            edgeFingers.insert( t.finger );
            continue;
        }
        if( edgeFingers.count( t.finger ) ) {
            if( t.type != AndroidTouch::MOVE ) edgeFingers.erase( t.finger );
            continue;
        }

        if( t.type == AndroidTouch::DOWN ) {
            if( t.secondsAgo > 1 ) continue; // from behind the pause screen
            // if we never got its mouse press, a panel or button used it
            if( ! t.isMouse || freePresses.count( t.press ) ) fingerDown( t.finger, p, time );
            if( t.isMouse ) freePresses.erase( freePresses.begin(), freePresses.upper_bound( t.press ) );
        }
        else if( t.type == AndroidTouch::MOVE ) fingerMove( t.finger, p, time );
        else if( t.type == AndroidTouch::UP ) fingerUp( t.finger, p, time );
        else {
            stopSteering( t.finger );
            recognizer.cancel( t.finger );
        }
    }
#endif
}


bool helpIsOpen() {
    return enabled && helpShown && HetuwMod::ourLiveObject != NULL;
}


bool pointerDown( float inX, float inY ) {
    // the other mouse buttons keep working as they always did
    if( ! enabled || HetuwMod::ourLiveObject == NULL ||
        isLastMouseButtonRight() || isLastMouseButtonMiddle() ) return false;

    mouseIsOurs = true;
#ifdef MOBILE
    freePresses.insert( androidMousePress() );
#else
    fingerDown( MOUSE_FINGER, toScreen( inX, inY ), game_getCurrentTime() );
#endif
    return true;
}


void pointerDrag( float inX, float inY ) {
    fingerMove( MOUSE_FINGER, toScreen( inX, inY ), game_getCurrentTime() );
}


bool pointerUp( float inX, float inY ) {
    if( ! mouseIsOurs || isLastMouseButtonRight() || isLastMouseButtonMiddle() ) return false;
    mouseIsOurs = false;
    fingerUp( MOUSE_FINGER, toScreen( inX, inY ), game_getCurrentTime() );
    return true;
}


bool keyDown( unsigned char inASCII ) {
    if( ! enabled || pressingKey ||
        ! HetuwMod::isCharKey( inASCII, secondFingerKey ) ) return false;
    if( recognizer.isDown( KEY_FINGER ) ) return true; // key repeat

    int x, y;
    HetuwMod::livingLifePage->hetuwGetMouseXY( x, y );
    doublePair p = toScreen( x, y );
    for( const Finger &f : recognizer.getFingers() ) {
        if( f.id != MOUSE_FINGER ) continue;
        p.x = f.side == LEFT ? 300 : -300;
        p.y = 0;
    }
    fingerDown( KEY_FINGER, p, game_getCurrentTime() );
    return true;
}


bool keyUp( unsigned char inASCII ) {
    if( ! HetuwMod::isCharKey( inASCII, secondFingerKey ) ) return false;

    for( const Finger &f : recognizer.getFingers() ) {
        if( f.id != KEY_FINGER ) continue;
        doublePair p = { f.x, f.y };
        fingerUp( KEY_FINGER, p, game_getCurrentTime() );
        return true;
    }
    return false;
}


void step() {
    recognizer.tapSlop = tapSlop;
    recognizer.swipeDistance = swipeDistance;
    recognizer.swipeSeconds = swipeMs / 1000.0;
    recognizer.tapSeconds = menuShown ? MENU_TAP_SECONDS : holdMs / 1000.0;
    recognizer.restSeconds = restMs / 1000.0;

    static bool wasEnabled = true;
    if( ! enabled ) {
        if( wasEnabled ) reset(); // once, when it's turned off
        wasEnabled = false;
        return;
    }
    wasEnabled = true;

#ifdef MOBILE
    if( androidIsAway() ) {
        // those fingers are in another app now
        const Finger *f = recognizer.get( LEFT );
        if( f != NULL ) stopSteering( f->id );
        reset();
        return;
    }
#endif
    double now = game_getCurrentTime();
    if( ! helpSeen && HetuwMod::ourLiveObject != NULL ) {
        helpSeen = true;
        showHelp();
        yumConfig::saveSettings( yummylifeSettingsFileName );
    }
    readFingers();
    recognizer.step( now );
    if( helpShown ) {
        stepPractice( now );
        return;
    }
    runGestures();
    updateAim();
    if( aimFinger != -1 ) HetuwMod::livingLifePage->touchHover( aimPos.x, aimPos.y );
    stepMenu( now );

    const Finger *left = recognizer.get( LEFT );
    if( left != NULL && left->role == GestureRecognizer::STEER ) steer( *left, now );

    if( armed != NOTHING && now - armedTime > ARMED_SECONDS ) armed = NOTHING;

#ifdef MOBILE
    if( keyboardShown && ! HetuwMod::isWaitingForTyping() ) {
        androidShowKeyboard( false );
        keyboardShown = false;
    }
#endif
}


// --- drawing

static void drawLabel( const char *inText, doublePair inPos, double inMaxWidth ) {
    LivingLifePage *page = HetuwMod::livingLifePage;
    double scale = HetuwMod::zoomScale;
    double width = page->hetuwMeasureScaledHandwritingFont( inText, scale );
    if( width > inMaxWidth * scale ) scale *= inMaxWidth * scale / width;
    page->hetuwDrawScaledHandwritingFont( inText, inPos, scale, alignCenter );
}


static void drawMenu() {
    double scale = HetuwMod::zoomScale;

    for( int i = 0; i < BUTTONS_PER_PAGE; i++ ) {
        std::string label = menuPage >= EMOTE_PAGE ? emoteLabel( i ) : "";
        const Button *b = menuPage >= EMOTE_PAGE ? NULL : &buttons[ menuPage ][ i ];
        if( b != NULL && b->name != NULL ) label = b->name;
        if( label.empty() ) continue;
        bool works = helpShown || b == NULL || b->works == NULL || b->works();
        doublePair screen = buttonCenter( i );
        doublePair p = toWorld( screen.x, screen.y );

        if( helpShown ) setDrawColor( 0.25, 0.25, 0.25, 1 ); // over the help's text
        else setDrawColor( 0, 0, 0, works ? 0.75 : 0.35 );
        drawRect( p, BUTTON_W / 2 * scale, BUTTON_H / 2 * scale );
        setDrawColor( 1, 1, 1, works ? 1 : 0.35 );
        drawLabel( label.c_str(), p, BUTTON_W - 16 );
    }
}


static void drawTile( double inTileX, double inTileY ) {
    doublePair p = { inTileX * CELL_D, inTileY * CELL_D };
    drawRect( p, CELL_D / 2, CELL_D / 2 );
}


static void drawTileBorder( double inTileX, double inTileY, double inWidth ) {
    double x = inTileX * CELL_D, y = inTileY * CELL_D;
    double half = CELL_D / 2, w = inWidth / 2;
    for( int side = -1; side <= 1; side += 2 ) {
        drawRect( doublePair{ x, y + side * ( half - w ) }, half, w );
        drawRect( doublePair{ x + side * ( half - w ), y }, w, half - inWidth );
    }
}


// the help is drawn in the game and on its own page, so where it goes is set here
static doublePair helpCenter = { 0, 0 };
static double helpScale = 1, helpHalfW = 640, helpHalfH = 360;

static doublePair helpPos( double inX, double inY ) {
    return { inX * helpScale + helpCenter.x, inY * helpScale + helpCenter.y };
}


// returns how wide it came out
static double drawHelpText( const char *inText, double inX, double inY, double inMaxWidth,
                            double inSize = 1 ) {
    double base = handwritingFont->hetuwGetScaleFactor();
    double scale = helpScale * inSize;
    handwritingFont->hetuwSetScaleFactor( base * scale );
    double width = handwritingFont->measureString( inText );
    if( width > inMaxWidth * helpScale ) {
        handwritingFont->hetuwSetScaleFactor( base * scale * inMaxWidth * helpScale / width );
    }
    handwritingFont->drawString( inText, helpPos( inX, inY ), alignCenter );
    handwritingFont->hetuwSetScaleFactor( base );
    return std::min( width / helpScale, inMaxWidth );
}


static void drawTick( double inX, double inY ) {
    // a short and a long stroke, meeting at the bottom
    doublePair a = helpPos( inX - 9, inY + 1 ), b = helpPos( inX - 2, inY - 8 ),
        c = helpPos( inX + 12, inY + 12 );
    double w = 5 * helpScale;
    double strokes[] = { a.x, a.y, b.x, b.y, b.x, b.y + w * 1.4, a.x, a.y + w * 1.4,
                         b.x, b.y, c.x, c.y, c.x, c.y + w * 1.4, b.x, b.y + w * 1.4 };
    drawQuads( 2, strokes );
}


// in the game each one has a box that is ticked once it was tried
static void drawHelpItem( const char *inText, double inX, double inY, double inMaxWidth,
                          bool inBoxes, int inPractice ) {
    static const double BOX = 26, GAP = 12;
    if( ! inBoxes ) {
        setDrawColor( 1, 1, 1, 1 );
        drawHelpText( inText, inX, inY, inMaxWidth );
        return;
    }
    bool done = practiced[ inPractice ];
    double x = inX + ( BOX + GAP ) / 2;
    if( done ) setDrawColor( 0.2, 1, 0.3, 1 );
    else setDrawColor( 1, 1, 1, 1 );
    double width = drawHelpText( inText, x, inY, inMaxWidth - BOX - GAP );

    double boxX = x - width / 2 - GAP - BOX / 2, boxY = inY;
    setDrawColor( 1, 1, 1, 0.8 );
    drawRect( helpPos( boxX, boxY ), BOX / 2 * helpScale, BOX / 2 * helpScale );
    setDrawColor( 0, 0, 0, 1 );
    drawRect( helpPos( boxX, boxY ), ( BOX / 2 - 2 ) * helpScale, ( BOX / 2 - 2 ) * helpScale );
    if( ! done ) return;
    setDrawColor( 0.2, 1, 0.3, 1 );
    drawTick( boxX, boxY );
}


static void drawHelp( bool inPlaying ) {
    double scale = helpScale;
    if( inPlaying ) {
        setDrawColor( 0, 0, 0, 0.96 );
        drawRect( helpPos( 0, 0 ), helpHalfW * scale, helpHalfH * scale );
    }
    setDrawColor( 1, 1, 1, 0.3 );
    drawRect( helpPos( 0, 110 ), 2 * scale, 125 * scale );

    double column = std::min( 330.0, helpHalfW / 2 );
    double width = std::min( 600.0, helpHalfW - 40 );
    double wide = std::min( 1100.0, 2 * helpHalfW - 60 );
    setDrawColor( 1, 1, 1, 1 );
    drawHelpText( inPlaying ? "TOUCH CONTROLS: TRY THEM HERE" : "TOUCH CONTROLS", 0, 300, 760, 1.4 );

    setDrawColor( 0.2, 1, 0.3, 1 );
    drawHelpText( "LEFT THUMB: MOVE", -column, 220, width, 1.15 );
    setDrawColor( 1, 0.7, 0.1, 1 );
    drawHelpText( "RIGHT THUMB: ACT", column, 220, width, 1.15 );

    drawHelpItem( "SLIDE AND HOLD: WALK THAT WAY", -column, 165, width, inPlaying, P_WALK );
    drawHelpItem( "LET GO: STOP", -column, 120, width, inPlaying, P_LET_GO );
    drawHelpItem( "QUICK SWIPE: ONE STEP", -column, 75, width, inPlaying, P_STEP );
    drawHelpItem( "TAP: STOP WALKING", -column, 30, width, inPlaying, P_STOP );

    drawHelpItem( "SWIPE: USE THE TILE THAT WAY", column, 165, width, inPlaying, P_USE );
    drawHelpItem( "TAP: USE YOUR OWN TILE", column, 120, width, inPlaying, P_USE_HERE );
    drawHelpItem( "LEFT THUMB RESTING, THEN SWIPE OR TAP:", column, 75, width, inPlaying, P_SPECIAL );
    if( inPlaying && practiced[ P_SPECIAL ] ) setDrawColor( 0.2, 1, 0.3, 1 );
    else setDrawColor( 1, 1, 1, 1 );
    drawHelpText( "SPECIAL ACTION, LIKE A RIGHT CLICK", column, 30, width );

    setDrawColor( 0.3, 0.7, 1, 1 );
    drawHelpText( "MOUSE CURSOR: REACH ANYTHING ON SCREEN", 0, -40, wide, 1.15 );
    setDrawColor( 1, 1, 1, 1 );
    drawHelpText( "HOLD THE RIGHT THUMB STILL, SLIDE THE LEFT TO MOVE THE CURSOR", 0, -90, wide );
    double lift = std::min( 270.0, column );
    drawHelpItem( "LIFT THE LEFT: WALK THERE", -lift, -135, width, inPlaying, P_CURSOR_WALK );
    drawHelpItem( "LIFT THE RIGHT: USE IT", lift, -135, width, inPlaying, P_CURSOR_USE );

    drawHelpItem( "MENU: HOLD ONE THUMB STILL, TAP THE BUTTONS WITH THE OTHER",
                  0, -195, wide, inPlaying, P_MENU );
    drawHelpItem( "ZOOM: BOTH THUMBS DOWN TOGETHER, QUICKLY PINCH IN OR SPREAD OUT",
                  0, -240, wide, inPlaying, P_ZOOM );

    setDrawColor( 1, 0.85, 0.3, 1 );
    drawHelpText( "IN A GAME: MENU, MORE, TOUCH HELP SHOWS IT AGAIN. ALSO IN SETTINGS",
                  0, -290, wide, 0.9 );
}


// a button, not any tap, so a stray touch can't close it before it was read
static bool overHelpClose( double inX, double inY ) {
    return fabs( inX - HELP_CLOSE_X ) < HELP_CLOSE_W / 2 + 20 &&
        fabs( inY - HELP_CLOSE_Y ) < HELP_CLOSE_H / 2 + 20;
}


static void drawHelpClose() {
    doublePair p = helpPos( HELP_CLOSE_X, HELP_CLOSE_Y );
    setDrawColor( 1, 1, 1, 0.9 );
    drawRect( p, HELP_CLOSE_W / 2 * helpScale, HELP_CLOSE_H / 2 * helpScale );
    setDrawColor( 0, 0, 0, 1 );
    drawRect( p, ( HELP_CLOSE_W / 2 - 3 ) * helpScale, ( HELP_CLOSE_H / 2 - 3 ) * helpScale );
    setDrawColor( 1, 1, 1, 1 );
    drawHelpText( "CLOSE", HELP_CLOSE_X, HELP_CLOSE_Y - 8, HELP_CLOSE_W - 20, 1.1 );
}


void drawHelpPage() {
    helpCenter = { 0, 0 };
    helpScale = 1;
    helpHalfW = 640;
    helpHalfH = 360;
    drawHelp( false );
}


static void drawFingers() {
    double scale = HetuwMod::zoomScale;
    for( const Finger &f : recognizer.getFingers() ) {
        if( f.role == GestureRecognizer::STEER ) {
            setDrawColor( 1, 1, 1, 0.15 );
            drawCircle( toWorld( f.startX, f.startY ), 60 * scale );
            setDrawColor( 0, 0, 0, 0.9 );
            drawCircle( toWorld( f.x, f.y ), 31 * scale );
            setDrawColor( 0.2, 1, 0.3, 1 );
            drawCircle( toWorld( f.x, f.y ), 28 * scale );
            if( helpShown ) continue;
            setDrawColor( 0.2, 1, 0.3, 0.25 );
            drawTile( steerTarget.x, steerTarget.y );
            setDrawColor( 0, 0, 0, 0.9 );
            drawTileBorder( steerTarget.x, steerTarget.y, 4 * scale );
        }
        else if( f.role == GestureRecognizer::AIM && aimFinger == f.id ) {
            double tileX = lrint( aimPos.x / CELL_D );
            double tileY = lrint( aimPos.y / CELL_D );
            if( ! helpShown ) {
                setDrawColor( 1, 0.7, 0.1, 0.25 );
                drawTile( tileX, tileY );
                setDrawColor( 0, 0, 0, 0.9 );
                drawTileBorder( tileX, tileY, 4 * scale );
            }
            setDrawColor( 0, 0, 0, 0.9 );
            drawRect( aimPos, 21 * scale, 5 * scale );
            drawRect( aimPos, 5 * scale, 21 * scale );
            setDrawColor( 1, 0.7, 0.1, 1 );
            drawRect( aimPos, 18 * scale, 2 * scale );
            drawRect( aimPos, 2 * scale, 18 * scale );
        }
        else if( ( debug || helpShown ) && f.role != GestureRecognizer::DONE ) {
            if( f.held ) setDrawColor( 1, 0.7, 0.1, 0.4 );
            else setDrawColor( 0.3, 0.7, 1, 0.4 );
            drawCircle( toWorld( f.x, f.y ), 28 * scale );
        }
    }
}


void draw() {
    if( ! enabled || HetuwMod::ourLiveObject == NULL ) return;

    double scale = HetuwMod::zoomScale;
    if( helpShown ) {
        helpCenter = lastScreenViewCenter;
        helpScale = scale;
        helpHalfW = halfWidth();
        helpHalfH = halfHeight();
        drawHelp( true );
        drawHelpClose();
        drawFingers();
        if( menuShown ) drawMenu();
        return;
    }

    drawFingers();
    if( menuShown ) drawMenu();

#ifdef MOBILE
    // the keyboard covers the real one
    std::string typed = Phex::hasFocus ? "PHEX: " + Phex::inputText.str : HetuwMod::getTypedString();
    if( HetuwMod::livingLifePage->hetuwSayFieldIsFocused() ) {
        char *said = HetuwMod::livingLifePage->yummySayFieldText();
        typed = said;
        delete [] said;
    }
    if( ! typed.empty() || HetuwMod::livingLifePage->hetuwSayFieldIsFocused() ) {
        doublePair pos = toWorld( 0, halfHeight() - 40 );
        setDrawColor( 1, 1, 1, 0.9 );
        drawRect( pos, 420 * scale, 24 * scale );
        setDrawColor( 0, 0, 0, 1 );
        for( char &c : typed ) c = toupper( c ); // the font has no small letters
        drawLabel( typed.c_str(), pos, 820 );
    }
#endif

    const char *text = armed == ALT ? "ALT USE: SWIPE OR TAP" :
        armed == ATTACK ? "ATTACK: TAP YOUR TARGET" :
        ( debug || labelTime == noticeTime ) &&
        game_getCurrentTime() - labelTime < LABEL_SECONDS ? label : "";
    if( text[0] == '\0' ) return;

    doublePair pos = toWorld( 0, halfHeight() - 110 );
    double width = HetuwMod::livingLifePage->hetuwMeasureScaledHandwritingFont( text, scale );
    setDrawColor( 0, 0, 0, 0.8 );
    drawRect( pos, width / 2 + 10 * scale, 20 * scale );
    setDrawColor( 1, 1, 1, 1 );
    drawLabel( text, pos, 600 );
}


void reset() {
#ifdef MOBILE
    AndroidTouch t;
    while( androidNextTouch( &t ) ) {}
#endif
    initDrawUtils(); // nothing else does, and drawCircle needs it
    recognizer.reset();
    label[0] = '\0';
    armed = NOTHING;
    waiting.clear();
    menuShown = false;
    helpShown = false;
    aimFinger = -1;
    freePresses.clear();
}

}
