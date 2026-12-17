#include "voiceNet.h"

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
typedef SOCKET SocketHandle;
#else
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <signal.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <sys/types.h>
#include <unistd.h>
typedef int SocketHandle;
#define INVALID_SOCKET (-1)
#endif

#include <openssl/err.h>
#include <openssl/evp.h>
#include <openssl/ssl.h>

#include <string.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>

#include <nlohmann/json.hpp>

#include "minorGems/util/log/AppLog.h"

using json = nlohmann::json;

static const int HEADER_BYTES = 13;          // version, session, sequence
static const int TAG_BYTES = 16;
static const int KEY_BYTES = 32;
static const int MAX_OPUS = 1275;
static const int MAX_DATAGRAM = HEADER_BYTES + 1 + 12 + MAX_OPUS + TAG_BYTES;
static const size_t MAX_LINES = 1024 * 1024; // most we buffer from the server
static const size_t MAX_QUEUED_AUDIO = 10;

enum { TO_SERVER = 0, TO_CLIENT = 1 };
enum { PACKET_PING = 0, PACKET_AUDIO = 1 };


static double nowSeconds() {
    return std::chrono::duration<double>(
        std::chrono::steady_clock::now().time_since_epoch() ).count();
    }


static void putBig( unsigned char *outBytes, uint64_t inValue, int inCount ) {
    for( int i = inCount - 1; i >= 0; i-- ) {
        outBytes[i] = (unsigned char)( inValue & 0xFF );
        inValue >>= 8;
        }
    }


static uint64_t getBig( const unsigned char *inBytes, int inCount ) {
    uint64_t value = 0;
    for( int i = 0; i < inCount; i++ ) {
        value = ( value << 8 ) | inBytes[i];
        }
    return value;
    }


static void closeSocket( SocketHandle inSocket ) {
#ifdef _WIN32
    closesocket( inSocket );
#else
    ::close( inSocket );
#endif
    }


static void setNonBlocking( SocketHandle inSocket ) {
#ifdef _WIN32
    u_long on = 1;
    ioctlsocket( inSocket, FIONBIO, &on );
#else
    fcntl( inSocket, F_SETFL, fcntl( inSocket, F_GETFL, 0 ) | O_NONBLOCK );
#endif
    }


static bool connectPending() {
#ifdef _WIN32
    int error = WSAGetLastError();
    return error == WSAEWOULDBLOCK || error == WSAEINPROGRESS;
#else
    return errno == EINPROGRESS;
#endif
    }


// waits at most inMilliseconds for either socket
// 1 if inA became writable, -1 if its connection failed
static int waitFor( SocketHandle inA, SocketHandle inB, bool inWriteA, int inMilliseconds ) {
    fd_set readSet, writeSet, errorSet;
    FD_ZERO( &readSet );
    FD_ZERO( &writeSet );
    FD_ZERO( &errorSet );
    SocketHandle highest = inA;
    if( inWriteA ) {
        FD_SET( inA, &writeSet );
        FD_SET( inA, &errorSet );
        }
    else {
        FD_SET( inA, &readSet );
        }
    if( inB != INVALID_SOCKET ) {
        FD_SET( inB, &readSet );
        if( inB > highest ) {
            highest = inB;
            }
        }
    timeval timeout = { 0, inMilliseconds * 1000 };
    if( select( (int)highest + 1, &readSet, &writeSet, &errorSet, &timeout ) <= 0 ) {
        return 0;
        }
    if( FD_ISSET( inA, &errorSet ) ) {
        return -1;
        }
    return FD_ISSET( inA, &writeSet ) ? 1 : 0;
    }


static std::string base64Decode( const std::string &inText ) {
    if( inText.empty() || inText.size() % 4 != 0 ) {
        return "";
        }
    std::vector<unsigned char> out( inText.size() );
    int length = EVP_DecodeBlock( out.data(), (const unsigned char *)inText.data(),
                                  (int)inText.size() );
    if( length < 0 ) {
        return "";
        }
    for( size_t i = inText.size(); i > 0 && inText[i - 1] == '='; i-- ) {
        length--;
        }
    return std::string( (const char *)out.data(), length );
    }


