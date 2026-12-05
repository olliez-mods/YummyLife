#include "voiceChat.h"

// first, it brings in winsock2.h which has to come before windows.h
#include "voiceNet.h"
#include "voiceAudio.h"

#include "hetuwmod.h"
#include "phex.h"
#include "LivingLifePage.h"

#include <openssl/rand.h>
#include <openssl/sha.h>

#include <algorithm>
#include <math.h>
#include <vector>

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
static const double TALKING_AGE = 1;
static const double TILE = 128;              // map units

static bool on = false;
static bool alive = false;
static bool online = false;
static bool access = false;
static bool problem = false;
static bool talkKey = false;
static bool talking = false;
static bool toldTooYoung = false;
static long sentBefore = 0;
static double nextRequest = 0;
static double nextNearby = 0;
static std::string secret;
static std::string secretHash;
static std::string lastSaid;
static std::string lastPeers;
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


static void stopTalking() {
    if( talking ) {
        talking = false;
        VoiceAudio::setTalking( false );
        AppLog::infoF( "Voice: sent %ld frames", VoiceAudio::framesSent() - sentBefore );
        }
    }


static void dropConnection() {
    stopTalking();
    if( net != NULL ) {
        net->disconnect();
        }
    VoiceAudio::clearSpeakers();
    online = false;
    access = false;
    lastPeers = "";
    }


void init() {
    on = SettingsManager::getIntSetting( "yumVoiceOn", 0 ) != 0;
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


void toggle() {
    on = !on;
    SettingsManager::setSetting( "yumVoiceOn", on ? 1 : 0 );
    lastSaid = "";
    problem = false;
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
        return talking ? TALKING : READY;
        }
    return problem ? PROBLEM : CONNECTING;
    }


static bool tooYoung() {
    return HetuwMod::livingLifePage->hetuwGetAge( HetuwMod::ourLiveObject ) < TALKING_AGE;
    }


void setTalkKey( bool inDown ) {
    if( inDown && !talkKey && alive && !toldTooYoung
        && HetuwMod::ourLiveObject != NULL && tooYoung() ) {
        toldTooYoung = true;
        say( "Too young to talk, you can listen until age 1" );
        }
    talkKey = inDown;
    if( !inDown ) {
        stopTalking();
        }
    }


void onBirth() {
    // a new life has a new player ID, so start over
    dropConnection();
    alive = true;
    talkKey = false;
    toldTooYoung = false;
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
    net->connect( inHost, inPort, inToken, secret );
    }


