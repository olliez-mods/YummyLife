#include <map>
#include <set>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <vector>

#include "minorGems/util/SimpleVector.h"
#include "minorGems/util/stringUtils.h"
#include "minorGems/util/SettingsManager.h"

#include "minorGems/io/file/File.h"

#include "minorGems/crypto/hashes/sha1.h"

#include "minorGems/formats/encodingUtils.h"

#include "dataSync.h"
#include "exporter.h"
#include "objectBank.h"
#include "spriteBank.h"
#include "animationBank.h"
#include "importer.h"
#include "transitionBank.h"
#include "categoryBank.h"



static SimpleVector<int> currentBundleObjectIDs;

// objects that replace the receiver's object with the same ID
static std::set<int> replaceObjectIDs;



// the transitions that go with the export, found by scanning the
// transitions folder, since the bank doesn't remember file names
typedef struct ExportTransFile {
        int actor;
        int target;
        char lastUseActor;
        char lastUseTarget;
        int contFlag;

        // file name without .txt
        std::string name;
    } ExportTransFile;

static std::vector<ExportTransFile> allTransFiles;

static std::vector<std::string> exportTransNames;
static SimpleVector<int> refObjectIDs;
// parent IDs
static std::set<int> exportCategoryIDs;
static char exportExtrasDirty = true;

// object text to write in place of the live one
static std::map<int, std::string> originalObjects;




static void loadTransFileIndex() {
    allTransFiles.clear();

    File dir( NULL, "transitions" );

    if( ! dir.exists() || ! dir.isDirectory() ) {
        return;
        }

    int numFiles = 0;
    File **files = dir.getChildFiles( &numFiles );

    for( int i=0; i<numFiles; i++ ) {
        char *fileName = files[i]->getFileName();
        int length = (int)strlen( fileName );

        int actor = 0;
        int target = -2;

        if( length > 4 && strcmp( &( fileName[ length - 4 ] ), ".txt" ) == 0 &&
            sscanf( fileName, "%d_%d", &actor, &target ) == 2 ) {

            ExportTransFile f;
            f.actor = actor;
            f.target = target;
            f.lastUseActor = ( strstr( fileName, "_LA" ) != NULL );
            f.lastUseTarget = ( strstr( fileName, "_LT" ) != NULL ||
                                strstr( fileName, "_L." ) != NULL );

            f.contFlag = 0;

            // same rules the transition bank uses
            if( strstr( fileName, "_CONT" ) != NULL ) {
                if( strstr( fileName, "_CONTF" ) != NULL ) f.contFlag = 1;
                else if( strstr( fileName, "_CONTL" ) != NULL ) f.contFlag = 2;
                else if( strstr( fileName, "_CONTS" ) != NULL ) f.contFlag = 3;
                else f.contFlag = 4;
                }

            fileName[ length - 4 ] = '\0';
            f.name = fileName;

            allTransFiles.push_back( f );
            }

        delete [] fileName;
        delete files[i];
        }
    delete [] files;
    }



// NULL for no category, or one with nothing in it
static CategoryRecord *getUsedCategory( int inParentID ) {
    CategoryRecord *r = getCategory( inParentID );

    if( r != NULL && r->objectIDSet.size() == 0 ) {
        return NULL;
        }
    return r;
    }



static void addReference( std::set<int> *inRefSet, int inID ) {
    if( currentBundleObjectIDs.getElementIndex( inID ) != -1 ) {
        return;
        }
    ObjectRecord *o = getObject( inID, true );

    if( o != NULL && ! o->isUseDummy ) {
        inRefSet->insert( inID );
        }
    }