// AES-256-GCM, returns bytes written or -1
static int crypt( bool inSeal, const unsigned char *inKey, int inDirection, uint64_t inSequence,
                  const unsigned char *inHeader, const unsigned char *inData, int inLength,
                  unsigned char *outData ) {
    unsigned char nonce[12] = { 0 };
    nonce[0] = (unsigned char)inDirection;
    putBig( nonce + 4, inSequence, 8 );

    int plainLength = inSeal ? inLength : inLength - TAG_BYTES;
    if( plainLength < 0 ) {
        return -1;
        }

    EVP_CIPHER_CTX *context = EVP_CIPHER_CTX_new();
    int written = 0, extra = 0;
    bool good = context != NULL
        && EVP_CipherInit_ex( context, EVP_aes_256_gcm(), NULL, inKey, nonce, inSeal ? 1 : 0 )
        && EVP_CipherUpdate( context, NULL, &written, inHeader, HEADER_BYTES )
        && EVP_CipherUpdate( context, outData, &written, inData, plainLength );
    if( good && !inSeal ) {
        good = EVP_CIPHER_CTX_ctrl( context, EVP_CTRL_GCM_SET_TAG, TAG_BYTES,
                                    (void *)( inData + plainLength ) );
        }
    good = good && EVP_CipherFinal_ex( context, outData + written, &extra ) > 0;
    if( good && inSeal ) {
        good = EVP_CIPHER_CTX_ctrl( context, EVP_CTRL_GCM_GET_TAG, TAG_BYTES,
                                    outData + plainLength );
        }
    EVP_CIPHER_CTX_free( context );
    if( !good ) {
        return -1;
        }
    return inSeal ? plainLength + TAG_BYTES : plainLength;
    }


struct Target {
    std::string host;
    int port;
    std::string token;
    std::string secret;
};


struct VoiceNet::Shared {
    AudioHandler audioHandler;

    std::mutex lock;
    std::condition_variable wake;
    // guarded by lock
    bool wanted = false;
    unsigned generation = 0;     // changes when a new connection is needed
    Target target;
    bool renewPending = false;
    std::vector<uint32_t> nearby;
    bool nearbyChanged = false;
    std::deque<std::string> audio;
    std::deque<std::string> commands;
    std::deque<Event> events;
    double lastKeepAlive = 0;

    std::atomic<bool> quit { false };
    std::thread thread;

    // network thread only
    SocketHandle tcp = INVALID_SOCKET;
    SocketHandle udp = INVALID_SOCKET;
    SSL_CTX *context = NULL;
    SSL *ssl = NULL;
    std::string incoming;
    std::string outgoing;
    unsigned char key[KEY_BYTES];
    uint32_t session = 0;
    uint64_t sendSequence = 0;
    uint64_t newestSequence = 0;
    uint64_t seenMask = 0;
    bool online = false;
    bool gotPong = false;
    double lastUdpPing = 0;
    double lastControlPing = 0;
    double lastHeard = 0;
    double started = 0;
    std::string failure;
    sockaddr_storage serverAddress;
    int serverAddressLength = 0;

    void run();
    bool abandoned( unsigned inGeneration );
    bool open( const Target &inTarget, unsigned inGeneration );
    void serve( unsigned inGeneration );
    void close();
    void fail( const std::string &inReason );
    void post( const Event &inEvent );
    void sendLine( const json &inMessage );
    bool pumpControl();
    void handleLine( const std::string &inLine );
    void startAudio( const json &inWelcome );
    void sendDatagram( int inKind, const unsigned char *inBody, int inLength );
    void readDatagrams();
};


void VoiceNet::Shared::fail( const std::string &inReason ) {
    if( failure.empty() ) {
        failure = inReason;
        }
    }


void VoiceNet::Shared::post( const Event &inEvent ) {
    std::lock_guard<std::mutex> hold( lock );
    events.push_back( inEvent );
    if( events.size() > 100 ) {
        events.pop_front();
        }
    }


bool VoiceNet::Shared::abandoned( unsigned inGeneration ) {
    std::lock_guard<std::mutex> hold( lock );
    return quit || !wanted || generation != inGeneration;
    }


