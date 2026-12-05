#ifndef VOICEAUDIO_INCLUDED
#define VOICEAUDIO_INCLUDED

#include <stdint.h>

namespace VoiceAudio {
    extern bool loopbackTest;

    // does nothing unless loopbackTest is set
    void init();
    void shutdown();

    // voice chat: open() uses the microphone and speakers until close()
    typedef void (*PacketSink)( const unsigned char *inData, int inLength );
    // false if nothing could be opened; without a microphone it can still play
    bool open( PacketSink inSink );
    void close();
    bool isOpen();
    bool hasMicrophone();

    // push-to-talk: the microphone is only encoded while this is on
    void setTalking( bool inTalking );
    // frames handed to the sink since open()
    long framesSent();

    // one Opus frame from another player, safe from any thread
    void receive( uint32_t inSpeaker, uint64_t inSequence,
                  const unsigned char *inData, int inLength );
    void clearSpeakers();

    // how loud a player comes out of each side, 0 to 1; silent until set
    void setSpeakerGain( uint32_t inSpeaker, float inLeft, float inRight );
    // their voice is playing right now
    bool isSpeaking( uint32_t inSpeaker );
}

#endif
