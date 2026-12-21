#ifndef GLESCOMPAT_INCLUDED
#define GLESCOMPAT_INCLUDED

// Desktop GL names on top of GLES 1.1, and the few GLU functions the engine calls

#ifdef __APPLE__
#include <OpenGLES/ES1/gl.h>
#include <OpenGLES/ES1/glext.h>
#else
#include <GLES/gl.h>
#endif
#include <math.h>

#define GLdouble GLfloat
#define GL_CLAMP GL_CLAMP_TO_EDGE
#define GL_SOURCE0_RGB GL_SRC0_RGB
#define GL_SOURCE0_ALPHA GL_SRC0_ALPHA
#define glClearDepth glClearDepthf
#define glOrtho glOrthof
#define glFrustum glFrustumf
#define glGetDoublev glGetFloatv


// nobody sees it while another app is open
bool androidIsAway();
static inline void drawArraysIfSeen( GLenum inMode, GLint inFirst, GLsizei inCount ) {
    if( ! androidIsAway() ) glDrawArrays( inMode, inFirst, inCount );
}
static inline void clearIfSeen( GLbitfield inMask ) {
    if( ! androidIsAway() ) glClear( inMask );
}
#define glDrawArrays drawArraysIfSeen
#define glClear clearIfSeen


static inline void gluPerspective( double inFovY, double inAspect, double inNear, double inFar ) {
    double top = inNear * tan( inFovY * M_PI / 360 );
    glFrustumf( -top * inAspect, top * inAspect, -top, top, inNear, inFar );
}


static inline void gluLookAt( double inEyeX, double inEyeY, double inEyeZ,
                              double inX, double inY, double inZ,
                              double inUpX, double inUpY, double inUpZ ) {
    double f[3] = { inX - inEyeX, inY - inEyeY, inZ - inEyeZ };
    double length = sqrt( f[0] * f[0] + f[1] * f[1] + f[2] * f[2] );
    for( int i = 0; i < 3; i++ ) f[i] /= length;

    double s[3] = { f[1] * inUpZ - f[2] * inUpY, f[2] * inUpX - f[0] * inUpZ,
                    f[0] * inUpY - f[1] * inUpX };
    length = sqrt( s[0] * s[0] + s[1] * s[1] + s[2] * s[2] );
    for( int i = 0; i < 3; i++ ) s[i] /= length;

    double u[3] = { s[1] * f[2] - s[2] * f[1], s[2] * f[0] - s[0] * f[2],
                    s[0] * f[1] - s[1] * f[0] };

    GLfloat m[16] = { (GLfloat)s[0], (GLfloat)u[0], (GLfloat)-f[0], 0,
                      (GLfloat)s[1], (GLfloat)u[1], (GLfloat)-f[1], 0,
                      (GLfloat)s[2], (GLfloat)u[2], (GLfloat)-f[2], 0,
                      0, 0, 0, 1 };
    glMultMatrixf( m );
    glTranslatef( -inEyeX, -inEyeY, -inEyeZ );
}


static inline void gluProject( double inX, double inY, double inZ,
                               const GLfloat *inModel, const GLfloat *inProjection,
                               const GLint *inViewport,
                               GLfloat *outX, GLfloat *outY, GLfloat *outZ ) {
    double in[4] = { inX, inY, inZ, 1 }, eye[4], clip[4];
    for( int r = 0; r < 4; r++ ) {
        eye[r] = 0;
        for( int c = 0; c < 4; c++ ) eye[r] += inModel[ c * 4 + r ] * in[c];
    }
    for( int r = 0; r < 4; r++ ) {
        clip[r] = 0;
        for( int c = 0; c < 4; c++ ) clip[r] += inProjection[ c * 4 + r ] * eye[c];
    }
    *outX = inViewport[0] + inViewport[2] * ( clip[0] / clip[3] + 1 ) / 2;
    *outY = inViewport[1] + inViewport[3] * ( clip[1] / clip[3] + 1 ) / 2;
    *outZ = ( clip[2] / clip[3] + 1 ) / 2;
}

#endif
