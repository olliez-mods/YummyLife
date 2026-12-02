#include "importPreview.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "minorGems/game/game.h"
#include "minorGems/game/gameGraphics.h"

#include "minorGems/util/SimpleVector.h"
#include "minorGems/util/stringUtils.h"

#include "minorGems/io/file/File.h"

#include "minorGems/graphics/RGBAImage.h"
#include "minorGems/sound/formats/aiff.h"

#include "objectBank.h"
#include "ogg.h"
#include "soundBank.h"


// age that people are shown at
#define PREVIEW_AGE 20

#define MAX_PREVIEW_ZOOM 1.5


typedef struct PreviewSprite {
        // bundle sprite ID, or local sprite ID
        int id;
        char local;

        // NULL if it couldn't be loaded
        SpriteHandle sprite;
        char multiplicative;

        // opaque area around the draw position, y up
        double minX, maxX, minY, maxY;
    } PreviewSprite;


typedef struct PreviewLayer {
        int spriteID;
        doublePair pos;
        double rot;
        char hFlip;
        FloatRGB color;
        double ageStart, ageEnd;
        int invisWorn;
        char behindSlots;
        char additive;
        char hidden;
    } PreviewLayer;


typedef struct PreviewObject {
        int id;
        char local;
        SimpleVector<PreviewLayer> *layers;
    } PreviewObject;


typedef struct PreviewSound {
        int id;
        SoundSpriteHandle sound;
    } PreviewSound;


static SimpleVector<PreviewSprite> previewSprites;
static SimpleVector<PreviewObject> previewObjects;
static SimpleVector<PreviewSound> previewSounds;

static ImportFileInfo *previewInfo = NULL;

static int nextSubSound = 0;



void clearImportPreview() {
    for( int i=0; i<previewSprites.size(); i++ ) {
        SpriteHandle s = previewSprites.getElement( i )->sprite;
        if( s != NULL ) {
            freeSprite( s );
            }
        }
    previewSprites.deleteAll();

    for( int i=0; i<previewObjects.size(); i++ ) {
        delete previewObjects.getElement( i )->layers;
        }
    previewObjects.deleteAll();

    for( int i=0; i<previewSounds.size(); i++ ) {
        SoundSpriteHandle s = previewSounds.getElement( i )->sound;
        if( s != NULL ) {
            freeSoundSprite( s );
            }
        }
    previewSounds.deleteAll();

    previewInfo = NULL;
    }



static void usePreviewInfo( ImportFileInfo *inInfo ) {
    if( previewInfo != inInfo ) {
        if( previewInfo != NULL ) {
            clearImportPreview();
            }
        previewInfo = inInfo;
        }
    }



static void loadPreviewSprite( PreviewSprite *outSprite,
                               unsigned char *inData, int inLength,
                               int inAnchorX, int inAnchorY ) {
    RawRGBAImage *image = readTGAFileRawFromBuffer( inData, inLength );

    if( image == NULL ) {
        return;
        }

    if( image->mNumChannels == 4 ) {
        int w = image->mWidth;
        int h = image->mHeight;

        int minX = w, maxX = -1, minY = h, maxY = -1;

        for( int y=0; y<h; y++ ) {
            for( int x=0; x<w; x++ ) {
                if( image->mRGBABytes[ ( y * w + x ) * 4 + 3 ] >= 64 ) {
                    if( x < minX ) minX = x;
                    if( x > maxX ) maxX = x;
                    if( y < minY ) minY = y;
                    if( y > maxY ) maxY = y;
                    }
                }
            }

        if( maxX >= minX ) {
            outSprite->minX = minX - w / 2 - inAnchorX;
            outSprite->maxX = maxX + 1 - w / 2 - inAnchorX;
            outSprite->minY = -( maxY + 1 - h / 2 - inAnchorY );
            outSprite->maxY = -( minY - h / 2 - inAnchorY );
            }

        outSprite->sprite = fillSprite( image->mRGBABytes, w, h );

        if( outSprite->sprite != NULL ) {
            doublePair offset = { (double)inAnchorX, (double)inAnchorY };
            setSpriteCenterOffset( outSprite->sprite, offset );
            }
        }

    delete image;
    }



static void loadLocalSprite( PreviewSprite *outSprite ) {
    File dir( NULL, "sprites" );

    char *tgaName = autoSprintf( "%d.tga", outSprite->id );
    char *txtName = autoSprintf( "%d.txt", outSprite->id );

    File *tga = dir.getChildFile( tgaName );
    File *txt = dir.getChildFile( txtName );

    delete [] tgaName;
    delete [] txtName;

    int mult = 0;
    int anchorX = 0;
    int anchorY = 0;

    if( txt->exists() ) {
        char *text = txt->readFileContents();

        if( text != NULL ) {
            sscanf( text, "%*s %d %d %d", &mult, &anchorX, &anchorY );
            delete [] text;
            }
        }

    if( tga->exists() ) {
        int length = 0;
        unsigned char *data = tga->readFileContents( &length );

        if( data != NULL ) {
            outSprite->multiplicative = ( mult == 1 );
            loadPreviewSprite( outSprite, data, length, anchorX, anchorY );
            delete [] data;
            }
        }

    delete tga;
    delete txt;
    }



