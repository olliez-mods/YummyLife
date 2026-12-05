#ifndef VOICENET_INCLUDED
#define VOICENET_INCLUDED

#include <stdint.h>
#include <string>
#include <vector>

// Connection to the voice service, run on its own thread. The protocol is in
// the YummyVoice README. Knows nothing about the game.
class VoiceNet {
public:
    struct Peer {
        uint32_t playerID;
        std::string account;
        std::string name;
        bool muted;              // by us
        bool micOff;             // they will not be talking
    };

    struct Event {
        enum Type { ONLINE, OFFLINE, STATUS, PEERS, MESSAGE };
        Type type;
        std::string reason;      // OFFLINE
        bool access;             // STATUS
        std::vector<Peer> peers; // PEERS
        std::string line;        // STATUS and MESSAGE, as received
    };

    // called on the network thread
    typedef void (*AudioHandler)( uint32_t inSpeaker, uint64_t inSequence,
                                  const unsigned char *inData, int inLength );

    VoiceNet( AudioHandler inAudioHandler );
    ~VoiceNet();

    // renews the token if already connected to the same place
    void connect( const std::string &inHost, int inPort,
                  const std::string &inToken, const std::string &inSecret );
    void disconnect();

    void setNearby( const std::vector<uint32_t> &inPlayerIDs );

    // a panel message, one JSON object; dropped unless signed in
    void sendCommand( const std::string &inLine );

    // one Opus frame, safe from any thread
    void sendAudio( const unsigned char *inData, int inLength );

    // drops the connection if not called every few seconds
    void keepAlive();

    bool pollEvent( Event &outEvent );

private:
    struct Shared;
    Shared *mShared;
};

#endif