bool VoiceNet::Shared::open( const Target &inTarget, unsigned inGeneration ) {
    addrinfo hints;
    memset( &hints, 0, sizeof( hints ) );
    hints.ai_socktype = SOCK_STREAM;
    addrinfo *found = NULL;
    std::string port = std::to_string( inTarget.port );
    if( getaddrinfo( inTarget.host.c_str(), port.c_str(), &hints, &found ) != 0 || !found ) {
        fail( "could not find " + inTarget.host );
        return false;
        }

    double deadline = nowSeconds() + 8;
    for( addrinfo *a = found; a != NULL && tcp == INVALID_SOCKET; a = a->ai_next ) {
        SocketHandle s = socket( a->ai_family, a->ai_socktype, a->ai_protocol );
        if( s == INVALID_SOCKET ) {
            continue;
            }
        setNonBlocking( s );
        bool connected = ::connect( s, a->ai_addr, (int)a->ai_addrlen ) == 0;
        if( !connected && connectPending() ) {
            while( !connected && nowSeconds() < deadline && !abandoned( inGeneration ) ) {
                int ready = waitFor( s, INVALID_SOCKET, true, 50 );
                if( ready == 0 ) {
                    continue;
                    }
                int error = 0;
                socklen_t errorLength = sizeof( error );
                getsockopt( s, SOL_SOCKET, SO_ERROR, (char *)&error, &errorLength );
                if( ready < 0 || error != 0 ) {
                    break;
                    }
                connected = true;
                }
            }
        if( connected ) {
            tcp = s;
            serverAddressLength = (int)a->ai_addrlen;
            memcpy( &serverAddress, a->ai_addr, a->ai_addrlen );
            }
        else {
            closeSocket( s );
            }
        }
    freeaddrinfo( found );
    if( tcp == INVALID_SOCKET ) {
        fail( "could not reach the voice server" );
        return false;
        }

    // encrypted, but the certificate is not checked: the server uses its own
    context = SSL_CTX_new( TLS_client_method() );
    ssl = context ? SSL_new( context ) : NULL;
    if( ssl == NULL ) {
        fail( "could not start TLS" );
        return false;
        }
    SSL_set_mode( ssl, SSL_MODE_ENABLE_PARTIAL_WRITE | SSL_MODE_ACCEPT_MOVING_WRITE_BUFFER );
    SSL_set_fd( ssl, (int)tcp );
    while( true ) {
        ERR_clear_error();
        int result = SSL_connect( ssl );
        if( result == 1 ) {
            break;
            }
        int error = SSL_get_error( ssl, result );
        if( ( error != SSL_ERROR_WANT_READ && error != SSL_ERROR_WANT_WRITE )
            || nowSeconds() > deadline || abandoned( inGeneration ) ) {
            fail( "TLS handshake failed" );
            return false;
            }
        waitFor( tcp, INVALID_SOCKET, error == SSL_ERROR_WANT_WRITE, 50 );
        }

    sendLine( { { "type", "hello" }, { "token", inTarget.token }, { "secret", inTarget.secret } } );
    started = lastHeard = lastControlPing = nowSeconds();
    return true;
    }


void VoiceNet::Shared::sendLine( const json &inMessage ) {
    outgoing += inMessage.dump( -1, ' ', false, json::error_handler_t::replace ) + "\n";
    }