static PreviewSprite *getPreviewSprite( int inID, char inLocal ) {
    for( int i=0; i<previewSprites.size(); i++ ) {
        PreviewSprite *s = previewSprites.getElement( i );

        if( s->id == inID && s->local == inLocal ) {
            return s;
            }
        }

    PreviewSprite s = { inID, inLocal, NULL, false, 0, 0, 0, 0 };

    if( inLocal ) {
        loadLocalSprite( &s );
        }
    else {
        for( int i=0; i<previewInfo->mSprites.size(); i++ ) {
            ImportAsset *a = previewInfo->mSprites.getElement( i );

            if( a->bundleID == inID ) {
                s.multiplicative = ( a->multiplicative == 1 );
                loadPreviewSprite( &s, a->data, a->length,
                                   a->anchorX, a->anchorY );
                break;
                }
            }
        }

    previewSprites.push_back( s );

    return previewSprites.getElement( previewSprites.size() - 1 );
    }



// marks the layers listed in a "name=1,4,5" line
static void markLayers( SimpleVector<PreviewLayer> *inLayers,
                        const char *inList, char inAdditive ) {
    int numParts = 0;
    char **parts = split( inList, ",", &numParts );

    for( int i=0; i<numParts; i++ ) {
        int index = -1;
        sscanf( parts[i], "%d", &index );

        if( index >= 0 && index < inLayers->size() ) {
            if( inAdditive ) {
                inLayers->getElement( index )->additive = true;
                }
            else {
                inLayers->getElement( index )->hidden = true;
                }
            }
        delete [] parts[i];
        }
    delete [] parts;
    }



static SimpleVector<PreviewLayer> *parseLayers( const char *inText ) {
    SimpleVector<PreviewLayer> *layers = new SimpleVector<PreviewLayer>;

    int numLines = 0;
    char **lines = split( inText, "\n", &numLines );

    for( int i=0; i<numLines; i++ ) {
        char *line = lines[i];

        if( strstr( line, "spriteID=" ) == line ) {
            PreviewLayer l = { -1, { 0, 0 }, 0, false, { 1, 1, 1 },
                               -1, -1, 0, false, false, false };
            sscanf( line, "spriteID=%d", &( l.spriteID ) );
            layers->push_back( l );
            }
        else if( layers->size() > 0 ) {
            PreviewLayer *l = layers->getElement( layers->size() - 1 );

            if( strstr( line, "pos=" ) == line ) {
                sscanf( line, "pos=%lf,%lf", &( l->pos.x ), &( l->pos.y ) );
                }
            else if( strstr( line, "rot=" ) == line ) {
                sscanf( line, "rot=%lf", &( l->rot ) );
                }
            else if( strstr( line, "hFlip=" ) == line ) {
                int flip = 0;
                sscanf( line, "hFlip=%d", &flip );
                l->hFlip = flip;
                }
            else if( strstr( line, "color=" ) == line ) {
                sscanf( line, "color=%f,%f,%f",
                        &( l->color.r ), &( l->color.g ), &( l->color.b ) );
                }
            else if( strstr( line, "ageRange=" ) == line ) {
                sscanf( line, "ageRange=%lf,%lf",
                        &( l->ageStart ), &( l->ageEnd ) );
                }
            else if( strstr( line, "invisHolding=" ) == line ) {
                int holding = 0;
                int worn = 0;
                int behind = 0;
                sscanf( line, "invisHolding=%d,invisWorn=%d,behindSlots=%d",
                        &holding, &worn, &behind );
                l->invisWorn = worn;
                l->behindSlots = behind;
                }
            else if( strstr( line, "spritesAdditiveBlend=" ) == line ) {
                markLayers( layers, strstr( line, "=" ) + 1, true );
                }
            else if( strstr( line, "useAppearIndex=" ) == line ) {
                // a fresh object doesn't show these yet
                markLayers( layers, strstr( line, "=" ) + 1, false );
                }
            }
        }

    for( int i=0; i<numLines; i++ ) {
        delete [] lines[i];
        }
    delete [] lines;

    return layers;
    }



static char isLayerShown( PreviewLayer *inLayer ) {
    if( inLayer->hidden || inLayer->invisWorn == 2 ) {
        return false;
        }
    if( inLayer->ageStart != -1 || inLayer->ageEnd != -1 ) {
        if( PREVIEW_AGE < inLayer->ageStart ||
            PREVIEW_AGE >= inLayer->ageEnd ) {
            return false;
            }
        }
    return true;
    }



