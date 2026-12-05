#ifndef VOICECHAT_INCLUDED
#define VOICECHAT_INCLUDED

#include <string>
#include <vector>

#include "minorGems/game/doublePair.h"

// In-game voice chat: asks Phex for a token, keeps the voice service told who
// is nearby, and handles push-to-talk. Off until the player turns it on.
namespace VoiceChat {

    enum Indicator { OFF, CONNECTING, READY, TALKING, NO_ACCESS, PROBLEM, MIC_OFF };

    void init();
    void shutdown();

    // once per step while in a life
    void step();
    // speaking icons, in map coordinates
    void draw();

    struct Person {
        std::string account;     // Phex public hash
        std::string character;   // their name in game
    };
    // Phex users within sight right now
    std::vector<Person> peopleInSight();

    // how loud one account is for you, in percent; saved
    void setPlayerVolume( const std::string &inAccount, int inPercent );
    int playerVolume( const std::string &inAccount );

    // the speaker icon, crossed out if muted, struck through if their mic is off
    void drawSpeaker( doublePair inCenter, double inSize, bool inTalking, bool inMuted,
                      bool inMicOff );

    // where a player's head was just drawn, in map pixels
    void drewPlayer( int inPlayerID, double inHeadX, double inHeadY );

    bool isOnline();
    // the talk key mutes the auto mic
    bool isMuted();
    std::string statusText();
    // a panel message for the voice service
    void sendCommand( const std::string &inLine );

    void onBirth();
    void onDeath();

    void toggle();
    bool isOn();
    Indicator indicator();

    void setTalkKey( bool inDown );

    // Phex answers
    void onToken( const std::string &inToken, const std::string &inHost, int inPort );
    void onDenied( const std::string &inCode, const std::string &inText );
}

#endif
