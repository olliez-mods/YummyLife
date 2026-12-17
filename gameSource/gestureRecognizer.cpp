#include "gestureRecognizer.h"

#include <math.h>
#include <stddef.h>

typedef GestureRecognizer::Finger Finger;


static double travelled( const Finger &inFinger ) {
    return hypot( inFinger.x - inFinger.startX, inFinger.y - inFinger.startY );
}


Finger *GestureRecognizer::find( int inID ) {
    for( Finger &f : fingers ) {
        if( f.id == inID ) return &f;
    }
    return NULL;
}


Finger *GestureRecognizer::inCharge( Side inSide ) {
    for( Finger &f : fingers ) {
        if( f.side == inSide && f.role != DONE ) return &f;
    }
    return NULL;
}


const Finger *GestureRecognizer::get( Side inSide ) {
    return inCharge( inSide );
}


bool GestureRecognizer::isDown( int inID ) {
    return find( inID ) != NULL;
}


bool GestureRecognizer::isResting( const Finger *inFinger, double inTime, double inSeconds ) {
    return inFinger != NULL && inFinger->role == UNDECIDED && ! inFinger->moved &&
        ( inFinger->held || inTime - inFinger->startTime >= inSeconds );
}


void GestureRecognizer::hold( Side inSide ) {
    Finger *f = inCharge( inSide );
    if( f != NULL && f->role == UNDECIDED && ! f->moved ) f->held = true;
}


void GestureRecognizer::add( Type inType, const Finger &inFinger, bool inSpecial,
                             double inTime ) {
    Gesture g = { inType, inFinger.side, inFinger.startX, inFinger.startY, 0, 0,
                  inSpecial, travelled( inFinger ), inTime - inFinger.startTime };

    if( inType == SWIPE ) {
        double dx = inFinger.x - inFinger.startX;
        double dy = inFinger.y - inFinger.startY;
        if( fabs( dx ) > fabs( dy ) ) g.dirX = dx > 0 ? 1 : -1;
        else g.dirY = dy > 0 ? 1 : -1;
    }
    gestures.push_back( g );
}


bool GestureRecognizer::pinch( double inTime ) {
    Finger *l = inCharge( LEFT );
    Finger *r = inCharge( RIGHT );
    if( l == NULL || r == NULL || r->role != UNDECIDED || l->held ||
        fabs( l->startTime - r->startTime ) > pinchSeconds ||
        inTime - fmax( l->startTime, r->startTime ) > pinchWait ) return false;

    // an aim that just started gives way, it hasn't done anything yet
    bool aiming = l->role == AIM && ! l->aimedWalking;
    if( ! aiming && ( l->role != UNDECIDED || r->held ) ) return false;

    double ldx = l->x - l->startX;
    double rdx = r->x - r->startX;
    if( fabs( ldx ) < pinchDistance || fabs( rdx ) < pinchDistance ||
        fabs( ldx ) < fabs( l->y - l->startY ) || fabs( rdx ) < fabs( r->y - r->startY ) ||
        ( ldx > 0 ) == ( rdx > 0 ) ) return false;

    Gesture g = { PINCH, RIGHT, r->startX, r->startY, ldx < 0 ? 1 : -1, 0, false,
                  fabs( ldx ) + fabs( rdx ), inTime - fmin( l->startTime, r->startTime ) };
    gestures.push_back( g );
    l->role = DONE;
    r->role = DONE;
    return true;
}


// actions are quick, so the still finger only has to land first
bool GestureRecognizer::makeSpecial( Finger *inOther, const Finger &inFinger, double inTime ) {
    if( ! isResting( inOther, inTime, 0 ) ||
        inOther->startTime > inFinger.startTime + togetherSeconds ) return false;
    inOther->held = true;
    inOther->idleSince = inTime;
    return true;
}


void GestureRecognizer::startAim( Finger *inLeft, Finger *inRight, double inX, double inY,
                                  double inTime ) {
    inLeft->aimedWalking = inLeft->role == STEER;
    inLeft->role = AIM;
    inLeft->anchorX = inX;
    inLeft->anchorY = inY;
    inRight->held = true;
    inRight->idleSince = inTime;
}