static void updateExportExtras() {
    if( ! exportExtrasDirty ) {
        return;
        }
    exportExtrasDirty = false;

    refObjectIDs.deleteAll();
    exportTransNames.clear();
    exportCategoryIDs.clear();

    if( currentBundleObjectIDs.size() == 0 ) {
        return;
        }

    loadTransFileIndex();

    std::set<int> chosen;

    for( int i=0; i<currentBundleObjectIDs.size(); i++ ) {
        int id = currentBundleObjectIDs.getElementDirect( i );

        // anything that uses the object as actor or target
        for( size_t f=0; f<allTransFiles.size(); f++ ) {
            if( allTransFiles[f].actor == id || allTransFiles[f].target == id ) {
                chosen.insert( (int)f );
                }
            }

        if( getUsedCategory( id ) != NULL ) {
            exportCategoryIDs.insert( id );
            }

        ReverseCategoryRecord *reverse = getReverseCategory( id );

        if( reverse != NULL ) {
            for( int c=0; c<reverse->categoryIDSet.size(); c++ ) {
                int parent = reverse->categoryIDSet.getElementDirect( c );

                if( getUsedCategory( parent ) != NULL ) {
                    exportCategoryIDs.insert( parent );
                    }
                }
            }

        // and anything that produces it
        SimpleVector<TransRecord*> *produces = getAllProduces( id );

        if( produces != NULL ) {
            for( int p=0; p<produces->size(); p++ ) {
                TransRecord *r = produces->getElementDirect( p );

                for( size_t f=0; f<allTransFiles.size(); f++ ) {
                    ExportTransFile *file = &( allTransFiles[f] );

                    if( file->actor == r->actor && file->target == r->target &&
                        file->lastUseActor == r->lastUseActor &&
                        file->lastUseTarget == r->lastUseTarget &&
                        file->contFlag == r->contTransFlag ) {
                        chosen.insert( (int)f );
                        }
                    }
                }
            }
        }

    File dir( NULL, "transitions" );

    std::set<std::string> sortedNames;
    std::set<int> refSet;

    for( std::set<int>::iterator it = chosen.begin(); it != chosen.end();
         it++ ) {
        ExportTransFile *f = &( allTransFiles[ *it ] );

        char *fileName = autoSprintf( "%s.txt", f->name.c_str() );
        File *file = dir.getChildFile( fileName );
        delete [] fileName;

        char *text = NULL;

        if( file->exists() ) {
            text = file->readFileContents();
            }
        delete file;

        if( text == NULL ) {
            continue;
            }

        int newActor = 0;
        int newTarget = 0;
        sscanf( text, "%d %d", &newActor, &newTarget );
        delete [] text;

        int ids[4] = { f->actor, f->target, newActor, newTarget };

        sortedNames.insert( f->name );

        for( int k=0; k<4; k++ ) {
            if( ids[k] > 0 ) {
                if( getUsedCategory( ids[k] ) != NULL ) {
                    exportCategoryIDs.insert( ids[k] );
                    }
                addReference( &refSet, ids[k] );
                }
            }
        }

    for( std::set<int>::iterator it = exportCategoryIDs.begin();
         it != exportCategoryIDs.end(); it++ ) {

        addReference( &refSet, *it );

        CategoryRecord *r = getCategory( *it );

        // the whole list matters for these, so the members travel too
        if( currentBundleObjectIDs.getElementIndex( *it ) != -1 ||
            r->isPattern || r->isProbabilitySet ) {

            for( int m=0; m<r->objectIDSet.size(); m++ ) {
                addReference( &refSet, r->objectIDSet.getElementDirect( m ) );
                }
            }
        }

    for( std::set<std::string>::iterator it = sortedNames.begin();
         it != sortedNames.end(); it++ ) {
        exportTransNames.push_back( *it );
        }
    for( std::set<int>::iterator it = refSet.begin(); it != refSet.end();
         it++ ) {
        refObjectIDs.push_back( *it );
        }
    }



SimpleVector<int> *getExportReferenceObjects() {
    updateExportExtras();
    return &refObjectIDs;
    }



int getExportTransitionCount() {
    updateExportExtras();
    return (int)exportTransNames.size();
    }



int getExportCategoryCount() {
    updateExportExtras();
    return (int)exportCategoryIDs.size();
    }



void getExportWiring( std::vector<std::string> *outTransNames,
                      std::set<int> *outCategoryIDs ) {
    updateExportExtras();

    *outTransNames = exportTransNames;
    *outCategoryIDs = exportCategoryIDs;
    }



void getFullExportList( SimpleVector<int> *outList ) {
    updateExportExtras();

    std::set<int> all;

    for( int i=0; i<currentBundleObjectIDs.size(); i++ ) {
        all.insert( currentBundleObjectIDs.getElementDirect( i ) );
        }
    for( int i=0; i<refObjectIDs.size(); i++ ) {
        all.insert( refObjectIDs.getElementDirect( i ) );
        }

    outList->deleteAll();

    for( std::set<int>::iterator it = all.begin(); it != all.end(); it++ ) {
        outList->push_back( *it );
        }
    }



void refreshExportExtras() {
    exportExtrasDirty = true;
    }



static int intCompare( const void *inA, const void * inB ) {
    int *a = (int*)inA;
    int *b = (int*)inB;
    
    if( *a < *b ) {
        return -1;
        }
    if( *a > *b ) {
        return 1;
        }
    return 0;
    }



static void sortBundleList() {
    int *idArray = currentBundleObjectIDs.getElementArray();
    int numObjects = currentBundleObjectIDs.size();
    
    qsort( idArray, numObjects, sizeof( int ), intCompare );

    currentBundleObjectIDs.deleteAll();
    
    currentBundleObjectIDs.push_back( idArray, numObjects );
    
    delete [] idArray;
    }



