#include <map>
#include <set>
#include <string>
#include <vector>
#include <time.h>

#include "minorGems/util/SimpleVector.h"

#include "minorGems/io/file/File.h"

#include "minorGems/formats/encodingUtils.h"
#include "minorGems/graphics/RGBAImage.h"


#include "exporter.h"
#include "importer.h"
#include "categoryBank.h"

#include "spriteBank.h"
#include "soundBank.h"
#include "objectBank.h"
#include "animationBank.h"

#define YUMMYLIFE_MODS_DIR_NAME "YummyLiveResources/mods"



static SimpleVector<File*> loadFileList;

static int currentLoadFileIndex;


static char currentLoadScanned;


// for current mod/import that we're working on loading
static SimpleVector<char *> scannedLoadBlockHeaders;
        
static SimpleVector<int> scannedLoadDataBlockLengths;
        
static SimpleVector<unsigned char*> scannedLoadDataBlocks;

static int currentScannedLoadBlock;

// these are the object that were actually inserted into our objectBank
SimpleVector<int> scannedLoadObjectActuallyInserted;

// these are maintained by animationBank
SimpleVector<AnimationRecord *> scannedLoadAnimationsActuallyInserted;




typedef struct IDMapEntry {
        int loadedID;
        int bankID;
    } IDMapEntry;


// maps IDs in mod/import file to live IDs in our banks
// (in some cases, we may add resources to our banks, in other cases
//  we may find resources with the same hashes)
static SimpleVector<IDMapEntry> spriteIDMap;
static SimpleVector<IDMapEntry> soundIDMap;


// this map only used for ADD mode when importing
// we remap each object to a new ID (not replacing existing IDs)
// so we need to remap our animations which load later
static SimpleVector<IDMapEntry> objectIDMap;


static char importReplaceMode = false;

// bundle object ID -> IMPORT_ACTION_*, for the file being imported
static SimpleVector<int> importActionIDs;
static SimpleVector<int> importActionValues;
static SimpleVector<int> importTargetValues;

static SimpleVector<char*> importReportLines;

static char *readObjectName( unsigned char *inData, int inLength );


static int getImportAction( int inBundleObjectID ) {
    for( int i=0; i<importActionIDs.size(); i++ ) {
        if( importActionIDs.getElementDirect( i ) == inBundleObjectID ) {
            return importActionValues.getElementDirect( i );
            }
        }
    if( importReplaceMode ) {
        return IMPORT_ACTION_REPLACE;
        }
    return IMPORT_ACTION_ADD;
    }



static int getImportTarget( int inBundleObjectID ) {
    for( int i=0; i<importTargetValues.size(); i++ ) {
        if( importActionIDs.getElementDirect( i ) == inBundleObjectID ) {
            return importTargetValues.getElementDirect( i );
            }
        }
    return 0;
    }



// returns NULL if not found
static IDMapEntry* idMapLookup( SimpleVector<IDMapEntry> *inMap,
                                int inLoadedID ) {
    for( int i=0; i< inMap->size(); i++ ) {
        IDMapEntry *e = inMap->getElement( i );
        
        if( e->loadedID == inLoadedID ) {
            return e;
            }
        }
    return NULL;    
    }



static int applyMap( SimpleVector<IDMapEntry> *inMap,
                     int inLoadedID ) {
    IDMapEntry *e = idMapLookup( inMap, inLoadedID );
    
    if( e != NULL ) {
        return e->bankID;
        }
    
    // else no map found
    
    // return an invalid ID
    return -1;
    }



static void remapSounds( SoundUsage *inUsage ) {
    for( int i=0; i< inUsage->numSubSounds; i++ ) {
        inUsage->ids[i] = applyMap( &soundIDMap, inUsage->ids[i] );
        }
    }



static char *remapSounds( char *inUsageString ) {
    if( strstr( inUsageString, "-1:" ) == inUsageString ) {
        // re-printing an empty slot would lose its volume
        return stringDuplicate( inUsageString );
        }
    SoundUsage u = scanSoundUsage( inUsageString );

    remapSounds( &u );    
    
    char *usageString = stringDuplicate( printSoundUsage( u ) );

    clearSoundUsage( &u );

    return usageString;
    }



static void freeScannedData() {    
    scannedLoadBlockHeaders.deallocateStringElements();
    
    scannedLoadDataBlockLengths.deleteAll();
    
    for( int i=0; i<scannedLoadDataBlocks.size(); i++ ) {
        delete [] scannedLoadDataBlocks.getElementDirect( i );
        }
    scannedLoadDataBlocks.deleteAll();
    
    scannedLoadObjectActuallyInserted.deleteAll();
    scannedLoadAnimationsActuallyInserted.deleteAll();
    }



static int totalNumLoadBlocksToScan;

static int totalNumLoadBlocksScannedSoFar;




// Add any YummyLife resource mods if present
void addYummyLifeModsIfPresent() {
    File yummyModDir( NULL, YUMMYLIFE_MODS_DIR_NAME );

    if (!yummyModDir.exists()) return;
    if (yummyModDir.isDirectory()) {
        int numLoads;
        File **loads = yummyModDir.getChildFiles(&numLoads);

        for (int i = 0; i < numLoads; i++) {
            loadFileList.push_back(loads[i]);
        }
        printf("Added %d YummyLife resource mods\n", numLoads);
        delete[] loads;
    } else {
        printf("YummyLife mods path exists but is not a directory: %s\n", YUMMYLIFE_MODS_DIR_NAME);
    }
}

static int initLoaderStartInternal( const char *inDirName ) {

    File loadDir( NULL, inDirName );
    
    if( ! loadDir.exists() ) {
        loadDir.makeDirectory();
        }
    
    if( loadDir.exists() && loadDir.isDirectory() ) {
        int numLoads;
        File **loads = loadDir.getChildFiles( &numLoads );
        
        for( int i=0; i<numLoads; i++ ) {
            loadFileList.push_back( loads[i] );
            }
        delete [] loads;
        }
    
    addYummyLifeModsIfPresent();

    currentLoadFileIndex = 0;
    
    currentLoadScanned = false;


    // peek at header of each file here
    // to get total number of blocks to load

    totalNumLoadBlocksToScan = 0;

    for( int i=0; i<loadFileList.size(); i++ ) {
        File *file = loadFileList.getElementDirect( i );
        
        char *name = file->getFullFileName();
        
        FILE *f = fopen( name, "rb" );
        
        if( f == NULL ) {
            printf( "Failed to open mod/import file for reading: %s\n", name );
            delete [] name;
            delete file;
            loadFileList.deleteElement( i );
            i--;
            continue;
            }
        
        int blocks = 0;
        int numRead = fscanf( f, "%d", &blocks );
        
        fclose( f );

        if( numRead != 1 ) {
            printf( "Failed to read header block count "
                    "from mod/import file: %s\n",
                    name );
            delete [] name;
            delete file;
            loadFileList.deleteElement( i );
            i--;
            continue;
            }
        
        delete [] name;

        totalNumLoadBlocksToScan += blocks;
        }
    
    totalNumLoadBlocksScannedSoFar = 0;
    
    printf( "Loader sees %d total blocks to scan from folder '%s'\n",
            totalNumLoadBlocksToScan, inDirName );

    return totalNumLoadBlocksToScan;
    }




int initModLoaderStart() {
    return initLoaderStartInternal( "mods" );
    }


// inText destroyed by this call
// returns newly allocated string, destroyed by caller
static char *replaceIDLine( char *inText, int inOldID, int inNewID ) {

    char *lineToReplace = autoSprintf( "id=%d", inOldID );
    char *newLine = autoSprintf( "id=%d", inNewID );
    
    char found = false;
                            
    char *replacedString =
        replaceOnce( inText, lineToReplace,
                     newLine,
                     &found );
    
    delete [] lineToReplace;
    
    delete [] newLine;

    delete [] inText;
                    
    return replacedString;
    }



static float getLoadProgress() {
    return (float)totalNumLoadBlocksScannedSoFar / 
        (float)totalNumLoadBlocksToScan;
    }

    


