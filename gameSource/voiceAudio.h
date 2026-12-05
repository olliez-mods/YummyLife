#ifndef VOICEAUDIO_INCLUDED
#define VOICEAUDIO_INCLUDED

namespace VoiceAudio {
    extern bool loopbackTest;

    // does nothing unless loopbackTest is set
    void init();
    void shutdown();
}

#endif
