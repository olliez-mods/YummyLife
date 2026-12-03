#include "transView.h"

#include "minorGems/game/Font.h"
#include "minorGems/game/drawUtils.h"
#include "minorGems/util/stringUtils.h"

#include <stdio.h>
#include <string.h>


extern Font *smallFont;



static void drawSmall( const char *inText, double inX, double inY ) {
    doublePair pos = { inX, inY };
    smallFont->drawString( inText, pos, alignLeft );
    }



const char *getTransSlotTitle( int inSlot ) {
    const char *titles[4] =
        { "Actor", "Target", "New actor", "New target" };

    return titles[ inSlot ];
    }



doublePair drawTransFrame( const TransStrip &inStrip, int inSlot, double inY,
                           FloatColor inEdge ) {
    double left = inStrip.left + inSlot * inStrip.step;
    double right = left + inStrip.wide;
    double half = inStrip.high / 2;

    setDrawColor( inEdge );
    drawRect( left, inY - half, right, inY + half );

    setDrawColor( 0.5, 0.5, 0.5, 1 );
    drawRect( left + 3, inY - half + 3, right - 3, inY + half - 3 );

    if( inSlot < 3 ) {
        setDrawColor( 1, 1, 1, 1 );
        doublePair sign = { ( right + left + inStrip.step ) / 2, inY };
        smallFont->drawString( inSlot == 1 ? "=" : "+", sign, alignCenter );
        }
    setDrawColor( 1, 1, 1, 1 );

    doublePair center = { left + inStrip.wide / 2, inY };
    return center;
    }



void drawTransWord( const TransStrip &inStrip, const char *inWord,
                    doublePair inCenter ) {
    setDrawColor( 0, 0, 0, 1 );

    const char *space = strchr( inWord, ' ' );

    if( space != NULL &&
        smallFont->measureString( inWord ) > inStrip.wide - 8 ) {

        char *first = stringDuplicate( inWord );
        first[ space - inWord ] = '\0';

        doublePair pos = { inCenter.x, inCenter.y + 8 };
        smallFont->drawString( first, pos, alignCenter );
        pos.y -= 16;
        smallFont->drawString( space + 1, pos, alignCenter );

        delete [] first;
        }
    else {
        smallFont->drawString( inWord, inCenter, alignCenter );
        }
    setDrawColor( 1, 1, 1, 1 );
    }



double drawWrappedText( const char *inText, double inX, double inY,
                        int inPerLine, int inMaxLines ) {
    const char *next = inText;

    for( int line=0; line<inMaxLines && next[0] != '\0'; line++ ) {
        int length = (int)strlen( next );

        if( length > inPerLine ) {
            length = inPerLine;

            int space = inPerLine;
            while( space > 0 && next[ space ] != ' ' ) {
                space--;
                }
            if( space > inPerLine / 2 ) {
                length = space;
                }
            }

        char *part = stringDuplicate( next );
        part[ length ] = '\0';

        doublePair pos = { inX, inY };
        smallFont->drawString( part, pos, alignLeft );
        delete [] part;

        next += length;

        while( next[0] == ' ' ) {
            next++;
            }
        inY -= 16;
        }
    return inY;
    }



#define NUM_TRANS_SETTINGS 9

// the numbers after the two results on a transition's first line
static void readTransSettings( const char *inText, double *outValues ) {
    double defaults[ NUM_TRANS_SETTINGS ] = { 0, 0, 0, 0, 0, 0, 1, 0, 0 };

    memcpy( outValues, defaults, sizeof( defaults ) );

    if( inText != NULL ) {
        sscanf( inText, "%*d %*d %lf %lf %lf %lf %lf %lf %lf %lf %lf",
                &( outValues[0] ), &( outValues[1] ), &( outValues[2] ),
                &( outValues[3] ), &( outValues[4] ), &( outValues[5] ),
                &( outValues[6] ), &( outValues[7] ), &( outValues[8] ) );
        }
    }



// destroyed by caller
static char *describeSetting( int inIndex, double inValue ) {
    const char *names[ NUM_TRANS_SETTINGS ] =
        { "Decay", "Actor min use", "Target min use",
          "Actor use reversed", "Target use reversed",
          "Move type", "Move distance",
          "Actor use kept", "Target use kept" };

    if( inIndex == 0 ) {
        if( inValue < 0 ) {
            return autoSprintf( "Decay: %d epochs", (int)( -inValue ) );
            }
        return autoSprintf( "Decay: %d sec", (int)inValue );
        }
    if( inIndex == 1 || inIndex == 2 ) {
        return autoSprintf( "%s: %.2f", names[ inIndex ], inValue );
        }
    if( inIndex == 5 || inIndex == 6 ) {
        return autoSprintf( "%s: %d", names[ inIndex ], (int)inValue );
        }
    return autoSprintf( "%s: %s", names[ inIndex ],
                        inValue != 0 ? "yes" : "no" );
    }



int drawTransSettings( const char *inOldText, const char *inNewText,
                       char inShowOld, char inShowNew, const char *inWas,
                       double inLeft, double inY, double inBottom,
                       const char *inFooter ) {
    double local[ NUM_TRANS_SETTINGS ];
    double bundle[ NUM_TRANS_SETTINGS ];
    double defaults[ NUM_TRANS_SETTINGS ];

    readTransSettings( inOldText, local );
    readTransSettings( inNewText, bundle );
    readTransSettings( NULL, defaults );

    char both = ( inShowOld && inShowNew );
    double *main = inShowNew ? bundle : local;

    double y = inY;
    int linesLeft = (int)( ( y - inBottom ) / 15 );
    int numDiffer = 0;
    int numHidden = 0;
    int numShown = 0;

    // differences first, then the other settings that aren't the default
    for( int pass=0; pass<2; pass++ ) {
        for( int i=0; i<NUM_TRANS_SETTINGS; i++ ) {
            char differs = ( both && local[i] != bundle[i] );

            if( differs != ( pass == 0 ) ||
                ( ! differs && main[i] == defaults[i] ) ) {
                continue;
                }
            if( differs ) {
                numDiffer++;
                }
            if( linesLeft <= 1 ) {
                numHidden++;
                continue;
                }

            char *line = describeSetting( i, main[i] );

            if( differs ) {
                char *was = describeSetting( i, local[i] );
                const char *value = strstr( was, ": " );

                char *longLine = autoSprintf(
                    "%s  (%s %s)", line, inWas,
                    value != NULL ? value + 2 : was );
                delete [] line;
                delete [] was;
                line = longLine;

                setDrawColor( 1, 0.85, 0.3, 1 );
                }
            drawSmall( line, inLeft, y );
            delete [] line;
            setDrawColor( 1, 1, 1, 1 );

            y -= 15;
            linesLeft--;
            numShown++;
            }
        }

    setDrawColor( 0.6, 0.6, 0.6, 1 );

    if( numHidden > 0 ) {
        char *more = autoSprintf( "+ %d more settings..", numHidden );
        drawSmall( more, inLeft, y );
        delete [] more;
        }
    else if( linesLeft > 0 && inFooter != NULL ) {
        drawSmall( inFooter, inLeft, y );
        }
    setDrawColor( 1, 1, 1, 1 );
    return numDiffer;
    }