// inReplaceObjects only observed if inSaveIntoDataDirs is true
// if inSaveIntoDataDirs is false, objects are always replaced
static float initLoaderStepInternal( char inSaveIntoDataDirs = false, 
                                     char inReplaceObjects = false ) {
    
    if( currentLoadFileIndex >= loadFileList.size() ) {
        return 1.0f;
        }

    if( ! currentLoadScanned ) {
        // scan it

        currentScannedLoadBlock = 0;
        
        File *currentFile =
            loadFileList.getElementDirect( currentLoadFileIndex );
        

        int dataSize;
        unsigned char *data = currentFile->readFileContents( &dataSize );
        
        if( data == NULL ) {
            currentLoadFileIndex ++;
            
            char *fileName = currentFile->getFileName();
            
            printf( "Failed to read from mod/import file %s\n", fileName );
            
            delete [] fileName;

            
            return getLoadProgress();
            }

        char isZip = false;
        
        char *fileName = currentFile->getFileName();

        if( strstr( fileName, ".oxz" ) != NULL ) {
            isZip = true;
            }

        delete [] fileName;

        if( isZip ) {
            
            char scanSuccess = false;
            
            unsigned char *dataWorking = data;
            // skip numBlocks at beginning of header
            scanIntAndSkip( (char **)( &dataWorking ), &scanSuccess );
            
            if( ! scanSuccess ) {
                // failed to scan header num blocks value
                delete [] data;

                char *fileName = currentFile->getFileName();

                printf( "Failed to scan block count header "
                        "from mod/import file %s\n",
                        fileName );
                
                delete [] fileName;

                currentLoadFileIndex ++;
                
                return getLoadProgress();
                }
            
            
            // this will skip the trailing # in the header too
            int plainDataLength =
                scanIntAndSkip( (char **)( &dataWorking ), &scanSuccess );
            
            // make sure # exists too, one char back from where we
            // ended our scanIntAndSkip
            if( ! scanSuccess || dataWorking[-1]  != '#' ) {

                // failed to scan header size value or trailing #
                delete [] data;

                char *fileName = currentFile->getFileName();

                printf( 
                    "Failed to scan decompressed size header "
                    "from mod/import file %s\n",
                    fileName );
                
                delete [] fileName;

                currentLoadFileIndex ++;
                
                return getLoadProgress();
                }
            
            // how far have we scanned ahead in data when skipping headers?
            int headerScanSize = (int)( dataWorking - data );
            

            unsigned char *plainData =
                zipDecompress( dataWorking,
                               // how much zipped data is left
                               // after headers scanned
                               dataSize - headerScanSize, 
                               plainDataLength );
            
            delete [] data;
            
            if( plainData == NULL ) {
                
                char *fileName = currentFile->getFileName();

                printf( "Failed to unzip from mod/import file %s\n", fileName );
                
                delete [] fileName;

                currentLoadFileIndex ++;
                
                return getLoadProgress();
                }
            

            data = plainData;
            dataSize = plainDataLength;
            }
        else {
            // not a zip file!
            // oxp files are not loadable (nor are other non .oxz files)
            delete [] data;
            
            
            char *fileName = currentFile->getFileName();
            
            printf( "Found unloadable file in mods/import folder: %s\n",
                    fileName );
            
            delete [] fileName;
            
            currentLoadFileIndex ++;
            
            return getLoadProgress();
            }
        
        
        // now have raw data


        // scan each block and save it
        
        // gather object ids as we go along
        SimpleVector<int> scannedObjectIDs;

        int dataPos = 0;
        
        int blockCount = 0;
        
        while( dataPos < dataSize ) {
            SimpleVector<char> scannedHeader;
            
            int headerStartPos = dataPos;

            while( data[ dataPos ] != '#' &&
                   dataPos < dataSize ) {
                
                scannedHeader.push_back( (char)( data[ dataPos ] ) );
                
                dataPos++;
                }
            
            if( data[dataPos] != '#' ) {
                printf( "Failed to find end of header when "
                        "scanning mod/import block %d\n", blockCount );
                
                break;
                }
            
            // terminate string
            data[dataPos] = '\0';
            
            char *header = stringDuplicate( (char*)( & data[headerStartPos] ) );
            
            if( strstr( header, "object " ) == header ) {
                // header is an object header
                
                int id = -1;
                sscanf( header, "object %d", &id );
                
                if( id != -1 ) {
                    scannedObjectIDs.push_back( id );
                    }
                }    
            
            int spacePos = dataPos;
            
            // walk backward to find space before end of header
            while( data[spacePos] != ' ' &&
                   spacePos >= 0 ) {
                
                spacePos--;
                }
            
            if( data[spacePos] != ' ' ) {
                printf( "Failed to find space near end of header when "
                        "scanning mod/import block %d\n", blockCount );
                
                delete [] header;
                break;
                }
            
            int blockDataLength = -1;
            
            sscanf( (char*)( & data[spacePos] ), "%d", &blockDataLength );
            
            if( blockDataLength == -1 ) {
                printf( "Failed to find block data length in header when "
                        "scanning mod/import block %d\n", blockCount );
                
                delete [] header;
                break;
                }
            

            // skip # in data (which has been replaced with \0 )
            dataPos++;
            
            if( dataSize - dataPos < blockDataLength ) {
                printf( "Block %d in mod/import file specifies data "
                        "length of %d "
                        "when there's only %d bytes left in data\n",
                        blockCount, blockDataLength, dataSize - dataPos );
                
                delete [] header;
                break;
                }
            
            unsigned char *blockData = new unsigned char[ blockDataLength ];
            
            memcpy( blockData, & data[ dataPos ], blockDataLength );
            

            scannedLoadBlockHeaders.push_back( header );
            scannedLoadDataBlockLengths.push_back( blockDataLength );
            scannedLoadDataBlocks.push_back( blockData );

            // skip the data, now that we've scanned it.
            dataPos += blockDataLength;
            
            blockCount++;
            }
        
        delete [] data;
        
        printf( "Scanned %d blocks from mod/import file\n", 
                scannedLoadBlockHeaders.size() );
        
        
        // compute hashes of object IDs

        char *correctHash = getObjectIDListHash( & scannedObjectIDs );
        
        fileName = currentFile->getFileName();

        char *extensionPos = strstr( fileName, ".oxz" );
        
        if( extensionPos != NULL ) {
            // terminate at .
            extensionPos[0] = '\0';
            }

        if( // extension not found
            extensionPos == NULL ||
            // OR stuff before extension too short for 6-letter hash
            ( extensionPos - fileName ) < 6 ||
            // OR six letters before extension do not match correct hash
            strcmp( correctHash, & extensionPos[ -6 ] ) != 0 ) {

            printf( "Hash check for mod/import file "
                    "failed (correct hash=%s): %s\n",
                    correctHash, & extensionPos[ -6 ] );
            
            delete [] correctHash;
            delete [] fileName;

            // dump this data
            freeScannedData();
            
            // move on to the next mod/import file
            currentLoadFileIndex ++;
            
            return getLoadProgress();
            }

        // hash check okay
        printf( "Hash for mod/import computed as %s, "
                "matches file name hash in %s\n",
                correctHash, fileName );
        delete [] correctHash;
        delete [] fileName;

        currentLoadScanned = true;

        if( ! inReplaceObjects ) {
            // show ID remapping
            printf( "Object ID remapping:\n" );
            }
        }
    else {
        // walk through blocks and process them
        
        char *currentHeader = 
            scannedLoadBlockHeaders.getElementDirect( currentScannedLoadBlock );
        
        int currentDataLength = 
            scannedLoadDataBlockLengths.getElementDirect( 
                currentScannedLoadBlock );
        
        unsigned char *currentDataBlock =
            scannedLoadDataBlocks.getElementDirect( currentScannedLoadBlock );
        
        if( strstr( currentHeader, "sprite " ) == currentHeader ) {
            
            char blockType[100];
            int id = -1;
            char tag[100];
            tag[0] = '\0';
            int multiplicativeBlend = 0;
            int centerAnchorXOffset = 0;
            int centerAnchorYOffset = 0;
            
            char authorTagBuffer[100];
            authorTagBuffer[0] = '\0';            

            char *authorTag = NULL;

            char containsAuthorTag = false;
            
            // skip spaces 3 times to get past tag field
            char *skipTag = strstr( currentHeader, " " );
            
            if( skipTag != NULL ) {
                skipTag = strstr( &( skipTag[1] ), " " );    
                }
            
            if( skipTag != NULL ) {
                skipTag = strstr( &( skipTag[1] ), " " );    
                }
            

            if( skipTag != NULL ) {
                // look for "author=" label
                // note that this might occur in the tag itself
                // (because = isn't a forbidden character there), which
                // is why we skip the tag before looking.

                if( strstr( skipTag, "author=" ) != NULL ) {
                    containsAuthorTag = true;
                    }
                }
            
            
            if( containsAuthorTag ) {
                sscanf( currentHeader, "%99s %d %99s %d %d %d author=%99s",
                        blockType, &id, tag, &multiplicativeBlend, 
                        &centerAnchorXOffset,
                        &centerAnchorYOffset,
                        authorTagBuffer );
                
                authorTag = authorTagBuffer;
                }
            else {
                sscanf( currentHeader, "%99s %d %99s %d %d %d",
                        blockType, &id, tag, &multiplicativeBlend, 
                        &centerAnchorXOffset,
                        &centerAnchorYOffset );
                }
            

            
            if( id > -1 ) {
                // header at least contained an ID                

                if( strstr( tag, "_HASH_" ) ) {
                    // restore hashes in tag from escape sequences
                    
                    char found;
                    char *tagWithHash = 
                        replaceAll( tag, "_HASH_", "#", &found );
                    
                    memcpy( tag, tagWithHash, strlen( tagWithHash ) + 1 );
                    
                    delete [] tagWithHash;
                    }
                
                

                int bankID = 
                    doesSpriteRecordExist(
                        currentDataLength,
                        currentDataBlock,
                        tag,
                        multiplicativeBlend,
                        centerAnchorXOffset, centerAnchorYOffset );
                
                if( bankID == -1 ) {
                    // no sprite found, need to add a new one to bank

                    if( inSaveIntoDataDirs ) {                        
                        RawRGBAImage *rawImage = 
                            readTGAFileRawFromBuffer( 
                                currentDataBlock, 
                                currentDataLength );
                        
                        if( rawImage != NULL ) {
                            
                            Image *im = RGBAImage::getImageFromBytes( 
                                rawImage->mRGBABytes,
                                rawImage->mWidth, rawImage->mHeight,
                                rawImage->mNumChannels );
                            
                            // since fillSprite can have side-effects on pixel
                            // data, do this second, so that origial
                            // untouched pixel data is written out to file.
                            SpriteHandle sprite =
                                fillSprite( rawImage );

                            delete rawImage;
                            
                            bankID = addSprite( tag, 
                                                sprite, 
                                                im,
                                                multiplicativeBlend,
                                                centerAnchorXOffset,
                                                centerAnchorYOffset,
                                                // will be NULL if label missing
                                                authorTag,
                                                // leave NULL tag alone
                                                // and don't force import
                                                // to have THIS author
                                                true,
                                                // pass raw file data
                                                // in for saving to disk
                                                // so imported sprite
                                                // will be file-identical.
                                                // We can't guarantee
                                                // that TGA file was originally
                                                // saved by our code
                                                // so we can't re-save
                                                // image data and be sure
                                                // that resulting file
                                                // will be identical.
                                                currentDataBlock,
                                                currentDataLength );
                            delete im;
                            }
                        }
                    else {    
                        // add a new sprite into RAM only
                        // don't save to disk
                        bankID = 
                            addSprite( tag, currentDataBlock, currentDataLength,
                                       multiplicativeBlend,
                                       centerAnchorXOffset,
                                       centerAnchorYOffset,
                                       // will be NULL if label missing
                                       authorTag,
                                       // leave NULL tag alone
                                       // and don't force import
                                       // to have THIS author
                                       true );
                        }
                    
                    if( bankID == -1 ) {
                        printf( "Loading sprite TGA data from data block "
                                "with %d bytes from mod/import failed\n",
                                currentDataLength );
                        }
                    }
                
                if( bankID != -1 &&
                    idMapLookup( &spriteIDMap, id ) == NULL ) {
                    IDMapEntry e = { id, bankID };
                    spriteIDMap.push_back( e );
                    }
                }
            }
        else if( strstr( currentHeader, "sound " ) == currentHeader ) {
                        
            char blockType[100];
            int id = -1;
            char soundType[100];

            char authorBuffer[100];
            
            char *authorTag = NULL;
            
            char containsAuthorTag = false;
            
            if( strstr( currentHeader, "author=" ) != NULL ) {
                containsAuthorTag = true;
                }
            
            if( containsAuthorTag ) {
                sscanf( currentHeader, "%99s %d %99s author=%99s",
                        blockType, &id, soundType, authorBuffer );
                authorTag = authorBuffer;
                }
            else {
                sscanf( currentHeader, "%99s %d %99s",
                        blockType, &id, soundType );
                }
            
            if( id > -1 ) {
                // header at least contained an ID

                int bankID = 
                    doesSoundRecordExist(
                        currentDataLength,
                        currentDataBlock );
                
                if( bankID == -1 ) {
                    // no sound found, need to add a new one to bank
                    
                    bankID = addSoundToBank( currentDataLength,
                                             currentDataBlock,
                                             soundType,
                                             inSaveIntoDataDirs,
                                             authorTag );
                    
                    if( bankID == -1 ) {
                        printf( "Loading sound data from data block "
                                "with %d bytes, type %s, "
                                "from mod/import failed\n",
                                currentDataLength, soundType );
                        }
                    }
                else {
                    printf( "Mod/import sound id %d exists in bank as ID %d\n",
                            id, bankID );
                    }
                
                if( bankID != -1 &&
                    idMapLookup( &soundIDMap, id ) == NULL ) {
                    IDMapEntry e = { id, bankID };
                    soundIDMap.push_back( e );
                    printf( "Mapping mod/import sound id %d to bank id %d\n",
                            id, bankID );
                    }
                }
            }
        else if( strstr( currentHeader, "object " ) == currentHeader ) {
            char blockType[100];
            int id = -1;
            
            sscanf( currentHeader, "%99s %d", blockType, &id );
            
            if( id > -1 && inSaveIntoDataDirs &&
                getImportAction( id ) == IMPORT_ACTION_SKIP ) {

                char *skipName =
                    readObjectName( currentDataBlock, currentDataLength );
                if( getImportTarget( id ) > 0 ) {
                    importReportLines.push_back(
                        autoSprintf( "SKIP  %d  %s  (using my %d)",
                                     id, skipName, getImportTarget( id ) ) );
                    }
                else {
                    importReportLines.push_back(
                        autoSprintf( "SKIP  %d  %s", id, skipName ) );
                    }
                delete [] skipName;
                }
            else if( id > -1 ) {
                // header at least contained an ID

                if( inSaveIntoDataDirs ) {
                    // copy data block into a string for parsing
                    char *objectString = new char[ currentDataLength + 1 ];
                    memcpy( objectString, 
                            currentDataBlock, currentDataLength );
                    objectString[ currentDataLength ] = '\0';
                    
                    int numLines = 0;
                    
                    char **objectLines = split( objectString, "\n", &numLines );
                    
                    delete [] objectString;

                    for( int i=0; i<numLines; i++ ) {
                        
                        char *line = objectLines[i];
                        
                        if( strstr( line, "sounds=" ) == line ) {
                            // sounds line in object text

                            int numSoundParts = 0;
                            // skip sounds= header in line
                            char **soundParts = split( &( line[7] ), ",", 
                                                       &numSoundParts );
                            
                            for( int j=0; j<numSoundParts; j++ ) {
                                char *newPart = remapSounds( soundParts[j] );
                                
                                delete [] soundParts[j];
                                
                                soundParts[j] = newPart;
                                }
                            
                            char *newSoundsString = 
                                join( soundParts, numSoundParts, "," );
                            
                            for( int j=0; j<numSoundParts; j++ ) {
                                delete [] soundParts[j];
                                }
                            delete [] soundParts;
                            

                            delete [] objectLines[i];

                            objectLines[i] = autoSprintf( "sounds=%s",
                                                          newSoundsString );
                            delete [] newSoundsString;
                            }
                        else  if( strstr( line, "spriteID=" ) == line ) {
                            // sprite line in object text
                            
                            int scannedID = -1;
                            sscanf( line, "spriteID=%d", &scannedID );
                            
                            if( scannedID != -1 ) {
                                
                                int mappedID = applyMap( &spriteIDMap,
                                                         scannedID );
                                
                                delete [] objectLines[i];
                                objectLines[i] = autoSprintf( "spriteID=%d",
                                                              mappedID );
                                }
                            }
                        }
                    
                    char *newObjectString = 
                        join( objectLines, numLines, "\n" );
                    
                    for( int i=0; i<numLines; i++ ) {
                        delete [] objectLines[i];
                        }
                    delete [] objectLines;
                    
                    File objectsDir( NULL, "objects" );
                
                    if( objectsDir.exists() && objectsDir.isDirectory() ) {
                        File *nextObjNumFile = 
                            objectsDir.getChildFile( "nextObjectNumber.txt" );
                        
                        int nextObjectNumber =
                            nextObjNumFile->readFileIntContents( -1 );
                        
                        if( nextObjectNumber < 1 ) {
                            nextObjectNumber = 1;
                            }

                        int idToWrite = id;

                        if( getImportAction( id ) == IMPORT_ACTION_REPLACE &&
                            getImportTarget( id ) > 0 ) {
                            idToWrite = getImportTarget( id );
                            }

                        if( getImportAction( id ) != IMPORT_ACTION_REPLACE ) {
                            idToWrite = nextObjectNumber;

                            // report each remapping
                            printf( "%d => %d\n", id, idToWrite );
                            }
                        else {
                            // If we're in Replace mode, check if object file
                            // exists to be overwritten
                            // if not, add object with nextObjectNumber instead
                            // to avoid inflating the object ID space

                            char *fileName = autoSprintf( "%d.txt", idToWrite );
                        
                            File *objFile = objectsDir.getChildFile( fileName );
                        
                            delete [] fileName;
                        
                            if( ! objFile->exists() ) {
                                // can't REPLACE if object doesn't exist
                                // avoid inflating ID space in this case
                                
                                printf( "Failed to replace object ID=%d, "
                                        "adding new object instead:  ",
                                        idToWrite );
                                
                                idToWrite = nextObjectNumber;

                                // report each remapping
                                printf( "%d => %d\n", id, idToWrite );
                                }
                            
                            delete objFile;
                            }
                        
                        if( idToWrite >= nextObjectNumber ) {
                            nextObjectNumber = idToWrite + 1;
                            
                            nextObjNumFile->writeToFile( nextObjectNumber );
                            }
                        
                        delete nextObjNumFile;
                        

                        char *fileName = autoSprintf( "%d.txt", idToWrite );
                        
                        File *objFile = objectsDir.getChildFile( fileName );
                        
                        delete [] fileName;
                        
                        if( id != idToWrite ) {
                            // replace ID line in object file data
                            newObjectString = 
                                replaceIDLine( newObjectString, id, idToWrite );
                            }


                        objFile->writeToFile( newObjectString );
                        
                        delete objFile;

                        
                        // clear cache
                        File *cacheFile =
                            objectsDir.getChildFile( "cache.fcz" );
                        
                        cacheFile->remove();
                        
                        delete cacheFile;

                        
                        if( idMapLookup( &objectIDMap, id ) == NULL ) {
                            IDMapEntry e = { id, idToWrite };
                            objectIDMap.push_back( e );
                            }

                        char *reportName =
                            readObjectName( currentDataBlock,
                                            currentDataLength );

                        if( getImportAction( id ) == IMPORT_ACTION_REPLACE &&
                            idToWrite == getImportTarget( id ) &&
                            id != idToWrite ) {
                            importReportLines.push_back(
                                autoSprintf( "REPLACE  %d => %d  %s",
                                             id, idToWrite, reportName ) );
                            }
                        else if( id != idToWrite ) {
                            importReportLines.push_back(
                                autoSprintf( "ADD  %d => %d  %s",
                                             id, idToWrite, reportName ) );
                            }
                        else if( getImportAction( id ) ==
                                 IMPORT_ACTION_REPLACE ) {
                            importReportLines.push_back(
                                autoSprintf( "REPLACE  %d  %s",
                                             id, reportName ) );
                            }
                        else {
                            importReportLines.push_back(
                                autoSprintf( "ADD  %d  %s", id, reportName ) );
                            }
                        delete [] reportName;
                        }
                    
                    delete [] newObjectString;
                    }
                else {
                    // only replace in live bank
                    // don't save to disk

                    // don't accept default object here
                    ObjectRecord *existingRecord = getObject( id, true );
                
                    if( existingRecord != NULL ) {
                    
                        // copy data block into a string for parsing
                        char *objectString = new char[ currentDataLength + 1 ];
                        memcpy( objectString, 
                                currentDataBlock, currentDataLength );
                        objectString[ currentDataLength ] = '\0';
                        
                        
                        ObjectRecord *modRecord =
                            scanObjectRecordFromString( objectString );
                    
                        delete [] objectString;
                    
                        if( modRecord != NULL ) {
                        
                            // remap sprites in our mod object
                            for( int i=0; i< modRecord->numSprites; i++ ) {
                                modRecord->sprites[i] = 
                                    applyMap( &spriteIDMap,
                                              modRecord->sprites[i] );
                                }
                            // same for sounds
                            remapSounds( & modRecord->creationSound );
                            remapSounds( & modRecord->usingSound );
                            remapSounds( & modRecord->eatingSound );
                            remapSounds( & modRecord->decaySound );
                        
                            // apply all visual/sound changes from our
                            // mod record into the object bank object
                            copyObjectAppearance( id, modRecord );
                        
                            freeObjectRecord( modRecord );
                        
                            scannedLoadObjectActuallyInserted.push_back( id );
                        
                            // also track useDummy and variableOummies
                            ObjectRecord *o = getObject( id );
                        
                            if( o->useDummyIDs != NULL ) {
                                for( int i=0; i< o->numUses - 1; i++ ) {
                                    scannedLoadObjectActuallyInserted.push_back(
                                        o->useDummyIDs[ i ] );
                                    }
                                }
                            if( o->variableDummyIDs != NULL ) {
                                for( int i=0; i< o->numVariableDummyIDs; i++ ) {
                                    scannedLoadObjectActuallyInserted.push_back(
                                        o->variableDummyIDs[ i ] );
                                    }
                                }
                            }
                        else {
                            printf( "Parsing object from mod/import failed\n" );
                            }
                        }
                    else {
                        printf( "Mod object id %d not found in object bank, "
                                "skipping\n", id );
                        }
                    }
                }
            }
        else if( strstr( currentHeader, "anim " ) == currentHeader ) {
            char blockType[100];
            int id = -1;
            char animSlot[100];
            
            sscanf( currentHeader, "%99s %d %99s", blockType, &id, animSlot );
            
            if( id > -1 ) {
                // header at least contained an ID
                
                int slotNumber = -1;
                
                char isExtra = false;
                int extraSlotNumber = -1;
                if( strstr( animSlot, "7x" ) == animSlot ) {
                    
                    sscanf( &( animSlot[2] ), "%d", &extraSlotNumber );
                
                    if( extraSlotNumber != -1 ) {
                        isExtra = true;
                        slotNumber = 7;
                        }
                    }

                if( ! isExtra ) {
                    sscanf( animSlot, "%d", &slotNumber );
                    }
                
                if( ( slotNumber >= 0 && slotNumber <= 2 )
                    ||
                    ( slotNumber >= 4 && slotNumber <= 5 )
                    ||
                    ( slotNumber == 7 && isExtra ) ) {
                    
                    // correct slot number present
                    

                    if( inSaveIntoDataDirs ) {
                        
                        int idToWrite =  applyMap( &objectIDMap, id );
                        
                        if( idToWrite != -1 ) {
                            // our animation's object is part of this 
                            // loaded import
                            
                            char *animationString = 
                                new char[ currentDataLength + 1 ];
                            memcpy( animationString, 
                                    currentDataBlock, currentDataLength );
                            animationString[ currentDataLength ] = '\0';

                            if( id != idToWrite ) {
                                animationString = 
                                    replaceIDLine( animationString, 
                                                   id, idToWrite );
                                }
                            
                            int numLines = 0;
                            
                            char **animLines = split( animationString, "\n", 
                                                      &numLines );
                            
                            delete [] animationString;

                            for( int i=0; i<numLines; i++ ) {
                                
                                char *line = animLines[i];
                        
                                if( strstr( line, "soundParam=" ) == line ) {

                                    char *spacePos = strstr( line, " " );

                                    const char *stuffAfterSpace = "";

                                    if( spacePos != NULL ) {
                                        // terminate at space
                                        spacePos[0] = '\0';
                                        
                                        stuffAfterSpace = &( spacePos[1] );
                                        }

                                    
                                    
                                    

                                    // skip soundParam= header
                                    char *newSoundString =
                                        remapSounds( &( line[11] ) );
                                    
                                    animLines[i] = 
                                        autoSprintf( "soundParam=%s %s",
                                                     newSoundString,
                                                     stuffAfterSpace );
                                    
                                    delete [] newSoundString;
                                    
                                    delete [] line;
                                    }
                                }

                            char *newAnimString = 
                                join( animLines, numLines, "\n" );
                                                
                            for( int i=0; i<numLines; i++ ) {
                                delete [] animLines[i];
                                }
                            delete [] animLines;
                            
                            File animDir( NULL, "animations" );
                

                            char *fileName = autoSprintf( "%d_%s.txt", 
                                                          idToWrite,
                                                          animSlot );
                        
                            File *animFile = animDir.getChildFile( fileName );
                        
                            delete [] fileName;
                         

                            animFile->writeToFile( newAnimString );
                        
                            delete animFile;
                    
                            delete [] newAnimString;

                            // clear cache
                            File *cacheFile = 
                                animDir.getChildFile( "cache.fcz" );
                            
                            cacheFile->remove();
                            
                            delete cacheFile;
                            }
                        }
                    else {
                        // only replace in live bank
                        // don't save to disk

                        ObjectRecord *existingRecord = getObject( id, true );
                
                        if( existingRecord != NULL ) {
                            // an object exists mathing this id
                        
                            // replace its animation
                        
                            // copy data block into a string for parsing
                            char *animationString = 
                                new char[ currentDataLength + 1 ];
                            memcpy( animationString, 
                                    currentDataBlock, currentDataLength );
                            animationString[ currentDataLength ] = '\0';
                    

                            AnimationRecord *modRecord =
                                scanAnimationRecordFromString( 
                                    animationString );
                        
                            delete [] animationString;
                        
                            if( modRecord != NULL ) {
                                // remap sounds                            
                                for( int i=0; i< modRecord->numSounds; i++ ) {

                                    remapSounds( 
                                        &( modRecord->soundAnim[i].sound ) );
                                    }
                            
                                // set extra slot if needed
                                if( isExtra ) {
                                    setExtraIndex( extraSlotNumber );
                                    }

                                // add to bank (will replace existing anim,
                                // if any) don't write to file
                                addAnimation( modRecord, true );
                            
                                AnimationRecord *insertedRecord =
                                    getAnimation( id, modRecord->type );

                                if( insertedRecord != NULL ) {
                                    scannedLoadAnimationsActuallyInserted.
                                        push_back(
                                            insertedRecord );
                                    }
                            
                            
                                // also re-insert animations for
                                // all use/var dummies
                                ObjectRecord *o = getObject( id );
                            
                                if( o->useDummyIDs != NULL ) {
                                
                                    for( int i=0; i< o->numUses - 1; i++ ) {
                                        modRecord->objectID =
                                            o->useDummyIDs[ i ];
                                    
                                        addAnimation( modRecord, true );
                                        insertedRecord =
                                            getAnimation( modRecord->objectID, 
                                                          modRecord->type );
                                    
                                        if( insertedRecord != NULL ) {
                                          scannedLoadAnimationsActuallyInserted.
                                                push_back( insertedRecord );
                                            }
                                        }
                                    }
                            
                                if( o->variableDummyIDs != NULL ) {
                                
                                    for( int i=0; 
                                         i< o->numVariableDummyIDs; i++ ) {
                                       
                                        modRecord->objectID = 
                                            o->variableDummyIDs[ i ];
                                    
                                        addAnimation( modRecord, true );
                                        insertedRecord =
                                            getAnimation( modRecord->objectID, 
                                                          modRecord->type );
                                    
                                        if( insertedRecord != NULL ) {
                                         scannedLoadAnimationsActuallyInserted.
                                                push_back( insertedRecord );
                                            }
                                        }
                                    }
                                // if these dummy lists are NULL, we may
                                // be in the Editor which doesn't generate
                                // dummies at startup.
                            
                                freeRecord( modRecord );
                                }
                            }
                        }
                    }
                }
            }

        currentScannedLoadBlock++;
        totalNumLoadBlocksScannedSoFar ++;
        
        if( currentScannedLoadBlock >= scannedLoadBlockHeaders.size() ) {
            // done processing scanned blocks from current mod
            

            // now clear any animations for mod objects
            // where an animation was NOT loaded for that slot
            for( int i=0; i< scannedLoadObjectActuallyInserted.size(); i++ ) {
                
                int id = 
                    scannedLoadObjectActuallyInserted.getElementDirect( i );
                
                for( int t=ground; t<endAnimType; t++ ) {
                    
                    AnimationRecord *a = getAnimation( id, (AnimType)t );
                    
                    if( a != NULL &&
                        scannedLoadAnimationsActuallyInserted.getElementIndex(
                            a  ) == -1 ) {
                        // base animation exists, but we didn't add one
                        // to replace it.  Mod has "no animation" for this slot
                        // which means object is intentionally not animated
                        // in mod
                        clearAnimation( id, (AnimType)t, true );
                        }
                    }
                // next check extras
                int numBankExtras = getNumExtraAnim( id );
                
                if( numBankExtras > 0 ) {
                    AnimationRecord **bankExtras = getAllExtraAnimations( id );
                    
                    for( int e=0; e<numBankExtras; e++ ) {
                        AnimationRecord *a = bankExtras[e];
                        
                        if( a != NULL &&
                            scannedLoadAnimationsActuallyInserted.
                            getElementIndex( a ) == -1 ) {
                            
                            setExtraIndex( a->extraIndex );
                            
                            clearAnimation( id, extra, true );
                            }
                        }
                    delete [] bankExtras;
                    }
                }
            

            // prepare for scanning next mod/import, if there is one
            currentLoadFileIndex++;
            
            currentLoadScanned = false;
            
            freeScannedData();
            }
        else {
            // done with another block from current mod/import
            }
        }
    
    

    
    return getLoadProgress();
    }




