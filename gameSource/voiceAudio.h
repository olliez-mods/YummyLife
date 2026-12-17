#ifndef VOICEAUDIO_INCLUDED
#define VOICEAUDIO_INCLUDED

#include <stdint.h>
#include <string>
#include <vector>

namespace VoiceAudio {
    extern bool loopbackTest;

    // loads the saved settings; opens nothing unless loopbackTest is set
    void init();
    void shutdown();

    // voice chat: open() uses the microphone and speakers until close()
    typedef void (*PacketSink)( const unsigned char *inData, int inLength );
    // false if nothing could be opened; without a microphone it can still play
    bool open( PacketSink inSink );
    void close();
    bool isOpen();
    bool hasMicrophone();
    // opens the microphone once Android allows it, call it often
    void retryMicrophone();

    // names of the microphones plugged in
    std::vector<std::string> microphones();
    // empty for the system default; saved, and switches over if open
    void setMicrophone( const std::string &inName );
    std::string microphone();
    // how loud the microphone is right now, 0 to 32767
    int microphoneLevel();

    // how loud other players are, in percent; saved
    void setVolume( int inPercent );
    int volume();

    // boosts or cuts your microphone, in percent; saved
    void setSensitivity( int inPercent );
    int sensitivity();

    // push-to-talk: the microphone is sent while this is on
    void setTalking( bool inTalking );
    // auto mic: sends by itself while loud enough, if allowed; both saved
    void setAutoMic( bool inAuto );
    bool autoMic();
    void setAutoAllowed( bool inAllowed );
    // how loud opens the auto mic, as percent of the level meter
    void setThreshold( int inPercent );
    int threshold();
    // the microphone is being sent right now
    bool isSending();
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