void setExportObjectReplace( int inObjectID, char inReplace ) {
    if( inReplace ) {
        replaceObjectIDs.insert( inObjectID );
        }
    else {
        replaceObjectIDs.erase( inObjectID );
        }
    }



char isExportObjectReplace( int inObjectID ) {
    return replaceObjectIDs.count( inObjectID ) > 0;
    }



char doesExportContain( int inObjectID ) {
    if( currentBundleObjectIDs.getElementIndex( inObjectID ) == -1 ) {
        return false;
        }
    return true;
    }


void addExportObject( int inObjectID ) {
    if( ! doesExportContain( inObjectID ) ) {
        currentBundleObjectIDs.push_back( inObjectID );
        sortBundleList();

        // one that the synced data has is an edit of it, not a new object
        char *path = autoSprintf( "%s/objects/%d.txt", SYNC_MIRROR_DIR,
                                  inObjectID );
        FILE *f = fopen( path, "rb" );

        if( f != NULL ) {
            fclose( f );
            replaceObjectIDs.insert( inObjectID );
            }
        delete [] path;
        exportExtrasDirty = true;
        }
    }



void removeExportObject( int inObjectID ) {
    currentBundleObjectIDs.deleteElementEqualTo( inObjectID );
    replaceObjectIDs.erase( inObjectID );
    exportExtrasDirty = true;
    // sorting maintained on removal
    }



void clearExportBundle() {
    currentBundleObjectIDs.deleteAll();
    replaceObjectIDs.clear();
    exportExtrasDirty = true;
    }






void writeAnimRecordToFile( FILE *inFILE, AnimationRecord *inRecord ) {
    File animationFolder( NULL, "animations" );

    if( ! animationFolder.exists() || ! animationFolder.isDirectory() ) {
        return;
        }
    char *animFileName = NULL;

    char *animTypeTag = NULL;
    
    if( inRecord->type < endAnimType ) {
        animFileName = 
            autoSprintf( "%d_%d.txt", inRecord->objectID, inRecord->type );
        animTypeTag = autoSprintf( "%d", inRecord->type );
        }
    else if( inRecord->type == extra ) {
        
        animFileName = 
            autoSprintf( "%d_7x%d.txt", inRecord->objectID, 
                         inRecord->extraIndex );
        animTypeTag = autoSprintf( "7x%d", inRecord->extraIndex );
        }
    else {
        // unsupported type
        printf( "Animation type %d for object id %d unsupported for export\n",
                inRecord->type, inRecord->objectID );
        return;
        }
    
    
    File *animFile = animationFolder.getChildFile( animFileName );
    
    if( ! animFile->exists() ) {
        printf( "Animation file %s does not exist\n", animFileName );
        
        delete [] animFileName;
        delete [] animTypeTag;
        delete animFile;
        return;
        }
    
    char *animTextData = animFile->readFileContents();
    
    delete animFile;
    
    if( animTextData == NULL ) {
        printf( "Failed to read animation file %s\n", animFileName );
        
        delete [] animFileName;
        delete [] animTypeTag;
        return;
        }
    
    delete [] animFileName;
    
    char found;
    char *cleanedAnimTextData = 
        replaceAll( animTextData, "\r\n", "\n", &found );
    
    delete [] animTextData;
    
    fprintf( inFILE, "anim %d %s %d#%s",
             inRecord->objectID,
             animTypeTag,
             (int)strlen( cleanedAnimTextData ), cleanedAnimTextData );
    
    delete [] animTypeTag;
    delete [] cleanedAnimTextData;
    }


SimpleVector<int> *getCurrentExportList() {
    return &currentBundleObjectIDs;
    }





char *getObjectIDListHash( SimpleVector<int> *inIDList ) {
    // make checksum of sorted list
    SimpleVector<char> idTextList;
    
    for( int i=0; i<inIDList->size(); i++ ) {
        
        char *s = autoSprintf( "%d ", 
                               inIDList->getElementDirect( i ) );
        
        idTextList.appendElementString( s );
        
        delete [] s;
        }

    char *idText = idTextList.getElementString();
    
    char *sha1Hash = computeSHA1Digest( idText );
    
    delete [] idText;

    // truncate to 6 characters
    sha1Hash[6] ='\0';

    char *lowerHash = stringToLowerCase( sha1Hash );
    
    delete [] sha1Hash;
    
    return lowerHash;
    }

    



// hash the same regardless of order in which objects are added
// since list is maintained in sorted order always.
char *getCurrentBundleHash() {
    // reference objects are in the bundle too, and the importer checks
    // the hash against every object it finds
    SimpleVector<int> fullList;
    getFullExportList( &fullList );

    return getObjectIDListHash( &fullList );
    }