float initModLoaderStep() {
    return initLoaderStepInternal( false, false );
    }



static void initLoaderFinishInternal() {
    for( int i=0; i< loadFileList.size(); i++ ) {
        delete loadFileList.getElementDirect( i );
        }
    
    loadFileList.deleteAll();

    spriteIDMap.deleteAll();
    soundIDMap.deleteAll();

    objectIDMap.deleteAll();
    }



void initModLoaderFinish() {
    initLoaderFinishInternal();
    }



ImportFileInfo::ImportFileInfo( const char *inDirName,
                                const char *inFileName )
        : mDirName( stringDuplicate( inDirName ) ),
          mFileName( stringDuplicate( inFileName ) ),
          mScanned( false ),
          mTitle( NULL ), mDescription( NULL ), mFormatVersion( 0 ),
          mNumBlocks( 0 ),
          mNumSprites( 0 ), mNumSpritesPresent( 0 ),
          mNumSounds( 0 ), mNumSoundsPresent( 0 ),
          mNumAnimations( 0 ) {

    mHasTransitions = false;
    mHasCategories = false;
    mIsChanges = false;
    }



static void freeTransRow( ImportTransRow *inRow ) {
    delete [] inRow->fileName;
    delete [] inRow->text;

    if( inRow->bundleText != NULL ) {
        delete [] inRow->bundleText;
        }
    if( inRow->localText != NULL ) {
        delete [] inRow->localText;
        }
    }



ImportFileInfo::~ImportFileInfo() {
    mChangeLines.deallocateStringElements();

    delete [] mDirName;
    delete [] mFileName;

    if( mTitle != NULL ) {
        delete [] mTitle;
        }
    if( mDescription != NULL ) {
        delete [] mDescription;
        }
    mObjectNames.deallocateStringElements();
    mLocalNames.deallocateStringElements();
    mObjectTexts.deallocateStringElements();

    for( int i=0; i<mSprites.size(); i++ ) {
        delete [] mSprites.getElement( i )->data;
        }
    for( int i=0; i<mSounds.size(); i++ ) {
        delete [] mSounds.getElement( i )->data;
        }

    mTransNames.deallocateStringElements();
    mTransData.deallocateStringElements();
    mKeptRemovals.deallocateStringElements();
    mCategoryData.deallocateStringElements();
    mCategoryOff.deallocateStringElements();

    for( int i=0; i<mTransRows.size(); i++ ) {
        freeTransRow( mTransRows.getElement( i ) );
        }
    }



static SimpleVector<ImportFileInfo*> importFileInfos;



static File *getImportFile( ImportFileInfo *inInfo ) {
    File dir( NULL, inInfo->mDirName );

    return dir.getChildFile( inInfo->mFileName );
    }



static void keepAsset( SimpleVector<ImportAsset> *inList, ImportAsset inAsset,
                       unsigned char *inData, int inLength ) {
    inAsset.data = new unsigned char[ inLength ];
    memcpy( inAsset.data, inData, inLength );
    inAsset.length = inLength;

    inList->push_back( inAsset );
    }



static void readMetaBlock( ImportFileInfo *inInfo,
                           unsigned char *inData, int inLength ) {
    char *text = new char[ inLength + 1 ];
    memcpy( text, inData, inLength );
    text[ inLength ] = '\0';

    int numLines = 0;
    char **lines = split( text, "\n", &numLines );

    delete [] text;

    for( int i=0; i<numLines; i++ ) {
        if( strstr( lines[i], "title=" ) == lines[i] ) {
            inInfo->mTitle = stringDuplicate( &( lines[i][6] ) );
            }
        else if( strstr( lines[i], "transitions=1" ) == lines[i] ) {
            inInfo->mHasTransitions = true;
            }
        else if( strstr( lines[i], "categories=1" ) == lines[i] ) {
            inInfo->mHasCategories = true;
            }
        else if( strstr( lines[i], "changes=1" ) == lines[i] ) {
            inInfo->mIsChanges = true;
            inInfo->mHasCategories = true;
            }
        else if( strstr( lines[i], "removeTrans=" ) == lines[i] ||
                 strstr( lines[i], "removeMember=" ) == lines[i] ||
                 strstr( lines[i], "removeAnim=" ) == lines[i] ||
                 strstr( lines[i], "context" ) == lines[i] ) {
            inInfo->mChangeLines.push_back( stringDuplicate( lines[i] ) );
            }
        else if( strstr( lines[i], "description=" ) == lines[i] ) {
            inInfo->mDescription = stringDuplicate( &( lines[i][12] ) );
            }
        else if( strstr( lines[i], "formatVersion=" ) == lines[i] ) {
            sscanf( &( lines[i][14] ), "%d", &( inInfo->mFormatVersion ) );
            }
        delete [] lines[i];
        }
    delete [] lines;
    }



// object text is "id=N" then the description on the next line
static char *readObjectName( unsigned char *inData, int inLength ) {
    int pos = 0;

    while( pos < inLength && inData[pos] != '\n' ) {
        pos++;
        }
    pos++;

    int start = pos;

    while( pos < inLength && inData[pos] != '\n' ) {
        pos++;
        }

    if( start >= inLength ) {
        return stringDuplicate( "" );
        }

    char *name = new char[ pos - start + 1 ];
    memcpy( name, &( inData[start] ), pos - start );
    name[ pos - start ] = '\0';

    return name;
    }



static void clearImportState() {
    for( int i=0; i< loadFileList.size(); i++ ) {
        delete loadFileList.getElementDirect( i );
        }
    loadFileList.deleteAll();

    freeScannedData();

    spriteIDMap.deleteAll();
    soundIDMap.deleteAll();
    objectIDMap.deleteAll();

    currentLoadFileIndex = 0;
    currentLoadScanned = false;
    }



static void setSingleLoadFile( ImportFileInfo *inInfo ) {
    clearImportState();

    loadFileList.push_back( getImportFile( inInfo ) );

    totalNumLoadBlocksToScan = inInfo->mNumBlocks;

    if( totalNumLoadBlocksToScan < 1 ) {
        totalNumLoadBlocksToScan = 1;
        }
    totalNumLoadBlocksScannedSoFar = 0;
    }



// removes carriage returns so line endings don't matter
static void stripCarriageReturns( char *inText ) {
    int out = 0;

    for( int i=0; inText[i] != '\0'; i++ ) {
        if( inText[i] != '\r' ) {
            inText[out] = inText[i];
            out++;
            }
        }
    inText[out] = '\0';
    }



// true if the bundle's object, with its sprite and sound IDs mapped to the
// live banks, is the same text as the live object with that ID
// needs spriteIDMap and soundIDMap filled in from the bundle first
static char isObjectIdenticalToLocal( int inID, unsigned char *inData,
                                      int inLength ) {
    File dir( NULL, "objects" );

    char *fileName = autoSprintf( "%d.txt", inID );
    File *file = dir.getChildFile( fileName );
    delete [] fileName;

    char *localText = NULL;

    if( file->exists() ) {
        localText = file->readFileContents();
        }
    delete file;

    if( localText == NULL ) {
        return false;
        }

    char *text = new char[ inLength + 1 ];
    memcpy( text, inData, inLength );
    text[ inLength ] = '\0';

    int numLines = 0;
    char **lines = split( text, "\n", &numLines );

    delete [] text;

    for( int i=0; i<numLines; i++ ) {
        char *line = lines[i];

        if( strstr( line, "sounds=" ) == line ) {
            int numParts = 0;
            char **parts = split( &( line[7] ), ",", &numParts );

            for( int j=0; j<numParts; j++ ) {
                char *newPart = remapSounds( parts[j] );
                delete [] parts[j];
                parts[j] = newPart;
                }

            char *joined = join( parts, numParts, "," );

            for( int j=0; j<numParts; j++ ) {
                delete [] parts[j];
                }
            delete [] parts;

            delete [] lines[i];
            lines[i] = autoSprintf( "sounds=%s", joined );
            delete [] joined;
            }
        else if( strstr( line, "spriteID=" ) == line ) {
            int scannedID = -1;
            sscanf( line, "spriteID=%d", &scannedID );

            if( scannedID != -1 ) {
                int mappedID = applyMap( &spriteIDMap, scannedID );

                delete [] lines[i];
                lines[i] = autoSprintf( "spriteID=%d", mappedID );
                }
            }
        }

    char *remapped = join( lines, numLines, "\n" );

    for( int i=0; i<numLines; i++ ) {
        delete [] lines[i];
        }
    delete [] lines;

    stripCarriageReturns( remapped );
    stripCarriageReturns( localText );

    char same = ( strcmp( remapped, localText ) == 0 );

    delete [] remapped;
    delete [] localText;

    return same;
    }



