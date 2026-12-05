#include "voiceAudio.h"

#include "miniaudio.h"
#include <opus.h>

#include <stdlib.h>
#include <string.h>

#include "minorGems/util/log/AppLog.h"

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


static void processCapture( const opus_int16 *inSamples, int inCount ) {
    for( int i = 0; i < inCount; i++ ) {
        int level = abs( (int)inSamples[i] );
        if( level > peakLevel ) {
            peakLevel = level;
            }
        captureFrame[captureFill++] = inSamples[i];

        if( captureFill == FRAME_SAMPLES ) {
            captureFill = 0;
            unsigned char packet[MAX_PACKET];
            int length = opus_encode( encoder, captureFrame, FRAME_SAMPLES, packet, MAX_PACKET );
            if( length > 0 ) {
                framesEncoded++;
                bytesEncoded += length;
                loopbackPacket( packet, length );
                }
            }
        }
    }


static void captureCallback( ma_device *, void *, const void *inInput, ma_uint32 inFrames ) {
    processCapture( (const opus_int16 *)inInput, inFrames );
    }


static void playbackCallback( ma_device *, void *outOutput, const void *, ma_uint32 inFrames ) {
    pullPlayback( (opus_int16 *)outOutput, inFrames );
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


static bool openDevice( ma_device &outDevice, ma_device_type inType, ma_device_data_proc inCallback ) {
    ma_device_config config = ma_device_config_init( inType );
    config.sampleRate = SAMPLE_RATE;
    config.capture.format = ma_format_s16;
    config.capture.channels = 1;
    config.playback.format = ma_format_s16;
    config.playback.channels = 1;
    config.periodSizeInMilliseconds = 10;
    config.dataCallback = inCallback;

    const char *name = ( inType == ma_device_type_capture ) ? "microphone" : "playback";

    ma_result result = ma_device_init( NULL, &config, &outDevice );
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


void init() {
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
    }

}