void onDenied( const std::string &inCode, const std::string &inText ) {
    if( !on ) {
        return;
        }
    AppLog::infoF( "Voice: Phex refused a token: %s (%s)", inCode.c_str(), inText.c_str() );
    if( inCode == "waiting" || inCode == "too_soon" || inCode == "no_life" ) {
        nextRequest = game_getCurrentTime() + RETRY_SECONDS;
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
                if( !VoiceAudio::isOpen() && !VoiceAudio::open( audioCaptured ) ) {
                    say( "Could not open your audio devices" );
                    }
                else if( !VoiceAudio::hasMicrophone() ) {
                    say( "No microphone, you can only listen" );
                    }
                break;
            case VoiceNet::Event::STATUS:
                access = event.access;
                if( access ) {
                    std::string key( 1, (char)HetuwMod::charKey_VoiceTalk );
                    say( "Connected, hold " + key + " to talk" );
                    }
                else {
                    say( "Connected, but you need somebody to vouch for you" );
                    }
                break;
            case VoiceNet::Event::PEERS: {
                std::string names;
                for( const VoiceNet::Peer &p : event.peers ) {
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
                online = false;
                access = false;
                lastPeers = "";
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


static void sendNearby() {
    LiveObject *us = HetuwMod::ourLiveObject;
    doublePair here = positionOf( us );

    std::vector<std::pair<double, uint32_t> > found;
    for( int i = 0; i < HetuwMod::gameObjects->size(); i++ ) {
        LiveObject *o = HetuwMod::gameObjects->getElement( i );
        if( o->id == us->id || o->outOfRange ) {
            continue;
            }
        doublePair there = positionOf( o );
        double distance = hypot( there.x - here.x, there.y - here.y );
        if( distance <= NEARBY_TILES ) {
            found.push_back( std::make_pair( distance, (uint32_t)o->id ) );
            }
        }
    std::sort( found.begin(), found.end() );
    if( found.size() > MAX_NEARBY ) {
        found.resize( MAX_NEARBY );
        }

    std::vector<uint32_t> ids;
    for( size_t i = 0; i < found.size(); i++ ) {
        ids.push_back( found[i].second );
        }
    // by ID, so people only swapping places is not a change
    std::sort( ids.begin(), ids.end() );
    net->setNearby( ids );
    }


// quieter with distance, and toward the side they are on
static void placeSpeakers() {
    doublePair here = positionOf( HetuwMod::ourLiveObject );
    for( int i = 0; i < HetuwMod::gameObjects->size(); i++ ) {
        LiveObject *o = HetuwMod::gameObjects->getElement( i );
        if( o->id == HetuwMod::ourLiveObject->id ) {
            continue;
            }
        doublePair there = positionOf( o );
        double distance = hypot( there.x - here.x, there.y - here.y );
        double volume = ( NEARBY_TILES - distance ) / ( NEARBY_TILES - FULL_TILES );
        volume = std::max( 0.0, std::min( 1.0, volume ) );
        volume = pow( volume, 1.5 );
        double pan = std::max( -1.0, std::min( 1.0, ( there.x - here.x ) / PAN_TILES ) ) * MAX_PAN;
        VoiceAudio::setSpeakerGain( (uint32_t)o->id,
                                    (float)( volume * ( pan > 0 ? 1 - pan : 1 ) ),
                                    (float)( volume * ( pan < 0 ? 1 + pan : 1 ) ) );
        }
    }


static void drawSpeakerIcon( doublePair inCenter ) {
    setDrawColor( 0, 0, 0, 0.7f );
    drawRect( inCenter, 22, 18 );
    setDrawColor( 1, 1, 1, 1 );
    doublePair magnet = { inCenter.x - 12, inCenter.y };
    drawRect( magnet, 4, 5 );
    double cone[6] = { inCenter.x - 10, inCenter.y,
                       inCenter.x + 1, inCenter.y + 12,
                       inCenter.x + 1, inCenter.y - 12 };
    drawTriangles( 1, cone );
    doublePair wave = { inCenter.x + 7, inCenter.y };
    drawRect( wave, 2, 6 );
    wave.x += 8;
    drawRect( wave, 2, 11 );
    }


void draw() {
    if( !on || !online || HetuwMod::ourLiveObject == NULL ) {
        return;
        }
    for( int i = 0; i < HetuwMod::gameObjects->size(); i++ ) {
        LiveObject *o = HetuwMod::gameObjects->getElement( i );
        bool us = o->id == HetuwMod::ourLiveObject->id;
        if( us ? !talking : ( o->outOfRange || HetuwMod::bHidePlayers
                              || !VoiceAudio::isSpeaking( (uint32_t)o->id ) ) ) {
            continue;
            }
        doublePair at = positionOf( o );
        at.x *= TILE;
        at.y *= TILE;
        // lower over children, and beside whoever is holding a baby
        bool small = HetuwMod::livingLifePage->hetuwGetAge( o ) < 6;
        at.y += small ? 80 : 118;
        if( o->heldByAdultID != -1 ) {
            at.x += 48;
            }
        drawSpeakerIcon( at );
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

    if( talkKey && !talking && online && access && VoiceAudio::hasMicrophone()
        && !tooYoung() ) {
        talking = true;
        sentBefore = VoiceAudio::framesSent();
        VoiceAudio::setTalking( true );
        }
    else if( talking && !( online && access ) ) {
        stopTalking();
        }
    }

}