static std::vector<std::string> getChangeFields( const char *inLine,
                                                 const char *inKey );



// animation text with comparable line endings and sound lists
// inRemap maps the bundle's sound IDs to ours
static std::string cleanAnimText( const char *inText, char inRemap ) {
    std::string clean;

    int numLines = 0;
    char **lines = split( inText, "\n", &numLines );

    for( int i=0; i<numLines; i++ ) {
        std::string line = lines[i];
        delete [] lines[i];

        while( line.size() > 0 && line[ line.size() - 1 ] == '\r' ) {
            line.erase( line.size() - 1 );
            }

        if( line.compare( 0, 11, "soundParam=" ) == 0 ) {
            size_t space = line.find( ' ' );

            std::string usage = line.substr( 11, space == std::string::npos ?
                                             space : space - 11 );
            std::string rest = space == std::string::npos ?
                "" : line.substr( space + 1 );

            if( usage.compare( 0, 3, "-1:" ) != 0 ) {
                char *usageText = stringDuplicate( usage.c_str() );
                SoundUsage u = scanSoundUsage( usageText );
                delete [] usageText;

                if( inRemap ) {
                    remapSounds( &u );
                    }
                usage = printSoundUsage( u );
                clearSoundUsage( &u );
                }
            line = "soundParam=" + usage + " " + rest;
            }
        clean += line + "\n";
        }
    delete [] lines;

    while( clean.size() > 0 && clean[ clean.size() - 1 ] == '\n' ) {
        clean.erase( clean.size() - 1 );
        }
    return clean;
    }



// true if importing this object's animations would leave ours as they are
// needs soundIDMap filled in from the bundle first
static char areAnimsIdentical( ImportFileInfo *inInfo, int inID ) {
    File dir( NULL, "animations" );

    for( int i=0; i<scannedLoadBlockHeaders.size(); i++ ) {
        char *header = scannedLoadBlockHeaders.getElementDirect( i );

        int id = -1;
        char slot[100] = "";

        if( strstr( header, "anim " ) != header ||
            sscanf( header, "anim %d %99s", &id, slot ) != 2 || id != inID ) {
            continue;
            }
        char *fileName = autoSprintf( "%d_%s.txt", inID, slot );
        File *file = dir.getChildFile( fileName );
        delete [] fileName;

        char *localText = NULL;

        if( file->exists() ) {
            localText = file->readFileContents();
            }
        delete file;

        if( localText == NULL ) {
            return false;
            }
        std::string bundleText(
            (char *)scannedLoadDataBlocks.getElementDirect( i ),
            scannedLoadDataBlockLengths.getElementDirect( i ) );

        char same = ( cleanAnimText( bundleText.c_str(), true ) ==
                      cleanAnimText( localText, false ) );
        delete [] localText;

        if( ! same ) {
            return false;
            }
        }

    for( int i=0; i<inInfo->mChangeLines.size(); i++ ) {
        std::vector<std::string> f = getChangeFields(
            inInfo->mChangeLines.getElementDirect( i ), "removeAnim" );

        if( f.size() != 2 || atoi( f[0].c_str() ) != inID ) {
            continue;
            }
        std::string fileName = f[0] + "_" + f[1] + ".txt";
        File *file = dir.getChildFile( fileName.c_str() );
        char exists = file->exists();
        delete file;

        if( exists ) {
            return false;
            }
        }
    return true;
    }



static void updateTransRows( ImportFileInfo *inInfo );



// objects that may have moved to another ID, matched by name alone, so
// only ever offered
static void findSuggestions( ImportFileInfo *inInfo ) {
    int num = 0;
    ObjectRecord **all = getAllObjects( &num );

    for( int i=0; i<inInfo->mObjectIDs.size(); i++ ) {
        int state = inInfo->mObjectStates.getElementDirect( i );

        if( state != IMPORT_STATE_NEW && state != IMPORT_STATE_DIFFERENT ) {
            continue;
            }
        int id = inInfo->mObjectIDs.getElementDirect( i );
        const char *name = inInfo->mObjectNames.getElementDirect( i );

        int found = 0;
        int numFound = 0;

        for( int o=0; o<num; o++ ) {
            if( all[o]->description != NULL &&
                strcmp( all[o]->description, name ) == 0 ) {
                found = all[o]->id;
                numFound++;
                }
            }
        if( numFound == 1 && found != id ) {
            *( inInfo->mSuggestedIDs.getElement( i ) ) = found;
            }
        }
    delete [] all;
    }



// scans the file (decompress, hash check) without applying anything
static void previewImportFile( ImportFileInfo *inInfo ) {
    File *file = getImportFile( inInfo );
    char *path = file->getFullFileName();
    delete file;

    FILE *f = fopen( path, "rb" );
    delete [] path;

    if( f != NULL ) {
        int blocks = 0;

        if( fscanf( f, "%d", &blocks ) == 1 ) {
            inInfo->mNumBlocks = blocks;
            }
        fclose( f );
        }

    setSingleLoadFile( inInfo );

    initLoaderStepInternal( false, false );

    if( currentLoadScanned ) {
        inInfo->mScanned = true;

        for( int i=0; i<scannedLoadBlockHeaders.size(); i++ ) {
            char *header = scannedLoadBlockHeaders.getElementDirect( i );
            int length = scannedLoadDataBlockLengths.getElementDirect( i );
            unsigned char *data = scannedLoadDataBlocks.getElementDirect( i );

            if( strstr( header, "meta " ) == header ) {
                readMetaBlock( inInfo, data, length );
                }
            else if( strstr( header, "sprite " ) == header ) {
                inInfo->mNumSprites++;

                int id, mult, ax, ay;
                char tag[100];

                if( sscanf( header, "sprite %d %99s %d %d %d",
                            &id, tag, &mult, &ax, &ay ) == 5 ) {
                    char found = false;
                    char *realTag = replaceAll( tag, "_HASH_", "#", &found );

                    int bankID = doesSpriteRecordExist( length, data, realTag,
                                                        mult, ax, ay );

                    ImportAsset asset = { id, (char)( bankID != -1 ), NULL, 0,
                                          mult, ax, ay, "" };
                    keepAsset( &( inInfo->mSprites ), asset, data, length );

                    if( bankID != -1 ) {
                        inInfo->mNumSpritesPresent++;

                        IDMapEntry e = { id, bankID };
                        spriteIDMap.push_back( e );
                        }
                    delete [] realTag;
                    }
                }
            else if( strstr( header, "sound " ) == header ) {
                inInfo->mNumSounds++;

                int id = -1;
                char soundType[8] = "";
                sscanf( header, "sound %d %7s", &id, soundType );

                int bankID = doesSoundRecordExist( length, data );

                ImportAsset asset = { id, (char)( bankID != -1 ), NULL, 0,
                                      0, 0, 0, "" };
                strcpy( asset.soundType, soundType );
                keepAsset( &( inInfo->mSounds ), asset, data, length );

                if( bankID != -1 ) {
                    inInfo->mNumSoundsPresent++;

                    IDMapEntry e = { id, bankID };
                    soundIDMap.push_back( e );
                    }
                }
            else if( strstr( header, "object " ) == header ) {
                int id = -1;
                sscanf( header, "object %d", &id );

                char *objectText = new char[ length + 1 ];
                memcpy( objectText, data, length );
                objectText[ length ] = '\0';
                inInfo->mObjectTexts.push_back( objectText );

                inInfo->mObjectIDs.push_back( id );
                inInfo->mObjectNames.push_back(
                    readObjectName( data, length ) );

                int flag = IMPORT_FLAG_NONE;

                if( strstr( header, " mode=replace " ) != NULL ) {
                    flag = IMPORT_FLAG_REPLACE;
                    }
                else if( strstr( header, " mode=new " ) != NULL ) {
                    flag = IMPORT_FLAG_NEW;
                    }
                else if( strstr( header, " mode=ref " ) != NULL ) {
                    flag = IMPORT_FLAG_REF;
                    }
                inInfo->mObjectFlags.push_back( flag );

                // filled in below, once all the sprites and sounds are known
                inInfo->mLocalNames.push_back( stringDuplicate( "" ) );
                inInfo->mObjectStates.push_back( IMPORT_STATE_NEW );
                inInfo->mAnimsDiffer.push_back( false );
                inInfo->mObjectActions.push_back( IMPORT_ACTION_ADD );
                inInfo->mObjectDefaultActions.push_back( IMPORT_ACTION_ADD );
                inInfo->mTargetIDs.push_back( 0 );
                inInfo->mSuggestedIDs.push_back( 0 );
                }
            else if( strstr( header, "trans " ) == header ) {
                char transName[100];
                transName[0] = '\0';
                sscanf( header, "trans %99s", transName );

                char *transText = new char[ length + 1 ];
                memcpy( transText, data, length );
                transText[ length ] = '\0';

                inInfo->mTransNames.push_back( stringDuplicate( transName ) );
                inInfo->mTransData.push_back( transText );
                inInfo->mTransEnabled.push_back( true );
                }
            else if( strstr( header, "anim " ) == header ) {
                inInfo->mNumAnimations++;
                }
            else if( strstr( header, "category " ) == header ) {
                int parent = 0;
                sscanf( header, "category %d", &parent );

                char *categoryText = new char[ length + 1 ];
                memcpy( categoryText, data, length );
                categoryText[ length ] = '\0';

                if( parent > 0 ) {
                    inInfo->mCategoryParents.push_back( parent );
                    inInfo->mCategoryData.push_back( categoryText );
                    }
                else {
                    delete [] categoryText;
                    }
                }
            }

        // second pass, now that the sprite and sound maps are complete
        int objectIndex = 0;

        for( int i=0; i<scannedLoadBlockHeaders.size(); i++ ) {
            char *header = scannedLoadBlockHeaders.getElementDirect( i );

            if( strstr( header, "object " ) != header ) {
                continue;
                }

            int length = scannedLoadDataBlockLengths.getElementDirect( i );
            unsigned char *data = scannedLoadDataBlocks.getElementDirect( i );

            int id = inInfo->mObjectIDs.getElementDirect( objectIndex );
            const char *name =
                inInfo->mObjectNames.getElementDirect( objectIndex );
            int flag = inInfo->mObjectFlags.getElementDirect( objectIndex );

            ObjectRecord *local = getObject( id, true );

            int state = IMPORT_STATE_NEW;

            if( local != NULL && local->description != NULL ) {
                if( isObjectIdenticalToLocal( id, data, length ) ) {
                    if( areAnimsIdentical( inInfo, id ) ) {
                        state = IMPORT_STATE_IDENTICAL;
                        }
                    else {
                        state = IMPORT_STATE_SAME_NAME;
                        *( inInfo->mAnimsDiffer.getElement( objectIndex ) ) =
                            true;
                        }
                    }
                else if( strcmp( local->description, name ) == 0 ) {
                    state = IMPORT_STATE_SAME_NAME;
                    }
                else {
                    state = IMPORT_STATE_DIFFERENT;
                    }

                char **localName =
                    inInfo->mLocalNames.getElement( objectIndex );
                delete [] *localName;
                *localName = stringDuplicate( local->description );
                }

            int action = IMPORT_ACTION_ADD;

            if( flag == IMPORT_FLAG_REF ) {
                // only needed so the transitions have something to point
                // at, never overwrites, adds only if it is missing
                if( state == IMPORT_STATE_NEW ) {
                    action = IMPORT_ACTION_ADD;
                    }
                else {
                    action = IMPORT_ACTION_SKIP;
                    }
                }
            else if( flag == IMPORT_FLAG_REPLACE ) {
                // follows the exporter, a conflict is only a warning.
                // there is nothing to replace if the ID is unused here
                if( state != IMPORT_STATE_NEW ) {
                    action = IMPORT_ACTION_REPLACE;
                    }
                }

            *( inInfo->mObjectStates.getElement( objectIndex ) ) = state;
            *( inInfo->mObjectActions.getElement( objectIndex ) ) = action;
            *( inInfo->mObjectDefaultActions.getElement( objectIndex ) ) =
                action;

            objectIndex++;
            }

        findSuggestions( inInfo );

        updateTransRows( inInfo );
        }

    clearImportState();
    }



#define IMPORT_DIR "import"



static void scanImportFolder( const char *inDirName ) {
    File dir( NULL, inDirName );

    if( ! dir.exists() ) {
        dir.makeDirectory();
        }

    if( ! dir.exists() || ! dir.isDirectory() ) {
        return;
        }

    int numFiles = 0;
    File **files = dir.getChildFiles( &numFiles );

    for( int i=0; i<numFiles; i++ ) {
        char *name = files[i]->getFileName();

        if( strstr( name, ".oxz" ) != NULL ) {
            ImportFileInfo *info =
                new ImportFileInfo( inDirName, name );

            previewImportFile( info );
            importFileInfos.push_back( info );
            }
        delete [] name;
        delete files[i];
        }
    delete [] files;
    }



int importScanFolders() {
    for( int i=0; i<importFileInfos.size(); i++ ) {
        delete importFileInfos.getElementDirect( i );
        }
    importFileInfos.deleteAll();

    scanImportFolder( IMPORT_DIR );

    return importFileInfos.size();
    }



// ---- backup and undo ----

#define IMPORT_BACKUP_DIR "importBackups"

#define NUM_IMPORT_DATA_DIRS 7

static const char *importDataDirs[NUM_IMPORT_DATA_DIRS] =
    { "objects", "animations", "sprites", "sounds", "soundsRaw",
      "transitions", "categories" };

// file names in each data dir, from before the import started
static std::set<std::string> importBeforeNames[NUM_IMPORT_DATA_DIRS];

static char *importBackupName = NULL;

// "dir/name" for each file copied into the backup
static SimpleVector<char*> importBackedUp;



static void listDirNames( const char *inDirName,
                          std::set<std::string> *inNames ) {
    File dir( NULL, inDirName );

    if( ! dir.exists() || ! dir.isDirectory() ) {
        return;
        }

    int numFiles = 0;
    File **files = dir.getChildFiles( &numFiles );

    for( int i=0; i<numFiles; i++ ) {
        char *name = files[i]->getFileName();
        inNames->insert( std::string( name ) );
        delete [] name;
        delete files[i];
        }
    delete [] files;
    }



static void makeDirIfNeeded( File *inDir ) {
    if( ! inDir->exists() ) {
        inDir->makeDirectory();
        }
    }



// returns new File, destroyed by caller
static File *getBackupRoot( const char *inBackupName ) {
    File top( NULL, IMPORT_BACKUP_DIR );
    makeDirIfNeeded( &top );

    File *root = top.getChildFile( inBackupName );
    makeDirIfNeeded( root );

    return root;
    }



static void backupOneFile( const char *inDirName, const char *inFileName ) {
    File srcDir( NULL, inDirName );
    File *src = srcDir.getChildFile( inFileName );

    if( src->exists() ) {
        File *root = getBackupRoot( importBackupName );
        File *destDir = root->getChildFile( inDirName );
        makeDirIfNeeded( destDir );

        File *dest = destDir->getChildFile( inFileName );

        src->copy( dest );

        importBackedUp.push_back( autoSprintf( "%s/%s",
                                               inDirName, inFileName ) );
        delete dest;
        delete destDir;
        delete root;
        }
    delete src;
    }



static void writeBackupText( const char *inFileName, const char *inText ) {
    File *root = getBackupRoot( importBackupName );
    File *file = root->getChildFile( inFileName );

    file->writeToFile( inText );

    delete file;
    delete root;
    }



