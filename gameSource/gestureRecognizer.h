#ifndef GESTURERECOGNIZER_INCLUDED
#define GESTURERECOGNIZER_INCLUDED

#include <vector>

// Turns raw finger events into gestures. Knows nothing about the game.
// The left half of the screen moves, the right half acts, and a finger resting
// on one half makes the other half special.
// Distances are in pixels of a 1280 wide screen, y pointing up. Times are in seconds.
class GestureRecognizer {
public:
    enum Side { LEFT, RIGHT };
    enum Type {
        TAP,
        SWIPE,
        AIM_WALK,   // aiming, and the left finger lifted
        AIM_USE,    // aiming, and the right finger lifted
        PINCH       // both fingers sliding sideways, dirX 1 apart, -1 together
    };

    struct Gesture {
        Type type;
        Side side;
        double x, y;        // where the finger landed
        int dirX, dirY;     // SWIPE only, one of them is 0
        bool special;       // a finger was resting on the other half
        double distance;
        double seconds;
    };

    enum Role {
        UNDECIDED,
        STEER,      // left finger as a joystick, centered where it landed
        AIM,        // left finger sliding a target, from anchorX, anchorY
        DONE        // did its job, ignored until it lifts
    };

    struct Finger {
        int id;
        Side side;
        Role role;
        double startX, startY, x, y, startTime;
        double anchorX, anchorY;
        bool moved;         // has left the spot where it landed
        bool held;          // made something special, so lifting it is not a tap
        bool aimedWalking;  // AIM that began as STEER
        double idleSince;   // landed, or last made something special
    };

    double tapSlop = 25;        // a finger moving less than this is still
    double swipeDistance = 60;
    double swipeSeconds = 0.25; // the left finger steers after this
    double tapSeconds = 0.35;   // longer than this is not a tap
    double restSeconds = 0.15;  // a still right finger lets the left one aim after this
    double togetherSeconds = 0.05; // fingers landing this close have no order
    double pinchSeconds = 0.25; // both fingers land this close to pinch
    double pinchDistance = 25;  // each finger slides this far sideways
    double pinchWait = 0.4;     // a pinch is over this long after landing

    void down( int inID, double inX, double inY, double inTime );
    void move( int inID, double inX, double inY, double inTime );
    void up( int inID, double inX, double inY, double inTime );
    void cancel( int inID );
    void step( double inTime );
    void reset();

    bool isDown( int inID );
    const std::vector<Finger> &getFingers() { return fingers; }
    // the finger in charge of that half, or NULL
    const Finger *get( Side inSide );
    // a resting finger that is showing something may drift a little
    void hold( Side inSide );
    bool isResting( const Finger *inFinger, double inTime, double inSeconds );

    // gestures since the last call
    std::vector<Gesture> take();

private:
    std::vector<Finger> fingers;
    std::vector<Gesture> gestures;

    Finger *find( int inID );
    Finger *inCharge( Side inSide );
    bool pinch( double inTime );
    bool makeSpecial( Finger *inOther, const Finger &inFinger, double inTime );
    void add( Type inType, const Finger &inFinger, bool inSpecial, double inTime );
    void startAim( Finger *inLeft, Finger *inRight, double inX, double inY, double inTime );
};

#endif
