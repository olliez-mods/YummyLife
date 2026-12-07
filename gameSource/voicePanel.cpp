#include "voicePanel.h"

#include "voiceChat.h"
#include "voiceAudio.h"
#include "hetuwmod.h"
#include "hetuwFont.h"
#include "musicPlayer.h"
#include "objectBank.h"
#include "soundBank.h"

#include <algorithm>
#include <functional>
#include <math.h>
#include <time.h>
#include <vector>

#include <nlohmann/json.hpp>

#include "minorGems/game/game.h"
#include "minorGems/game/gameGraphics.h"
#include "minorGems/game/drawUtils.h"
#include "minorGems/util/SettingsManager.h"

using json = nlohmann::json;

extern doublePair lastScreenViewCenter;
extern float musicLoudness;

namespace VoicePanel {

// sizes before scaling
static const double WIDTH = 1080;
static const double HEIGHT = 660;
static const double ROW = 32;
static const int ROWS = 10;
static const int PLAYER_ROWS = 12;           // headings included
static const int SERVER_PAGE = 50;           // must be a multiple of ROWS
static const int MIC_ROWS = 4;
static const int THRESHOLD_STEP = 5;
static const int VOLUME_STEP = 10;
static const int SENSITIVITY_STEP = 25;
static const double LOOK_SECONDS = 1;        // how often to see who is around
static const double PLAYERS_REFRESH = 20;
static const double MESSAGE_SECONDS = 6;

enum Tab { PLAYERS, ME, AUDIO, TAB_COUNT };
static const char *TAB_NAMES[TAB_COUNT] = { "Players", "Me", "Audio" };
// the pages of the Me tab: your status, then your lists
static const char *LIST_NAMES[3] = { "vouches", "reports", "mutes" };
static const char *PAGE_TITLES[4] = { "Status", "Vouches", "Reports", "Mutes" };

struct Hit {
    double left, bottom, right, top;
    std::function<void()> action;
};

static bool open = false;
static bool pressed = false;
static Tab tab = PLAYERS;
static int list = -1;                        // on the Me tab, -1 for status
static int page = 0;
static std::vector<VoiceChat::Person> people; // in sight, for the Players tab
static double lookedAt = 0;
static std::vector<std::string> mics;        // for the Audio tab
static SoundUsage testSound = blankSoundUsage;
static double requestedAt = 0;

static json status;                          // null until the server sends it
static json items = json::array();           // one server page
static int itemsOffset = 0;
static int total = 0;
static bool loaded = false;
static json recent = json::array();          // recently heard, newest first
static bool recentLoaded = false;

static std::string confirmAccount;           // report waiting for a yes
static std::string confirmName;
static bool showHelp = false;               // the how vouching works screen
static std::string message;
static double messageAt = 0;

static std::vector<Hit> hits;
static double unit = 1;                      // scale of the panel
static doublePair corner;                    // top left


static bool showsRows() {
    if( tab == ME ) {
        return list >= 0;
        }
    return tab == PLAYERS && !status.is_null() && status.value( "access", false );
    }


static void request() {
    requestedAt = game_getCurrentTime();
    if( !VoiceChat::isOnline() || !showsRows() ) {
        return;
        }
    if( tab == PLAYERS ) {
        json accounts = json::array();
        for( size_t i = 0; i < people.size(); i++ ) {
            accounts.push_back( people[i].account );
            }
        json users = { { "type", "users" }, { "accounts", accounts } };
        VoiceChat::sendCommand( users.dump() );
        json heard = { { "type", "list" }, { "offset", 0 }, { "what", "heard" } };
        VoiceChat::sendCommand( heard.dump() );
        return;
        }
    int offset = page * ROWS / SERVER_PAGE * SERVER_PAGE;
    json out = { { "type", "list" }, { "offset", offset }, { "what", LIST_NAMES[list] } };
    VoiceChat::sendCommand( out.dump() );
    }


// true if the people in sight changed
static bool look() {
    lookedAt = game_getCurrentTime();
    std::vector<VoiceChat::Person> now = VoiceChat::peopleInSight();
    bool changed = now.size() != people.size();
    for( size_t i = 0; !changed && i < now.size(); i++ ) {
        changed = now[i].account != people[i].account;
        }
    people = now;
    return changed;
    }


static void reload() {
    items = json::array();
    total = 0;
    loaded = false;
    recent = json::array();
    recentLoaded = false;
    if( tab == PLAYERS ) {
        look();
        }
    if( tab == AUDIO ) {
        mics = VoiceAudio::microphones();
        }
    request();
    }


static void showTab( Tab inTab ) {
    tab = inTab;
    page = 0;
    confirmAccount = "";
    showHelp = false;
    reload();
    }


static int rowsPerPage() {
    return tab == AUDIO ? MIC_ROWS : tab == PLAYERS ? PLAYER_ROWS : ROWS;
    }


static void turnPage( int inDirection ) {
    int last = std::max( 0, ( total - 1 ) / rowsPerPage() );
    int wanted = std::max( 0, std::min( last, page + inDirection ) );
    if( wanted == page ) {
        return;
        }
    page = wanted;
    if( tab == ME && list >= 0 && ( page * ROWS < itemsOffset || page * ROWS >= itemsOffset + SERVER_PAGE ) ) {
        loaded = false;
        request();
        }
    }


static void act( const char *inType, const std::string &inAccount ) {
    json out = { { "type", inType }, { "account", inAccount } };
    VoiceChat::sendCommand( out.dump() );
    }


void close() {
    open = false;
    confirmAccount = "";
    showHelp = false;
    hits.clear();
    }


void toggle() {
    if( open ) {
        close();
        return;
        }
    open = true;
    message = "";
    showTab( PLAYERS );
    }


bool isOpen() {
    return open;
    }


void forget() {
    status = json();
    items = json::array();
    total = 0;
    loaded = false;
    recent = json::array();
    recentLoaded = false;
    confirmAccount = "";
    }


static std::string reasonText( const std::string &inReason ) {
    if( inReason == "no_access" ) return "You need access to do that";
    if( inReason == "no_slots" ) return "You have no vouches left, take one back first";
    if( inReason == "already_vouched" ) return "You already vouch for them";
    if( inReason == "already_reported" ) return "You already reported them";
    if( inReason == "target_has_no_access" ) return "They have no access to report";
    if( inReason == "yourself" ) return "That is you";
    if( inReason == "too_fast" ) return "Slow down a moment";
    return "That did not work: " + inReason;
    }


void onMessage( const std::string &inLine ) {
    try {
        json in = json::parse( inLine );
        std::string type = in.at( "type" ).get<std::string>();
        if( type == "status" ) {
            bool had = !status.is_null() && status.value( "access", false );
            status = in;
            if( open && !loaded && had != status.value( "access", false ) ) {
                request();
                }
            }
        // answers to something no longer on screen are ignored
        else if( type == "users" ) {
            if( tab == PLAYERS ) {
                items = in.at( "items" );
                loaded = true;
                }
            }
        else if( type == "list" && in.at( "what" ) == "heard" ) {
            if( tab == PLAYERS ) {
                recent = in.at( "items" );
                recentLoaded = true;
                }
            }
        else if( type == "list" ) {
            if( tab != ME || list < 0 || in.at( "what" ) != LIST_NAMES[list] ) {
                return;
                }
            items = in.at( "items" );
            loaded = true;
            itemsOffset = in.at( "offset" ).get<int>();
            total = in.at( "total" ).get<int>();
            int last = std::max( 0, ( total - 1 ) / ROWS );
            if( page > last ) {
                page = last;
                request();
                }
            }
        else if( type == "ok" ) {
            message = "";
            if( open ) {
                request();
                }
            }
        else if( type == "failed" ) {
            message = reasonText( in.value( "reason", std::string() ) );
            messageAt = game_getCurrentTime();
            }
        }
    catch( const std::exception & ) {
        message = "The voice server sent something unreadable";
        messageAt = game_getCurrentTime();
        }
    }


// the font only has plain characters, and byte 7 starts a color code
static std::string plain( const std::string &inText ) {
    std::string out;
    for( size_t i = 0; i < inText.size(); i++ ) {
        unsigned char c = (unsigned char)inText[i];
        if( c >= 32 && c < 127 ) {
            out += (char)c;
            }
        }
    return out;
    }


static std::string nameOf( const json &inItem ) {
    std::string name = plain( inItem.value( "name", std::string() ) );
    return name.empty() ? "(no name)" : name;
    }


// from the top left corner, y going down
static doublePair at( double inX, double inY ) {
    doublePair p = { corner.x + inX * unit, corner.y - inY * unit };
    return p;
    }


static void box( double inX, double inY, double inWidth, double inHeight ) {
    drawRect( at( inX + inWidth / 2, inY + inHeight / 2 ),
              inWidth / 2 * unit, inHeight / 2 * unit );
    }


static void text( const std::string &inText, double inX, double inY,
                  TextAlignment inAlign = alignLeft ) {
    HetuwMod::customFont->drawString( inText.c_str(), at( inX, inY ), inAlign );
    }


// inY is the middle of the button
static void button( const std::string &inLabel, double inX, double inY, double inWidth,
                    std::function<void()> inAction, bool inLit = false ) {
    int mouseX, mouseY;
    HetuwMod::livingLifePage->hetuwGetMouseXY( mouseX, mouseY );
    doublePair low = at( inX, inY + 13 );
    doublePair high = at( inX + inWidth, inY - 13 );
    bool over = mouseX >= low.x && mouseX <= high.x && mouseY >= low.y && mouseY <= high.y;

    if( inLit ) setDrawColor( 0.1f, 0.45f, 0.7f, 1 );
    else if( over ) setDrawColor( 0.4f, 0.4f, 0.45f, 1 );
    else setDrawColor( 0.22f, 0.22f, 0.26f, 1 );
    box( inX, inY - 13, inWidth, 26 );
    setDrawColor( 1, 1, 1, 1 );
    text( inLabel, inX + inWidth / 2, inY, alignCenter );
    Hit hit = { low.x, low.y, high.x, high.y, inAction };
    hits.push_back( hit );
    }


static void speakerButton( double inX, double inY, bool inMuted,
                           std::function<void()> inAction ) {
    button( "", inX, inY, 40, inAction );
    if( inMuted ) {
        setDrawColor( 0.35f, 0.1f, 0.1f, 1 );
        box( inX, inY - 13, 40, 26 );
        }
    setDrawColor( 1, 1, 1, 1 );
    VoiceChat::drawSpeaker( at( inX + 20, inY ), 0.7 * unit, false, inMuted, false );
    setDrawColor( 1, 1, 1, 1 );
    }


static void muteButton( const std::string &inAccount, double inY, bool inMuted ) {
    const char *type = inMuted ? "unmute" : "mute";
    speakerButton( 852, inY, inMuted, [type, inAccount]() { act( type, inAccount ); } );
    }


static void drawMe() {
    if( status.is_null() ) {
        text( "Waiting for your status...", 30, 140 );
        return;
        }
    double y = 190;
    bool access = status.value( "access", false );
    std::string standing = access ? "Yes" : "No, ask somebody with access to vouch for you";
    if( status.value( "blocked", false ) ) standing = "No, blocked by an admin";
    else if( status.value( "seeder", false ) ) standing = "Yes, always (seeder)";
    else if( status.value( "staff", false ) ) standing = "Yes, always (staff)";
    text( "Access: " + standing, 30, y );
    y += ROW;
    char line[128];
    snprintf( line, sizeof( line ), "Score: %.1f  (above 0 gives access)",
              status.value( "score", 0.0 ) );
    text( line, 30, y );
    y += ROW;
    snprintf( line, sizeof( line ), "Reports on you: %d", status.value( "reports", 0 ) );
    text( line, 30, y );
    y += ROW;
    snprintf( line, sizeof( line ), "Reports on people you vouched for: %d",
              status.value( "penalties", 0 ) );
    text( line, 30, y );
    y += ROW;
    if( status.count( "slots_left" ) && status["slots_left"].is_number() ) {
        snprintf( line, sizeof( line ), "Vouches you can still give: %d",
                  status["slots_left"].get<int>() );
        }
    else {
        snprintf( line, sizeof( line ), "Vouches you can still give: unlimited" );
        }
    text( line, 30, y );
    y += ROW * 1.5;

    json by = status.value( "vouched_by", json::array() );
    text( by.empty() ? "Nobody has vouched for you yet" : "Vouched for by:", 30, y );
    const size_t SHOWN = 10;
    for( size_t i = 0; i < by.size() && i < SHOWN; i++ ) {
        bool counting = by[i].value( "counting", false );
        if( !counting ) setDrawColor( 0.6f, 0.6f, 0.6f, 1 );
        // two columns
        text( nameOf( by[i] ) + ( counting ? "" : " (not counting)" ),
              50 + ( i % 2 ) * 430, y + ROW * 0.9 * ( 1 + i / 2 ) );
        setDrawColor( 1, 1, 1, 1 );
        }
    if( by.size() > SHOWN ) {
        snprintf( line, sizeof( line ), "and %d more", (int)( by.size() - SHOWN ) );
        text( line, 50, y + ROW * 0.9 * ( 2 + SHOWN / 2 ) );
        }
    }


static std::string agoText( const json &inItem ) {
    long seconds = (long)time( NULL ) - inItem.value( "last", 0L );
    if( seconds < 90 ) return "just now";
    if( seconds < 5400 ) return std::to_string( seconds / 60 ) + " min ago";
    return std::to_string( seconds / 3600 ) + " h ago";
    }


static std::string fitted( const std::string &inText, double inWidth, size_t inMost = 32 ) {
    // wide letters would run into the next column
    std::string out = inText.substr( 0, inMost );
    while( out.size() > 1 && HetuwMod::customFont->measureString( out.c_str() ) > inWidth * unit ) {
        out.erase( out.size() - 1 );
        }
    return out;
    }


static void drawVolume( const std::string &inAccount, double inY ) {
    int percent = VoiceChat::playerVolume( inAccount );
    button( "-", 906, inY, 32, [inAccount, percent]() {
            VoiceChat::setPlayerVolume( inAccount, percent - VOLUME_STEP );
            } );
    button( "+", 1018, inY, 32, [inAccount, percent]() {
            VoiceChat::setPlayerVolume( inAccount, percent + VOLUME_STEP );
            } );
    setDrawColor( 1, 1, 1, percent == 100 ? 0.6f : 1 );
    text( std::to_string( percent ) + "%", 978, inY, alignCenter );
    setDrawColor( 1, 1, 1, 1 );
    }


enum RowKind { LISTED, IN_SIGHT, RECENT };


// inCharacter is their name in game, only known for people in sight
static void drawRow( const json &inItem, double inY, RowKind inKind,
                     const std::string &inCharacter = "" ) {
    std::string account = inItem.value( "account", std::string() );
    std::string name = nameOf( inItem );
    bool theirAccess = inItem.value( "access", false );
    bool vouched = inItem.value( "vouched", false );
    bool reported = inItem.value( "reported", false );
    bool muted = inItem.value( "muted", false );
    bool myAccess = !status.is_null() && status.value( "access", false );
    bool self = !status.is_null() && status.value( "account", std::string() ) == account;
    bool slots = status.is_null() || !status.count( "slots_left" )
        || !status["slots_left"].is_number() || status["slots_left"].get<int>() > 0;

    bool listed = inKind == LISTED;
    setDrawColor( 1, 1, 1, 1 );
    text( fitted( name, listed ? 290 : 210 ), 30, inY );
    setDrawColor( 0.6f, 0.6f, 0.6f, 1 );
    if( inKind == IN_SIGHT ) {
        text( fitted( inCharacter.empty() ? "(unnamed)" : plain( inCharacter ), 190 ), 250, inY );
        }
    else if( inKind == RECENT ) {
        text( agoText( inItem ), 250, inY );
        }
    else {
        text( plain( account ).substr( 0, 6 ), 330, inY );
        }
    if( theirAccess ) setDrawColor( 0.4f, 0.9f, 0.4f, 1 );
    text( theirAccess ? "access" : "no access", listed ? 430 : 450, inY );
    setDrawColor( 1, 1, 1, 1 );
    if( self ) {
        text( "you", 640, inY );
        return;
        }

    if( !vouched && myAccess && slots ) {
        button( "Vouch", 550, inY, 108, [account]() { act( "vouch", account ); } );
        }
    // Unreport, Unvouch and Report share a slot, so Vouch never moves
    if( reported ) {
        button( "Unreport", 666, inY, 116, [account]() { act( "unreport", account ); } );
        }
    else if( vouched ) {
        button( "Unvouch", 666, inY, 116, [account]() { act( "unvouch", account ); } );
        }
    else if( myAccess && theirAccess ) {
        button( "Report", 666, inY, 116, [account, name]() {
                confirmAccount = account;
                confirmName = name;
                } );
        }
    muteButton( account, inY, muted );
    if( !listed ) {
        drawVolume( account, inY );
        }
    }


static void drawPages() {
    int pages = ( total + rowsPerPage() - 1 ) / rowsPerPage();
    if( pages > 1 ) {
        char line[64];
        snprintf( line, sizeof( line ), "page %d / %d", page + 1, pages );
        setDrawColor( 1, 1, 1, 1 );
        text( line, WIDTH - 140, HEIGHT - 26, alignCenter );
        button( "<", WIDTH - 250, HEIGHT - 26, 40, []() { turnPage( -1 ); } );
        button( ">", WIDTH - 70, HEIGHT - 26, 40, []() { turnPage( 1 ); } );
        }
    }


static void drawPerson( const VoiceChat::Person &inPerson, double inY ) {
    for( size_t i = 0; i < items.size(); i++ ) {
        if( items[i].value( "account", std::string() ) == inPerson.account ) {
            drawRow( items[i], inY, IN_SIGHT, inPerson.character );
            return;
            }
        }
    setDrawColor( 0.6f, 0.6f, 0.6f, 1 );
    text( plain( inPerson.account ).substr( 0, 6 ), 30, inY );
    text( fitted( plain( inPerson.character ), 190 ), 250, inY );
    text( loaded ? "not known to voice yet" : "loading...", 450, inY );
    }


static void drawHeading( const char *inText, double inY, bool inVolume ) {
    setDrawColor( 0.45f, 0.75f, 1, 1 );
    text( inText, 30, inY );
    if( inVolume ) {
        text( "Volume", 978, inY, alignCenter );
        }
    }


static void drawNote( const char *inText, double inY ) {
    setDrawColor( 0.6f, 0.6f, 0.6f, 1 );
    text( inText, 30, inY );
    }


// people in sight, then whoever else you heard lately, paged as one list
static void drawPlayers( double inTop ) {
    std::vector<std::function<void( double )> > lines;

    lines.push_back( []( double y ) { drawHeading( "Nearby", y, true ); } );
    if( people.empty() ) {
        lines.push_back( []( double y ) { drawNote( "No Phex users in sight.", y ); } );
        }
    for( size_t i = 0; i < people.size(); i++ ) {
        lines.push_back( [i]( double y ) { drawPerson( people[i], y ); } );
        }

    lines.push_back( []( double y ) { drawHeading( "Recently heard", y, false ); } );
    size_t before = lines.size();
    for( size_t i = 0; i < recent.size(); i++ ) {
        std::string account = recent[i].value( "account", std::string() );
        bool inSight = false;
        for( size_t k = 0; k < people.size() && !inSight; k++ ) {
            inSight = people[k].account == account;
            }
        if( !inSight ) {
            lines.push_back( [i]( double y ) { drawRow( recent[i], y, RECENT ); } );
            }
        }
    if( lines.size() == before ) {
        lines.push_back( []( double y ) {
                drawNote( recentLoaded ? "Nobody else in the last day." : "Loading...", y );
                } );
        }

    total = (int)lines.size();
    page = std::min( page, ( total - 1 ) / PLAYER_ROWS );
    for( int i = 0; i < PLAYER_ROWS && page * PLAYER_ROWS + i < total; i++ ) {
        lines[page * PLAYER_ROWS + i]( inTop + i * ( ROW + 2 ) );
        }
    setDrawColor( 1, 1, 1, 1 );
    drawPages();
    }


static void drawRows( double inTop ) {
    if( tab == PLAYERS ) {
        drawPlayers( inTop );
        return;
        }
    if( !loaded ) {
        text( "Loading...", 30, inTop );
        return;
        }
    if( total == 0 ) {
        text( "Nothing here", 30, inTop );
        return;
        }
    for( int i = 0; i < ROWS; i++ ) {
        int index = page * ROWS + i - itemsOffset;
        if( index >= 0 && index < (int)items.size() ) {
            drawRow( items[index], inTop + i * ( ROW + 2 ), LISTED );
            }
        }
    drawPages();
    }


static void drawMeter( double inY ) {
    const double LEFT = 250, LENGTH = 500;
    const double GOOD = 0.6, LOUD = 0.95;    // of a 60 dB scale
    double level = VoiceAudio::microphoneLevel() / 32767.0;
    double fill = level > 0 ? std::max( 0.0, std::min( 1.0, 1 + log10( level ) / 3 ) ) : 0;

    setDrawColor( 0.15f, 0.15f, 0.18f, 1 );
    box( LEFT, inY - 10, LENGTH, 20 );
    // where normal speech should land
    setDrawColor( 0.12f, 0.28f, 0.14f, 1 );
    box( LEFT + LENGTH * GOOD, inY - 10, LENGTH * ( LOUD - GOOD ), 20 );

    if( fill > LOUD ) setDrawColor( 0.95f, 0.35f, 0.3f, 1 );
    else if( fill > GOOD ) setDrawColor( 0.35f, 0.9f, 0.4f, 1 );
    else setDrawColor( 0.55f, 0.65f, 0.8f, 1 );
    box( LEFT, inY - 6, LENGTH * fill, 12 );
    if( VoiceAudio::autoMic() ) {
        // the auto mic opens past this line
        setDrawColor( 1, 1, 1, 1 );
        box( LEFT + LENGTH * VoiceAudio::threshold() / 100.0 - 1.5, inY - 13, 3, 26 );
        }
    setDrawColor( 1, 1, 1, 1 );
    if( VoiceAudio::isSending() ) {
        text( "sending", LEFT + LENGTH + 20, inY );
        }
    else if( VoiceChat::isMuted() ) {
        setDrawColor( 1, 0.62f, 0.1f, 1 );
        text( "muted", LEFT + LENGTH + 20, inY );
        setDrawColor( 1, 1, 1, 1 );
        }
    }


static void playTestSound() {
    if( testSound.numSubSounds > 0 ) {
        doublePair center = { 0, 0 };
        playSound( testSound, center );
        }
    }


// a person's use sound, as the settings page picks
static void keepTestSound() {
    for( int i = 0; i < 10 && testSound.numSubSounds == 0; i++ ) {
        int id = getRandomPersonObject();
        if( id <= 0 ) {
            continue;
            }
        ObjectRecord *person = getObject( id );
        if( person->usingSound.numSubSounds >= 1 ) {
            testSound = copyUsage( person->usingSound );
            testSound.numSubSounds = 1;
            testSound.volumes[0] = 1.0;
            }
        }
    if( testSound.numSubSounds > 0 ) {
        markSoundUsageLive( testSound );
        }
    }


static void setGameVolume( int inPercent ) {
    setSoundEffectsLoudness( inPercent / 100.0 );
    playTestSound();
    }


static void setMusicVolume( int inPercent ) {
    musicLoudness = inPercent / 100.0f;
    SettingsManager::setSetting( "musicLoudness", musicLoudness );
    setMusicLoudness( musicLoudness, true );
    }


// single steps below one block
static int nextVolume( int inPercent, int inDirection, int inMax, bool inFine ) {
    if( inFine && ( inDirection > 0 ? inPercent < VOLUME_STEP : inPercent <= VOLUME_STEP ) ) {
        return std::max( 0, inPercent + inDirection );
        }
    int next = inPercent + inDirection * VOLUME_STEP;
    return std::max( inFine ? VOLUME_STEP : 0, std::min( inMax, next ) );
    }


// one block per step, click one to jump there
static void volumeRow( const char *inName, double inY, int inPercent, int inMax,
                       std::function<void( int )> inSet, bool inFine = false ) {
    const double LEFT = 305, LENGTH = 400;
    int count = inMax / VOLUME_STEP;
    double each = LENGTH / count;

    setDrawColor( 1, 1, 1, 1 );
    text( inName, 30, inY );
    button( "-", 250, inY, 40,
            [=]() { inSet( nextVolume( inPercent, -1, inMax, inFine ) ); } );
    button( "+", 720, inY, 40,
            [=]() { inSet( nextVolume( inPercent, 1, inMax, inFine ) ); } );
    for( int i = 0; i < count; i++ ) {
        int value = ( i + 1 ) * VOLUME_STEP;
        if( value > inPercent ) setDrawColor( 0.18f, 0.18f, 0.22f, 1 );
        else if( value > 100 ) setDrawColor( 1, 0.62f, 0.1f, 1 );
        else setDrawColor( 0.2f, 0.6f, 0.85f, 1 );
        double x = LEFT + i * each;
        box( x + 1, inY - 8, each - 2, 16 );
        int into = inPercent - ( value - VOLUME_STEP );
        if( into > 0 && into < VOLUME_STEP ) {
            setDrawColor( 0.2f, 0.6f, 0.85f, 1 );
            box( x + 1, inY - 8, ( each - 2 ) * into / VOLUME_STEP, 16 );
            }
        doublePair low = at( x, inY + 13 );
        doublePair high = at( x + each, inY - 13 );
        Hit hit = { low.x, low.y, high.x, high.y, [=]() { inSet( value ); } };
        hits.push_back( hit );
        }
    setDrawColor( 1, 1, 1, 1 );
    if( inMax > 100 ) {
        // normal volume
        box( LEFT + each * 100 / VOLUME_STEP - 1, inY - 13, 2, 26 );
        }
    char line[16];
    snprintf( line, sizeof( line ), "%d%%", inPercent );
    text( line, 780, inY );
    }


// the level to come back to is remembered under inSetting
static void loudnessRow( const char *inName, double inY, int inPercent,
                         const char *inSetting, std::function<void( int )> inSet ) {
    volumeRow( inName, inY, inPercent, 100, inSet, true );
    speakerButton( 850, inY, inPercent == 0, [=]() {
            if( inPercent > 0 ) {
                SettingsManager::setSetting( inSetting, inPercent );
                inSet( 0 );
                return;
                }
            int before = SettingsManager::getIntSetting( inSetting, 100 );
            inSet( before > 0 ? std::min( before, 100 ) : 100 );
            } );
    }


static void drawAudio() {
    char line[64];
    keepTestSound();
    volumeRow( "Voice chat", 140, VoiceAudio::volume(), 300,
               []( int percent ) { VoiceAudio::setVolume( percent ); } );
    loudnessRow( "Game sounds", 176, (int)lround( getSoundEffectsLoudness() * 100 ),
                 "yumVoiceGameUnmuted", setGameVolume );
    loudnessRow( "Music", 212, (int)lround( musicLoudness * 100 ),
                 "yumVoiceMusicUnmuted", setMusicVolume );
    setDrawColor( 0.35f, 0.35f, 0.4f, 1 );
    box( 30, 238, WIDTH - 60, 2 );
    setDrawColor( 1, 1, 1, 1 );

    int boost = VoiceAudio::sensitivity();
    snprintf( line, sizeof( line ), "Mic sensitivity: %d%%", boost );
    text( line, 30, 266 );
    button( "-", 250, 266, 40, [boost]() { VoiceAudio::setSensitivity( boost - SENSITIVITY_STEP ); } );
    button( "+", 300, 266, 40, [boost]() { VoiceAudio::setSensitivity( boost + SENSITIVITY_STEP ); } );
    setDrawColor( 0.6f, 0.6f, 0.6f, 1 );
    text( "Raise it if you are quiet or the mic will not open.", 360, 266 );
    setDrawColor( 1, 1, 1, 1 );

    bool automatic = VoiceAudio::autoMic();
    text( "Talking:", 30, 304 );
    button( "Push to talk", 250, 304, 180, []() { VoiceAudio::setAutoMic( false ); }, !automatic );
    button( "Auto mic", 440, 304, 150, []() { VoiceAudio::setAutoMic( true ); }, automatic );

    text( "Mic level:", 30, 344 );
    if( VoiceAudio::hasMicrophone() ) {
        drawMeter( 344 );
        }
    else {
        setDrawColor( 0.6f, 0.6f, 0.6f, 1 );
        text( VoiceChat::isOnline() ? "No microphone could be opened" : "Shown once voice is connected",
              250, 344 );
        setDrawColor( 1, 1, 1, 1 );
        }

    if( automatic ) {
        int at = VoiceAudio::threshold();
        text( "Opens at:", 30, 380 );
        button( "-", 250, 380, 40, [at]() { VoiceAudio::setThreshold( at - THRESHOLD_STEP ); } );
        button( "+", 300, 380, 40, [at]() { VoiceAudio::setThreshold( at + THRESHOLD_STEP ); } );
        setDrawColor( 0.6f, 0.6f, 0.6f, 1 );
        text( std::string( "Put the white line just under your voice. " )
              + (char)HetuwMod::charKey_VoiceTalk + " mutes.", 360, 380 );
        }
    else {
        setDrawColor( 0.6f, 0.6f, 0.6f, 1 );
        text( std::string( "Hold " ) + (char)HetuwMod::charKey_VoiceTalk
              + " to talk. Speaking normally should reach the green.", 30, 380 );
        }
    setDrawColor( 1, 1, 1, 1 );

    text( "Microphone:", 30, 420 );
    button( "Refresh", WIDTH - 150, 420, 120, []() { mics = VoiceAudio::microphones(); } );
    std::string chosen = VoiceAudio::microphone();
    total = (int)mics.size() + 1;
    page = std::min( page, ( total - 1 ) / MIC_ROWS );
    bool found = chosen.empty();
    for( size_t i = 0; i < mics.size(); i++ ) {
        found = found || mics[i] == chosen;
        }
    for( int i = 0; i < MIC_ROWS && page * MIC_ROWS + i < total; i++ ) {
        int index = page * MIC_ROWS + i;
        std::string name = index == 0 ? "" : mics[index - 1];
        double y = 456 + i * ( ROW + 2 );
        bool inUse = name == chosen;
        button( inUse ? "In use" : "Use", 30, y, 100,
                [name]() { VoiceAudio::setMicrophone( name ); }, inUse );
        setDrawColor( 1, 1, 1, 1 );
        text( index == 0 ? "System default" : fitted( plain( name ), 740, 70 ), 150, y );
        }
    if( !found ) {
        setDrawColor( 1, 0.6f, 0.3f, 1 );
        text( "Your chosen mic is missing, using the default.", 30, HEIGHT - 56 );
        setDrawColor( 1, 1, 1, 1 );
        }
    drawPages();
    }


static void drawHelp() {
    static const char *LINES[] = {
        "Voice access is built from trust.",
        "",
        "To talk and listen you need somebody who already has access to vouch",
        "for you. Once they do, you are in.",
        "",
        "You can vouch for people too, but only for people you trust. If somebody",
        "you vouched for gets reported, it counts against you as well, and",
        "enough reports can cost you your own access.",
        "",
        "If somebody is causing trouble, you can report them. Reports count",
        "against them and against whoever vouched for them.",
        "",
        "You have a limited number of vouches. Taking one back frees it up.",
        "Losing access is not permanent, it can come back if vouches are",
        "added or reports are withdrawn.",
        };
    double y = 150;
    for( size_t i = 0; i < sizeof( LINES ) / sizeof( LINES[0] ); i++ ) {
        text( LINES[i], 30, y );
        y += ROW * 0.8;
        }
    button( "Back", WIDTH / 2 - 85, HEIGHT - 70, 170, []() { showHelp = false; } );
    }


static void drawBody() {
    if( showHelp ) {
        drawHelp();
        return;
        }
    // usable before voice is on or connected
    if( tab == AUDIO ) {
        drawAudio();
        return;
        }
    if( !VoiceChat::isOn() ) {
        text( "Voice chat is off.", WIDTH / 2, 220, alignCenter );
        button( "Turn voice on", WIDTH / 2 - 100, 280, 200, []() { VoiceChat::toggle(); } );
        return;
        }
    if( !VoiceChat::isOnline() ) {
        text( "Not connected yet.", 30, 140 );
        return;
        }
    if( !confirmAccount.empty() ) {
        text( "Report " + confirmName + "?", WIDTH / 2, 220, alignCenter );
        text( "It counts against them and against whoever vouched for them.",
              WIDTH / 2, 262, alignCenter );
        std::string account = confirmAccount;
        button( "Yes, report", WIDTH / 2 - 190, 330, 170, [account]() {
                act( "report", account );
                confirmAccount = "";
                } );
        button( "Cancel", WIDTH / 2 + 20, 330, 170, []() { confirmAccount = ""; } );
        return;
        }
    double top = 140;
    if( tab == ME ) {
        for( int i = 0; i < 4; i++ ) {
            button( PAGE_TITLES[i], 30 + i * 150, 140, 140, [i]() {
                    list = i - 1;
                    page = 0;
                    reload();
                    }, list == i - 1 );
            }
        setDrawColor( 1, 1, 1, 1 );
        if( list < 0 ) {
            drawMe();
            return;
            }
        top = 180;
        }
    else if( !showsRows() ) {
        text( "You need access first, ask somebody to vouch for you.", 30, 140 );
        return;
        }
    setDrawColor( 1, 1, 1, 1 );
    drawRows( top );
    }


void draw() {
    if( !open ) {
        return;
        }
    double now = game_getCurrentTime();
    if( tab == PLAYERS && now - lookedAt > LOOK_SECONDS && look() ) {
        request();
        }
    else if( VoiceChat::isOnline() && showsRows()
             && now - requestedAt > ( loaded ? PLAYERS_REFRESH : 3 )
             && ( tab == PLAYERS || !loaded ) ) {
        request();
        }

    unit = std::min( (double)HetuwMod::guiScale,
                     std::min( HetuwMod::viewWidth * 0.95 / WIDTH,
                               HetuwMod::viewHeight * 0.95 / HEIGHT ) );
    corner.x = lastScreenViewCenter.x - WIDTH / 2 * unit;
    corner.y = lastScreenViewCenter.y + HEIGHT / 2 * unit;
    hits.clear();

    HetuwFont *font = HetuwMod::customFont;
    double oldScale = font->hetuwGetScaleFactor();
    font->hetuwSetScaleFactor( oldScale * 20 * unit / font->getFontHeight() );

    setDrawColor( 0.35f, 0.35f, 0.4f, 1 );
    box( -3, -3, WIDTH + 6, HEIGHT + 6 );
    setDrawColor( 0.05f, 0.05f, 0.07f, 0.96f );
    box( 0, 0, WIDTH, HEIGHT );

    bool on = VoiceChat::isOn();
    button( on ? "Voice: ON" : "Voice: OFF", 20, 30, 150,
            []() { VoiceChat::toggle(); }, on );
    setDrawColor( 1, 1, 1, 1 );
    text( plain( VoiceChat::statusText() ).substr( 0, 60 ), 190, 30 );
    button( "X", WIDTH - 60, 30, 40, []() { close(); } );
    button( "How does vouching work?", WIDTH - 330, 78, 310,
            []() { showHelp = !showHelp; confirmAccount = ""; }, showHelp );
    for( int i = 0; i < TAB_COUNT; i++ ) {
        button( TAB_NAMES[i], 20 + i * 160, 78, 150,
                [i]() { showTab( (Tab)i ); }, tab == i );
        }
    setDrawColor( 0.35f, 0.35f, 0.4f, 1 );
    box( 0, 102, WIDTH, 2 );

    setDrawColor( 1, 1, 1, 1 );
    drawBody();

    if( !message.empty() && now - messageAt < MESSAGE_SECONDS ) {
        setDrawColor( 1, 0.6f, 0.3f, 1 );
        text( plain( message ), 30, HEIGHT - 26 );
        }
    font->hetuwSetScaleFactor( oldScale );
    }


bool mouseDown( float inX, float inY ) {
    if( !open ) {
        return false;
        }
    double right = corner.x + WIDTH * unit;
    double bottom = corner.y - HEIGHT * unit;
    if( inX < corner.x || inX > right || inY > corner.y || inY < bottom ) {
        return false;
        }
    pressed = true;
    for( size_t i = 0; i < hits.size(); i++ ) {
        const Hit &h = hits[i];
        if( inX >= h.left && inX <= h.right && inY >= h.bottom && inY <= h.top ) {
            // copied, since the action may clear the list
            std::function<void()> action = h.action;
            action();
            hits.clear();
            break;
            }
        }
    return true;
    }


bool mouseUp() {
    bool was = pressed;
    pressed = false;
    return was;
    }


bool scroll( int inDirection ) {
    if( !open ) {
        return false;
        }
    int mouseX, mouseY;
    HetuwMod::livingLifePage->hetuwGetMouseXY( mouseX, mouseY );
    if( mouseX < corner.x || mouseX > corner.x + WIDTH * unit
        || mouseY > corner.y || mouseY < corner.y - HEIGHT * unit ) {
        return false;
        }
    turnPage( inDirection > 0 ? 1 : -1 );
    return true;
    }


bool keyDown( unsigned char inASCII ) {
    if( open && inASCII == 27 ) {
        close();
        return true;
        }
    return false;
    }

}