static void beginImportBackup( ImportFileInfo *inInfo ) {
    if( importBackupName != NULL ) {
        delete [] importBackupName;
        }
    importBackupName = autoSprintf( "import_%ld", (long)time( NULL ) );

    importBackedUp.deallocateStringElements();

    for( int d=0; d<NUM_IMPORT_DATA_DIRS; d++ ) {
        importBeforeNames[d].clear();
        listDirNames( importDataDirs[d], &( importBeforeNames[d] ) );
        }

    // counters, so new IDs are handed out again after an undo
    backupOneFile( "objects", "nextObjectNumber.txt" );
    backupOneFile( "sprites", "nextSpriteNumber.txt" );
    backupOneFile( "sounds", "nextSoundNumber.txt" );

    // files a replace will overwrite
    for( int i=0; i<importActionIDs.size(); i++ ) {
        if( importActionValues.getElementDirect( i ) != IMPORT_ACTION_REPLACE ) {
            continue;
            }
        int id = importActionIDs.getElementDirect( i );

        if( importTargetValues.getElementDirect( i ) > 0 ) {
            id = importTargetValues.getElementDirect( i );
            }

        char *objName = autoSprintf( "%d.txt", id );
        backupOneFile( "objects", objName );
        delete [] objName;

        char *animPrefix = autoSprintf( "%d_", id );
        int prefixLength = strlen( animPrefix );

        std::set<std::string> *anims = &( importBeforeNames[1] );

        for( std::set<std::string>::iterator it = anims->begin();
             it != anims->end(); it++ ) {
            if( it->compare( 0, prefixLength, animPrefix ) == 0 ) {
                backupOneFile( "animations", it->c_str() );
                }
            }
        delete [] animPrefix;
        }

    writeBackupText( "source.txt", inInfo->mFileName );

    // keeps the bundle itself, so undo can put it back in its import folder
    File *bundle = getImportFile( inInfo );

    if( bundle->exists() ) {
        File *root = getBackupRoot( importBackupName );
        File *bundleCopy = root->getChildFile( "bundle.oxz" );

        bundle->copy( bundleCopy );

        delete bundleCopy;
        delete root;
        }
    delete bundle;
    }



static char *joinLines( SimpleVector<char*> *inLines ) {
    SimpleVector<char> text;

    for( int i=0; i<inLines->size(); i++ ) {
        char *line = inLines->getElementDirect( i );
        text.appendElementString( line );
        text.push_back( '\n' );
        }
    text.push_back( '\0' );

    return text.getElementString();
    }



static void finishImportBackup() {
    if( importBackupName == NULL ) {
        return;
        }

    SimpleVector<char*> created;

    for( int d=0; d<NUM_IMPORT_DATA_DIRS; d++ ) {
        std::set<std::string> after;
        listDirNames( importDataDirs[d], &after );

        for( std::set<std::string>::iterator it = after.begin();
             it != after.end(); it++ ) {
            if( importBeforeNames[d].count( *it ) == 0 ) {
                created.push_back( autoSprintf( "%s/%s", importDataDirs[d],
                                                it->c_str() ) );
                }
            }
        }

    char *backedText = joinLines( &importBackedUp );
    writeBackupText( "backed.txt", backedText );
    delete [] backedText;

    char *reportText = joinLines( &importReportLines );
    writeBackupText( "report.txt", reportText );
    delete [] reportText;

    // written last, an undo only considers backups that have it
    char *createdText = joinLines( &created );
    writeBackupText( "created.txt", createdText );
    delete [] createdText;

    created.deallocateStringElements();
    }



// returns the newest backup that can still be undone, NULL if none
// destroyed by caller
static char *findUndoBackupName() {
    File top( NULL, IMPORT_BACKUP_DIR );

    if( ! top.exists() || ! top.isDirectory() ) {
        return NULL;
        }

    char *best = NULL;

    int numFiles = 0;
    File **files = top.getChildFiles( &numFiles );

    for( int i=0; i<numFiles; i++ ) {
        char *name = files[i]->getFileName();

        File *created = files[i]->getChildFile( "created.txt" );
        File *undone = files[i]->getChildFile( "undone.txt" );

        char usable = ( strstr( name, "import_" ) == name &&
                        created->exists() && ! undone->exists() );

        delete created;
        delete undone;

        if( usable &&
            ( best == NULL ||
              strlen( name ) > strlen( best ) ||
              ( strlen( name ) == strlen( best ) &&
                strcmp( name, best ) > 0 ) ) ) {

            if( best != NULL ) {
                delete [] best;
                }
            best = stringDuplicate( name );
            }
        delete [] name;
        delete files[i];
        }
    delete [] files;

    return best;
    }



static char *readBackupText( File *inRoot, const char *inFileName ) {
    File *file = inRoot->getChildFile( inFileName );

    char *text = NULL;

    if( file->exists() ) {
        text = file->readFileContents();
        }
    delete file;

    return text;
    }



char importHasUndo() {
    char *name = findUndoBackupName();

    if( name == NULL ) {
        return false;
        }
    delete [] name;
    return true;
    }



// destroyed by caller, NULL if nothing to undo
char *importGetUndoDescription() {
    char *name = findUndoBackupName();

    if( name == NULL ) {
        return NULL;
        }

    File *root = getBackupRoot( name );
    delete [] name;

    char *source = readBackupText( root, "source.txt" );
    delete root;

    if( source == NULL ) {
        source = stringDuplicate( "unknown file" );
        }
    return source;
    }



char importUndoLast() {
    char *name = findUndoBackupName();

    if( name == NULL ) {
        return false;
        }

    File *root = getBackupRoot( name );
    delete [] name;

    // remove what the import created
    char *createdText = readBackupText( root, "created.txt" );

    if( createdText != NULL ) {
        int numLines = 0;
        char **lines = split( createdText, "\n", &numLines );
        delete [] createdText;

        for( int i=0; i<numLines; i++ ) {
            char *slash = strstr( lines[i], "/" );

            if( slash != NULL ) {
                slash[0] = '\0';

                File dir( NULL, lines[i] );
                File *file = dir.getChildFile( &( slash[1] ) );
                file->remove();
                delete file;
                }
            delete [] lines[i];
            }
        delete [] lines;
        }

    // put back what it overwrote
    char *backedText = readBackupText( root, "backed.txt" );

    if( backedText != NULL ) {
        int numLines = 0;
        char **lines = split( backedText, "\n", &numLines );
        delete [] backedText;

        for( int i=0; i<numLines; i++ ) {
            char *slash = strstr( lines[i], "/" );

            if( slash != NULL ) {
                slash[0] = '\0';

                File *backupDir = root->getChildFile( lines[i] );
                File *backupFile = backupDir->getChildFile( &( slash[1] ) );

                File dir( NULL, lines[i] );
                File *dest = dir.getChildFile( &( slash[1] ) );

                dest->remove();
                backupFile->copy( dest );

                delete dest;
                delete backupFile;
                delete backupDir;
                }
            delete [] lines[i];
            }
        delete [] lines;
        }

    // caches are rebuilt on the next start
    for( int d=0; d<NUM_IMPORT_DATA_DIRS; d++ ) {
        File dir( NULL, importDataDirs[d] );
        File *cache = dir.getChildFile( "cache.fcz" );
        cache->remove();
        delete cache;
        }

    // put the bundle back where it came from, so it can be imported again
    char *bundleName = readBackupText( root, "source.txt" );
    File *bundleCopy = root->getChildFile( "bundle.oxz" );

    if( bundleName != NULL && bundleCopy->exists() ) {
        File folder( NULL, IMPORT_DIR );
        makeDirIfNeeded( &folder );

        File *dest = folder.getChildFile( bundleName );

        if( ! dest->exists() ) {
            bundleCopy->copy( dest );
            }
        delete dest;

        // it is no longer imported, so don't leave a second copy there
        File importedDir( NULL, "imported" );
        File *importedFile = importedDir.getChildFile( bundleName );

        if( importedFile->exists() ) {
            importedFile->remove();
            }
        delete importedFile;
        }
    delete bundleCopy;

    if( bundleName != NULL ) {
        delete [] bundleName;
        }

    File *undone = root->getChildFile( "undone.txt" );
    undone->writeToFile( "undone" );
    delete undone;

    delete root;
    return true;
    }



int importGetNumReportLines() {
    return importReportLines.size();
    }



const char *importGetReportLine( int inIndex ) {
    if( inIndex < 0 || inIndex >= importReportLines.size() ) {
        return "";
        }
    return importReportLines.getElementDirect( inIndex );
    }



const char *importGetBackupName() {
    return importBackupName;
    }



void importSetAllActions( int inIndex, char inReplace ) {
    ImportFileInfo *info = importGetFileInfo( inIndex );

    if( info == NULL ) {
        return;
        }

    for( int i=0; i<info->mObjectIDs.size(); i++ ) {
        char haveLocal =
            ( info->mLocalNames.getElementDirect( i )[0] != '\0' );

        if( info->mObjectFlags.getElementDirect( i ) == IMPORT_FLAG_REF ) {
            // needed objects aren't part of what was exported
            continue;
            }

        int action = IMPORT_ACTION_ADD;

        if( inReplace && haveLocal ) {
            action = IMPORT_ACTION_REPLACE;
            }
        *( info->mObjectActions.getElement( i ) ) = action;
        *( info->mTargetIDs.getElement( i ) ) = 0;
        }
    }



// the ID of ours a bundle object stands on, 0 if it gets its own
static int getUsedID( ImportFileInfo *inInfo, int inObject ) {
    int action = inInfo->mObjectActions.getElementDirect( inObject );
    int state = inInfo->mObjectStates.getElementDirect( inObject );

    if( action == IMPORT_ACTION_ADD ) {
        return 0;
        }
    if( inInfo->mTargetIDs.getElementDirect( inObject ) > 0 ) {
        return inInfo->mTargetIDs.getElementDirect( inObject );
        }
    if( state == IMPORT_STATE_NEW ||
        ( action == IMPORT_ACTION_SKIP && state == IMPORT_STATE_DIFFERENT ) ) {
        return 0;
        }
    return inInfo->mObjectIDs.getElementDirect( inObject );
    }



std::string importGetTargetClash( int inIndex ) {
    ImportFileInfo *info = importGetFileInfo( inIndex );

    if( info == NULL ) {
        return "";
        }
    for( int i=0; i<info->mObjectIDs.size(); i++ ) {
        int target = info->mTargetIDs.getElementDirect( i );

        if( target <= 0 || getUsedID( info, i ) != target ) {
            continue;
            }
        for( int j=0; j<info->mObjectIDs.size(); j++ ) {
            if( j != i && getUsedID( info, j ) == target ) {
                char *text = autoSprintf(
                    "Your %d is already taken by bundle object %d.",
                    target, info->mObjectIDs.getElementDirect( j ) );
                std::string result = text;
                delete [] text;
                return result;
                }
            }
        }
    return "";
    }



void importClearTarget( int inIndex, int inObject ) {
    ImportFileInfo *info = importGetFileInfo( inIndex );

    if( info == NULL || inObject < 0 || inObject >= info->mTargetIDs.size() ) {
        return;
        }
    *( info->mTargetIDs.getElement( inObject ) ) = 0;
    *( info->mObjectActions.getElement( inObject ) ) =
        info->mObjectDefaultActions.getElementDirect( inObject );
    }



char importSetTarget( int inIndex, int inObject, int inTargetID,
                      std::string *outError ) {
    ImportFileInfo *info = importGetFileInfo( inIndex );

    if( info == NULL || inObject < 0 || inObject >= info->mTargetIDs.size() ) {
        return false;
        }
    if( getObject( inTargetID, true ) == NULL ) {
        *outError = "That object isn't here.";
        return false;
        }
    int *target = info->mTargetIDs.getElement( inObject );
    int *action = info->mObjectActions.getElement( inObject );

    int oldTarget = *target;
    int oldAction = *action;

    // a needed object was never exported, so ours is used as it is, unless
    // overwriting was already chosen
    *action = IMPORT_ACTION_REPLACE;

    if( info->mObjectFlags.getElementDirect( inObject ) == IMPORT_FLAG_REF &&
        oldAction != IMPORT_ACTION_REPLACE ) {
        *action = IMPORT_ACTION_SKIP;
        }

    *target = inTargetID;

    // its own ID needs no target, except to say that a different object
    // there will do
    if( inTargetID == info->mObjectIDs.getElementDirect( inObject ) &&
        ! ( *action == IMPORT_ACTION_SKIP &&
            info->mObjectStates.getElementDirect( inObject ) ==
            IMPORT_STATE_DIFFERENT ) ) {
        *target = 0;
        }

    std::string clash = importGetTargetClash( inIndex );

    if( clash.size() > 0 ) {
        *target = oldTarget;
        *action = oldAction;
        *outError = clash;
        return false;
        }
    return true;
    }



// ---- transitions

// stand-ins for IDs that aren't known before the import runs
#define TRANS_ID_NEW -1000000
#define TRANS_ID_UNRESOLVED -1000001


static ImportFileInfo *importCurrentInfo = NULL;

static int importNumTransWritten = 0;
static int importNumTransRemoved = 0;



// false if the name isn't actor_target plus flag letters, which also keeps a
// bundle from writing outside the transitions folder
static char parseTransName( const char *inName, int *outActor,
                            int *outTarget, const char **outSuffix ) {
    int length = 0;

    if( sscanf( inName, "%d_%d%n", outActor, outTarget, &length ) != 2 ) {
        return false;
        }
    *outSuffix = &( inName[ length ] );

    for( const char *c = *outSuffix; *c != '\0'; c++ ) {
        if( ! ( *c == '_' || ( *c >= 'A' && *c <= 'Z' ) ) ) {
            return false;
            }
        }
    return true;
    }



// destroyed by caller, NULL if there is no such transition
static char *readTransFile( const char *inName ) {
    File dir( NULL, "transitions" );

    char *fileName = autoSprintf( "%s.txt", inName );
    File *file = dir.getChildFile( fileName );
    delete [] fileName;

    char *text = NULL;

    if( file->exists() ) {
        text = file->readFileContents();
        }
    delete file;

    return text;
    }



// same text, ignoring line endings and trailing white space
static char isTransTextSame( const char *inA, const char *inB ) {
    std::string a( inA );
    std::string b( inB );

    std::string *both[2] = { &a, &b };

    for( int i=0; i<2; i++ ) {
        std::string clean;

        for( size_t c=0; c<both[i]->size(); c++ ) {
            if( ( *both[i] )[c] != '\r' ) {
                clean += ( *both[i] )[c];
                }
            }
        while( clean.size() > 0 &&
               isspace( (unsigned char)clean[ clean.size() - 1 ] ) ) {
            clean.erase( clean.size() - 1 );
            }
        *( both[i] ) = clean;
        }
    return a == b;
    }



// swaps the two result IDs on the first line, destroyed by caller
static char *remapTransText( const char *inText, int inNewActor,
                             int inNewTarget ) {
    int newActor, newTarget;
    int length = 0;

    if( sscanf( inText, "%d %d%n", &newActor, &newTarget, &length ) != 2 ) {
        return NULL;
        }
    return autoSprintf( "%d %d%s", inNewActor, inNewTarget,
                        &( inText[ length ] ) );
    }



// where a bundle object ID ends up
// inFinal uses the IDs the running import actually wrote
static int resolveBundleID( ImportFileInfo *inInfo, int inID, char inFinal ) {
    if( inID <= 0 ) {
        return inID;
        }

    int index = inInfo->mObjectIDs.getElementIndex( inID );

    if( index == -1 ) {
        return TRANS_ID_UNRESOLVED;
        }

    int action = inInfo->mObjectActions.getElementDirect( index );
    int state = inInfo->mObjectStates.getElementDirect( index );
    int target = inInfo->mTargetIDs.getElementDirect( index );

    if( action == IMPORT_ACTION_SKIP ) {
        if( target > 0 ) {
            return target;
            }
        // the local object stands in only if it is the same object
        if( state == IMPORT_STATE_IDENTICAL ||
            state == IMPORT_STATE_SAME_NAME ) {
            return inID;
            }
        return TRANS_ID_UNRESOLVED;
        }

    if( inFinal ) {
        int mapped = applyMap( &objectIDMap, inID );

        if( mapped == -1 ) {
            return TRANS_ID_UNRESOLVED;
            }
        return mapped;
        }

    if( action == IMPORT_ACTION_REPLACE && target > 0 ) {
        return target;
        }
    if( action == IMPORT_ACTION_REPLACE && state != IMPORT_STATE_NEW ) {
        return inID;
        }
    return TRANS_ID_NEW;
    }