static void drawLayers( SimpleVector<PreviewLayer> *inLayers, char inLocal,
                        doublePair inCenter,
                        double inWide, double inHigh ) {
    double minX = 0, maxX = 0, minY = 0, maxY = 0;
    char any = false;

    for( int i=0; i<inLayers->size(); i++ ) {
        PreviewLayer *l = inLayers->getElement( i );

        if( ! isLayerShown( l ) ) {
            continue;
            }

        PreviewSprite *s = getPreviewSprite( l->spriteID, inLocal );

        if( s->sprite == NULL ) {
            continue;
            }

        double angle = -2 * M_PI * l->rot;
        double c = cos( angle );
        double n = sin( angle );

        for( int k=0; k<4; k++ ) {
            double x = ( k & 1 ) ? s->maxX : s->minX;
            double y = ( k & 2 ) ? s->maxY : s->minY;

            if( l->hFlip ) {
                x = -x;
                }

            double rx = l->pos.x + x * c - y * n;
            double ry = l->pos.y + x * n + y * c;

            if( ! any || rx < minX ) minX = rx;
            if( ! any || rx > maxX ) maxX = rx;
            if( ! any || ry < minY ) minY = ry;
            if( ! any || ry > maxY ) maxY = ry;
            any = true;
            }
        }

    if( ! any ) {
        return;
        }

    double zoom = MAX_PREVIEW_ZOOM;

    if( ( maxX - minX ) * zoom > inWide ) {
        zoom = inWide / ( maxX - minX );
        }
    if( ( maxY - minY ) * zoom > inHigh ) {
        zoom = inHigh / ( maxY - minY );
        }

    doublePair origin = { inCenter.x - zoom * ( minX + maxX ) / 2,
                          inCenter.y - zoom * ( minY + maxY ) / 2 };

    // layers behind container slots first
    for( int pass=0; pass<2; pass++ ) {
        for( int i=0; i<inLayers->size(); i++ ) {
            PreviewLayer *l = inLayers->getElement( i );

            if( ! isLayerShown( l ) ||
                (char)( pass == 0 ) != (char)( l->behindSlots != 0 ) ) {
                continue;
                }

            PreviewSprite *s = getPreviewSprite( l->spriteID, inLocal );

            if( s->sprite == NULL ) {
                continue;
                }

            doublePair pos = { origin.x + zoom * l->pos.x,
                               origin.y + zoom * l->pos.y };

            setDrawColor( l->color.r, l->color.g, l->color.b, 1 );

            if( s->multiplicative ) {
                toggleMultiplicativeBlend( true );
                setDrawFade( 0.0f );
                }
            if( l->additive ) {
                toggleAdditiveBlend( true );
                }

            drawSprite( s->sprite, pos, zoom, l->rot, l->hFlip );

            if( s->multiplicative ) {
                toggleMultiplicativeBlend( false );
                }
            if( l->additive ) {
                toggleAdditiveBlend( false );
                }
            }
        }

    setDrawColor( 1, 1, 1, 1 );
    }



static SimpleVector<PreviewLayer> *getPreviewLayers( int inKey, char inLocal,
                                                     const char *inText ) {
    for( int i=0; i<previewObjects.size(); i++ ) {
        PreviewObject *o = previewObjects.getElement( i );

        if( o->id == inKey && o->local == inLocal ) {
            return o->layers;
            }
        }

    PreviewObject o = { inKey, inLocal, NULL };

    if( inLocal ) {
        File dir( NULL, "objects" );

        char *name = autoSprintf( "%d.txt", inKey );
        File *file = dir.getChildFile( name );
        delete [] name;

        char *text = NULL;

        if( file->exists() ) {
            text = file->readFileContents();
            }
        delete file;

        o.layers = parseLayers( text != NULL ? text : "" );

        if( text != NULL ) {
            delete [] text;
            }
        }
    else {
        o.layers = parseLayers( inText );
        }

    previewObjects.push_back( o );

    return o.layers;
    }



void drawImportPreviewObject( ImportFileInfo *inInfo, int inObjectIndex,
                              doublePair inCenter,
                              double inWide, double inHigh ) {
    usePreviewInfo( inInfo );

    if( inObjectIndex < 0 || inObjectIndex >= inInfo->mObjectTexts.size() ) {
        return;
        }

    drawLayers(
        getPreviewLayers( inObjectIndex, false,
                          inInfo->mObjectTexts.getElementDirect(
                              inObjectIndex ) ),
        false, inCenter, inWide, inHigh );
    }



void drawLocalPreviewObject( int inID, doublePair inCenter,
                             double inWide, double inHigh ) {
    drawLayers( getPreviewLayers( inID, true, NULL ),
                true, inCenter, inWide, inHigh );
    }



