#include "voicePanel.h"

#include "voiceChat.h"
#include "voiceAudio.h"
#include "hetuwmod.h"
#include "hetuwFont.h"

#include <algorithm>
#include <functional>
#include <math.h>
#include <time.h>
#include <vector>

#include <nlohmann/json.hpp>

#include "minorGems/game/game.h"
#include "minorGems/game/gameGraphics.h"
#include "minorGems/game/drawUtils.h"

using json = nlohmann::json;

extern doublePair lastScreenViewCenter;

namespace VoicePanel {

// sizes before scaling
static const double WIDTH = 920;
static const double HEIGHT = 560;
static const double ROW = 32;
static const int ROWS = 10;
static const int SERVER_PAGE = 50;           // must be a multiple of ROWS
static const int MIC_ROWS = 5;
static const int THRESHOLD_STEP = 5;
static const int VOLUME_STEP = 10;
static const double LOOK_SECONDS = 1;        // how often to see who is around
static const double HEARD_REFRESH = 10;
static const double NEARBY_REFRESH = 20;
static const double MESSAGE_SECONDS = 6;

enum Tab { NEARBY, HEARD, LISTS, AUDIO, ME, TAB_COUNT };
static const char *TAB_NAMES[TAB_COUNT] = { "Nearby", "Heard", "My lists", "Audio", "Me" };
static const char *LIST_NAMES[3] = { "vouches", "reports", "mutes" };
static const char *LIST_TITLES[3] = { "Vouches", "Reports", "Mutes" };

struct Hit {
    double left, bottom, right, top;
    std::function<void()> action;
};

static bool open = false;
static bool pressed = false;
static Tab tab = NEARBY;
static int list = 0;
static int page = 0;
static std::vector<VoiceChat::Person> people; // in sight, for the Nearby tab
static double lookedAt = 0;
static std::vector<std::string> mics;        // for the Audio tab
static double requestedAt = 0;

static json status;                          // null until the server sends it
static json items = json::array();           // one server page
static int itemsOffset = 0;
static int total = 0;
static bool loaded = false;

static std::string confirmAccount;           // report waiting for a yes
static std::string confirmName;
static std::string message;
static double messageAt = 0;

static std::vector<Hit> hits;
static double unit = 1;                      // scale of the panel
static doublePair corner;                    // top left


static bool showsRows() {
    if( tab == LISTS ) {
        return true;
        }
    return ( tab == HEARD || tab == NEARBY ) && !status.is_null()
        && status.value( "access", false );
    }


static void request() {
    requestedAt = game_getCurrentTime();
    if( !VoiceChat::isOnline() || !showsRows() ) {
        return;
        }
    int offset = page * ROWS / SERVER_PAGE * SERVER_PAGE;
    json out;
    if( tab == NEARBY ) {
        json accounts = json::array();
        for( size_t i = 0; i < people.size(); i++ ) {
            accounts.push_back( people[i].account );
            }
        out = { { "type", "users" }, { "accounts", accounts } };
        }
    else {
        out = { { "type", "list" }, { "offset", offset },
                { "what", tab == HEARD ? "heard" : LIST_NAMES[list] } };
        }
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
    if( tab == NEARBY ) {
        total = (int)people.size();
        page = std::min( page, std::max( 0, ( total - 1 ) / ROWS ) );
        }
    return changed;
    }


static void reload() {
    items = json::array();
    total = 0;
    loaded = false;
    if( tab == NEARBY ) {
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
    reload();
    }


static int rowsPerPage() {
    return tab == AUDIO ? MIC_ROWS : ROWS;
    }


static void turnPage( int inDirection ) {
    int last = std::max( 0, ( total - 1 ) / rowsPerPage() );
    int wanted = std::max( 0, std::min( last, page + inDirection ) );
    if( wanted == page ) {
        return;
        }
    page = wanted;
    if( ( tab == HEARD || tab == LISTS ) && ( page * ROWS < itemsOffset || page * ROWS >= itemsOffset + SERVER_PAGE ) ) {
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
    hits.clear();
    }


void toggle() {
    if( open ) {
        close();
        return;
        }
    open = true;
    message = "";
    showTab( NEARBY );
    }


bool isOpen() {
    return open;
    }


void forget() {
    status = json();
    items = json::array();
    total = 0;
    loaded = false;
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
        else if( type == "list" || type == "users" ) {
            // ignore answers to something no longer on screen
            if( type == "users" ? tab != NEARBY
                : ( in.at( "what" ) != ( tab == HEARD ? "heard" : LIST_NAMES[list] )
                    || ( tab != HEARD && tab != LISTS ) ) ) {
                return;
                }
            items = in.at( "items" );
            loaded = true;
            if( type == "users" ) {
                return;
                }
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


static void drawMe() {
    if( status.is_null() ) {
        text( "Waiting for your status...", 30, 140 );
        return;
        }
    double y = 140;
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
    const size_t SHOWN = 12;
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


// inCharacter is their name in game, only known for people in sight
static void drawRow( const json &inItem, double inY, const std::string &inCharacter = "" ) {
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

    bool nearby = tab == NEARBY;
    setDrawColor( 1, 1, 1, 1 );
    text( fitted( name, nearby ? 210 : 290 ), 30, inY );
    setDrawColor( 0.6f, 0.6f, 0.6f, 1 );
    if( nearby ) {
        text( fitted( inCharacter.empty() ? "(unnamed)" : plain( inCharacter ), 190 ), 250, inY );
        }
    else {
        text( plain( account ).substr( 0, 6 ), 330, inY );
        }
    if( tab == HEARD ) {
        text( agoText( inItem ), 430, inY );
        }
    else {
        if( theirAccess ) setDrawColor( 0.4f, 0.9f, 0.4f, 1 );
        text( theirAccess ? "access" : "no access", nearby ? 450 : 430, inY );
        }
    setDrawColor( 1, 1, 1, 1 );
    if( self ) {
        text( "you", 640, inY );
        return;
        }

    if( vouched ) {
        button( "Unvouch", 550, inY, 108, [account]() { act( "unvouch", account ); } );
        }
    else if( myAccess && slots ) {
        button( "Vouch", 550, inY, 108, [account]() { act( "vouch", account ); } );
        }
    if( reported ) {
        button( "Unreport", 666, inY, 116, [account]() { act( "unreport", account ); } );
        }
    else if( myAccess && theirAccess ) {
        button( "Report", 666, inY, 116, [account, name]() {
                confirmAccount = account;
                confirmName = name;
                } );
        }
    if( muted ) {
        button( "Unmute", 790, inY, 100, [account]() { act( "unmute", account ); }, true );
        }
    else {
        button( "Mute", 790, inY, 100, [account]() { act( "mute", account ); } );
        }
    }


static void drawPages() {
    int pages = ( total + rowsPerPage() - 1 ) / rowsPerPage();
    if( pages > 1 ) {
        char line[64];
        snprintf( line, sizeof( line ), "page %d / %d", page + 1, pages );
        setDrawColor( 1, 1, 1, 1 );
        text( line, 780, HEIGHT - 26, alignCenter );
        button( "<", 670, HEIGHT - 26, 40, []() { turnPage( -1 ); } );
        button( ">", 850, HEIGHT - 26, 40, []() { turnPage( 1 ); } );
        }
    }


static void drawNearby( double inTop ) {
    if( people.empty() ) {
        text( "No Phex users in sight.", 30, inTop );
        return;
        }
    for( int i = 0; i < ROWS && page * ROWS + i < (int)people.size(); i++ ) {
        const VoiceChat::Person &person = people[page * ROWS + i];
        double y = inTop + i * ( ROW + 2 );
        bool found = false;
        for( size_t k = 0; k < items.size() && !found; k++ ) {
            if( items[k].value( "account", std::string() ) == person.account ) {
                drawRow( items[k], y, person.character );
                found = true;
                }
            }
        if( !found ) {
            setDrawColor( 0.6f, 0.6f, 0.6f, 1 );
            text( plain( person.account ).substr( 0, 6 ), 30, y );
            text( fitted( plain( person.character ), 190 ), 250, y );
            text( loaded ? "not known to voice yet" : "loading...", 450, y );
            }
        }
    drawPages();
    }


static void drawRows( double inTop ) {
    if( tab == NEARBY ) {
        drawNearby( inTop );
        return;
        }
    if( !loaded ) {
        text( "Loading...", 30, inTop );
        return;
        }
    if( total == 0 ) {
        const char *none = tab == HEARD ? "You have not heard anybody in the last day" : "Nothing here";
        text( none, 30, inTop );
        return;
        }
    for( int i = 0; i < ROWS; i++ ) {
        int index = page * ROWS + i - itemsOffset;
        if( index >= 0 && index < (int)items.size() ) {
            drawRow( items[index], inTop + i * ( ROW + 2 ) );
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


static void drawAudio() {
    char line[64];
    int percent = VoiceAudio::volume();
    snprintf( line, sizeof( line ), "Voice volume: %d%%", percent );
    text( line, 30, 140 );
    button( "-", 330, 140, 40, [percent]() { VoiceAudio::setVolume( percent - VOLUME_STEP ); } );
    button( "+", 380, 140, 40, [percent]() { VoiceAudio::setVolume( percent + VOLUME_STEP ); } );

    bool automatic = VoiceAudio::autoMic();
    text( "Talking:", 30, 178 );
    button( "Push to talk", 250, 178, 180, []() { VoiceAudio::setAutoMic( false ); }, !automatic );
    button( "Auto mic", 440, 178, 150, []() { VoiceAudio::setAutoMic( true ); }, automatic );

    text( "Mic level:", 30, 220 );
    if( VoiceAudio::hasMicrophone() ) {
        drawMeter( 220 );
        }
    else {
        setDrawColor( 0.6f, 0.6f, 0.6f, 1 );
        text( VoiceChat::isOnline() ? "No microphone could be opened" : "Shown once voice is connected",
              250, 220 );
        setDrawColor( 1, 1, 1, 1 );
        }

    if( automatic ) {
        int at = VoiceAudio::threshold();
        text( "Opens at:", 30, 256 );
        button( "-", 250, 256, 40, [at]() { VoiceAudio::setThreshold( at - THRESHOLD_STEP ); } );
        button( "+", 300, 256, 40, [at]() { VoiceAudio::setThreshold( at + THRESHOLD_STEP ); } );
        setDrawColor( 0.6f, 0.6f, 0.6f, 1 );
        text( std::string( "Put the white line just under your voice. " )
              + (char)HetuwMod::charKey_VoiceTalk + " mutes.", 360, 256 );
        }
    else {
        setDrawColor( 0.6f, 0.6f, 0.6f, 1 );
        text( std::string( "Hold " ) + (char)HetuwMod::charKey_VoiceTalk
              + " to talk. Speaking normally should reach the green.", 30, 256 );
        }
    setDrawColor( 1, 1, 1, 1 );

    text( "Microphone:", 30, 296 );
    button( "Refresh", 770, 296, 120, []() { mics = VoiceAudio::microphones(); } );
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
        double y = 332 + i * ( ROW + 2 );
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


static void drawBody() {
    // usable before voice is on or connected
    if( tab == AUDIO ) {
        drawAudio();
        return;
        }
    if( !VoiceChat::isOn() ) {
        text( "Turn voice on to use this panel.", 30, 140 );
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
    if( tab == ME ) {
        drawMe();
        return;
        }
    if( !showsRows() ) {
        text( "You need access first, ask somebody to vouch for you.", 30, 140 );
        return;
        }

    double top = 140;
    if( tab == LISTS ) {
        for( int i = 0; i < 3; i++ ) {
            button( LIST_TITLES[i], 30 + i * 150, 140, 140, [i]() {
                    list = i;
                    page = 0;
                    reload();
                    }, list == i );
            }
        top = 180;
        }
    setDrawColor( 1, 1, 1, 1 );
    drawRows( top );
    }


void draw() {
    if( !open ) {
        return;
        }
    double now = game_getCurrentTime();
    if( tab == NEARBY && now - lookedAt > LOOK_SECONDS && look() ) {
        request();
        }
    else if( VoiceChat::isOnline() && showsRows()
             && now - requestedAt > ( !loaded ? 3 : tab == NEARBY ? NEARBY_REFRESH : HEARD_REFRESH )
             && ( tab == HEARD || tab == NEARBY || !loaded ) ) {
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