const char *importGetTransSlotWord( int inID, int inSlot, int inNewTarget ) {
    if( inSlot == 0 ) {
        if( inID == -1 ) {
            return "time";
            }
        if( inID == -2 ) {
            return "default";
            }
        return "empty hand";
        }
    if( inSlot == 1 ) {
        if( inID == 0 ) {
            return "person";
            }
        if( inID == -1 && inNewTarget == 0 ) {
            return "use/eat";
            }
        if( inID == -1 ) {
            return "ground";
            }
        return "default";
        }
    if( inSlot == 2 && inID == 0 ) {
        return "empty hand";
        }
    return "nothing";
    }



static std::string getShortIDName( ImportFileInfo *inInfo, int inID,
                                   char inFromBundle,
                                   int inSlot, int inNewTarget ) {
    if( inID <= 0 ) {
        return importGetTransSlotWord( inID, inSlot, inNewTarget );
        }

    std::string name;

    int index = -1;

    if( inFromBundle ) {
        index = inInfo->mObjectIDs.getElementIndex( inID );
        }

    if( index != -1 ) {
        name = inInfo->mObjectNames.getElementDirect( index );
        }
    else {
        ObjectRecord *o = NULL;

        if( inID > 0 ) {
            o = getObject( inID, true );
            }
        if( o != NULL && o->description != NULL ) {
            name = o->description;
            }
        else {
            char *number = autoSprintf( "%d", inID );
            name = number;
            delete [] number;
            }
        }

    if( name.size() > 14 ) {
        name = name.substr( 0, 12 ) + "..";
        }
    return name;
    }



static char *makeTransText( ImportFileInfo *inInfo, const int *inIDs,
                            const char *inSuffix, char inFromBundle ) {
    std::string text =
        getShortIDName( inInfo, inIDs[0], inFromBundle, 0, inIDs[3] ) + " + " +
        getShortIDName( inInfo, inIDs[1], inFromBundle, 1, inIDs[3] ) + " = " +
        getShortIDName( inInfo, inIDs[2], inFromBundle, 2, inIDs[3] ) + " + " +
        getShortIDName( inInfo, inIDs[3], inFromBundle, 3, inIDs[3] );

    if( inSuffix[0] != '\0' ) {
        text += "  ";
        text += inSuffix;
        }
    return stringDuplicate( text.c_str() );
    }



static int findString( SimpleVector<char*> *inList, const char *inString ) {
    for( int i=0; i<inList->size(); i++ ) {
        if( strcmp( inList->getElementDirect( i ), inString ) == 0 ) {
            return i;
            }
        }
    return -1;
    }



// ---- categories

#define CATEGORY_PLAIN 0
#define CATEGORY_PATTERN 1
#define CATEGORY_PROB_SET 2


typedef struct CategoryDef {
        int type;
        std::vector<int> ids;
        std::vector<float> weights;

        // only filled in for a bundle's copy
        std::vector<std::string> names;
    } CategoryDef;



static CategoryDef readBundleCategory( const char *inText ) {
    CategoryDef def;
    def.type = CATEGORY_PLAIN;

    int numLines = 0;
    char **lines = split( inText, "\n", &numLines );

    for( int i=0; i<numLines; i++ ) {
        int id = 0;
        float weight = 0;
        int length = 0;

        if( strcmp( lines[i], "type=pattern" ) == 0 ) {
            def.type = CATEGORY_PATTERN;
            }
        else if( strcmp( lines[i], "type=probSet" ) == 0 ) {
            def.type = CATEGORY_PROB_SET;
            }
        else if( sscanf( lines[i], "%d %f%n", &id, &weight, &length ) == 2 &&
                 id > 0 ) {
            const char *name = &( lines[i][ length ] );

            if( name[0] == ' ' ) {
                name++;
                }
            def.ids.push_back( id );
            def.weights.push_back( weight );
            def.names.push_back( name );
            }
        delete [] lines[i];
        }
    delete [] lines;

    return def;
    }



// read from disk, since the bank doesn't see earlier imports until restart
// false if there is no such category, or it is empty
static char readLocalCategory( int inParentID, CategoryDef *outDef ) {
    outDef->type = CATEGORY_PLAIN;
    outDef->ids.clear();
    outDef->weights.clear();
    outDef->names.clear();

    File dir( NULL, "categories" );

    char *fileName = autoSprintf( "%d.txt", inParentID );
    File *file = dir.getChildFile( fileName );
    delete [] fileName;

    char *text = NULL;

    if( file->exists() ) {
        text = file->readFileContents();
        }
    delete file;

    if( text == NULL ) {
        return false;
        }
    stripCarriageReturns( text );

    int numLines = 0;
    char **lines = split( text, "\n", &numLines );
    delete [] text;

    char inList = false;

    for( int i=0; i<numLines; i++ ) {
        int id = 0;
        float weight = 0;

        if( strstr( lines[i], "numObjects=" ) == lines[i] ) {
            inList = true;
            }
        else if( ! inList ) {
            if( strstr( lines[i], "pattern" ) != NULL ) {
                outDef->type = CATEGORY_PATTERN;
                }
            else if( strstr( lines[i], "probSet" ) != NULL ) {
                outDef->type = CATEGORY_PROB_SET;
                }
            }
        else if( sscanf( lines[i], "%d %f", &id, &weight ) >= 1 && id > 0 ) {
            outDef->ids.push_back( id );
            outDef->weights.push_back( weight );
            }
        delete [] lines[i];
        }
    delete [] lines;

    return outDef->ids.size() > 0;
    }



static char categoryHas( const CategoryDef &inDef, int inID ) {
    for( size_t i=0; i<inDef.ids.size(); i++ ) {
        if( inDef.ids[i] == inID ) {
            return true;
            }
        }
    return false;
    }



// a member that isn't in the bundle only counts if ours has the same name
static int resolveMember( ImportFileInfo *inInfo, int inID,
                          const std::string &inName, char inFinal ) {
    if( inInfo->mObjectIDs.getElementIndex( inID ) != -1 ) {
        return resolveBundleID( inInfo, inID, inFinal );
        }
    ObjectRecord *o = getObject( inID, true );

    if( o != NULL && o->description != NULL && inName == o->description ) {
        return inID;
        }
    return TRANS_ID_UNRESOLVED;
    }



static std::string getLocalObjectName( int inID ) {
    ObjectRecord *o = getObject( inID, true );

    if( o != NULL && o->description != NULL ) {
        return o->description;
        }
    char *number = autoSprintf( "%d", inID );
    std::string name = number;
    delete [] number;

    return name;
    }



static std::string shortName( std::string inName ) {
    if( inName.size() > 22 ) {
        inName = inName.substr( 0, 20 ) + "..";
        }
    return inName;
    }



// one member per line
static std::string listMembers( const CategoryDef &inDef ) {
    std::string list;

    for( size_t i=0; i<inDef.ids.size(); i++ ) {
        std::string name = ( i < inDef.names.size() ?
                             inDef.names[i] :
                             getLocalObjectName( inDef.ids[i] ) );

        if( inDef.type == CATEGORY_PROB_SET ) {
            char *weight = autoSprintf( "  %.2f", inDef.weights[i] );
            name += weight;
            delete [] weight;
            }
        list += name + "\n";
        }
    return list;
    }



// the ID of ours that a bundle object is, or would replace
static int getLocalID( ImportFileInfo *inInfo, int inObject ) {
    int target = inInfo->mTargetIDs.getElementDirect( inObject );

    if( target > 0 &&
        inInfo->mObjectActions.getElementDirect( inObject ) !=
        IMPORT_ACTION_ADD ) {
        return target;
        }
    return inInfo->mObjectIDs.getElementDirect( inObject );
    }



static char isInBundle( ImportFileInfo *inInfo, int inLocalID ) {
    for( int i=0; i<inInfo->mObjectIDs.size(); i++ ) {
        if( getLocalID( inInfo, i ) == inLocalID ) {
            return true;
            }
        }
    return false;
    }



static void addCategoryRow( ImportFileInfo *inInfo, int inCategory,
                            int inKind, const std::string &inKey,
                            const std::string &inText,
                            int inBundleParent, int inBundleMember,
                            int inLocalParent, int inLocalMember,
                            const char *inBundleList,
                            const char *inLocalList ) {
    ImportTransRow row;
    row.kind = inKind;
    row.category = inCategory;
    row.bundleIndex = -1;
    row.outsideBundle = false;
    row.hasBundle = ( inBundleParent > 0 );
    row.hasLocal = ( inLocalParent > 0 );

    for( int k=0; k<4; k++ ) {
        row.bundleIDs[k] = 0;
        row.localIDs[k] = 0;
        row.changed[k] = false;
        }
    row.bundleIDs[0] = inBundleParent;
    row.bundleIDs[1] = inBundleMember;
    row.localIDs[0] = inLocalParent;
    row.localIDs[1] = inLocalMember;

    if( inKind == IMPORT_TRANS_REMOVE ) {
        row.outsideBundle = ! isInBundle( inInfo, inLocalMember );
        }

    row.enabled =
        ( inKind != IMPORT_TRANS_IDENTICAL &&
          inKind != IMPORT_TRANS_UNRESOLVED &&
          findString( &( inInfo->mCategoryOff ), inKey.c_str() ) == -1 );

    row.fileName = stringDuplicate( inKey.c_str() );
    row.text = stringDuplicate( inText.c_str() );

    row.bundleText = NULL;
    row.localText = NULL;

    if( inBundleList != NULL ) {
        row.bundleText = stringDuplicate( inBundleList );
        }
    if( inLocalList != NULL ) {
        row.localText = stringDuplicate( inLocalList );
        }
    inInfo->mTransRows.push_back( row );
    }



static std::string makeKey( const char *inFormat, int inA, int inB ) {
    char *key = autoSprintf( inFormat, inA, inB );
    std::string result = key;
    delete [] key;
    return result;
    }



// exported objects that replace one of ours
static std::set<int> getReplacedIDs( ImportFileInfo *inInfo ) {
    std::set<int> replaced;

    if( inInfo->mIsChanges ) {
        return replaced;
        }

    for( int i=0; i<inInfo->mObjectIDs.size(); i++ ) {
        if( inInfo->mObjectActions.getElementDirect( i ) ==
            IMPORT_ACTION_REPLACE &&
            ( inInfo->mObjectStates.getElementDirect( i ) != IMPORT_STATE_NEW ||
              inInfo->mTargetIDs.getElementDirect( i ) > 0 ) &&
            // a needed object's wiring isn't all in the bundle
            inInfo->mObjectFlags.getElementDirect( i ) != IMPORT_FLAG_REF ) {

            replaced.insert( getLocalID( inInfo, i ) );
            }
        }
    return replaced;
    }



// the tab separated fields after "key=", empty if the line has another key
static std::vector<std::string> getChangeFields( const char *inLine,
                                                 const char *inKey ) {
    std::vector<std::string> fields;

    size_t length = strlen( inKey );

    if( strncmp( inLine, inKey, length ) != 0 || inLine[ length ] != '=' ) {
        return fields;
        }
    std::string rest = &( inLine[ length + 1 ] );

    while( rest.size() > 0 && rest[ rest.size() - 1 ] == '\r' ) {
        rest.erase( rest.size() - 1 );
        }
    size_t start = 0;

    while( true ) {
        size_t tab = rest.find( '\t', start );

        if( tab == std::string::npos ) {
            fields.push_back( rest.substr( start ) );
            return fields;
            }
        fields.push_back( rest.substr( start, tab - start ) );
        start = tab + 1;
        }
    }



// memberships the sender took out
static void addListedMemberRemovals( ImportFileInfo *inInfo ) {
    for( int i=0; i<inInfo->mChangeLines.size(); i++ ) {
        std::vector<std::string> f = getChangeFields(
            inInfo->mChangeLines.getElementDirect( i ), "removeMember" );

        if( f.size() != 4 ) {
            continue;
            }
        int parent = resolveMember( inInfo, atoi( f[0].c_str() ), f[2],
                                    false );
        int member = resolveMember( inInfo, atoi( f[1].c_str() ), f[3],
                                    false );
        CategoryDef local;

        if( parent <= 0 || member <= 0 ||
            ! readLocalCategory( parent, &local ) ||
            ! categoryHas( local, member ) ) {
            continue;
            }
        std::string localList = listMembers( local );
        std::string pair = makeKey( "%d:%d", parent, member );

        addCategoryRow( inInfo, IMPORT_CAT_MEMBER, IMPORT_TRANS_REMOVE,
                        "rm" + pair,
                        "- " + shortName( getLocalObjectName( member ) ) +
                        "  in " + shortName( getLocalObjectName( parent ) ),
                        0, 0, parent, member, NULL, localList.c_str() );
        }
    }



// marked by the sender as something they didn't change, so ours wins
static char isContext( ImportFileInfo *inInfo, const char *inKey,
                       const char *inName ) {
    for( int i=0; i<inInfo->mChangeLines.size(); i++ ) {
        std::vector<std::string> f = getChangeFields(
            inInfo->mChangeLines.getElementDirect( i ), inKey );

        if( f.size() == 1 && f[0] == inName ) {
            return true;
            }
        }
    return false;
    }