// letters, digits, - and _ only, so the title is safe in a file name
static char *makeSafeFileTitle( const char *inTitle ) {
    char *safe = stringDuplicate( inTitle );

    for( int i=0; safe[i] != '\0'; i++ ) {
        char c = safe[i];

        if( ! ( ( c >= 'a' && c <= 'z' ) || ( c >= 'A' && c <= 'Z' ) ||
                ( c >= '0' && c <= '9' ) || c == '-' || c == '_' ) ) {
            safe[i] = '_';
            }
        }
    return safe;
    }



// single-line text for the meta block
static char *makeSingleLine( const char *inText ) {
    char *line = stringDuplicate( inText );

    for( int i=0; line[i] != '\0'; i++ ) {
        if( line[i] == '\n' || line[i] == '\r' ) {
            line[i] = ' ';
            }
        }
    return line;
    }



// members are listed with names, so ones not in the bundle can be matched
static std::string makeCategoryBody( CategoryRecord *inRecord ) {
    const char *type = "plain";

    if( inRecord->isPattern ) {
        type = "pattern";
        }
    else if( inRecord->isProbabilitySet ) {
        type = "probSet";
        }

    std::string body = std::string( "type=" ) + type + "\n";

    for( int i=0; i<inRecord->objectIDSet.size(); i++ ) {
        int id = inRecord->objectIDSet.getElementDirect( i );

        ObjectRecord *o = getObject( id, true );

        const char *name = "";

        if( o != NULL && o->description != NULL ) {
            name = o->description;
            }

        char *line = autoSprintf( "%d %f %s\n", id,
                                  inRecord->objectWeights.getElementDirect( i ),
                                  name );
        body += line;
        delete [] line;
        }
    return body;
    }



typedef std::vector< std::pair<int, std::string> > CategoryBlocks;


// sprite and sound IDs used by an object's file text
static void addTextAssets( const std::string &inText,
                           SimpleVector<int> *ioSprites,
                           SimpleVector<int> *ioSounds ) {
    int numLines = 0;
    char **lines = split( inText.c_str(), "\n", &numLines );

    for( int i=0; i<numLines; i++ ) {
        int id = -1;

        if( sscanf( lines[i], "spriteID=%d", &id ) == 1 ) {
            if( id > 0 && ioSprites->getElementIndex( id ) == -1 ) {
                ioSprites->push_back( id );
                }
            }
        else if( strstr( lines[i], "sounds=" ) == lines[i] ) {
            // slots split by , and sub sounds by #, each id:volume
            const char *c = &( lines[i][7] );

            while( c != NULL ) {
                id = atoi( c );

                if( id > 0 && ioSounds->getElementIndex( id ) == -1 ) {
                    ioSounds->push_back( id );
                    }
                c = strpbrk( c, ",#" );

                if( c != NULL ) {
                    c++;
                    }
                }
            }
        delete [] lines[i];
        }
    delete [] lines;
    }