bool VoiceNet::Shared::pumpControl() {
    while( !outgoing.empty() ) {
        ERR_clear_error();
        int sent = SSL_write( ssl, outgoing.data(), (int)outgoing.size() );
        if( sent > 0 ) {
            outgoing.erase( 0, sent );
            continue;
            }
        int error = SSL_get_error( ssl, sent );
        if( error == SSL_ERROR_WANT_READ || error == SSL_ERROR_WANT_WRITE ) {
            break;
            }
        fail( "lost the voice server" );
        return false;
        }

    char buffer[4096];
    bool closed = false;
    while( incoming.size() < MAX_LINES ) {
        ERR_clear_error();
        int got = SSL_read( ssl, buffer, sizeof( buffer ) );
        if( got > 0 ) {
            incoming.append( buffer, got );
            lastHeard = nowSeconds();
            continue;
            }
        int error = SSL_get_error( ssl, got );
        closed = error != SSL_ERROR_WANT_READ && error != SSL_ERROR_WANT_WRITE;
        break;
        }

    // lines first, the server says why before it hangs up
    size_t end;
    while( failure.empty() && ( end = incoming.find( '\n' ) ) != std::string::npos ) {
        std::string line = incoming.substr( 0, end );
        incoming.erase( 0, end + 1 );
        handleLine( line );
        }
    if( incoming.size() >= MAX_LINES ) {
        fail( "voice server sent too much" );
        }
    if( closed ) {
        fail( "voice server closed the connection" );
        }
    return failure.empty();
    }


void VoiceNet::Shared::handleLine( const std::string &inLine ) {
    try {
        json message = json::parse( inLine );
        std::string type = message.at( "type" ).get<std::string>();
        if( type == "welcome" ) {
            startAudio( message );
            }
        else if( type == "status" ) {
            Event event;
            event.type = Event::STATUS;
            event.access = message.at( "access" ).get<bool>();
            event.line = inLine;
            post( event );
            }
        else if( type == "peers" ) {
            Event event;
            event.type = Event::PEERS;
            for( const json &p : message.at( "peers" ) ) {
                Peer peer;
                peer.playerID = p.at( "player_id" ).get<uint32_t>();
                peer.account = p.at( "account" ).get<std::string>();
                peer.name = p.at( "name" ).get<std::string>();
                peer.muted = p.value( "muted", false );
                peer.micOff = p.value( "mic_off", false );
                event.peers.push_back( peer );
                }
            post( event );
            }
        else if( type == "ok" || type == "failed" || type == "list" || type == "users" ) {
            Event event;
            event.type = Event::MESSAGE;
            event.line = inLine;
            post( event );
            }
        else if( type == "error" ) {
            fail( "voice server: " + message.value( "reason", std::string( "error" ) ) );
            }
        }
    catch( const std::exception & ) {
        fail( "voice server sent something unreadable" );
        }
    }


void VoiceNet::Shared::startAudio( const json &inWelcome ) {
    std::string decoded = base64Decode( inWelcome.at( "key" ).get<std::string>() );
    if( decoded.size() != KEY_BYTES ) {
        fail( "voice server sent a bad key" );
        return;
        }
    memcpy( key, decoded.data(), KEY_BYTES );
    session = inWelcome.at( "session" ).get<uint32_t>();
    int port = inWelcome.at( "udp_port" ).get<int>();

    sockaddr_storage address = serverAddress;
    if( address.ss_family == AF_INET6 ) {
        ( (sockaddr_in6 *)&address )->sin6_port = htons( (unsigned short)port );
        }
    else {
        ( (sockaddr_in *)&address )->sin_port = htons( (unsigned short)port );
        }
    udp = socket( address.ss_family, SOCK_DGRAM, IPPROTO_UDP );
    if( udp == INVALID_SOCKET
        || ::connect( udp, (sockaddr *)&address, serverAddressLength ) != 0 ) {
        fail( "could not open the audio socket" );
        return;
        }
    setNonBlocking( udp );

    online = true;
    {
        std::lock_guard<std::mutex> hold( lock );
        nearbyChanged = true;
        audio.clear();
        commands.clear();
        }
    Event event;
    event.type = Event::ONLINE;
    post( event );
    }


void VoiceNet::Shared::sendDatagram( int inKind, const unsigned char *inBody, int inLength ) {
    unsigned char plain[1 + MAX_OPUS];
    unsigned char packet[MAX_DATAGRAM];
    if( inLength > MAX_OPUS ) {
        return;
        }
    plain[0] = (unsigned char)inKind;
    if( inLength > 0 ) {
        memcpy( plain + 1, inBody, inLength );
        }
    packet[0] = 1;
    putBig( packet + 1, session, 4 );
    putBig( packet + 5, sendSequence, 8 );
    int sealedLength = crypt( true, key, TO_SERVER, sendSequence, packet,
                              plain, inLength + 1, packet + HEADER_BYTES );
    // a sequence number is never used twice with one key
    sendSequence++;
    if( sealedLength > 0 ) {
        send( udp, (const char *)packet, HEADER_BYTES + sealedLength, 0 );
        }
    }