static void updateCategoryRows( ImportFileInfo *inInfo ) {
    if( ! inInfo->mHasCategories ) {
        return;
        }

    std::set<int> replaced = getReplacedIDs( inInfo );

    // local parents the bundle lists, and the local members it gives them
    std::map<int, std::set<int> > listed;

    // local parents rewritten as a whole
    std::set<int> rewritten;

    // "parent:member" pairs that already have a removal row
    std::set<std::string> removing;

    for( int c=0; c<inInfo->mCategoryParents.size(); c++ ) {
        int bundleParent = inInfo->mCategoryParents.getElementDirect( c );

        CategoryDef def =
            readBundleCategory( inInfo->mCategoryData.getElementDirect( c ) );

        int index = inInfo->mObjectIDs.getElementIndex( bundleParent );

        std::string parentName = "missing object";
        char rebuild = false;

        if( index != -1 ) {
            parentName = inInfo->mObjectNames.getElementDirect( index );
            rebuild = ( replaced.count( getLocalID( inInfo, index ) ) > 0 );
            }
        std::string shortParent = shortName( parentName );

        std::string bundleList = listMembers( def );
        std::string defKey = makeKey( "%d:def%d", bundleParent, 0 );

        int parent = resolveBundleID( inInfo, bundleParent, false );

        if( parent == TRANS_ID_UNRESOLVED ) {
            addCategoryRow( inInfo, IMPORT_CAT_WHOLE, IMPORT_TRANS_UNRESOLVED,
                            defKey, "category " + shortParent + "  (no parent)",
                            bundleParent, 0, 0, 0, bundleList.c_str(), NULL );
            continue;
            }

        std::vector<int> mapped;
        int numMissing = 0;
        char anyExportedMember = false;

        for( size_t m=0; m<def.ids.size(); m++ ) {
            int id = resolveMember( inInfo, def.ids[m], def.names[m], false );
            mapped.push_back( id );

            if( id == TRANS_ID_UNRESOLVED ) {
                numMissing++;
                }
            else if( id > 0 ) {
                listed[ parent ].insert( id );
                }
            int memberIndex = inInfo->mObjectIDs.getElementIndex( def.ids[m] );

            // a changes bundle only lists what the sender changed
            if( inInfo->mIsChanges ||
                ( memberIndex != -1 &&
                  inInfo->mObjectFlags.getElementDirect( memberIndex ) !=
                  IMPORT_FLAG_REF ) ) {
                anyExportedMember = true;
                }
            }
        if( parent > 0 ) {
            // listed, even if none of its members resolve
            listed[ parent ];
            }

        CategoryDef local;
        char haveLocal = ( parent > 0 && readLocalCategory( parent, &local ) );

        std::string localList;

        if( haveLocal ) {
            localList = listMembers( local );
            }

        char *parentText = autoSprintf( "%d", bundleParent );
        char keepOurs = haveLocal &&
            isContext( inInfo, "contextCategory", parentText );
        delete [] parentText;

        if( keepOurs ) {
            continue;
            }

        // patterns and probability sets only make sense complete
        char complete = ( def.type != CATEGORY_PLAIN );

        if( ! haveLocal ||
            complete || local.type != CATEGORY_PLAIN ) {

            int kind = haveLocal ? IMPORT_TRANS_DIFFERS : IMPORT_TRANS_NEW;

            if( haveLocal ) {
                char same = ( local.type == def.type &&
                              local.ids.size() == def.ids.size() );

                for( size_t m=0; same && m<def.ids.size(); m++ ) {
                    float diff = local.weights[m] - def.weights[m];

                    same = ( mapped[m] == local.ids[m] &&
                             diff < 0.00001 && diff > -0.00001 );
                    }
                if( same ) {
                    kind = IMPORT_TRANS_IDENTICAL;
                    }
                else if( ! rebuild && ! anyExportedMember ) {
                    // only needed by transitions, keep ours
                    continue;
                    }
                }

            if( kind != IMPORT_TRANS_IDENTICAL &&
                ( numMissing == (int)def.ids.size() ||
                  ( complete && numMissing > 0 ) ) ) {
                kind = IMPORT_TRANS_UNRESOLVED;
                }

            std::string text =
                std::string( haveLocal ? "rewrite category " :
                                         "new category " ) + shortParent;

            char *count = autoSprintf( "  (%d members", (int)def.ids.size() );
            text += count;
            delete [] count;

            if( numMissing > 0 ) {
                char *missing = autoSprintf( ", %d missing", numMissing );
                text += missing;
                delete [] missing;
                }
            text += ")";

            addCategoryRow( inInfo, IMPORT_CAT_WHOLE, kind, defKey, text,
                            bundleParent, 0, haveLocal ? parent : 0, 0,
                            bundleList.c_str(),
                            haveLocal ? localList.c_str() : NULL );

            if( haveLocal && kind == IMPORT_TRANS_DIFFERS &&
                findString( &( inInfo->mCategoryOff ),
                            defKey.c_str() ) == -1 ) {
                rewritten.insert( parent );
                }
            continue;
            }

        // plain category that we already have, change single members
        std::set<int> done;

        for( size_t m=0; m<def.ids.size(); m++ ) {
            int memberIndex = inInfo->mObjectIDs.getElementIndex( def.ids[m] );

            char memberExported =
                ( inInfo->mIsChanges ||
                  ( memberIndex != -1 &&
                    inInfo->mObjectFlags.getElementDirect( memberIndex ) !=
                    IMPORT_FLAG_REF ) );

            // if we only have the category by reference, just the
            // exported objects join it
            if( ! rebuild && ! memberExported ) {
                continue;
                }
            if( mapped[m] > 0 && ! done.insert( mapped[m] ).second ) {
                continue;
                }

            int kind = IMPORT_TRANS_NEW;
            const char *verb = "+ ";

            if( mapped[m] == TRANS_ID_UNRESOLVED ) {
                kind = IMPORT_TRANS_UNRESOLVED;
                }
            else if( mapped[m] > 0 && categoryHas( local, mapped[m] ) ) {
                if( ! memberExported ) {
                    continue;
                    }
                kind = IMPORT_TRANS_IDENTICAL;
                verb = "= ";
                }

            addCategoryRow( inInfo, IMPORT_CAT_MEMBER, kind,
                            makeKey( "%d:add%d", bundleParent, def.ids[m] ),
                            verb + shortName( def.names[m] ) + "  in " +
                            shortParent,
                            bundleParent, def.ids[m], parent, 0,
                            bundleList.c_str(), localList.c_str() );
            }

        if( rebuild ) {
            for( size_t m=0; m<local.ids.size(); m++ ) {
                int id = local.ids[m];

                if( listed[ parent ].count( id ) > 0 ) {
                    continue;
                    }
                std::string pair = makeKey( "%d:%d", parent, id );
                removing.insert( pair );

                addCategoryRow( inInfo, IMPORT_CAT_MEMBER, IMPORT_TRANS_REMOVE,
                                "rm" + pair,
                                "- " + shortName( getLocalObjectName( id ) ) +
                                "  in " + shortParent,
                                bundleParent, 0, parent, id,
                                bundleList.c_str(), localList.c_str() );
                }
            }
        }

    if( inInfo->mIsChanges ) {
        addListedMemberRemovals( inInfo );
        }

    if( replaced.size() == 0 ) {
        return;
        }

    // memberships of replaced objects that the bundle doesn't have
    std::set<std::string> files;
    listDirNames( "categories", &files );

    for( std::set<std::string>::iterator it = files.begin();
         it != files.end(); it++ ) {

        int parent = 0;
        int length = 0;

        if( sscanf( it->c_str(), "%d.txt%n", &parent, &length ) != 1 ||
            length != (int)it->size() || rewritten.count( parent ) > 0 ) {
            continue;
            }

        CategoryDef local;

        if( ! readLocalCategory( parent, &local ) ) {
            continue;
            }

        char parentReplaced = ( replaced.count( parent ) > 0 );
        char parentListed = ( listed.count( parent ) > 0 );

        std::string localList = listMembers( local );

        for( size_t m=0; m<local.ids.size(); m++ ) {
            int id = local.ids[m];

            // a replaced object that left this category, or a replaced
            // parent whose category is gone
            if( ! ( replaced.count( id ) > 0 &&
                    ! ( parentListed && listed[ parent ].count( id ) > 0 ) ) &&
                ! ( parentReplaced && ! parentListed ) ) {
                continue;
                }

            std::string pair = makeKey( "%d:%d", parent, id );

            if( ! removing.insert( pair ).second ) {
                continue;
                }

            addCategoryRow( inInfo, IMPORT_CAT_MEMBER, IMPORT_TRANS_REMOVE,
                            "rm" + pair,
                            "- " + shortName( getLocalObjectName( id ) ) +
                            "  in " +
                            shortName( getLocalObjectName( parent ) ),
                            0, 0, parent, id, NULL, localList.c_str() );
            }
        }
    }



static int importNumCategoriesWritten = 0;


static void writeLocalCategory( int inParentID, const CategoryDef &inDef ) {
    File dir( NULL, "categories" );
    makeDirIfNeeded( &dir );

    char *fileName = autoSprintf( "%d.txt", inParentID );

    backupOneFile( "categories", fileName );

    File *file = dir.getChildFile( fileName );
    delete [] fileName;

    if( inDef.ids.size() == 0 ) {
        file->remove();
        delete file;
        return;
        }

    char *header = autoSprintf( "parentID=%d\n", inParentID );
    std::string text = header;
    delete [] header;

    if( inDef.type == CATEGORY_PATTERN ) {
        text += "pattern\n";
        }
    else if( inDef.type == CATEGORY_PROB_SET ) {
        text += "probSet\n";
        }

    char *count = autoSprintf( "numObjects=%d", (int)inDef.ids.size() );
    text += count;
    delete [] count;

    for( size_t i=0; i<inDef.ids.size(); i++ ) {
        char *line;

        if( inDef.type == CATEGORY_PROB_SET ) {
            line = autoSprintf( "\n%d %f", inDef.ids[i], inDef.weights[i] );
            }
        else {
            line = autoSprintf( "\n%d", inDef.ids[i] );
            }
        text += line;
        delete [] line;
        }

    file->writeToFile( text.c_str() );
    delete file;
    }



static void normalizeWeights( CategoryDef *ioDef ) {
    float sum = 0;

    for( size_t i=0; i<ioDef->weights.size(); i++ ) {
        sum += ioDef->weights[i];
        }
    for( size_t i=0; i<ioDef->weights.size(); i++ ) {
        if( sum > 0 ) {
            ioDef->weights[i] /= sum;
            }
        else {
            ioDef->weights[i] = 1.0f / ioDef->weights.size();
            }
        }
    }



// uses the rows from before the import, and the IDs it actually wrote
static void applyCategories( ImportFileInfo *inInfo ) {
    std::map<int, CategoryDef> changed;

    for( int i=0; i<inInfo->mTransRows.size(); i++ ) {
        ImportTransRow *row = inInfo->mTransRows.getElement( i );

        if( row->category == IMPORT_CAT_NONE ) {
            continue;
            }
        if( ! row->enabled ) {
            if( row->kind != IMPORT_TRANS_IDENTICAL ) {
                importReportLines.push_back(
                    autoSprintf( "CATEGORY SKIP  %s", row->text ) );
                }
            continue;
            }

        int parent = row->localIDs[0];

        if( row->kind != IMPORT_TRANS_REMOVE ) {
            parent = resolveBundleID( inInfo, row->bundleIDs[0], true );
            }
        if( parent <= 0 ) {
            importReportLines.push_back(
                autoSprintf( "CATEGORY SKIP  %s  missing parent", row->text ) );
            continue;
            }

        CategoryDef def;

        if( changed.count( parent ) > 0 ) {
            def = changed[ parent ];
            }
        else {
            readLocalCategory( parent, &def );
            }

        int blockIndex =
            inInfo->mCategoryParents.getElementIndex( row->bundleIDs[0] );

        if( row->category == IMPORT_CAT_WHOLE ) {
            if( blockIndex == -1 ) {
                continue;
                }
            CategoryDef bundle = readBundleCategory(
                inInfo->mCategoryData.getElementDirect( blockIndex ) );

            def.type = bundle.type;
            def.ids.clear();
            def.weights.clear();

            for( size_t m=0; m<bundle.ids.size(); m++ ) {
                int id = resolveMember( inInfo, bundle.ids[m],
                                        bundle.names[m], true );
                if( id > 0 ) {
                    def.ids.push_back( id );
                    def.weights.push_back( bundle.weights[m] );
                    }
                }
            if( def.type == CATEGORY_PROB_SET &&
                def.ids.size() != bundle.ids.size() ) {
                normalizeWeights( &def );
                }
            }
        else if( row->kind == IMPORT_TRANS_REMOVE ) {
            for( size_t m=0; m<def.ids.size(); ) {
                if( def.ids[m] == row->localIDs[1] ) {
                    def.ids.erase( def.ids.begin() + m );
                    def.weights.erase( def.weights.begin() + m );
                    }
                else {
                    m++;
                    }
                }
            if( def.type == CATEGORY_PROB_SET ) {
                normalizeWeights( &def );
                }
            }
        else {
            int id = TRANS_ID_UNRESOLVED;

            if( blockIndex != -1 ) {
                CategoryDef bundle = readBundleCategory(
                    inInfo->mCategoryData.getElementDirect( blockIndex ) );

                for( size_t m=0; m<bundle.ids.size(); m++ ) {
                    if( bundle.ids[m] == row->bundleIDs[1] ) {
                        id = resolveMember( inInfo, bundle.ids[m],
                                            bundle.names[m], true );
                        break;
                        }
                    }
                }
            if( id <= 0 || categoryHas( def, id ) ) {
                continue;
                }
            def.ids.push_back( id );
            def.weights.push_back( 0 );
            }

        changed[ parent ] = def;

        importReportLines.push_back(
            autoSprintf( "CATEGORY %d  %s", parent, row->text ) );
        }

    for( std::map<int, CategoryDef>::iterator it = changed.begin();
         it != changed.end(); it++ ) {
        writeLocalCategory( it->first, it->second );
        importNumCategoriesWritten++;
        }

    if( changed.size() > 0 ) {
        File dir( NULL, "categories" );
        File *cache = dir.getChildFile( "cache.fcz" );
        cache->remove();
        delete cache;
        }
    }



int importGetNumCategoriesWritten() {
    return importNumCategoriesWritten;
    }



// ---- transition rows

// transitions the sender deleted
static void addListedTransRemovals( ImportFileInfo *inInfo,
                                    const std::set<std::string> &inCovered ) {
    for( int i=0; i<inInfo->mChangeLines.size(); i++ ) {
        std::vector<std::string> f = getChangeFields(
            inInfo->mChangeLines.getElementDirect( i ), "removeTrans" );

        int ids[4];
        const char *suffix;

        if( f.size() != 3 ||
            ! parseTransName( f[0].c_str(),
                              &( ids[0] ), &( ids[1] ), &suffix ) ) {
            continue;
            }
        char found = true;

        for( int k=0; k<2; k++ ) {
            if( ids[k] > 0 ) {
                ids[k] = resolveMember( inInfo, ids[k], f[ k + 1 ], false );

                if( ids[k] <= 0 ) {
                    found = false;
                    }
                }
            }
        if( ! found ) {
            continue;
            }
        char *stem = autoSprintf( "%d_%d%s", ids[0], ids[1], suffix );
        char *local = readTransFile( stem );

        if( local == NULL || inCovered.count( stem ) > 0 ||
            sscanf( local, "%d %d", &( ids[2] ), &( ids[3] ) ) != 2 ) {
            if( local != NULL ) {
                delete [] local;
                }
            delete [] stem;
            continue;
            }

        ImportTransRow row;
        row.kind = IMPORT_TRANS_REMOVE;
        row.category = IMPORT_CAT_NONE;
        row.bundleIndex = -1;
        row.outsideBundle = false;
        row.hasBundle = false;
        row.hasLocal = true;
        row.bundleText = NULL;
        row.localText = local;

        for( int k=0; k<4; k++ ) {
            row.bundleIDs[k] = 0;
            row.localIDs[k] = ids[k];
            row.changed[k] = false;
            }
        row.enabled =
            ( findString( &( inInfo->mKeptRemovals ), stem ) == -1 );
        row.fileName = stem;
        row.text = makeTransText( inInfo, ids, suffix, false );

        inInfo->mTransRows.push_back( row );
        }
    }



