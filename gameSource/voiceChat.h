#ifndef VOICECHAT_INCLUDED
#define VOICECHAT_INCLUDED

#include <string>

// In-game voice chat: asks Phex for a token, keeps the voice service told who
// is nearby, and handles push-to-talk. Off until the player turns it on.
namespace VoiceChat {

    enum Indicator { OFF, CONNECTING, READY, TALKING, NO_ACCESS, PROBLEM };

    void init();
    void shutdown();

    // once per step while in a life
    void step();
    // speaking icons, in map coordinates
    void draw();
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