// writes the objects, references and transitions currently listed
static char writeBundle( const char *inTitle, const char *inDescription,
                         const CategoryBlocks &inCategories,
                         const std::string &inMetaExtra,
                         std::string *outFileName ) {

    File exportDir( NULL, "exports" );
    
    if( !exportDir.exists() ) {
        exportDir.makeDirectory();
        }
    
    if( ! exportDir.exists() || ! exportDir.isDirectory() ) {
        printf( "Export failed:  'exports' directory doesn't exist.\n" );
        
        return false;
        }


    sortBundleList();

    SimpleVector<int> fullList;
    getFullExportList( &fullList );


    char *hash = getCurrentBundleHash();

    
    char *safeTitle = makeSafeFileTitle( inTitle );

    char *oxpFileName = autoSprintf( "%s_%d_%s.oxp", safeTitle, 
                                  currentBundleObjectIDs.size(),
                                  hash );

    delete [] safeTitle;
    
    delete [] hash;

    File *outFile = exportDir.getChildFile( oxpFileName );
    
    
    char *outFileAccessPath = outFile->getFullFileName();

    delete outFile;

    FILE *outFILE = fopen( outFileAccessPath, "wb" );

    delete [] outFileAccessPath;


    if( outFILE == NULL ) {
    
        printf( "Export failed:  failed to open file for writing:  exports/%s\n",
                oxpFileName );

        delete [] oxpFileName;
    
        return false;
        }
    




    // meta block comes first, importers that don't know it skip it
    char *metaTitle = makeSingleLine( inTitle );
    char *metaDescription = makeSingleLine( inDescription );

    char *metaBody = autoSprintf( "generator=YummyLife\n"
                                  "formatVersion=%d\n"
                                  "title=%s\n"
                                  "description=%s\n"
                                  "%s",
                                  YUMMY_EXPORT_FORMAT_VERSION,
                                  metaTitle, metaDescription,
                                  inMetaExtra.c_str() );
    delete [] metaTitle;
    delete [] metaDescription;

    fprintf( outFILE, "meta %d#%s", (int)strlen( metaBody ), metaBody );

    delete [] metaBody;


    // next is full export of all sprites
    // but first, get list of unique sprite IDs
    // don't repeat data if same sprite occurs multiple times in object
    
    SimpleVector<int> uniqueSpriteIDs;

    // do the same to accumulate list of unique sounds
    SimpleVector<int> uniqueSoundIDs;

    
    // when working on assembling uniqueSoundIDs, gather SoundUsages
    SimpleVector<SoundUsage *> soundUsages;

    

    // also scan animations for sounds
    // we'll use this list of animations later too
    SimpleVector<AnimationRecord *> animations;

    
    for( int i=0; i < fullList.size(); i++ ) {
        int objectID = fullList.getElementDirect( i );

        if( originalObjects.count( objectID ) > 0 ) {
            // only what the original uses, so left out edits don't travel
            addTextAssets( originalObjects[ objectID ], &uniqueSpriteIDs,
                           &uniqueSoundIDs );
            continue;
            }

        ObjectRecord *o = getObject( objectID );

        if( o == NULL ) {
            // skip any missing objects
            // they might have been deleted out from underneath us
            continue;
            }
        
        for( int s=0; s< o->numSprites; s++ ) {
            int id = o->sprites[ s ];
            
            if( uniqueSpriteIDs.getElementIndex( id ) == -1 ) {
                // not already seen on our list of unique IDs
                
                uniqueSpriteIDs.push_back( id );
                }
            }
        
    
        soundUsages.push_back( &( o->creationSound ) );
        soundUsages.push_back( &( o->usingSound ) );
        soundUsages.push_back( &( o->eatingSound ) );
        soundUsages.push_back( &( o->decaySound ) );
        
        SimpleVector<AnimationRecord*> thisObjectAnimations;
        
        for( int a=ground; a<endAnimType; a++ ) {
            AnimationRecord *r = getAnimation( objectID, (AnimType)a );
            
            if( r != NULL ) {
                thisObjectAnimations.push_back( r );
                }
            }
        
        int numExtra = getNumExtraAnim( objectID );
        
        if( numExtra > 0 ) {
            AnimationRecord **extras = getAllExtraAnimations( objectID );    

            for( int e=0; e<numExtra; e++ ) {
                AnimationRecord *r = extras[e];
            
                if( r != NULL ) {
                    thisObjectAnimations.push_back( r );
                    }
                }
            delete [] extras;
            }
        
    
        for( int a=0; a < thisObjectAnimations.size(); a++ ) {
            AnimationRecord *r = thisObjectAnimations.getElementDirect( a );
        
            for( int s=0; s < r->numSounds; s++ ) {
                soundUsages.push_back( &( r->soundAnim[s].sound ) );
                }
            }

        animations.push_back_other( & thisObjectAnimations );
        }
    
    

    // now that we've gathered all SoundUsages, scan them for unique sound IDs
    
    for( int s=0; s< soundUsages.size(); s++ ) {
        SoundUsage *u = soundUsages.getElementDirect( s );
        
        for( int b=0; b < u->numSubSounds; b++ ) {
            int id = u->ids[b];
            
            
            if( uniqueSoundIDs.getElementIndex( id ) == -1 ) {
                // not already seen on our list of unique IDs
                
                uniqueSoundIDs.push_back( id );
                }
            }
        }
    
    // done gathering unique sound IDs

        



    File spriteFolder( NULL, "sprites" );
    
    if( ! spriteFolder.exists() || ! spriteFolder.isDirectory() ) {
        printf( "Export failed:  'sprites' directory does not exist\n" );
        
        fclose( outFILE );
        
        delete [] oxpFileName;

        return false;
        }


    File soundFolder( NULL, "sounds" );
    
    if( ! soundFolder.exists() || ! soundFolder.isDirectory() ) {
        printf( "Export failed:  'sounds' directory does not exist\n" );
        
        fclose( outFILE );

        delete [] oxpFileName;
        
        return false;
        }


    File objectFolder( NULL, "objects" );
    
    if( ! objectFolder.exists() || ! objectFolder.isDirectory() ) {
        printf( "Export failed:  'objects' directory does not exist\n" );
        
        fclose( outFILE );
        
        delete [] oxpFileName;

        return false;
        }


    File animationFolder( NULL, "animations" );
    
    if( ! animationFolder.exists() || ! animationFolder.isDirectory() ) {
        printf( "Export failed:  'animations' directory does not exist\n" );
        
        fclose( outFILE );
        
        delete [] oxpFileName;
        
        return false;
        }



    // first in file, output unique sprites

    for( int s=0; s< uniqueSpriteIDs.size(); s++ ) {
        int id = uniqueSpriteIDs.getElementDirect( s );
        
        SpriteRecord *r = getSpriteRecord( id );
        
        if( r != NULL ) {
            
            int tgaFileSize;
            unsigned char *tgaData = NULL;
            
            char *tgaFileName = autoSprintf( "%d.tga", id );
            
            File *tgaFile = spriteFolder.getChildFile( tgaFileName );
            
            if( ! tgaFile->exists() ) {
                printf( "TGA file sprites/%s does not exist\n",
                        tgaFileName );
                }
            else {
                tgaData = tgaFile->readFileContents( &tgaFileSize );
                }
            
            delete tgaFile;
            delete [] tgaFileName;
                    
            
            if( tgaData == NULL ) {
                printf( "Failed to read from sprite TGA file for id %d\n", id );
                continue;
                }

            // header format:
            // sprite id multBlend centAncXOff centAncYOff tgaSize#

            // escape any # in sprite tag
            char *tag = r->tag;
            
            char *tagToDestroy = NULL;
            
            
            if( strstr( tag, "#" ) != NULL ) {
                char found;
                
                tagToDestroy = replaceAll( tag, "#", "_HASH_", &found );
                
                tag = tagToDestroy;
                }
            

            const char *authorString = "";
            
            char *authorStringToDestroy = NULL;
            

            if( r->authorTag != NULL ) {
                authorStringToDestroy = autoSprintf( "author=%s ", 
                                                     r->authorTag );
                authorString = authorStringToDestroy;
                }
            

            fprintf( outFILE, "sprite %d %s %d %d %d %s%d#",
                     id, tag, r->multiplicativeBlend, 
                     r->centerAnchorXOffset,
                     r->centerAnchorYOffset,
                     authorString,
                     tgaFileSize );
            
            fwrite( tgaData, 1, tgaFileSize, outFILE );

            delete [] tgaData;

            if( tagToDestroy != NULL ) {
                delete [] tagToDestroy;
                }

            if( authorStringToDestroy != NULL ) {
                delete [] authorStringToDestroy;
                }
            }
        }



    
    // next in file, output unique sounds

    for( int s=0; s< uniqueSoundIDs.size(); s++ ) {
        int id = uniqueSoundIDs.getElementDirect( s );
            
        int soundFileSize;
        
        // can also be OGG
        const char *soundFileType = "AIFF";
        
        unsigned char *soundFileData = NULL;
        
        File *soundFile = NULL;
        
        
        char *aiffFileName = autoSprintf( "%d.aiff", id );
            
        soundFile = soundFolder.getChildFile( aiffFileName );
        
        delete [] aiffFileName;
        

        if( ! soundFile->exists() ) {
            
            delete soundFile;
            
            // try ogg
            soundFileType = "OGG";
            
            char *oggFileName = autoSprintf( "%d.ogg", id );
            
            soundFile = soundFolder.getChildFile( oggFileName );
            
            delete [] oggFileName;
            }
        
        if( ! soundFile->exists() ) {
            printf( "Neither file sounds/%d.aiff nor sounds/%d.ogg exists\n",
                    id, id );
            delete soundFile;
            continue;
            }
        
        soundFileData = soundFile->readFileContents( &soundFileSize );
        
        delete soundFile;
            
        if( soundFileData == NULL ) {
            printf( "Failed to read from sound AIFF or OGG file for id %d\n", 
                    id );
            continue;
            }

        // header format:
        // sound id type fileSize#
        //
        // OR
        // sound id type author=authorTag fileSize#
        
        const char *authorString = "";
            
        char *authorStringToDestroy = NULL;

        char *txtFileName = autoSprintf( "%d.txt", id );
            
        File *txtFile = soundFolder.getChildFile( txtFileName );
            
        delete [] txtFileName;

        if( txtFile->exists() ) {
            char *authorFileContents = txtFile->readFileContents();

            if( authorFileContents != NULL ) {
                
                char loneTagBuffer[100];
                
                loneTagBuffer[0] = '\0';
                
                sscanf( authorFileContents, "author=%99s", loneTagBuffer );
                
                if( strlen( loneTagBuffer ) > 0 ) {
                    
                    authorStringToDestroy = autoSprintf( "author=%s ", 
                                                         loneTagBuffer );
                    authorString = authorStringToDestroy;
                    }
                
                delete [] authorFileContents;
                }
            }
        delete txtFile;
        
        fprintf( outFILE, "sound %d %s %s%d#",
                 id, soundFileType, authorString, soundFileSize );
        
        fwrite( soundFileData, 1, soundFileSize, outFILE );
        
        delete [] soundFileData;

        if( authorStringToDestroy != NULL ) {
            delete [] authorStringToDestroy;
            }
        }
    
    

    

    // next output the objects
    int numObjectsWritten = 0;

    for( int i=0; i < fullList.size(); i++ ) {
        int objectID = fullList.getElementDirect( i );

        char *objectFileName = autoSprintf( "%d.txt", objectID );
            
        File *objectFile = objectFolder.getChildFile( objectFileName );
        
        delete [] objectFileName;
    
  
        if( ! objectFile->exists() ) {
            printf( "Export non-fatal error, "
                    "objects/%d.txt does not exist\n", objectID );

            // skip this object that has no file
            delete objectFile;
        
            continue;
            }
    
        
        char *objectTextData = objectFile->readFileContents();
    
        delete objectFile;
    

        if( objectTextData == NULL ) {
            printf( "Export non-fatal error, "
                    "failed to read from objects/%d.txt\n", objectID );
            
            continue;
            }
    
        
        if( originalObjects.count( objectID ) > 0 ) {
            delete [] objectTextData;
            objectTextData =
                stringDuplicate( originalObjects[ objectID ].c_str() );
            }

        // normalize line endings

        char found;
        char *cleanedObjectTextData = 
            replaceAll( objectTextData, "\r\n", "\n", &found );
        
        delete [] objectTextData;
        
        // the mode goes before the size, which has to stay the last field
        const char *modeName = "new";

        if( refObjectIDs.getElementIndex( objectID ) != -1 ) {
            // only used by the transitions, not part of what was exported
            modeName = "ref";
            }
        else if( isExportObjectReplace( objectID ) ) {
            modeName = "replace";
            }

        fprintf( outFILE, "object %d mode=%s %d#%s",
                 objectID, modeName,
                 (int)strlen( cleanedObjectTextData ), cleanedObjectTextData );
        numObjectsWritten++;
        
        delete [] cleanedObjectTextData;    
        }
    
    

    // last, write animations to file
    // we assembled list of animations earlier, when working on sounds
    for( int a=0; a<animations.size(); a++ ) {
        writeAnimRecordToFile( outFILE, animations.getElementDirect( a ) );
        }


    // categories, importers that don't know them skip them
    int numCategoriesWritten = 0;

    for( size_t c=0; c<inCategories.size(); c++ ) {
        fprintf( outFILE, "category %d %d#%s", inCategories[c].first,
                 (int)inCategories[c].second.size(),
                 inCategories[c].second.c_str() );
        numCategoriesWritten++;
        }


    // then the transitions, importers that don't know them skip them
    int numTransWritten = 0;
    File transFolder( NULL, "transitions" );

    for( size_t tr=0; tr<exportTransNames.size(); tr++ ) {
        char *transFileName = autoSprintf( "%s.txt",
                                           exportTransNames[tr].c_str() );
        File *transFile = transFolder.getChildFile( transFileName );
        delete [] transFileName;

        char *transText = NULL;

        if( transFile->exists() ) {
            transText = transFile->readFileContents();
            }
        delete transFile;

        if( transText == NULL ) {
            continue;
            }

        char transFound;
        char *cleanedTransText =
            replaceAll( transText, "\r\n", "\n", &transFound );
        delete [] transText;

        fprintf( outFILE, "trans %s %d#%s", exportTransNames[tr].c_str(),
                 (int)strlen( cleanedTransText ), cleanedTransText );

        delete [] cleanedTransText;
        numTransWritten++;
        }
    
    
    fclose( outFILE );


    if( SettingsManager::getIntSetting( "compressExports", 1 ) != 1 ) {
        // compression of exports disabled
        // stop here
        if( outFileName != NULL ) {
            *outFileName = oxpFileName;
            }
        delete [] oxpFileName;

        return true;
        }
    

    
    File *inFile = exportDir.getChildFile( oxpFileName );
    


    int inLength;
    unsigned char *inData = inFile->readFileContents( &inLength );
    
    if( inData == NULL ) {
        printf( "Export failed:  could not re-open %s for reading\n",
                oxpFileName );
    
        delete [] oxpFileName;
        
        delete inFile;

        return false;
        }

    


    int zipLength;
    unsigned char *zipData = zipCompress( inData, inLength, &zipLength );
    
    delete [] inData;
    

    if( zipData == NULL ) {
        printf( "Export failed:  zipCompress failed\n" );
    
        delete [] oxpFileName;
        
        delete inFile;

        return false;
        }

    
    // turn .oxp into .oxz
    int lastCharIndex = strlen( oxpFileName ) - 1;
    
    if( oxpFileName[ lastCharIndex ] == 'p' ) {
        oxpFileName[ lastCharIndex ] = 'z';
        }
    else {
        printf( "Export failed:  base file %s does not end with .oxp\n",
                oxpFileName );
        
        delete [] zipData;
        delete [] oxpFileName;
        
        delete inFile;

        return false;
        }

    
    // this is the .oxz file
    outFile = exportDir.getChildFile( oxpFileName );
    
    // total number of blocks in the zipped bundle
    int totalBlockCount =
        1 + uniqueSpriteIDs.size() + uniqueSoundIDs.size() +
        numObjectsWritten + animations.size() + numCategoriesWritten +
        numTransWritten;

    printf( "Export has %d sprites, %d sounds, %d objects (%d only needed by "
            "transitions), %d animations, %d categories, and "
            "%d transitions\n",
            uniqueSpriteIDs.size(), uniqueSoundIDs.size(),
            numObjectsWritten, refObjectIDs.size(), animations.size(),
            numCategoriesWritten, numTransWritten );

    char *header = autoSprintf( "%d %d#", totalBlockCount, inLength );
    
    int headerLength = strlen( header );
    
    int headerPlusDataLength = headerLength + zipLength;
    
    unsigned char *headerPlusData = 
        new unsigned char[ headerPlusDataLength ];
    
    memcpy( headerPlusData, header, headerLength );
    
    delete [] header;

    memcpy( &( headerPlusData[headerLength] ), zipData, zipLength );
    
    delete [] zipData;
    

    char success = outFile->writeToFile( headerPlusData, headerPlusDataLength );

    delete [] headerPlusData;
    delete outFile;
    
    
    if( ! success ) {
        printf( "Export failed:  could not write to %s\n",
                oxpFileName );
    
        delete [] oxpFileName;
        
        delete inFile;

        return false;
        }    


    if( outFileName != NULL ) {
        *outFileName = oxpFileName;
        }
    delete [] oxpFileName;



    // don't keep base .oxp file around after export
    inFile->remove();

    delete inFile;

    return true;
    }