// bundle sound IDs and volumes for one slot of an object
static void getSlotSounds( ImportFileInfo *inInfo, int inObjectIndex,
                           int inSlot,
                           SimpleVector<ImportAsset*> *outSounds,
                           SimpleVector<double> *outVolumes ) {
    if( inObjectIndex < 0 || inObjectIndex >= inInfo->mObjectTexts.size() ) {
        return;
        }

    const char *line =
        strstr( inInfo->mObjectTexts.getElementDirect( inObjectIndex ),
                "\nsounds=" );

    if( line == NULL ) {
        return;
        }
    line += strlen( "\nsounds=" );

    char *copy = stringDuplicate( line );

    char *end = strpbrk( copy, "\r\n" );
    if( end != NULL ) {
        end[0] = '\0';
        }

    int numSlots = 0;
    char **slots = split( copy, ",", &numSlots );
    delete [] copy;

    if( inSlot < numSlots ) {
        int numSubs = 0;
        char **subs = split( slots[ inSlot ], "#", &numSubs );

        for( int i=0; i<numSubs; i++ ) {
            int id = -1;
            double volume = 1.0;
            sscanf( subs[i], "%d:%lf", &id, &volume );

            for( int s=0; id != -1 && s<inInfo->mSounds.size(); s++ ) {
                ImportAsset *a = inInfo->mSounds.getElement( s );

                if( a->bundleID == id ) {
                    outSounds->push_back( a );
                    outVolumes->push_back( volume );
                    break;
                    }
                }
            delete [] subs[i];
            }
        delete [] subs;
        }

    for( int i=0; i<numSlots; i++ ) {
        delete [] slots[i];
        }
    delete [] slots;
    }



int importPreviewSoundState( ImportFileInfo *inInfo, int inObjectIndex,
                             int inSlot ) {
    SimpleVector<ImportAsset*> sounds;
    SimpleVector<double> volumes;

    getSlotSounds( inInfo, inObjectIndex, inSlot, &sounds, &volumes );

    if( sounds.size() == 0 ) {
        return 0;
        }

    for( int i=0; i<sounds.size(); i++ ) {
        if( ! sounds.getElementDirect( i )->present ) {
            return 2;
            }
        }
    return 1;
    }



static SoundSpriteHandle decodeSound( ImportAsset *inAsset ) {
    SoundSpriteHandle handle = NULL;

    if( strcmp( inAsset->soundType, "AIFF" ) == 0 ) {
        int numSamples = 0;
        int16_t *samples = readMono16AIFFData( inAsset->data,
                                               inAsset->length,
                                               &numSamples );
        if( samples != NULL ) {
            handle = setSoundSprite( samples, numSamples );
            delete [] samples;
            }
        }
    else if( strcmp( inAsset->soundType, "OGG" ) == 0 ) {
        OGGHandle o = openOGG( inAsset->data, inAsset->length );

        int channels = getOGGChannels( o );
        int numSamples = getOGGTotalSamples( o );

        if( channels == 1 ) {
            int16_t *samples = new int16_t[ numSamples ];
            readAllMonoSamplesOGG( o, samples );
            handle = setSoundSprite( samples, numSamples );
            delete [] samples;
            }
        else if( channels == 2 ) {
            int16_t *left = new int16_t[ numSamples ];
            int16_t *right = new int16_t[ numSamples ];
            readAllStereoSamplesOGG( o, left, right );
            handle = setSoundSprite( left, right, numSamples );
            delete [] left;
            delete [] right;
            }
        closeOGG( o );
        }

    return handle;
    }



void playImportPreviewSound( ImportFileInfo *inInfo, int inObjectIndex,
                             int inSlot ) {
    usePreviewInfo( inInfo );

    SimpleVector<ImportAsset*> sounds;
    SimpleVector<double> volumes;

    getSlotSounds( inInfo, inObjectIndex, inSlot, &sounds, &volumes );

    if( sounds.size() == 0 ) {
        return;
        }

    int pick = nextSubSound % sounds.size();
    nextSubSound++;

    ImportAsset *asset = sounds.getElementDirect( pick );

    SoundSpriteHandle handle = NULL;
    char found = false;

    for( int i=0; i<previewSounds.size(); i++ ) {
        if( previewSounds.getElement( i )->id == asset->bundleID ) {
            handle = previewSounds.getElement( i )->sound;
            found = true;
            break;
            }
        }

    if( ! found ) {
        handle = decodeSound( asset );

        PreviewSound p = { asset->bundleID, handle };
        previewSounds.push_back( p );
        }

    if( handle != NULL ) {
        playSoundSprite( handle,
                         volumes.getElementDirect( pick ) *
                         getSoundEffectsLoudness(),
                         0.5 );
        }
    }