void GestureRecognizer::down( int inID, double inX, double inY, double inTime ) {
    cancel( inID ); // we never saw it leave
    step( inTime );

    Finger f = { inID, inX < 0 ? LEFT : RIGHT, UNDECIDED,
                 inX, inY, inX, inY, inTime, inX, inY, false, false, false, inTime };
    if( inCharge( f.side ) != NULL ) f.role = DONE;
    fingers.push_back( f );
}


void GestureRecognizer::move( int inID, double inX, double inY, double inTime ) {
    step( inTime );
    Finger *f = find( inID );
    if( f == NULL ) return;

    f->x = inX;
    f->y = inY;
    if( ( f->role == UNDECIDED || f->role == AIM ) && pinch( inTime ) ) return;
    if( f->role != UNDECIDED ) return;

    // a finger holding something open drifts, so it has to move on purpose
    if( travelled( *f ) > ( f->held ? swipeDistance : tapSlop ) ) f->moved = true;
    if( ! f->moved ) return;

    Finger *other = inCharge( f->side == LEFT ? RIGHT : LEFT );

    if( f->side == LEFT ) {
        if( isResting( other, inTime, restSeconds ) ) startAim( f, other, f->startX, f->startY, inTime );
    }
    else if( travelled( *f ) >= swipeDistance ) {
        add( SWIPE, *f, makeSpecial( other, *f, inTime ), inTime );
        f->role = DONE;
    }
}


void GestureRecognizer::up( int inID, double inX, double inY, double inTime ) {
    // what the finger was doing is decided by when it lifted, not by slow frames
    Finger *f = find( inID );
    if( f == NULL ) return;
    if( f->role != UNDECIDED || inTime - f->startTime > swipeSeconds ) step( inTime );
    move( inID, inX, inY, inTime );

    Finger *other = inCharge( f->side == LEFT ? RIGHT : LEFT );

    if( f->role == AIM ) {
        add( AIM_WALK, *f, true, inTime );
        if( other != NULL ) other->idleSince = inTime; // still resting, for the next one
    }
    else if( f->side == RIGHT && f->role == UNDECIDED && other != NULL && other->role == AIM ) {
        bool aimed = ! other->aimedWalking ||
            hypot( other->x - other->anchorX, other->y - other->anchorY ) > tapSlop;
        if( aimed ) {
            add( AIM_USE, *f, true, inTime );
            other->role = DONE;
        }
        else {
            // changed their mind, or it was only a slow tap
            other->role = STEER;
            if( inTime - f->startTime <= tapSeconds ) add( TAP, *f, false, inTime );
        }
    }
    else if( f->role == UNDECIDED && f->moved ) {
        if( f->side == LEFT && travelled( *f ) >= swipeDistance ) add( SWIPE, *f, false, inTime );
    }
    else if( f->role == UNDECIDED && ! f->held && inTime - f->startTime <= tapSeconds ) {
        add( TAP, *f, makeSpecial( other, *f, inTime ), inTime );
    }
    cancel( inID );
}


void GestureRecognizer::cancel( int inID ) {
    Finger *f = find( inID );
    if( f != NULL ) fingers.erase( fingers.begin() + ( f - &fingers[0] ) );
}


void GestureRecognizer::step( double inTime ) {
    Finger *left = inCharge( LEFT );
    if( left == NULL ) return;

    if( left->role == UNDECIDED && left->moved &&
        inTime - left->startTime > swipeSeconds ) left->role = STEER;

    Finger *right = inCharge( RIGHT );

    if( left->role == STEER && isResting( right, inTime, restSeconds ) ) {
        startAim( left, right, left->x, left->y, inTime );
    }
}


void GestureRecognizer::reset() {
    fingers.clear();
    gestures.clear();
}


std::vector<GestureRecognizer::Gesture> GestureRecognizer::take() {
    std::vector<Gesture> result;
    result.swap( gestures );
    return result;
}