char exportChangesBundle( const char *inTitle, const char *inDescription,
                          const ExportChanges &inChanges,
                          std::string *outFileName ) {

    // borrow the export lists, and put the user's back after
    SimpleVector<int> savedIDs;
    savedIDs.push_back_other( &currentBundleObjectIDs );

    std::set<int> savedReplace = replaceObjectIDs;

    currentBundleObjectIDs.deleteAll();
    replaceObjectIDs = inChanges.replaceIDs;

    std::set<int> chosen = inChanges.newIDs;
    chosen.insert( inChanges.replaceIDs.begin(), inChanges.replaceIDs.end() );

    for( std::set<int>::iterator it = chosen.begin(); it != chosen.end();
         it++ ) {
        currentBundleObjectIDs.push_back( *it );
        }

    std::set<int> refSet;

    for( std::set<int>::const_iterator it = inChanges.neededIDs.begin();
         it != inChanges.neededIDs.end(); it++ ) {
        addReference( &refSet, *it );
        }

    exportTransNames = inChanges.transNames;

    for( size_t t=0; t<exportTransNames.size(); t++ ) {
        int ids[4] = { 0, 0, 0, 0 };
        sscanf( exportTransNames[t].c_str(), "%d_%d", &( ids[0] ), &( ids[1] ) );

        File folder( NULL, "transitions" );
        File *file = folder.getChildFile(
            ( exportTransNames[t] + ".txt" ).c_str() );

        if( file->exists() ) {
            char *text = file->readFileContents();

            if( text != NULL ) {
                sscanf( text, "%d %d", &( ids[2] ), &( ids[3] ) );
                delete [] text;
                }
            }
        delete file;

        for( int k=0; k<4; k++ ) {
            if( ids[k] > 0 ) {
                addReference( &refSet, ids[k] );
                }
            }
        }

    refObjectIDs.deleteAll();

    for( std::set<int>::iterator it = refSet.begin(); it != refSet.end();
         it++ ) {
        refObjectIDs.push_back( *it );
        }
    exportExtrasDirty = false;

    originalObjects.clear();

    for( int i=0; i<refObjectIDs.size(); i++ ) {
        int id = refObjectIDs.getElementDirect( i );

        std::map<int, std::string>::const_iterator it =
            inChanges.originalObjects.find( id );

        if( it != inChanges.originalObjects.end() ) {
            originalObjects[ id ] = it->second;
            }
        }

    std::string meta = "changes=1\n";

    for( size_t i=0; i<inChanges.metaLines.size(); i++ ) {
        meta += inChanges.metaLines[i] + "\n";
        }

    char success = writeBundle( inTitle, inDescription, inChanges.categories,
                                meta, outFileName );

    originalObjects.clear();

    currentBundleObjectIDs.deleteAll();
    currentBundleObjectIDs.push_back_other( &savedIDs );
    replaceObjectIDs = savedReplace;
    exportExtrasDirty = true;

    return success;
    }

