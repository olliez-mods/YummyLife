#include "voiceChat.h"

// first, it brings in winsock2.h which has to come before windows.h
#include "voiceNet.h"
#include "voiceAudio.h"
#include "voicePanel.h"

#include "hetuwmod.h"
#include "phex.h"
#include "LivingLifePage.h"

#include <openssl/rand.h>
#include <openssl/sha.h>

#include <algorithm>
#include <math.h>
#include <stdlib.h>
#include <map>

#include "minorGems/game/game.h"
#include "minorGems/game/gameGraphics.h"
#include "minorGems/game/drawUtils.h"
#include "minorGems/util/SettingsManager.h"
#include "minorGems/util/log/AppLog.h"

namespace VoiceChat {

static const double RENEW_SECONDS = 120;     // tokens last 5 minutes
static const double REPLY_SECONDS = 10;
static const double RETRY_SECONDS = 6;       // Phex wants 5 between requests
static const double REFUSED_SECONDS = 60;
static const double BIRTH_SECONDS = 3;       // Phex reconnects on birth
static const double NEARBY_SECONDS = 0.5;
static const double NEARBY_TILES = 20;
static const size_t MAX_NEARBY = 30;
static const double FULL_TILES = 3;          // full volume this close
static const double PAN_TILES = 12;          // furthest left or right from here
static const double MAX_PAN = 0.8;           // the far ear keeps the rest
static const double TALKING_AGE = 2;
static const double TILE = 128;              // map units
static const double ICON_ABOVE = 58;         // from the middle of the head
static const int MAX_PLAYER_VOLUME = 200;

static bool on = false;
static bool alive = false;
static bool online = false;
static bool access = false;
static bool problem = false;
static bool talkKey = false;
static bool holding = false;                 // the talk key is sending
static bool muted = false;                   // of the auto mic, saved
static bool micOff = false;                  // we will not be talking
static int toldMicOff = -1;                  // what the service last heard
static bool toldTooYoung = false;
static long sentBefore = 0;
static double nextRequest = 0;
static int waitedForToken = 0;               // answers in a row that were only "wait"
static const int WAITS_BEFORE_SAYING = 4;
static double nextNearby = 0;
static std::string secret;
static std::string secretHash;
static std::string lastSaid;
static std::string lastPeers;
static std::map<uint32_t, VoiceNet::Peer> peers; // in range, can hear each other
static std::map<int, doublePair> heads;      // drawn this frame
static std::map<std::string, int> volumes;   // by account, only changed ones
static VoiceNet *net = NULL;


static std::string toHex( const unsigned char *inBytes, int inCount ) {
    static const char digits[] = "0123456789abcdef";
    std::string out;
    for( int i = 0; i < inCount; i++ ) {
        out += digits[inBytes[i] >> 4];
        out += digits[inBytes[i] & 15];
        }
    return out;
    }


// into the Phex chat, without repeating itself
static void say( const std::string &inMessage ) {
    AppLog::infoF( "Voice: %s", inMessage.c_str() );
    if( inMessage != lastSaid ) {
        lastSaid = inMessage;
        Phex::addCmdMessageToChatWindow( "VOICE: " + inMessage );
        }
    }


static void audioArrived( uint32_t inSpeaker, uint64_t inSequence,
                          const unsigned char *inData, int inLength ) {
    VoiceAudio::receive( inSpeaker, inSequence, inData, inLength );
    }


static void audioCaptured( const unsigned char *inData, int inLength ) {
    net->sendAudio( inData, inLength );
    }


static void releaseKey() {
    if( holding ) {
        holding = false;
        VoiceAudio::setTalking( false );
        AppLog::infoF( "Voice: sent %ld frames", VoiceAudio::framesSent() - sentBefore );
        }
    }


static void stopTalking() {
    releaseKey();
    VoiceAudio::setAutoAllowed( false );
    }


static std::string howToTalk() {
    std::string key( 1, (char)HetuwMod::charKey_VoiceTalk );
    if( isMuted() ) {
        return "Connected, mic muted, tap " + key + " to unmute";
        }
    if( VoiceAudio::autoMic() ) {
        return "Connected, mic opens as you speak, " + key + " mutes";
        }
    return "Connected, hold " + key + " to talk";
    }


static void dropConnection() {
    stopTalking();
    if( net != NULL ) {
        net->disconnect();
        }
    VoiceAudio::clearSpeakers();
    VoicePanel::forget();
    online = false;
    access = false;
    lastPeers = "";
    peers.clear();
    }


// saved as account:percent,account:percent
static void loadVolumes() {
    volumes.clear();
    char *saved = SettingsManager::getStringSetting( "yumVoiceVolumes" );
    if( saved == NULL ) {
        return;
        }
    std::string all = saved;
    delete [] saved;
    size_t from = 0;
    while( from < all.size() ) {
        size_t to = all.find( ',', from );
        if( to == std::string::npos ) {
            to = all.size();
            }
        size_t colon = all.find( ':', from );
        if( colon != std::string::npos && colon < to ) {
            int percent = atoi( all.substr( colon + 1, to - colon - 1 ).c_str() );
            if( percent >= 0 && percent <= MAX_PLAYER_VOLUME ) {
                volumes[all.substr( from, colon - from )] = percent;
                }
            }
        from = to + 1;
        }
    }


int playerVolume( const std::string &inAccount ) {
    auto found = volumes.find( inAccount );
    return found == volumes.end() ? 100 : found->second;
    }


void setPlayerVolume( const std::string &inAccount, int inPercent ) {
    int percent = std::max( 0, std::min( MAX_PLAYER_VOLUME, inPercent ) );
    if( percent == 100 ) {
        volumes.erase( inAccount );
        }
    else {
        volumes[inAccount] = percent;
        }
    std::string all;
    for( const auto &entry : volumes ) {
        all += ( all.empty() ? "" : "," ) + entry.first + ":" + std::to_string( entry.second );
        }
    SettingsManager::setSetting( "yumVoiceVolumes", all.c_str() );
    }


void init() {
    loadVolumes();
    on = SettingsManager::getIntSetting( "yumVoiceOn", 0 ) != 0;
    muted = SettingsManager::getIntSetting( "yumVoiceMuted", 0 ) != 0;
    }


void shutdown() {
    dropConnection();
    // the microphone feeds the connection, so it closes first
    VoiceAudio::close();
    delete net;
    net = NULL;
    }


bool isOn() {
    return on;
    }


bool isMuted() {
    return muted && VoiceAudio::autoMic();
    }


bool isOnline() {
    return online;
    }


std::string statusText() {
    if( !on ) {
        return "Off";
        }
    if( online ) {
        if( !access ) {
            return "Connected, nobody has vouched for you yet";
            }
        return howToTalk();
        }
    if( !Phex::isReadyForVoice() ) {
        return "Waiting for Phex";
        }
    return problem && !lastSaid.empty() ? lastSaid : "Connecting...";
    }


void sendCommand( const std::string &inLine ) {
    if( online && net != NULL ) {
        net->sendCommand( inLine );
        }
    }


void toggle() {
    on = !on;
    SettingsManager::setSetting( "yumVoiceOn", on ? 1 : 0 );
    lastSaid = "";
    problem = false;
    waitedForToken = 0;
    if( on ) {
        nextRequest = 0;
        say( "On" );
        }
    else {
        dropConnection();
        VoiceAudio::close();
        say( "Off" );
        }
    }


Indicator indicator() {
    if( !on ) {
        return OFF;
        }
    if( online ) {
        if( !access ) {
            return NO_ACCESS;
            }
        return VoiceAudio::isSending() ? TALKING : micOff ? MIC_OFF : READY;
        }
    return problem ? PROBLEM : CONNECTING;
    }


static bool tooYoung() {
    return HetuwMod::livingLifePage->hetuwGetAge( HetuwMod::ourLiveObject ) < TALKING_AGE;
    }


static void sayTooYoung() {
    if( !toldTooYoung ) {
        toldTooYoung = true;
        say( "Too young to talk, you can listen until age 2" );
        }
    }


void setTalkKey( bool inDown ) {
    if( inDown && !talkKey ) {
        if( VoiceAudio::autoMic() ) {
            muted = !muted;
            SettingsManager::setSetting( "yumVoiceMuted", muted ? 1 : 0 );
            AppLog::info( muted ? "Voice: mic muted" : "Voice: mic unmuted" );
            if( muted ) {
                VoiceAudio::setAutoAllowed( false );
                }
            }
        else if( alive && HetuwMod::ourLiveObject != NULL && tooYoung() ) {
            sayTooYoung();
            }
        }
    talkKey = inDown;
    if( !inDown ) {
        releaseKey();
        }
    }


void onBirth() {
    // a new life has a new player ID, so start over
    dropConnection();
    alive = true;
    talkKey = false;
    toldTooYoung = false;
    waitedForToken = 0;
    nextRequest = game_getCurrentTime() + BIRTH_SECONDS;
    }


void onDeath() {
    alive = false;
    dropConnection();
    }


void onToken( const std::string &inToken, const std::string &inHost, int inPort ) {
    if( !on || !alive ) {
        return;
        }
    if( net == NULL ) {
        net = new VoiceNet( audioArrived );
        }
    nextRequest = game_getCurrentTime() + RENEW_SECONDS;
    waitedForToken = 0;
    net->connect( inHost, inPort, inToken, secret );
    }


void onDenied( const std::string &inCode, const std::string &inText ) {
    if( !on ) {
        return;
        }
    AppLog::infoF( "Voice: Phex refused a token: %s (%s)", inCode.c_str(), inText.c_str() );
    if( inCode == "waiting" || inCode == "too_soon" || inCode == "no_life" ) {
        nextRequest = game_getCurrentTime() + RETRY_SECONDS;
        // normal for a few seconds after birth, but not for minutes
        if( ++waitedForToken >= WAITS_BEFORE_SAYING ) {
            problem = true;
            say( inText + " (" + inCode + ")" );
            }
        return;
        }
    nextRequest = game_getCurrentTime() + REFUSED_SECONDS;
    problem = true;
    if( inCode == "banned" || inCode == "muted" || inCode == "disabled"
        || inCode == "wrong_account" ) {
        dropConnection();
        }
    say( inText );
    }


static void handleEvents() {
    VoiceNet::Event event;
    while( net != NULL && net->pollEvent( event ) ) {
        switch( event.type ) {
            case VoiceNet::Event::ONLINE:
                online = true;
                problem = false;
                nextNearby = 0;
                toldMicOff = -1;
                if( !VoiceAudio::isOpen() && !VoiceAudio::open( audioCaptured ) ) {
                    say( "Could not open your audio devices" );
                    }
                else if( !VoiceAudio::hasMicrophone() ) {
                    say( "No microphone, you can only listen" );
                    }
                break;
            case VoiceNet::Event::MESSAGE:
                VoicePanel::onMessage( event.line );
                break;
            case VoiceNet::Event::STATUS:
                VoicePanel::onMessage( event.line );
                access = event.access;
                if( access ) {
                    say( howToTalk() );
                    }
                else {
                    say( "Connected, but you need somebody to vouch for you" );
                    }
                break;
            case VoiceNet::Event::PEERS: {
                std::string names;
                peers.clear();
                for( const VoiceNet::Peer &p : event.peers ) {
                    peers[p.playerID] = p;
                    names += ( names.empty() ? "" : ", " ) + p.name;
                    }
                if( names != lastPeers ) {
                    lastPeers = names;
                    AppLog::infoF( "Voice: in range: %s",
                                   names.empty() ? "nobody" : names.c_str() );
                    }
                break;
                }
            case VoiceNet::Event::OFFLINE:
                stopTalking();
                VoiceAudio::clearSpeakers();
                VoicePanel::forget();
                online = false;
                access = false;
                lastPeers = "";
                peers.clear();
                problem = true;
                nextRequest = game_getCurrentTime() + RETRY_SECONDS;
                say( "Disconnected, " + event.reason );
                break;
            }
        }
    }


// held babies are wherever whoever holds them is
static doublePair positionOf( LiveObject *inObject ) {
    if( inObject->heldByAdultID != -1 ) {
        for( int i = 0; i < HetuwMod::gameObjects->size(); i++ ) {
            LiveObject *holder = HetuwMod::gameObjects->getElement( i );
            if( holder->id == inObject->heldByAdultID ) {
                return holder->currentPos;
                }
            }
        }
    return inObject->currentPos;
    }


// players within voice range, nearest first
static std::vector<std::pair<double, LiveObject *> > around() {
    LiveObject *us = HetuwMod::ourLiveObject;
    doublePair here = positionOf( us );

    std::vector<std::pair<double, LiveObject *> > found;
    for( int i = 0; i < HetuwMod::gameObjects->size(); i++ ) {
        LiveObject *o = HetuwMod::gameObjects->getElement( i );
        if( o->id == us->id || o->outOfRange ) {
            continue;
            }
        doublePair there = positionOf( o );
        double distance = hypot( there.x - here.x, there.y - here.y );
        if( distance <= NEARBY_TILES ) {
            found.push_back( std::make_pair( distance, o ) );
            }
        }
    std::sort( found.begin(), found.end() );
    if( found.size() > MAX_NEARBY ) {
        found.resize( MAX_NEARBY );
        }
    return found;
    }


static void sendNearby() {
    std::vector<std::pair<double, LiveObject *> > found = around();
    std::vector<uint32_t> ids;
    for( size_t i = 0; i < found.size(); i++ ) {
        ids.push_back( (uint32_t)found[i].second->id );
        }
    // by ID, so people only swapping places is not a change
    std::sort( ids.begin(), ids.end() );
    net->setNearby( ids );
    }


std::vector<Person> peopleInSight() {
    std::vector<Person> people;
    if( !alive || HetuwMod::ourLiveObject == NULL ) {
        return people;
        }
    std::vector<std::pair<double, LiveObject *> > found = around();
    // by ID, so rows do not swap around as people move
    std::sort( found.begin(), found.end(),
               []( const std::pair<double, LiveObject *> &a,
                   const std::pair<double, LiveObject *> &b ) {
                   return a.second->id < b.second->id;
                   } );
    for( size_t i = 0; i < found.size(); i++ ) {
        LiveObject *o = found[i].second;
        Person person;
        // who is talking comes first: it covers people Phex does not announce
        auto voice = peers.find( (uint32_t)o->id );
        if( voice != peers.end() ) {
            person.account = voice->second.account;
            }
        else {
            auto phex = Phex::playerIdToHash.find( o->id );
            if( phex == Phex::playerIdToHash.end() ) {
                continue;
                }
            person.account = phex->second;
            }
        person.character = o->name != NULL ? o->name : "";
        people.push_back( person );
        }
    return people;
    }


// quieter with distance, and toward the side they are on
static void placeSpeakers() {
    doublePair here = positionOf( HetuwMod::ourLiveObject );
    for( int i = 0; i < HetuwMod::gameObjects->size(); i++ ) {
        LiveObject *o = HetuwMod::gameObjects->getElement( i );
        if( o->id == HetuwMod::ourLiveObject->id ) {
            VoiceAudio::setSpeakerGain( (uint32_t)o->id, 1, 1 ); // only our intro song comes back as us
            continue;
            }
        doublePair there = positionOf( o );
        double distance = hypot( there.x - here.x, there.y - here.y );
        double volume = ( NEARBY_TILES - distance ) / ( NEARBY_TILES - FULL_TILES );
        volume = std::max( 0.0, std::min( 1.0, volume ) );
        volume = pow( volume, 1.5 );
        auto voice = peers.find( (uint32_t)o->id );
        if( voice != peers.end() ) {
            volume *= playerVolume( voice->second.account ) / 100.0;
            }
        double pan = std::max( -1.0, std::min( 1.0, ( there.x - here.x ) / PAN_TILES ) ) * MAX_PAN;
        VoiceAudio::setSpeakerGain( (uint32_t)o->id,
                                    (float)( volume * ( pan > 0 ? 1 - pan : 1 ) ),
                                    (float)( volume * ( pan < 0 ? 1 + pan : 1 ) ) );
        }
    }


static void drawDisc( doublePair inCenter, double inRadius ) {
    const int SIDES = 24;
    double points[SIDES * 6];
    for( int i = 0; i < SIDES; i++ ) {
        double from = 6.283185307 * i / SIDES;
        double to = 6.283185307 * ( i + 1 ) / SIDES;
        double *p = points + i * 6;
        p[0] = inCenter.x;
        p[1] = inCenter.y;
        p[2] = inCenter.x + inRadius * cos( from );
        p[3] = inCenter.y + inRadius * sin( from );
        p[4] = inCenter.x + inRadius * cos( to );
        p[5] = inCenter.y + inRadius * sin( to );
        }
    drawTriangles( SIDES, points );
    }


void drawSpeaker( doublePair inCenter, double inSize, bool inTalking, bool inMuted,
                  bool inMicOff ) {
    double size = inSize;
    bool off = inMicOff && !inTalking && !inMuted;
    if( off ) {
        setDrawColor( 1, 0.62f, 0.1f, 1 );
        }
    else {
        setDrawColor( 1, 1, 1, inTalking ? 1 : 0.75f );
        }
    doublePair magnet = { inCenter.x - 11 * size, inCenter.y };
    drawRect( magnet, 4 * size, 5 * size );
    double cone[6] = { inCenter.x - 9 * size, inCenter.y,
                       inCenter.x + 1 * size, inCenter.y + 12 * size,
                       inCenter.x + 1 * size, inCenter.y - 12 * size };
    drawTriangles( 1, cone );

    if( inMuted ) {
        // you muted them: a red cross where the sound would be
        setDrawColor( 1, 0.25f, 0.2f, 1 );
        for( int side = -1; side <= 1; side += 2 ) {
            double x = inCenter.x + 10 * size;
            double d = 6 * size, w = 2 * size;
            double bar[12] = { x - d - w, inCenter.y - side * d,
                               x - d + w, inCenter.y - side * d,
                               x + d + w, inCenter.y + side * d,
                               x - d - w, inCenter.y - side * d,
                               x + d + w, inCenter.y + side * d,
                               x + d - w, inCenter.y + side * d };
            drawTriangles( 2, bar );
            }
        }
    else if( off ) {
        // struck through
        double d = 13 * size, w = 2.5 * size;
        double bar[12] = { inCenter.x - d - w, inCenter.y - d,
                           inCenter.x - d + w, inCenter.y - d,
                           inCenter.x + d + w, inCenter.y + d,
                           inCenter.x - d - w, inCenter.y - d,
                           inCenter.x + d + w, inCenter.y + d,
                           inCenter.x + d - w, inCenter.y + d };
        drawTriangles( 2, bar );
        }
    else {
        doublePair wave = { inCenter.x + 7 * size, inCenter.y };
        drawRect( wave, 2 * size, 6 * size );
        if( inTalking ) {
            wave.x += 6 * size;
            drawRect( wave, 2 * size, 11 * size );
            }
        }
    }


// faint while quiet, green while talking, orange if they will not be
static void drawVoiceIcon( doublePair inCenter, bool inTalking, bool inMuted,
                           bool inMicOff ) {
    double size = 0.7;
    if( inTalking ) {
        setDrawColor( 0.1f, 0.65f, 0.25f, 0.95f );
        }
    else {
        setDrawColor( 0, 0, 0, 0.45f );
        }
    drawDisc( inCenter, 23 * size );
    drawSpeaker( inCenter, size, inTalking, inMuted, inMicOff );
    }


// on everyone you and they can hear each other, and on yourself
void drewPlayer( int inPlayerID, double inHeadX, double inHeadY ) {
    doublePair head = { inHeadX, inHeadY };
    heads[inPlayerID] = head;
    }


void draw() {
    std::map<int, doublePair> drawn;
    drawn.swap( heads );
    if( !on || !online || !access || HetuwMod::ourLiveObject == NULL ) {
        return;
        }
    for( const auto &head : drawn ) {
        bool speaking = VoiceAudio::isSending();
        bool mutedByUs = false;
        bool theirsOff = micOff;
        if( head.first != HetuwMod::ourLiveObject->id ) {
            auto peer = peers.find( (uint32_t)head.first );
            if( peer == peers.end() ) {
                continue;
                }
            mutedByUs = peer->second.muted;
            theirsOff = peer->second.micOff;
            speaking = !mutedByUs && VoiceAudio::isSpeaking( (uint32_t)head.first );
            }
        doublePair at = { head.second.x, head.second.y + ICON_ABOVE };
        drawVoiceIcon( at, speaking, mutedByUs, theirsOff );
        }
    }


void step() {
    if( !on || HetuwMod::ourLiveObject == NULL ) {
        return;
        }
    if( net != NULL ) {
        net->keepAlive();
        }
    handleEvents();
    VoiceAudio::retryMicrophone();

    double now = game_getCurrentTime();
    if( alive && now >= nextRequest && Phex::isReadyForVoice() ) {
        if( secret.empty() ) {
            unsigned char random[32];
            if( RAND_bytes( random, sizeof( random ) ) != 1 ) {
                return;
                }
            secret = toHex( random, sizeof( random ) );
            unsigned char hash[SHA256_DIGEST_LENGTH];
            SHA256( (const unsigned char *)secret.data(), secret.size(), hash );
            secretHash = toHex( hash, sizeof( hash ) );
            }
        nextRequest = now + REPLY_SECONDS;
        Phex::requestVoiceToken( secretHash );
        }

    if( online ) {
        placeSpeakers();
        }

    if( online && now >= nextNearby ) {
        nextNearby = now + NEARBY_SECONDS;
        sendNearby();
        }

    bool mayTalk = alive && online && access && VoiceAudio::hasMicrophone();
    if( mayTalk && tooYoung() ) {
        mayTalk = false;
        if( VoiceAudio::autoMic() ) {
            sayTooYoung();
            }
        }
    VoiceAudio::setAutoAllowed( mayTalk && !isMuted() );

    micOff = isMuted() || ( online && !VoiceAudio::hasMicrophone() )
        || ( alive && tooYoung() );
    if( online && toldMicOff != (int)micOff ) {
        toldMicOff = micOff;
        net->sendCommand( micOff ? "{\"type\":\"mic\",\"off\":true}"
                          : "{\"type\":\"mic\",\"off\":false}" );
        }

    if( talkKey && !holding && mayTalk && !VoiceAudio::autoMic() ) {
        holding = true;
        sentBefore = VoiceAudio::framesSent();
        VoiceAudio::setTalking( true );
        }
    else if( holding && ( !mayTalk || VoiceAudio::autoMic() ) ) {
        releaseKey();
        }
    }

}