void VoiceNet::Shared::readDatagrams() {
    unsigned char packet[MAX_DATAGRAM + 1];
    unsigned char plain[MAX_DATAGRAM];
    for( int i = 0; i < 200; i++ ) {
        int length = (int)recv( udp, (char *)packet, sizeof( packet ), 0 );
        if( length < 0 ) {
            return;
            }
        if( length < HEADER_BYTES + 1 + TAG_BYTES || length > MAX_DATAGRAM
            || packet[0] != 1 || getBig( packet + 1, 4 ) != session ) {
            continue;
            }
        uint64_t sequence = getBig( packet + 5, 8 );
        int plainLength = crypt( false, key, TO_CLIENT, sequence, packet,
                                 packet + HEADER_BYTES, length - HEADER_BYTES, plain );
        if( plainLength < 1 ) {
            continue;
            }

        // refuse replays: a window over the last 64 sequence numbers
        uint64_t number = sequence + 1;
        if( number > newestSequence ) {
            uint64_t shift = number - newestSequence;
            seenMask = shift >= 64 ? 0 : seenMask << shift;
            seenMask |= 1;
            newestSequence = number;
            }
        else {
            uint64_t age = newestSequence - number;
            if( age >= 64 || ( seenMask & ( (uint64_t)1 << age ) ) ) {
                continue;
                }
            seenMask |= (uint64_t)1 << age;
            }

        if( plain[0] == PACKET_PING ) {
            gotPong = true;
            }
        else if( plain[0] == PACKET_AUDIO && plainLength > 13 ) {
            audioHandler( (uint32_t)getBig( plain + 1, 4 ), getBig( plain + 5, 8 ),
                          plain + 13, plainLength - 13 );
            }
        }
    }


void VoiceNet::Shared::serve( unsigned inGeneration ) {
    while( !abandoned( inGeneration ) ) {
        waitFor( tcp, udp, false, 5 );

        std::deque<std::string> frames;
        {
            std::lock_guard<std::mutex> hold( lock );
            if( nowSeconds() - lastKeepAlive > 5 ) {
                fail( "game stopped responding" );
                return;
                }
            if( online && renewPending ) {
                sendLine( { { "type", "renew" }, { "token", target.token },
                            { "secret", target.secret } } );
                renewPending = false;
                }
            if( online && nearbyChanged ) {
                sendLine( { { "type", "nearby" }, { "ids", nearby } } );
                nearbyChanged = false;
                }
            if( online ) {
                for( const std::string &command : commands ) {
                    outgoing += command + "\n";
                    }
                commands.clear();
                }
            frames.swap( audio );
            }

        double now = nowSeconds();
        if( online ) {
            if( now - lastControlPing > 15 ) {
                sendLine( { { "type", "ping" } } );
                lastControlPing = now;
                }
            if( now - lastUdpPing > ( gotPong ? 15 : 1 ) ) {
                sendDatagram( PACKET_PING, NULL, 0 );
                lastUdpPing = now;
                }
            for( const std::string &frame : frames ) {
                sendDatagram( PACKET_AUDIO, (const unsigned char *)frame.data(), (int)frame.size() );
                }
            readDatagrams();
            if( now - lastHeard > 45 ) {
                fail( "voice server stopped answering" );
                }
            }
        else if( now - started > 10 ) {
            fail( "voice server did not sign us in" );
            }

        if( !failure.empty() || !pumpControl() ) {
            return;
            }
        }
    }


void VoiceNet::Shared::close() {
    if( ssl != NULL ) {
        SSL_free( ssl );
        ssl = NULL;
        }
    if( context != NULL ) {
        SSL_CTX_free( context );
        context = NULL;
        }
    if( tcp != INVALID_SOCKET ) {
        closeSocket( tcp );
        tcp = INVALID_SOCKET;
        }
    if( udp != INVALID_SOCKET ) {
        closeSocket( udp );
        udp = INVALID_SOCKET;
        }
    incoming.clear();
    outgoing.clear();
    sendSequence = newestSequence = seenMask = 0;
    online = gotPong = false;
    lastUdpPing = 0;
    }


