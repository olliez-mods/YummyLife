#include "voiceAudio.h"

#include "miniaudio.h"
#include <opus.h>

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include <atomic>
#include <deque>
#include <map>
#include <mutex>
#include <string>

#include "minorGems/game/game.h"
#include "minorGems/util/SettingsManager.h"
#include "minorGems/util/log/AppLog.h"

#ifdef __ANDROID__
#include "android/compat/androidApp.h"
#endif

namespace VoiceAudio {

bool loopbackTest = false;

static const int SAMPLE_RATE = 48000;
static const int FRAME_SAMPLES = 960;        // 20 ms
static const int BITRATE = 24000;
static const int MAX_PACKET = 1275;
static const int PLAYBACK_BUFFER = 24000;    // 500 ms
static const int PLAYBACK_PRIME = 2880;      // 60 ms
static const int LOOPBACK_DELAY = 50;        // packets, 1 second

struct Packet {
    int length;
    unsigned char data[MAX_PACKET];
};

static OpusEncoder *encoder = NULL;
static OpusDecoder *decoder = NULL;
static ma_pcm_rb playbackBuffer;
static bool playbackBufferReady = false;
static ma_device captureDevice;
static ma_device playbackDevice;
static bool captureOpen = false;
static bool playbackOpen = false;

// capture thread only, until the device is closed
static opus_int16 captureFrame[FRAME_SAMPLES];
static int captureFill = 0;
static Packet delayLine[LOOPBACK_DELAY];
static int delayPos = 0;
static int framesEncoded = 0;
static long bytesEncoded = 0;
static int peakLevel = 0;

// playback thread only
static bool playbackPrimed = false;

// voice chat
static const int PRIME_FRAMES = 3;           // held back to ride out jitter
static const int MAX_WAITING_FRAMES = 15;
static const int MAX_CONCEALED = 3;
static const int FORGET_AFTER = SAMPLE_RATE * 30;
static const int MAX_MIX = 4800;
static const int SPEAKING_HOLD = SAMPLE_RATE / 5; // rides over short gaps
static const int MAX_VOLUME = 300;
static const int MIN_SENSITIVITY = 25;
static const int MAX_SENSITIVITY = 400;
static const int DEFAULT_THRESHOLD = 40;
static const int PRE_FRAMES = 3;             // sent from before the auto mic opened
static const int HANG_FRAMES = 25;           // stays open this long after quiet

struct Gain {
    float left = 0;
    float right = 0;
};

struct Speaker {
    OpusDecoder *decoder = NULL;
    std::map<uint64_t, std::string> waiting;  // by sequence
    bool playing = false;
    bool any = false;
    uint64_t last = 0;
    opus_int16 pcm[FRAME_SAMPLES];
    int position = 0;
    int length = 0;
    int waited = 0;
    int idle = 0;
    Gain applied;                             // eases toward the wanted gain
};

static std::atomic<bool> voiceOpen( false );
static PacketSink sink = NULL;
static std::atomic<bool> talking( false );
static std::atomic<long> sentCount( 0 );
static std::atomic<bool> autoOn( false );
static std::atomic<bool> autoAllowed( false );
static std::atomic<int> thresholdPercent( DEFAULT_THRESHOLD );
static std::atomic<bool> sending( false );
// capture thread only
static opus_int16 earlier[PRE_FRAMES][FRAME_SAMPLES];
static int earlierCount = 0;
static int earlierNext = 0;
static int hang = 0;
static std::atomic<int> volumePercent( 100 );
static std::atomic<int> sensitivityPercent( 100 );
static std::atomic<int> micLevel( 0 );
static std::string wantedMic;                 // empty for the system default
static ma_context context;                    // for listing and picking devices
static bool contextReady = false;
static std::mutex speakerLock;
static std::map<uint32_t, Speaker> speakers;  // guarded by speakerLock
static std::map<uint32_t, Gain> gains;        // guarded by speakerLock


static void pushPlayback( const opus_int16 *inSamples, int inCount ) {
    // may take two passes where the ring wraps; drops what does not fit
    while( inCount > 0 ) {
        ma_uint32 frames = inCount;
        void *dest;
        if( ma_pcm_rb_acquire_write( &playbackBuffer, &frames, &dest ) != MA_SUCCESS
            || frames == 0 ) {
            return;
            }
        memcpy( dest, inSamples, frames * sizeof( opus_int16 ) );
        ma_pcm_rb_commit_write( &playbackBuffer, frames );
        inSamples += frames;
        inCount -= frames;
        }
    }


static void pullPlayback( opus_int16 *outSamples, int inCount ) {
    if( !playbackPrimed ) {
        if( ma_pcm_rb_available_read( &playbackBuffer ) < PLAYBACK_PRIME ) {
            return;
            }
        playbackPrimed = true;
        }
    while( inCount > 0 ) {
        ma_uint32 frames = inCount;
        void *source;
        if( ma_pcm_rb_acquire_read( &playbackBuffer, &frames, &source ) != MA_SUCCESS
            || frames == 0 ) {
            // ran dry, the rest stays silent
            playbackPrimed = false;
            return;
            }
        memcpy( outSamples, source, frames * sizeof( opus_int16 ) );
        ma_pcm_rb_commit_read( &playbackBuffer, frames );
        outSamples += frames;
        inCount -= frames;
        }
    }


static void loopbackPacket( const unsigned char *inData, int inLength ) {
    Packet &slot = delayLine[delayPos];

    // the slot holds the packet from one delay ago
    if( slot.length > 0 ) {
        opus_int16 pcm[FRAME_SAMPLES];
        int samples = opus_decode( decoder, slot.data, slot.length, pcm, FRAME_SAMPLES, 0 );
        if( samples > 0 ) {
            pushPlayback( pcm, samples );
            }
        }

    memcpy( slot.data, inData, inLength );
    slot.length = inLength;
    delayPos = ( delayPos + 1 ) % LOOPBACK_DELAY;
    }


static void encodeFrame( const opus_int16 *inFrame ) {
    unsigned char packet[MAX_PACKET];
    int length = opus_encode( encoder, inFrame, FRAME_SAMPLES, packet, MAX_PACKET );
    if( length > 0 ) {
        framesEncoded++;
        bytesEncoded += length;
        if( voiceOpen ) {
            sentCount++;
            sink( packet, length );
            }
        else {
            loopbackPacket( packet, length );
            }
        }
    }


// the sample level at a point on the level meter, which covers 60 dB
static int levelAt( int inPercent ) {
    return (int)( 32767 * pow( 10.0, ( inPercent / 100.0 - 1 ) * 3 ) );
    }


// voice chat: sends this frame if the talk key or the auto mic says so
static void gateFrame( const opus_int16 *inFrame ) {
    bool listening = autoOn && autoAllowed;
    if( !listening ) {
        hang = 0;
        earlierCount = 0;
        }
    else {
        int loudest = 0;
        for( int i = 0; i < FRAME_SAMPLES; i++ ) {
            int level = abs( (int)inFrame[i] );
            if( level > loudest ) {
                loudest = level;
                }
            }
        if( loudest >= levelAt( thresholdPercent ) ) {
            hang = HANG_FRAMES;
            }
        else if( hang > 0 ) {
            hang--;
            }
        }

    if( talking || hang > 0 ) {
        // so the first sound of a word is not cut off
        for( int i = 0; i < earlierCount; i++ ) {
            encodeFrame( earlier[( earlierNext + PRE_FRAMES - earlierCount + i ) % PRE_FRAMES] );
            }
        earlierCount = 0;
        encodeFrame( inFrame );
        sending = true;
        return;
        }
    sending = false;
    // only the auto mic keeps anything from before
    if( listening ) {
        memcpy( earlier[earlierNext], inFrame, FRAME_SAMPLES * sizeof( opus_int16 ) );
        earlierNext = ( earlierNext + 1 ) % PRE_FRAMES;
        if( earlierCount < PRE_FRAMES ) {
            earlierCount++;
            }
        }
    }


static void processCapture( const opus_int16 *inSamples, int inCount ) {
    // for the level meter, falling off slowly enough to be seen
    int loudest = (int)( micLevel * 0.9 );
    int gain = sensitivityPercent;

    for( int i = 0; i < inCount; i++ ) {
        int sample = inSamples[i] * gain / 100;
        sample = sample > 32767 ? 32767 : sample < -32768 ? -32768 : sample;
        int level = abs( sample );
        if( level > loudest ) {
            loudest = level;
            }
        if( level > peakLevel ) {
            peakLevel = level;
            }
        captureFrame[captureFill++] = (opus_int16)sample;

        if( captureFill == FRAME_SAMPLES ) {
            captureFill = 0;
            if( voiceOpen ) {
                gateFrame( captureFrame );
                }
            else {
                encodeFrame( captureFrame );
                }
            }
        }
    micLevel = loudest;
    }


// decodes the speaker's next frame, false if there is nothing to play yet
static bool nextFrame( Speaker &s, int inWanted ) {
    if( !s.playing ) {
        if( s.waiting.empty() ) {
            return false;
            }
        s.waited += inWanted;
        // a very short word never fills the buffer, so also start after a wait
        if( (int)s.waiting.size() < PRIME_FRAMES && s.waited < PRIME_FRAMES * FRAME_SAMPLES ) {
            return false;
            }
        s.playing = true;
        s.waited = 0;
        }
    if( s.waiting.empty() ) {
        s.playing = false;
        return false;
        }

    auto next = s.waiting.begin();
    int samples;
    uint64_t gap = s.any ? next->first - s.last : 1;
    if( gap > 1 && gap <= MAX_CONCEALED + 1 ) {
        // lost on the way: let the decoder fill in
        samples = opus_decode( s.decoder, NULL, 0, s.pcm, FRAME_SAMPLES, 0 );
        s.last++;
        }
    else {
        samples = opus_decode( s.decoder, (const unsigned char *)next->second.data(),
                               (int)next->second.size(), s.pcm, FRAME_SAMPLES, 0 );
        s.last = next->first;
        s.any = true;
        s.waiting.erase( next );
        }
    s.position = 0;
    s.length = samples > 0 ? samples : 0;
    return true;
    }


// rounds off peaks, so boosted voices do not crackle
static float softLimit( float inValue ) {
    const float KNEE = 24000, ROOM = 32767 - KNEE;
    float size = fabsf( inValue );
    if( size <= KNEE ) {
        return inValue;
        }
    return copysignf( KNEE + ROOM * tanhf( ( size - KNEE ) / ROOM ), inValue );
    }



// inCount stereo frames
static void mixSpeakers( opus_int16 *outSamples, int inCount ) {
    float mix[MAX_MIX * 2];
    if( inCount > MAX_MIX ) {
        inCount = MAX_MIX;
        }
    memset( mix, 0, inCount * 2 * sizeof( float ) );

    std::lock_guard<std::mutex> hold( speakerLock );
    for( auto it = speakers.begin(); it != speakers.end(); ) {
        Speaker &s = it->second;
        Gain wanted;
        auto found = gains.find( it->first );
        if( found != gains.end() ) {
            wanted = found->second;
            }
        // ramped over the block, so moving around does not click
        float stepLeft = ( wanted.left - s.applied.left ) / inCount;
        float stepRight = ( wanted.right - s.applied.right ) / inCount;
        int done = 0;
        while( done < inCount ) {
            if( s.position >= s.length && !nextFrame( s, inCount ) ) {
                break;
                }
            while( done < inCount && s.position < s.length ) {
                float sample = s.pcm[s.position++];
                mix[done * 2] += sample * ( s.applied.left + stepLeft * done );
                mix[done * 2 + 1] += sample * ( s.applied.right + stepRight * done );
                done++;
                }
            }
        s.applied = wanted;
        s.idle = done > 0 || !s.waiting.empty() ? 0 : s.idle + inCount;
        if( s.idle > FORGET_AFTER ) {
            opus_decoder_destroy( s.decoder );
            it = speakers.erase( it );
            }
        else {
            ++it;
            }
        }

    float master = volumePercent / 100.0f;
    for( int i = 0; i < inCount * 2; i++ ) {
        outSamples[i] = (opus_int16)softLimit( mix[i] * master );
        }
    }


void receive( uint32_t inSpeaker, uint64_t inSequence,
              const unsigned char *inData, int inLength ) {
    if( inLength <= 0 || inLength > MAX_PACKET ) {
        return;
        }
    std::lock_guard<std::mutex> hold( speakerLock );
    if( !voiceOpen ) {
        return;
        }
    Speaker &s = speakers[inSpeaker];
    if( s.decoder == NULL ) {
        int error;
        s.decoder = opus_decoder_create( SAMPLE_RATE, 1, &error );
        if( error != OPUS_OK ) {
            speakers.erase( inSpeaker );
            return;
            }
        AppLog::infoF( "Voice: hearing player %u", inSpeaker );
        }
    if( !s.playing && s.waiting.empty() && s.idle > SAMPLE_RATE / 2 ) {
        // after a pause anything goes: they may have reconnected and started over
        s.any = false;
        }
    if( s.any && inSequence <= s.last ) {
        if( s.last - inSequence < 500 ) {
            return;
            }
        // far behind: they reconnected and are counting from the start again
        s.any = false;
        s.waiting.clear();
        }
    s.waiting[inSequence] = std::string( (const char *)inData, inLength );
    while( (int)s.waiting.size() > MAX_WAITING_FRAMES ) {
        s.waiting.erase( s.waiting.begin() );
        s.any = false;
        }
    }


void clearSpeakers() {
    std::lock_guard<std::mutex> hold( speakerLock );
    for( auto &entry : speakers ) {
        opus_decoder_destroy( entry.second.decoder );
        }
    speakers.clear();
    gains.clear();
    }


void setSpeakerGain( uint32_t inSpeaker, float inLeft, float inRight ) {
    std::lock_guard<std::mutex> hold( speakerLock );
    Gain &g = gains[inSpeaker];
    g.left = inLeft;
    g.right = inRight;
    }


bool isSpeaking( uint32_t inSpeaker ) {
    std::lock_guard<std::mutex> hold( speakerLock );
    auto found = speakers.find( inSpeaker );
    return found != speakers.end() && found->second.any
        && found->second.idle < SPEAKING_HOLD;
    }


// only while there is no capture thread
static void resetCapture() {
    captureFill = 0;
    earlierCount = 0;
    earlierNext = 0;
    hang = 0;
    sending = false;
    }


static void captureCallback( ma_device *, void *, const void *inInput, ma_uint32 inFrames ) {
    processCapture( (const opus_int16 *)inInput, inFrames );
    }


static void playbackCallback( ma_device *, void *outOutput, const void *, ma_uint32 inFrames ) {
    if( voiceOpen ) {
        mixSpeakers( (opus_int16 *)outOutput, inFrames );
        }
    else {
        pullPlayback( (opus_int16 *)outOutput, inFrames );
        }
    }


static bool openCodec() {
    int error;
    encoder = opus_encoder_create( SAMPLE_RATE, 1, OPUS_APPLICATION_VOIP, &error );
    if( error != OPUS_OK ) {
        AppLog::errorF( "Voice: opus encoder failed: %s", opus_strerror( error ) );
        return false;
        }
    opus_encoder_ctl( encoder, OPUS_SET_BITRATE( BITRATE ) );

    decoder = opus_decoder_create( SAMPLE_RATE, 1, &error );
    if( error != OPUS_OK ) {
        AppLog::errorF( "Voice: opus decoder failed: %s", opus_strerror( error ) );
        return false;
        }

    if( ma_pcm_rb_init( ma_format_s16, 1, PLAYBACK_BUFFER, NULL, NULL, &playbackBuffer ) != MA_SUCCESS ) {
        AppLog::error( "Voice: could not create playback buffer" );
        return false;
        }
    playbackBufferReady = true;

    captureFill = 0;
    delayPos = 0;
    framesEncoded = 0;
    bytesEncoded = 0;
    peakLevel = 0;
    playbackPrimed = false;
    for( int i = 0; i < LOOPBACK_DELAY; i++ ) {
        delayLine[i].length = 0;
        }
    return true;
    }


static bool openDevice( ma_device &outDevice, ma_device_type inType, ma_device_data_proc inCallback,
                        const ma_device_id *inID = NULL ) {
    ma_device_config config = ma_device_config_init( inType );
    config.sampleRate = SAMPLE_RATE;
    config.capture.format = ma_format_s16;
    config.capture.channels = 1;
    config.capture.pDeviceID = inID;
    config.playback.format = ma_format_s16;
    // voice chat places people left and right
    config.playback.channels = voiceOpen ? 2 : 1;
    config.periodSizeInMilliseconds = 10;
    config.dataCallback = inCallback;

    const char *name = ( inType == ma_device_type_capture ) ? "microphone" : "playback";

    // an ID only means something to the context it came from
    ma_result result = ma_device_init( inID != NULL ? &context : NULL, &config, &outDevice );
    if( result != MA_SUCCESS ) {
        AppLog::errorF( "Voice: could not open %s: %s", name, ma_result_description( result ) );
        return false;
        }

    result = ma_device_start( &outDevice );
    if( result != MA_SUCCESS ) {
        AppLog::errorF( "Voice: could not start %s: %s", name, ma_result_description( result ) );
        ma_device_uninit( &outDevice );
        return false;
        }

    AppLog::infoF( "Voice: %s is '%s' (%s)", name,
                   inType == ma_device_type_capture ? outDevice.capture.name : outDevice.playback.name,
                   ma_get_backend_name( outDevice.pContext->backend ) );
    return true;
    }


// the microphones and their IDs, false if they could not be listed
static bool listMicrophones( ma_device_info *&outDevices, ma_uint32 &outCount ) {
    if( !contextReady ) {
        contextReady = ma_context_init( NULL, 0, NULL, &context ) == MA_SUCCESS;
        }
    return contextReady
        && ma_context_get_devices( &context, NULL, NULL, &outDevices, &outCount ) == MA_SUCCESS;
    }


// the chosen microphone, or the system default if it is missing or fails
static bool openMicrophone() {
    micLevel = 0;
#ifdef __ANDROID__
    // without the permission Android records silence
    if( !androidMicAllowed() ) {
        androidAskMic();
        return false;
        }
#endif
    if( !wantedMic.empty() ) {
        ma_device_info *devices;
        ma_uint32 count;
        if( listMicrophones( devices, count ) ) {
            for( ma_uint32 i = 0; i < count; i++ ) {
                if( wantedMic != devices[i].name ) {
                    continue;
                    }
                ma_device_id id = devices[i].id;
                if( openDevice( captureDevice, ma_device_type_capture, captureCallback, &id ) ) {
                    return true;
                    }
                break;
                }
            }
        AppLog::infoF( "Voice: '%s' is not usable, using the default microphone",
                       wantedMic.c_str() );
        }
    return openDevice( captureDevice, ma_device_type_capture, captureCallback );
    }


std::vector<std::string> microphones() {
    std::vector<std::string> names;
    ma_device_info *devices;
    ma_uint32 count;
    if( listMicrophones( devices, count ) ) {
        for( ma_uint32 i = 0; i < count; i++ ) {
            names.push_back( devices[i].name );
            }
        }
    return names;
    }


void setMicrophone( const std::string &inName ) {
    wantedMic = inName;
    SettingsManager::setSetting( "yumVoiceMic", wantedMic.c_str() );
    if( !voiceOpen ) {
        return;
        }
    if( captureOpen ) {
        ma_device_uninit( &captureDevice );
        captureOpen = false;
        }
    // the capture thread is gone until the next one opens
    resetCapture();
    captureOpen = openMicrophone();
    }


std::string microphone() {
    return wantedMic;
    }


int microphoneLevel() {
    return captureOpen ? (int)micLevel : 0;
    }


void setVolume( int inPercent ) {
    volumePercent = inPercent < 0 ? 0 : inPercent > MAX_VOLUME ? MAX_VOLUME : inPercent;
    SettingsManager::setSetting( "yumVoiceVolume", (int)volumePercent );
    }


int volume() {
    return volumePercent;
    }


static int withinSensitivity( int inPercent ) {
    return inPercent < MIN_SENSITIVITY ? MIN_SENSITIVITY
        : inPercent > MAX_SENSITIVITY ? MAX_SENSITIVITY : inPercent;
    }


void setSensitivity( int inPercent ) {
    sensitivityPercent = withinSensitivity( inPercent );
    SettingsManager::setSetting( "yumVoiceSensitivity", (int)sensitivityPercent );
    }


int sensitivity() {
    return sensitivityPercent;
    }


void setAutoMic( bool inAuto ) {
    autoOn = inAuto;
    SettingsManager::setSetting( "yumVoiceAuto", inAuto ? 1 : 0 );
    }


bool autoMic() {
    return autoOn;
    }


void setAutoAllowed( bool inAllowed ) {
    autoAllowed = inAllowed;
    }


static int percentOfMeter( int inPercent ) {
    return inPercent < 0 ? 0 : inPercent > 100 ? 100 : inPercent;
    }


void setThreshold( int inPercent ) {
    thresholdPercent = percentOfMeter( inPercent );
    SettingsManager::setSetting( "yumVoiceThreshold", (int)thresholdPercent );
    }


int threshold() {
    return thresholdPercent;
    }


bool isSending() {
    return sending;
    }


static void loadSettings() {
    autoOn = SettingsManager::getIntSetting( "yumVoiceAuto", 1 ) != 0;
    thresholdPercent = percentOfMeter(
        SettingsManager::getIntSetting( "yumVoiceThreshold", DEFAULT_THRESHOLD ) );
    sensitivityPercent = withinSensitivity(
        SettingsManager::getIntSetting( "yumVoiceSensitivity", 100 ) );
    int percent = SettingsManager::getIntSetting( "yumVoiceVolume", 100 );
    volumePercent = percent < 0 ? 0 : percent > MAX_VOLUME ? MAX_VOLUME : percent;
    char *name = SettingsManager::getStringSetting( "yumVoiceMic" );
    if( name != NULL ) {
        wantedMic = name;
        delete [] name;
        wantedMic.erase( wantedMic.find_last_not_of( " \r\n\t" ) + 1 );
        }
    }


void init() {
    loadSettings();
    if( !loopbackTest || encoder != NULL ) {
        return;
        }

    if( openCodec() ) {
        playbackOpen = openDevice( playbackDevice, ma_device_type_playback, playbackCallback );
        if( playbackOpen ) {
            captureOpen = openDevice( captureDevice, ma_device_type_capture, captureCallback );
            }
        }

    if( !captureOpen ) {
        shutdown();
        return;
        }
    AppLog::info( "Voice: loopback test running" );
    }


bool open( PacketSink inSink ) {
    if( voiceOpen ) {
        return true;
        }
    if( encoder != NULL ) {
        AppLog::error( "Voice: turn voice_loopback_test off to use voice chat" );
        return false;
        }
    if( !openCodec() ) {
        shutdown();
        return false;
        }
    sink = inSink;
    talking = false;
    autoAllowed = false;
    sentCount = 0;
    resetCapture();
    voiceOpen = true;
    playbackOpen = openDevice( playbackDevice, ma_device_type_playback, playbackCallback );
    if( !playbackOpen ) {
        close();
        return false;
        }
    captureOpen = openMicrophone();
    return true;
    }


void close() {
    if( voiceOpen ) {
        shutdown();
        }
    }


bool isOpen() {
    return voiceOpen;
    }


bool hasMicrophone() {
    return voiceOpen && captureOpen;
    }


void retryMicrophone() {
#ifdef __ANDROID__
    static double lastTry = 0;
    double now = game_getCurrentTime();
    if( !voiceOpen || captureOpen || now - lastTry < 1 ) {
        return;
        }
    lastTry = now;
    if( androidMicAllowed() ) {
        resetCapture();
        captureOpen = openMicrophone();
        }
#endif
    }


void setTalking( bool inTalking ) {
    talking = inTalking;
    }


long framesSent() {
    return sentCount;
    }


void shutdown() {
    // closing a device waits for its callback, so everything after is ours
    if( captureOpen ) {
        ma_device_uninit( &captureDevice );
        captureOpen = false;
        AppLog::infoF( "Voice: encoded %d frames, average %ld bytes, mic peak %d of 32767",
                       framesEncoded, framesEncoded > 0 ? bytesEncoded / framesEncoded : 0,
                       peakLevel );
        }
    if( playbackOpen ) {
        ma_device_uninit( &playbackDevice );
        playbackOpen = false;
        }
    if( playbackBufferReady ) {
        ma_pcm_rb_uninit( &playbackBuffer );
        playbackBufferReady = false;
        }
    if( encoder != NULL ) {
        opus_encoder_destroy( encoder );
        encoder = NULL;
        }
    if( decoder != NULL ) {
        opus_decoder_destroy( decoder );
        decoder = NULL;
        }
    clearSpeakers();
    {
        std::lock_guard<std::mutex> hold( speakerLock );
        voiceOpen = false;
        }
    talking = false;
    autoAllowed = false;
    sending = false;
    micLevel = 0;
    if( contextReady ) {
        ma_context_uninit( &context );
        contextReady = false;
        }
    }

}