static void updateTransRows( ImportFileInfo *inInfo ) {
    for( int i=0; i<inInfo->mTransRows.size(); i++ ) {
        freeTransRow( inInfo->mTransRows.getElement( i ) );
        }
    inInfo->mTransRows.deleteAll();

    updateCategoryRows( inInfo );

    // local names the bundle speaks for
    std::set<std::string> covered;

    for( int i=0; i<inInfo->mTransNames.size(); i++ ) {
        const char *name = inInfo->mTransNames.getElementDirect( i );
        const char *data = inInfo->mTransData.getElementDirect( i );

        int ids[4];
        const char *suffix;

        if( ! parseTransName( name, &( ids[0] ), &( ids[1] ), &suffix ) ||
            sscanf( data, "%d %d", &( ids[2] ), &( ids[3] ) ) != 2 ) {
            continue;
            }

        int mapped[4];
        char anyNew = false;
        char anyUnresolved = false;

        for( int k=0; k<4; k++ ) {
            mapped[k] = resolveBundleID( inInfo, ids[k], false );

            if( mapped[k] == TRANS_ID_NEW ) {
                anyNew = true;
                }
            if( mapped[k] == TRANS_ID_UNRESOLVED ) {
                anyUnresolved = true;
                }
            }

        char *localName = NULL;

        if( mapped[0] != TRANS_ID_NEW && mapped[1] != TRANS_ID_NEW ) {
            int actor = mapped[0];
            int target = mapped[1];

            if( actor == TRANS_ID_UNRESOLVED ) {
                actor = ids[0];
                }
            if( target == TRANS_ID_UNRESOLVED ) {
                target = ids[1];
                }
            localName = autoSprintf( "%d_%d%s", actor, target, suffix );
            covered.insert( localName );
            }

        ImportTransRow row;
        row.category = IMPORT_CAT_NONE;
        row.bundleIndex = i;
        row.outsideBundle = false;
        row.hasBundle = true;
        row.hasLocal = false;
        row.bundleText = stringDuplicate( data );
        row.localText = NULL;

        for( int k=0; k<4; k++ ) {
            row.bundleIDs[k] = ids[k];
            row.localIDs[k] = 0;
            row.changed[k] = false;
            }
        row.kind = IMPORT_TRANS_NEW;

        if( anyUnresolved ) {
            row.kind = IMPORT_TRANS_UNRESOLVED;
            }
        else if( localName != NULL ) {
            char *local = readTransFile( localName );

            if( local != NULL ) {
                row.kind = IMPORT_TRANS_DIFFERS;

                // a result that gets a new ID can't match what is there
                char *remapped = NULL;

                if( ! anyNew ) {
                    remapped = remapTransText( data, mapped[2], mapped[3] );
                    }

                if( remapped != NULL ) {
                    if( isTransTextSame( remapped, local ) ) {
                        row.kind = IMPORT_TRANS_IDENTICAL;
                        }
                    delete [] remapped;
                    }
                delete [] local;
                }
            }

        char keepOurs = false;

        if( row.kind == IMPORT_TRANS_DIFFERS &&
            isContext( inInfo, "contextTrans", name ) ) {
            row.kind = IMPORT_TRANS_IDENTICAL;
            keepOurs = true;
            }

        row.enabled =
            ( row.kind == IMPORT_TRANS_NEW ||
              row.kind == IMPORT_TRANS_DIFFERS ) &&
            inInfo->mTransEnabled.getElementDirect( i );

        if( localName != NULL ) {
            char *local = readTransFile( localName );
            const char *localSuffix;

            if( local != NULL &&
                parseTransName( localName, &( row.localIDs[0] ),
                                &( row.localIDs[1] ), &localSuffix ) &&
                sscanf( local, "%d %d", &( row.localIDs[2] ),
                        &( row.localIDs[3] ) ) == 2 ) {

                row.hasLocal = true;
                row.localText = local;

                for( int k=0; k<4; k++ ) {
                    row.changed[k] = ( mapped[k] != row.localIDs[k] );
                    }
                }
            else if( local != NULL ) {
                delete [] local;
                }
            }

        row.fileName =
            stringDuplicate( localName != NULL ? localName : name );
        row.text = makeTransText( inInfo, ids, suffix, true );

        if( keepOurs ) {
            char *kept = autoSprintf( "(yours kept)  %s", row.text );
            delete [] row.text;
            row.text = kept;
            }

        if( localName != NULL ) {
            delete [] localName;
            }
        inInfo->mTransRows.push_back( row );
        }

    if( inInfo->mIsChanges ) {
        addListedTransRemovals( inInfo, covered );
        return;
        }

    if( ! inInfo->mHasTransitions ) {
        return;
        }

    // objects being replaced get their transitions rebuilt
    std::set<int> replaced = getReplacedIDs( inInfo );

    if( replaced.size() == 0 ) {
        return;
        }

    std::set<std::string> localFiles;
    listDirNames( "transitions", &localFiles );

    for( std::set<std::string>::iterator it = localFiles.begin();
         it != localFiles.end(); it++ ) {

        if( it->size() <= 4 ||
            it->compare( it->size() - 4, 4, ".txt" ) != 0 ) {
            continue;
            }
        std::string stem = it->substr( 0, it->size() - 4 );

        int ids[4];
        const char *suffix;

        if( ! parseTransName( stem.c_str(),
                              &( ids[0] ), &( ids[1] ), &suffix ) ) {
            continue;
            }
        if( replaced.count( ids[0] ) == 0 && replaced.count( ids[1] ) == 0 ) {
            continue;
            }
        if( covered.count( stem ) > 0 ) {
            continue;
            }

        char *local = readTransFile( stem.c_str() );

        if( local == NULL ) {
            continue;
            }
        if( sscanf( local, "%d %d", &( ids[2] ), &( ids[3] ) ) != 2 ) {
            delete [] local;
            continue;
            }

        char usesCategory = false;
        char outside = false;

        for( int k=0; k<4; k++ ) {
            if( ids[k] > 0 ) {
                if( getCategory( ids[k] ) != NULL ) {
                    usesCategory = true;
                    }
                if( ! isInBundle( inInfo, ids[k] ) ) {
                    outside = true;
                    }
                }
            }

        if( usesCategory && ! inInfo->mHasCategories ) {
            // older bundles don't carry these, so they are never removed
            delete [] local;
            continue;
            }

        ImportTransRow row;
        row.kind = IMPORT_TRANS_REMOVE;
        row.category = IMPORT_CAT_NONE;
        row.bundleIndex = -1;
        row.hasBundle = false;
        row.hasLocal = true;
        row.bundleText = NULL;
        row.localText = local;

        for( int k=0; k<4; k++ ) {
            row.bundleIDs[k] = 0;
            row.localIDs[k] = ids[k];
            row.changed[k] = false;
            }
        row.outsideBundle = outside;
        row.enabled =
            ( findString( &( inInfo->mKeptRemovals ), stem.c_str() ) == -1 );
        row.fileName = stringDuplicate( stem.c_str() );
        row.text = makeTransText( inInfo, ids, suffix, false );

        inInfo->mTransRows.push_back( row );
        }
    }



void importUpdateTransRows( int inIndex ) {
    ImportFileInfo *info = importGetFileInfo( inIndex );

    if( info != NULL && info->mScanned ) {
        updateTransRows( info );
        }
    }



void importToggleTransRow( int inIndex, int inRow ) {
    ImportFileInfo *info = importGetFileInfo( inIndex );

    if( info == NULL || inRow < 0 || inRow >= info->mTransRows.size() ) {
        return;
        }

    ImportTransRow *row = info->mTransRows.getElement( inRow );

    if( row->category != IMPORT_CAT_NONE ) {
        if( row->kind == IMPORT_TRANS_IDENTICAL ||
            row->kind == IMPORT_TRANS_UNRESOLVED ) {
            return;
            }
        int off = findString( &( info->mCategoryOff ), row->fileName );

        if( off == -1 ) {
            info->mCategoryOff.push_back( stringDuplicate( row->fileName ) );
            }
        else {
            delete [] info->mCategoryOff.getElementDirect( off );
            info->mCategoryOff.deleteElement( off );
            }
        }
    else if( row->kind == IMPORT_TRANS_REMOVE ) {
        int kept = findString( &( info->mKeptRemovals ), row->fileName );

        if( kept == -1 ) {
            info->mKeptRemovals.push_back( stringDuplicate( row->fileName ) );
            }
        else {
            delete [] info->mKeptRemovals.getElementDirect( kept );
            info->mKeptRemovals.deleteElement( kept );
            }
        }
    else if( row->kind == IMPORT_TRANS_NEW ||
             row->kind == IMPORT_TRANS_DIFFERS ) {
        int *enabled = info->mTransEnabled.getElement( row->bundleIndex );
        *enabled = ! *enabled;
        }

    updateTransRows( info );
    }



// runs after the objects are written, while their new IDs are still known
static void applyTransitions( ImportFileInfo *inInfo ) {
    if( inInfo == NULL ) {
        return;
        }

    File dir( NULL, "transitions" );
    makeDirIfNeeded( &dir );

    // removals were listed before the import changed anything
    for( int i=0; i<inInfo->mTransRows.size(); i++ ) {
        ImportTransRow *row = inInfo->mTransRows.getElement( i );

        if( row->category != IMPORT_CAT_NONE ||
            row->kind != IMPORT_TRANS_REMOVE || ! row->enabled ) {
            continue;
            }
        char *fileName = autoSprintf( "%s.txt", row->fileName );

        backupOneFile( "transitions", fileName );

        File *file = dir.getChildFile( fileName );
        file->remove();
        delete file;
        delete [] fileName;

        importNumTransRemoved++;
        importReportLines.push_back(
            autoSprintf( "TRANS REMOVE  %s  %s", row->fileName, row->text ) );
        }

    for( int i=0; i<inInfo->mTransNames.size(); i++ ) {
        const char *name = inInfo->mTransNames.getElementDirect( i );
        const char *data = inInfo->mTransData.getElementDirect( i );

        int ids[4];
        const char *suffix;

        if( ! parseTransName( name, &( ids[0] ), &( ids[1] ), &suffix ) ||
            sscanf( data, "%d %d", &( ids[2] ), &( ids[3] ) ) != 2 ) {
            importReportLines.push_back(
                autoSprintf( "TRANS SKIP  %s  unreadable", name ) );
            continue;
            }
        if( ! inInfo->mTransEnabled.getElementDirect( i ) ) {
            importReportLines.push_back(
                autoSprintf( "TRANS SKIP  %s", name ) );
            continue;
            }

        int mapped[4];
        char unresolved = false;

        for( int k=0; k<4; k++ ) {
            mapped[k] = resolveBundleID( inInfo, ids[k], true );

            if( mapped[k] == TRANS_ID_UNRESOLVED ) {
                unresolved = true;
                }
            }

        char *remapped = NULL;

        if( ! unresolved ) {
            remapped = remapTransText( data, mapped[2], mapped[3] );
            }
        if( remapped == NULL ) {
            importReportLines.push_back(
                autoSprintf( "TRANS SKIP  %s  missing object", name ) );
            continue;
            }

        char *newName = autoSprintf( "%d_%d%s", mapped[0], mapped[1], suffix );
        char *fileName = autoSprintf( "%s.txt", newName );

        char *local = readTransFile( newName );

        if( local != NULL && isContext( inInfo, "contextTrans", name ) ) {
            importReportLines.push_back(
                autoSprintf( "TRANS KEEP  %s", newName ) );
            }
        else if( local == NULL || ! isTransTextSame( local, remapped ) ) {
            if( local != NULL ) {
                backupOneFile( "transitions", fileName );
                }
            File *file = dir.getChildFile( fileName );
            file->writeToFile( remapped );
            delete file;

            importNumTransWritten++;
            importReportLines.push_back(
                autoSprintf( "TRANS %s  %s => %s",
                             local != NULL ? "REPLACE" : "ADD",
                             name, newName ) );
            }

        if( local != NULL ) {
            delete [] local;
            }
        delete [] fileName;
        delete [] newName;
        delete [] remapped;
        }

    if( importNumTransWritten > 0 || importNumTransRemoved > 0 ) {
        File *cache = dir.getChildFile( "cache.fcz" );
        cache->remove();
        delete cache;
        }
    }



int importGetNumTransWritten() {
    return importNumTransWritten;
    }



int importGetNumTransRemoved() {
    return importNumTransRemoved;
    }



int importGetNumFiles() {
    return importFileInfos.size();
    }



ImportFileInfo *importGetFileInfo( int inIndex ) {
    if( inIndex < 0 || inIndex >= importFileInfos.size() ) {
        return NULL;
        }
    return importFileInfos.getElementDirect( inIndex );
    }



void importStartFile( int inIndex, char inReplace ) {
    ImportFileInfo *info = importGetFileInfo( inIndex );

    if( info == NULL ) {
        return;
        }
    importReplaceMode = inReplace;

    importActionIDs.deleteAll();
    importActionValues.deleteAll();
    importTargetValues.deleteAll();

    for( int i=0; i<info->mObjectIDs.size(); i++ ) {
        importActionIDs.push_back( info->mObjectIDs.getElementDirect( i ) );
        importActionValues.push_back(
            info->mObjectActions.getElementDirect( i ) );
        importTargetValues.push_back( info->mTargetIDs.getElementDirect( i ) );
        }

    importReportLines.deallocateStringElements();

    importCurrentInfo = info;
    importNumTransWritten = 0;
    importNumTransRemoved = 0;
    importNumCategoriesWritten = 0;
    updateTransRows( info );

    setSingleLoadFile( info );

    beginImportBackup( info );
    }



float importStepFile() {
    return initLoaderStepInternal( true, importReplaceMode );
    }



// animations the sender deleted from objects being replaced
static void applyRemovedAnims( ImportFileInfo *inInfo ) {
    std::set<int> done;

    for( int i=0; i<inInfo->mChangeLines.size(); i++ ) {
        std::vector<std::string> f = getChangeFields(
            inInfo->mChangeLines.getElementDirect( i ), "removeAnim" );

        if( f.size() != 2 || f[1].size() == 0 ||
            f[1].find_first_not_of( "0123456789x" ) != std::string::npos ) {
            continue;
            }
        int id = atoi( f[0].c_str() );
        int index = inInfo->mObjectIDs.getElementIndex( id );

        if( index == -1 ||
            inInfo->mObjectActions.getElementDirect( index ) !=
            IMPORT_ACTION_REPLACE ||
            resolveBundleID( inInfo, id, true ) !=
            getLocalID( inInfo, index ) ) {
            continue;
            }
        id = getLocalID( inInfo, index );
        char *fileName = autoSprintf( "%d_%s.txt", id, f[1].c_str() );

        // already backed up along with the replaced object
        File dir( NULL, "animations" );
        File *file = dir.getChildFile( fileName );

        if( file->exists() ) {
            file->remove();
            done.insert( id );
            importReportLines.push_back(
                autoSprintf( "ANIM REMOVE  %s", fileName ) );
            }
        delete file;
        delete [] fileName;
        }

    if( done.size() > 0 ) {
        File dir( NULL, "animations" );
        File *cache = dir.getChildFile( "cache.fcz" );
        cache->remove();
        delete cache;
        }
    }



void importFinishFile() {
    if( importCurrentInfo != NULL ) {
        applyRemovedAnims( importCurrentInfo );
        applyCategories( importCurrentInfo );
        }
    applyTransitions( importCurrentInfo );
    importCurrentInfo = NULL;

    finishImportBackup();
    clearImportState();
    }



static void dropImportInfo( int inIndex ) {
    delete importFileInfos.getElementDirect( inIndex );
    importFileInfos.deleteElement( inIndex );
    }



char importMoveFileToImported( int inIndex ) {
    ImportFileInfo *info = importGetFileInfo( inIndex );

    if( info == NULL ) {
        return false;
        }

    File destDir( NULL, "imported" );

    if( ! destDir.exists() ) {
        destDir.makeDirectory();
        }

    if( ! destDir.exists() || ! destDir.isDirectory() ) {
        return false;
        }

    File *file = getImportFile( info );
    File *destFile = destDir.getChildFile( info->mFileName );

    file->copy( destFile );
    char removed = file->remove();

    delete file;
    delete destFile;

    if( removed ) {
        dropImportInfo( inIndex );
        }
    return removed;
    }



char importDeleteFile( int inIndex ) {
    ImportFileInfo *info = importGetFileInfo( inIndex );

    if( info == NULL ) {
        return false;
        }

    File *file = getImportFile( info );
    char removed = file->remove();
    delete file;

    if( removed ) {
        dropImportInfo( inIndex );
        }
    return removed;
    }



void freeImporter() {
    // clean up, in case we got interrupted during loading

    for( int i=0; i<importFileInfos.size(); i++ ) {
        delete importFileInfos.getElementDirect( i );
        }
    importFileInfos.deleteAll();

    for( int i=0; i< loadFileList.size(); i++ ) {
        delete loadFileList.getElementDirect( i );
        }
    
    loadFileList.deleteAll();

    spriteIDMap.deleteAll();
    soundIDMap.deleteAll();

    
    freeScannedData();
    }