void VoiceNet::Shared::run() {
    while( !quit ) {
        Target to;
        unsigned current;
        {
            std::unique_lock<std::mutex> hold( lock );
            while( !quit && !wanted ) {
                wake.wait( hold );
                }
            if( quit ) {
                break;
                }
            to = target;
            current = generation;
            renewPending = false;
            }

        failure.clear();
        if( open( to, current ) ) {
            serve( current );
            }
        close();

        bool replaced;
        {
            std::lock_guard<std::mutex> hold( lock );
            replaced = generation != current;
            if( !replaced ) {
                wanted = false;
                }
            audio.clear();
            }
        if( !replaced && !quit ) {
            Event event;
            event.type = Event::OFFLINE;
            event.reason = failure;
            post( event );
            }
        }
    }


VoiceNet::VoiceNet( AudioHandler inAudioHandler )
        : mShared( new Shared() ) {
#ifdef _WIN32
    WSADATA data;
    WSAStartup( MAKEWORD( 2, 2 ), &data );
#else
    signal( SIGPIPE, SIG_IGN );
#endif
    mShared->audioHandler = inAudioHandler;
    mShared->thread = std::thread( &Shared::run, mShared );
    }


VoiceNet::~VoiceNet() {
    {
        std::lock_guard<std::mutex> hold( mShared->lock );
        mShared->quit = true;
        }
    mShared->wake.notify_all();
    mShared->thread.join();
    delete mShared;
#ifdef _WIN32
    WSACleanup();
#endif
    }


void VoiceNet::connect( const std::string &inHost, int inPort,
                        const std::string &inToken, const std::string &inSecret ) {
    {
        std::lock_guard<std::mutex> hold( mShared->lock );
        bool same = mShared->wanted && mShared->target.host == inHost
            && mShared->target.port == inPort;
        mShared->target = { inHost, inPort, inToken, inSecret };
        if( same ) {
            mShared->renewPending = true;
            }
        else {
            mShared->generation++;
            mShared->wanted = true;
            mShared->nearby.clear();
            mShared->events.clear();
            }
        mShared->lastKeepAlive = nowSeconds();
        }
    mShared->wake.notify_all();
    }


void VoiceNet::disconnect() {
    std::lock_guard<std::mutex> hold( mShared->lock );
    mShared->wanted = false;
    mShared->generation++;
    mShared->nearby.clear();
    mShared->events.clear();
    }


void VoiceNet::setNearby( const std::vector<uint32_t> &inPlayerIDs ) {
    std::lock_guard<std::mutex> hold( mShared->lock );
    if( inPlayerIDs != mShared->nearby ) {
        mShared->nearby = inPlayerIDs;
        mShared->nearbyChanged = true;
        }
    }


void VoiceNet::sendCommand( const std::string &inLine ) {
    std::lock_guard<std::mutex> hold( mShared->lock );
    if( mShared->wanted && mShared->commands.size() < 20 ) {
        mShared->commands.push_back( inLine );
        }
    }


void VoiceNet::sendAudio( const unsigned char *inData, int inLength ) {
    std::lock_guard<std::mutex> hold( mShared->lock );
    if( !mShared->wanted ) {
        return;
        }
    mShared->audio.push_back( std::string( (const char *)inData, inLength ) );
    if( mShared->audio.size() > MAX_QUEUED_AUDIO ) {
        mShared->audio.pop_front();
        }
    }


void VoiceNet::keepAlive() {
    std::lock_guard<std::mutex> hold( mShared->lock );
    mShared->lastKeepAlive = nowSeconds();
    }


bool VoiceNet::pollEvent( Event &outEvent ) {
    std::lock_guard<std::mutex> hold( mShared->lock );
    if( mShared->events.empty() ) {
        return false;
        }
    outEvent = mShared->events.front();
    mShared->events.pop_front();
    return true;
    }
