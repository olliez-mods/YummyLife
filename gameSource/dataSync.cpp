#include "dataSync.h"
#include "downloadProcess.h"

#include <algorithm>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <zlib.h>

#include "minorGems/game/game.h"
#include "minorGems/io/file/File.h"
#include "minorGems/util/SettingsManager.h"
#include "minorGems/util/stringUtils.h"


#define SYNC_DIR "sync"
#define SYNC_INCOMING_DIR "sync/incoming"
#define SYNC_OLD_DIR "sync/mirrorOld"
#define SYNC_ARCHIVE "sync/download.tar.gz"
#define SYNC_TAG_LIST "sync/tags.txt"
#define SYNC_TAG_DATES "sync/tagDates.txt"
#define SYNC_INFO "sync/info.txt"

// seconds of work per frame
#define STEP_TIME 0.03



// ---- files

static char pathExists( const std::string &inPath ) {
    File f( NULL, inPath.c_str() );
    return f.exists();
    }



static char isDirectory( const std::string &inPath ) {
    File f( NULL, inPath.c_str() );
    return f.exists() && f.isDirectory();
    }



// makes every folder above the last /
static void makeParentDirs( const std::string &inPath ) {
    size_t slash = inPath.find( '/' );

    while( slash != std::string::npos ) {
        File dir( NULL, inPath.substr( 0, slash ).c_str() );

        if( ! dir.exists() ) {
            dir.makeDirectory();
            }
        slash = inPath.find( '/', slash + 1 );
        }
    }



char syncReadFile( const std::string &inPath, std::string *outData ) {
    outData->clear();

    FILE *f = fopen( inPath.c_str(), "rb" );

    if( f == NULL ) {
        return false;
        }
    char buffer[16384];
    size_t num;

    while( ( num = fread( buffer, 1, sizeof( buffer ), f ) ) > 0 ) {
        outData->append( buffer, num );
        }
    char good = ! ferror( f );
    fclose( f );

    return good;
    }



static char writeFile( const std::string &inPath, const std::string &inData ) {
    makeParentDirs( inPath );

    FILE *f = fopen( inPath.c_str(), "wb" );

    if( f == NULL ) {
        return false;
        }
    char good =
        ( fwrite( inData.data(), 1, inData.size(), f ) == inData.size() );

    if( fclose( f ) != 0 ) {
        good = false;
        }
    return good;
    }



static char copyFile( const std::string &inFrom, const std::string &inTo ) {
    std::string data;

    return syncReadFile( inFrom, &data ) && writeFile( inTo, data );
    }



std::string syncCleanText( const std::string &inText ) {
    std::string clean;
    clean.reserve( inText.size() );

    for( size_t i=0; i<inText.size(); i++ ) {
        if( inText[i] != '\r' ) {
            clean += inText[i];
            }
        }
    while( clean.size() > 0 &&
           ( clean[ clean.size() - 1 ] == '\n' ||
             clean[ clean.size() - 1 ] == ' ' ) ) {
        clean.erase( clean.size() - 1 );
        }
    return clean;
    }



// the same transition can be written with or without the later fields and the
// author line, so rewrite it one way, with the loader's defaults
static std::string cleanTransition( const std::string &inText ) {
    std::string text = syncCleanText( inText );

    size_t end = text.find( '\n' );
    std::string first = text.substr( 0, end );

    int newActor = 0, newTarget = 0, decay = 0;
    float actorFraction = 0, targetFraction = 0;
    int reverseActor = 0, reverseTarget = 0, move = 0, moveDist = 1;
    int noActor = 0, noTarget = 0;

    sscanf( first.c_str(), "%d %d %d %f %f %d %d %d %d %d %d",
            &newActor, &newTarget, &decay, &actorFraction, &targetFraction,
            &reverseActor, &reverseTarget, &move, &moveDist,
            &noActor, &noTarget );

    // the distance means nothing without movement
    if( move == 0 ) {
        moveDist = 1;
        }

    std::string comment;

    if( end != std::string::npos ) {
        size_t next = text.find( '\n', end + 1 );
        comment = text.substr( end + 1, next == std::string::npos ?
                               next : next - end - 1 );

        if( comment.compare( 0, 7, "author=" ) == 0 ) {
            comment = "";
            }
        }
    while( comment.size() > 0 && comment[ comment.size() - 1 ] == ' ' ) {
        comment.erase( comment.size() - 1 );
        }

    char line[300];
    snprintf( line, sizeof( line ), "%d %d %d %f %f %d %d %d %d %d %d\n",
              newActor, newTarget, decay, actorFraction, targetFraction,
              reverseActor == 1, reverseTarget == 1, move, moveDist,
              noActor == 1, noTarget == 1 );

    return line + comment;
    }



char syncSameText( const std::string &inPath, const std::string &inA,
                   const std::string &inB ) {
    if( inPath.find( "transitions/" ) != std::string::npos ) {
        return cleanTransition( inA ) == cleanTransition( inB );
        }
    return syncCleanText( inA ) == syncCleanText( inB );
    }



static char hasEnding( const std::string &inName, const char *inEnding ) {
    size_t length = strlen( inEnding );

    return inName.size() >= length &&
        inName.compare( inName.size() - length, length, inEnding ) == 0;
    }



static char isSameFile( const std::string &inA, const std::string &inB ) {
    std::string a, b;

    if( ! syncReadFile( inA, &a ) || ! syncReadFile( inB, &b ) ) {
        return false;
        }
    if( a == b ) {
        return true;
        }
    if( hasEnding( inA, ".txt" ) ) {
        return syncSameText( inA, a, b );
        }
    return false;
    }



// generated or hidden files, never compared or replaced
static char isIgnoredName( const std::string &inName ) {
    return inName.size() == 0 || inName[0] == '.' ||
        hasEnding( inName, ".fcz" ) || hasEnding( inName, "~" ) ||
        hasEnding( inName, ".flag" ) || inName == "Thumbs.db";
    }



static char isManagedDir( const std::string &inName ) {
    return ! isIgnoredName( inName ) && inName != "settings" &&
        inName != "working" && inName != SYNC_DIR && inName != "import" &&
        inName != "exports" && inName != "imported" &&
        inName != "importBackups" && inName != "graphics" &&
        inName != "languages";
    }



static char isManagedTopFile( const std::string &inName ) {
    return inName == "dataVersionNumber.txt" || inName == "isAHAP.txt";
    }



// files under inRoot/inDir, as inDir/...
static void listTree( const std::string &inRoot, const std::string &inDir,
                      std::vector<std::string> *outFiles,
                      std::vector<std::string> *outDirs,
                      char inKeepIgnored ) {
    File dir( NULL, ( inRoot + inDir ).c_str() );

    if( ! dir.exists() || ! dir.isDirectory() ) {
        return;
        }
    int num = 0;
    File **files = dir.getChildFiles( &num );

    for( int i=0; i<num; i++ ) {
        char *name = files[i]->getFileName();
        std::string path = inDir + "/" + name;

        if( inKeepIgnored || ! isIgnoredName( name ) ) {
            if( files[i]->isDirectory() ) {
                listTree( inRoot, path, outFiles, outDirs, inKeepIgnored );

                if( outDirs != NULL ) {
                    outDirs->push_back( path );
                    }
                }
            else {
                outFiles->push_back( path );
                }
            }
        delete [] name;
        delete files[i];
        }
    delete [] files;
    }



static std::vector<std::string> listNames( const std::string &inDir ) {
    std::vector<std::string> names;

    File dir( NULL, inDir.c_str() );

    if( ! dir.exists() || ! dir.isDirectory() ) {
        return names;
        }
    int num = 0;
    File **files = dir.getChildFiles( &num );

    for( int i=0; i<num; i++ ) {
        char *name = files[i]->getFileName();
        names.push_back( name );
        delete [] name;
        delete files[i];
        }
    delete [] files;

    return names;
    }



// ---- compare

DataCompare::DataCompare()
        : mNextDir( 0 ), mListed( false ), mNumDone( 0 ) {
    }



void DataCompare::start( const char *inOtherRoot ) {
    mRoot = std::string( inOtherRoot ) + "/";
    mDirs.clear();
    mFiles.clear();
    mDiffs.clear();
    mNextDir = 0;
    mListed = false;
    mNumDone = 0;

    std::vector<std::string> names = listNames( inOtherRoot );

    for( size_t i=0; i<names.size(); i++ ) {
        if( isDirectory( mRoot + names[i] ) ) {
            if( isManagedDir( names[i] ) ) {
                mDirs.push_back( names[i] );
                }
            }
        else if( isManagedTopFile( names[i] ) ) {
            mFiles[ names[i] ] |= 2;

            if( pathExists( names[i] ) ) {
                mFiles[ names[i] ] |= 1;
                }
            }
        }
    }



char DataCompare::step() {
    double startTime = game_getCurrentTime();

    if( ! mListed ) {
        if( mNextDir < mDirs.size() ) {
            std::vector<std::string> here, there;

            listTree( "", mDirs[ mNextDir ], &here, NULL, false );
            listTree( mRoot, mDirs[ mNextDir ], &there, NULL, false );

            for( size_t i=0; i<here.size(); i++ ) {
                mFiles[ here[i] ] |= 1;
                }
            for( size_t i=0; i<there.size(); i++ ) {
                mFiles[ there[i] ] |= 2;
                }
            mNextDir++;
            return false;
            }
        mListed = true;
        mNextFile = mFiles.begin();
        }

    while( mNextFile != mFiles.end() ) {
        DataDiff d;
        d.path = mNextFile->first;
        d.status = -1;

        if( mNextFile->second == 1 ) {
            d.status = DIFF_ADDED;
            }
        else if( mNextFile->second == 2 ) {
            d.status = DIFF_REMOVED;
            }
        else if( ! isSameFile( d.path, mRoot + d.path ) ) {
            d.status = DIFF_MODIFIED;
            }
        if( d.status != -1 ) {
            mDiffs.push_back( d );
            }
        ++mNextFile;
        mNumDone++;

        if( game_getCurrentTime() - startTime > STEP_TIME ) {
            return false;
            }
        }
    return true;
    }



float DataCompare::getProgress() {
    if( ! mListed ) {
        return 0;
        }
    if( mFiles.size() == 0 ) {
        return 1;
        }
    return (float)mNumDone / mFiles.size();
    }



// ---- sources

const char *syncGetSourceName( int inSource ) {
    if( inSource == SYNC_SOURCE_OHOL ) {
        return "OHOL";
        }
    if( inSource == SYNC_SOURCE_AHAP ) {
        return "AHAP";
        }
    if( inSource == SYNC_SOURCE_2HOL ) {
        return "2HOL";
        }
    return "Custom";
    }



std::string syncGetCustomRepo() {
    char *value = SettingsManager::getStringSetting( "syncCustomRepo" );

    std::string result;

    if( value != NULL ) {
        result = value;
        delete [] value;
        }
    return result;
    }



void syncSetCustomRepo( const char *inURL ) {
    SettingsManager::setSetting( "syncCustomRepo", inURL );
    }



// without a trailing / or .git
static std::string getRepoURL( int inSource ) {
    const char *setting = "syncOHOLRepo";
    const char *fallback = "https://github.com/jasonrohrer/OneLifeData7";

    if( inSource == SYNC_SOURCE_AHAP ) {
        setting = "syncAHAPRepo";
        fallback = "https://github.com/jasonrohrer/AnotherPlanetData";
        }
    else if( inSource == SYNC_SOURCE_2HOL ) {
        setting = "sync2HOLRepo";
        fallback = "https://github.com/twohoursonelife/OneLifeData7";
        }
    else if( inSource == SYNC_SOURCE_CUSTOM ) {
        setting = "syncCustomRepo";
        fallback = "";
        }

    std::string url = fallback;

    char *value = SettingsManager::getStringSetting( setting );

    if( value != NULL ) {
        if( strlen( value ) > 0 ) {
            url = value;
            }
        delete [] value;
        }
    while( url.size() > 0 && url[ url.size() - 1 ] == '/' ) {
        url.erase( url.size() - 1 );
        }
    if( hasEnding( url, ".git" ) ) {
        url.erase( url.size() - 4 );
        }
    return url;
    }



static int readIntFile( const char *inPath, int inDefault ) {
    std::string data;
    int value = inDefault;

    if( syncReadFile( inPath, &data ) ) {
        sscanf( data.c_str(), "%d", &value );
        }
    return value;
    }



int syncGetLocalVersion() {
    return readIntFile( "dataVersionNumber.txt", -1 );
    }



char syncGetMirrorInfo( int *outSource, std::string *outTag ) {
    std::string data;

    if( ! isDirectory( SYNC_MIRROR_DIR ) ||
        ! syncReadFile( SYNC_INFO, &data ) ) {
        return false;
        }
    int source = 0;
    char tag[100];
    tag[0] = '\0';

    if( sscanf( data.c_str(), "source=%d tag=%99s", &source, tag ) != 2 ) {
        return false;
        }
    *outSource = source;
    *outTag = tag;
    return true;
    }



int syncDetectSource() {
    int source;
    std::string tag;

    if( syncGetMirrorInfo( &source, &tag ) ) {
        return source;
        }
    if( readIntFile( "isAHAP.txt", -1 ) == 1 ) {
        return SYNC_SOURCE_AHAP;
        }
    if( readIntFile( "isAHAP.txt", -1 ) == 0 ) {
        return SYNC_SOURCE_OHOL;
        }
    // AHAP version numbers are far behind OHOL's
    int version = syncGetLocalVersion();

    if( version >= 0 && version < 300 ) {
        return SYNC_SOURCE_AHAP;
        }
    return SYNC_SOURCE_OHOL;
    }



// ---- job

static int state = SYNC_IDLE;
static std::string status;

static int fetchSource = SYNC_SOURCE_OHOL;
static std::vector<SyncVersion> versions;

static char datesFetching = false;
static std::set<std::string> datesAsked;


// the downloader is needed for something else
static void stopDates() {
    if( datesFetching ) {
        downloadCancel();
        datesFetching = false;
        }
    }

static int planSource = 0;
static std::string planTag;
static std::string planRepo;

static gzFile archive = NULL;
static long archiveSize = 0;
static int numUnpacked = 0;

static DataCompare compare;
// first compares with the old mirror, to count your changes
static char comparingMirror = false;
// replacing from the mirror we already have, nothing was downloaded
static char fromMirror = false;

static std::vector<DataDiff> plan;
static int planUpdated = 0;
static int planAdded = 0;
static int planRemoved = 0;
static int planYours = -1;

static std::string backupDir;
static size_t planNext = 0;
static std::string backupList;
static char dataReplaced = false;

// installing into this folder, "" when syncing
static std::string installDir;
// written last, so a broken install never looks finished
static std::string installVersion;

static std::vector<std::string> cleanFiles;
static std::vector<std::string> cleanDirs;
static size_t cleanNext = 0;
// what comes after cleaning
static int afterCleaning = SYNC_IDLE;



static void fail( const std::string &inMessage ) {
    installDir.clear();
    if( archive != NULL ) {
        gzclose( archive );
        archive = NULL;
        }
    state = SYNC_FAILED;
    status = inMessage;
    printf( "Sync failed:  %s\n", inMessage.c_str() );
    }



static void startCleaning( const char *inDir, int inAfter ) {
    cleanFiles.clear();
    cleanDirs.clear();
    cleanNext = 0;
    afterCleaning = inAfter;

    if( isDirectory( inDir ) ) {
        listTree( "", inDir, &cleanFiles, &cleanDirs, true );
        cleanDirs.push_back( inDir );
        }
    state = SYNC_CLEANING;
    status = "Removing old copy";
    }



char syncStartFetchVersions( int inSource ) {
    if( state == SYNC_REPLACING || state == SYNC_CLEANING || dataReplaced ) {
        return false;
        }
    syncCancel();
    stopDates();

    versions.clear();
    datesAsked.clear();
    fetchSource = inSource;

    std::string repo = getRepoURL( inSource );

    if( repo.size() == 0 ) {
        fail( "Enter the address of a repository first." );
        return false;
        }
    makeParentDirs( SYNC_TAG_LIST );
    remove( SYNC_TAG_LIST );

    std::string url = repo + ".git/info/refs?service=git-upload-pack";

    if( ! downloadStart( url.c_str(), SYNC_TAG_LIST ) ) {
        fail( "Could not start the download, check the repository address." );
        return false;
        }
    state = SYNC_FETCHING;
    status = "Getting the version list";
    return true;
    }



static char newerFirst( const SyncVersion &inA, const SyncVersion &inB ) {
    return inA.number > inB.number;
    }



static void readVersionList() {
    std::string data;
    syncReadFile( SYNC_TAG_LIST, &data );

    std::set<std::string> seen;

    size_t at = data.find( "refs/tags/" );

    while( at != std::string::npos ) {
        size_t start = at + 10;
        size_t end = start;

        while( end < data.size() && data[end] != '\n' && data[end] != '\0' &&
               data[end] != ' ' && data[end] != '^' ) {
            end++;
            }
        std::string tag = data.substr( start, end - start );
        at = data.find( "refs/tags/", end );

        size_t digits = tag.size();

        while( digits > 0 && tag[ digits - 1 ] >= '0' &&
               tag[ digits - 1 ] <= '9' ) {
            digits--;
            }
        if( digits == tag.size() || digits < 2 ||
            tag.compare( digits - 2, 2, "_v" ) != 0 ) {
            continue;
            }
        std::string prefix = tag.substr( 0, digits );

        if( ( fetchSource == SYNC_SOURCE_OHOL && prefix != "OneLife_v" ) ||
            ( fetchSource == SYNC_SOURCE_AHAP &&
              prefix != "AnotherPlanet_v" ) ||
            ( fetchSource == SYNC_SOURCE_2HOL && prefix != "2HOL_v" ) ||
            ! seen.insert( tag ).second ) {
            continue;
            }
        SyncVersion v;
        v.tag = tag;
        v.number = atoi( tag.c_str() + digits );
        v.time = 0;
        versions.push_back( v );
        }
    std::sort( versions.begin(), versions.end(), newerFirst );
    remove( SYNC_TAG_LIST );
    }



const std::vector<SyncVersion> &syncGetVersions() {
    return versions;
    }



// from a UTC date like 2026-05-09T21:01:03Z, 0 if unreadable
static double parseDate( const char *inText ) {
    int y, mo, d, h, mi, s;

    if( sscanf( inText, "%d-%d-%dT%d:%d:%d",
                &y, &mo, &d, &h, &mi, &s ) != 6 ) {
        return 0;
        }
    // days since 1970, counting years from March
    y -= mo <= 2;
    int era = y / 400;
    int yearOfEra = y - era * 400;
    int dayOfYear = ( 153 * ( mo > 2 ? mo - 3 : mo + 9 ) + 2 ) / 5 + d - 1;
    int dayOfEra = yearOfEra * 365 + yearOfEra / 4 - yearOfEra / 100 +
        dayOfYear;

    double days = era * 146097.0 + dayOfEra - 719468;

    return days * 86400 + h * 3600 + mi * 60 + s;
    }



static void readTagDates() {
    std::string data;
    syncReadFile( SYNC_TAG_DATES, &data );
    remove( SYNC_TAG_DATES );

    size_t at = data.find( "<entry>" );

    while( at != std::string::npos ) {
        size_t next = data.find( "<entry>", at + 1 );
        std::string entry = data.substr( at, next - at );
        at = next;

        size_t date = entry.find( "<updated>" );
        size_t title = entry.find( "<title>" );
        size_t end = entry.find( "</title>" );

        if( date == std::string::npos || title == std::string::npos ||
            end == std::string::npos ) {
            continue;
            }
        std::string tag = entry.substr( title + 7, end - title - 7 );

        for( size_t i=0; i<versions.size(); i++ ) {
            if( versions[i].tag == tag ) {
                versions[i].time = parseDate( entry.c_str() + date + 9 );
                }
            }
        }
    }



void syncStepDates( int inFirst, int inCount ) {
    if( state != SYNC_VERSIONS_READY && state != SYNC_PLAN_READY &&
        state != SYNC_FAILED ) {
        return;
        }
    if( datesFetching ) {
        int code;
        int result = downloadPoll( &code );

        if( result == DOWNLOAD_RUNNING ) {
            return;
            }
        datesFetching = false;

        if( result == DOWNLOAD_DONE ) {
            readTagDates();
            }
        }

    for( int i = inFirst;
         i < inFirst + inCount && i < (int)versions.size(); i++ ) {

        if( i < 0 || versions[i].time != 0 ) {
            continue;
            }
        // the feed holds ten tags, starting after the one named
        std::string after = i > 0 ? versions[ i - 1 ].tag : "";

        if( ! datesAsked.insert( after ).second ) {
            continue;
            }
        std::string url = getRepoURL( fetchSource ) + "/tags.atom";

        if( after.size() > 0 ) {
            url += "?after=" + after;
            }
        datesFetching = downloadStart( url.c_str(), SYNC_TAG_DATES );
        return;
        }
    }



static void beginDownload() {
    remove( SYNC_ARCHIVE );

    std::string url = planRepo + "/archive/refs/tags/" + planTag + ".tar.gz";

    if( ! downloadStart( url.c_str(), SYNC_ARCHIVE ) ) {
        fail( "Could not start the download." );
        return;
        }
    state = SYNC_DOWNLOADING;
    status = "Downloading " + planTag;
    }



char syncStartDownload( int inVersionIndex ) {
    if( ( state != SYNC_VERSIONS_READY && state != SYNC_PLAN_READY &&
          state != SYNC_FAILED ) || dataReplaced ||
        inVersionIndex < 0 || inVersionIndex >= (int)versions.size() ) {
        return false;
        }
    planSource = fetchSource;
    fromMirror = false;
    stopDates();
    planTag = versions[ inVersionIndex ].tag;
    planRepo = getRepoURL( fetchSource );

    // the tag becomes part of a folder name and an address
    for( size_t i=0; i<planTag.size(); i++ ) {
        char c = planTag[i];

        if( ! isalnum( (unsigned char)c ) && c != '_' && c != '-' &&
            c != '.' ) {
            fail( "That version has an unusable name." );
            return false;
            }
        }
    // clear out anything left from last time first
    startCleaning( SYNC_INCOMING_DIR, SYNC_DOWNLOADING );
    return true;
    }



static long getFileSize( const char *inPath ) {
    FILE *f = fopen( inPath, "rb" );

    if( f == NULL ) {
        return 0;
        }
    fseek( f, 0, SEEK_END );
    long size = ftell( f );
    fclose( f );
    return size;
    }



static void beginUnpack() {
    archiveSize = getFileSize( SYNC_ARCHIVE );
    archive = gzopen( SYNC_ARCHIVE, "rb" );

    if( archive == NULL ) {
        fail( "Could not open the download." );
        return;
        }
    numUnpacked = 0;
    state = SYNC_UNPACKING;
    status = "Unpacking " + planTag;
    }



static std::string readField( const char *inField, int inLength ) {
    int length = 0;

    while( length < inLength && inField[ length ] != '\0' ) {
        length++;
        }
    return std::string( inField, length );
    }



static long readOctal( const char *inField, int inLength ) {
    long value = 0;

    for( int i=0; i<inLength; i++ ) {
        if( inField[i] >= '0' && inField[i] <= '7' ) {
            value = value * 8 + ( inField[i] - '0' );
            }
        }
    return value;
    }



static char isHeaderValid( const char *inHeader ) {
    long sum = 0;

    for( int i=0; i<512; i++ ) {
        if( i >= 148 && i < 156 ) {
            sum += ' ';
            }
        else {
            sum += (unsigned char)inHeader[i];
            }
        }
    return sum == readOctal( inHeader + 148, 8 );
    }



// where an archive entry goes, "" if it isn't one we want
static std::string getUnpackPath( const std::string &inName ) {
    // the archive holds everything in one top folder
    size_t slash = inName.find( '/' );

    if( slash == std::string::npos ) {
        return "";
        }
    std::string path = inName.substr( slash + 1 );

    if( path.size() == 0 || path[0] == '/' ||
        path.find( ".." ) != std::string::npos ||
        path.find( '\\' ) != std::string::npos ||
        path.find( ':' ) != std::string::npos ) {
        return "";
        }
    size_t first = path.find( '/' );

    if( first == std::string::npos ) {
        return isManagedTopFile( path ) ? path : "";
        }
    if( ! isManagedDir( path.substr( 0, first ) ) ||
        path[ path.size() - 1 ] == '/' ) {
        return "";
        }
    return path;
    }



static std::string longName;


// true when the whole archive is done
static char unpackOne() {
    char header[512];

    if( gzread( archive, header, 512 ) != 512 ) {
        fail( "The download is incomplete or not an archive." );
        return false;
        }
    if( header[0] == '\0' ) {
        return true;
        }
    if( ! isHeaderValid( header ) ) {
        fail( "The download is not a .tar.gz archive." );
        return false;
        }
    std::string name = readField( header, 100 );
    std::string prefix = readField( header + 345, 155 );

    if( prefix.size() > 0 ) {
        name = prefix + "/" + name;
        }
    long size = readOctal( header + 124, 12 );
    char type = header[156];

    if( size < 0 || size > 100000000 ) {
        fail( "The archive has an oversized file." );
        return false;
        }

    std::string data;
    long left = ( size + 511 ) / 512 * 512;
    char buffer[16384];

    while( left > 0 ) {
        int want = left > (long)sizeof( buffer ) ? sizeof( buffer ) : left;

        if( gzread( archive, buffer, want ) != want ) {
            fail( "The download is incomplete." );
            return false;
            }
        data.append( buffer, want );
        left -= want;
        }
    data.resize( size );

    if( type == 'x' ) {
        // extended header, only the long path matters
        size_t at = data.find( " path=" );

        if( at != std::string::npos ) {
            size_t end = data.find( '\n', at );
            longName = data.substr( at + 6, end - at - 6 );
            }
        return false;
        }
    if( type == 'L' ) {
        longName = data.c_str();
        return false;
        }
    if( type != '0' && type != '\0' ) {
        longName.clear();
        return false;
        }
    if( longName.size() > 0 ) {
        name = longName;
        longName.clear();
        }
    std::string path = getUnpackPath( name );

    if( installDir.size() > 0 ) {
        // what only data makers use
        if( path.compare( 0, 10, "soundsRaw/" ) == 0 ||
            path.compare( 0, 8, "scripts/" ) == 0 ) {
            return false;
            }
        if( path == "dataVersionNumber.txt" ) {
            installVersion = data;
            return false;
            }
        }
    if( path.size() > 0 ) {
        std::string dir = installDir.size() > 0 ? installDir : SYNC_INCOMING_DIR;

        if( ! writeFile( dir + "/" + path, data ) ) {
            fail( "Could not write " + path + ", is the disk full?" );
            return false;
            }
        numUnpacked++;
        }
    return false;
    }



static void beginCompare( char inWithMirror ) {
    comparingMirror = inWithMirror;
    compare.start( inWithMirror ? SYNC_MIRROR_DIR : SYNC_INCOMING_DIR );
    state = SYNC_COMPARING;
    status = inWithMirror ? "Looking for your changes" :
        "Comparing with " + planTag;
    }



static char isGameData( const std::string &inRoot ) {
    return isDirectory( inRoot + "/objects" ) &&
        pathExists( inRoot + "/dataVersionNumber.txt" );
    }



char syncStartFromMirror() {
    if( ( state != SYNC_IDLE && state != SYNC_VERSIONS_READY &&
          state != SYNC_PLAN_READY && state != SYNC_FAILED ) ||
        dataReplaced ) {
        return false;
        }
    int source;
    std::string tag;

    // a missing or broken copy would take our data with it
    if( ! syncGetMirrorInfo( &source, &tag ) ||
        ! isGameData( SYNC_MIRROR_DIR ) ) {
        fail( "There is no usable saved copy, download one." );
        return false;
        }
    stopDates();
    planSource = source;
    planTag = tag;
    planYours = -1;
    fromMirror = true;

    beginCompare( true );
    status = "Comparing with the saved " + planTag;
    return true;
    }



static void finishInstall() {
    if( ! isDirectory( installDir + "/objects" ) || installVersion.size() == 0 ) {
        fail( "That archive doesn't look like game data." );
        return;
        }
    if( planSource == SYNC_SOURCE_AHAP && ! pathExists( installDir + "/isAHAP.txt" ) ) {
        writeFile( installDir + "/isAHAP.txt", "1" );
        }
    if( ! writeFile( installDir + "/dataVersionNumber.txt", installVersion ) ) {
        fail( "Could not finish, is the disk full?" );
        return;
        }
    installDir.clear();
    state = SYNC_DONE;
    status = "Installed " + planTag;
    }



static void finishUnpack() {
    gzclose( archive );
    archive = NULL;
    remove( SYNC_ARCHIVE );

    if( installDir.size() > 0 ) {
        finishInstall();
        return;
        }

    std::string incoming = SYNC_INCOMING_DIR;

    if( ! isGameData( incoming ) ) {
        fail( "That archive doesn't look like game data." );
        return;
        }
    planYours = -1;

    int source;
    std::string tag;

    beginCompare( syncGetMirrorInfo( &source, &tag ) );
    }



static void finishCompare() {
    if( comparingMirror ) {
        planYours = 0;

        for( size_t i=0; i<compare.mDiffs.size(); i++ ) {
            const std::string &path = compare.mDiffs[i].path;

            // ID counters aren't something anyone edits
            if( path.find( "/next" ) == std::string::npos ) {
                planYours++;
                }
            }
        if( ! fromMirror ) {
            beginCompare( false );
            return;
            }
        // the mirror is also what we are replacing with
        if( compare.mDiffs.size() == 0 ) {
            state = versions.size() > 0 ? SYNC_VERSIONS_READY : SYNC_IDLE;
            status = "Your data already matches the saved " + planTag + ".";
            return;
            }
        }
    plan = compare.mDiffs;
    planUpdated = 0;
    planAdded = 0;
    planRemoved = 0;

    for( size_t i=0; i<plan.size(); i++ ) {
        if( plan[i].status == DIFF_MODIFIED ) {
            planUpdated++;
            }
        else if( plan[i].status == DIFF_REMOVED ) {
            planAdded++;
            }
        else {
            planRemoved++;
            }
        }
    state = SYNC_PLAN_READY;
    status = "Ready to replace your data with " + planTag;
    }



void syncRecheckPlan() {
    if( state != SYNC_PLAN_READY ) {
        return;
        }
    planYours = -1;

    int source;
    std::string tag;

    beginCompare( syncGetMirrorInfo( &source, &tag ) );
    }



char syncStartReplace() {
    if( state != SYNC_PLAN_READY ) {
        return false;
        }
    char *name = autoSprintf( "%s/backups/%ld", SYNC_DIR, (long)time( NULL ) );
    backupDir = name;
    delete [] name;

    makeParentDirs( backupDir + "/changes.txt" );

    if( ! isDirectory( backupDir ) ) {
        fail( "Could not make a backup folder, nothing was changed." );
        return false;
        }
    planNext = 0;
    backupList.clear();
    dataReplaced = true;
    state = SYNC_REPLACING;
    status = "Replacing data";
    return true;
    }



static void replaceFailed( const std::string &inPath ) {
    writeFile( backupDir + "/changes.txt", backupList );
    fail( "Could not replace " + inPath + ".  The data is only partly "
          "updated, replaced files are in " + backupDir );
    }



// false on failure
static char replaceOne( const DataDiff &inDiff ) {
    const std::string &path = inDiff.path;
    std::string from = std::string( fromMirror ? SYNC_MIRROR_DIR :
                                    SYNC_INCOMING_DIR ) + "/" + path;

    if( inDiff.status != DIFF_REMOVED ) {
        // nothing is overwritten or deleted without a copy
        if( ! copyFile( path, backupDir + "/" + path ) ) {
            replaceFailed( path );
            return false;
            }
        }
    if( inDiff.status == DIFF_ADDED ) {
        if( remove( path.c_str() ) != 0 ) {
            replaceFailed( path );
            return false;
            }
        backupList += "removed " + path + "\n";
        }
    else {
        if( ! copyFile( from, path ) ) {
            replaceFailed( path );
            return false;
            }
        backupList += ( inDiff.status == DIFF_MODIFIED ?
                        "replaced " : "added " ) + path + "\n";
        }
    return true;
    }



static void removeCaches() {
    std::vector<std::string> names = listNames( "." );

    for( size_t i=0; i<names.size(); i++ ) {
        if( ! isDirectory( names[i] ) || ! isManagedDir( names[i] ) ) {
            continue;
            }
        std::vector<std::string> files = listNames( names[i] );

        for( size_t f=0; f<files.size(); f++ ) {
            if( hasEnding( files[f], ".fcz" ) ) {
                remove( ( names[i] + "/" + files[f] ).c_str() );
                }
            }
        }

    // these are kept by sound ID, or built from the ground files
    char groundChanged = false;

    for( size_t i=0; i<plan.size(); i++ ) {
        const std::string &path = plan[i].path;

        if( path.compare( 0, 7, "sounds/" ) == 0 ) {
            remove( ( "reverbCache/" + path.substr( 7 ) ).c_str() );
            }
        if( path.compare( 0, 7, "ground/" ) == 0 ) {
            groundChanged = true;
            }
        }
    if( groundChanged ) {
        std::vector<std::string> files = listNames( "groundTileCache" );

        for( size_t f=0; f<files.size(); f++ ) {
            remove( ( "groundTileCache/" + files[f] ).c_str() );
            }
        }
    }



static void finishReplace() {
    removeCaches();
    writeFile( backupDir + "/changes.txt", backupList );

    if( fromMirror ) {
        // the mirror and its info stay as they are
        state = SYNC_DONE;
        status = "Done.";
        return;
        }

    remove( SYNC_INFO );

    if( isDirectory( SYNC_MIRROR_DIR ) &&
        rename( SYNC_MIRROR_DIR, SYNC_OLD_DIR ) != 0 ) {
        fail( "Data replaced, but the old mirror couldn't be moved." );
        return;
        }
    if( rename( SYNC_INCOMING_DIR, SYNC_MIRROR_DIR ) != 0 ) {
        fail( "Data replaced, but the new mirror couldn't be moved." );
        return;
        }
    char *info = autoSprintf( "source=%d\ntag=%s\n", planSource,
                              planTag.c_str() );
    writeFile( SYNC_INFO, info );
    delete [] info;

    startCleaning( SYNC_OLD_DIR, SYNC_DONE );
    }



void syncCancel() {
    if( state == SYNC_REPLACING ||
        ( state == SYNC_CLEANING && afterCleaning == SYNC_DONE ) ||
        state == SYNC_DONE ) {
        return;
        }
    downloadCancel();
    datesFetching = false;
    installDir.clear();

    if( archive != NULL ) {
        gzclose( archive );
        archive = NULL;
        }
    remove( SYNC_ARCHIVE );
    state = versions.size() > 0 ? SYNC_VERSIONS_READY : SYNC_IDLE;
    status = "";
    }



int syncStep() {
    double startTime = game_getCurrentTime();

    if( state == SYNC_FETCHING || state == SYNC_DOWNLOADING ) {
        int code;
        int result = downloadPoll( &code );

        if( result == DOWNLOAD_FAILED ) {
            fail( downloadErrorText( code ) );
            }
        else if( result == DOWNLOAD_DONE ) {
            if( state == SYNC_DOWNLOADING ) {
                beginUnpack();
                }
            else {
                readVersionList();

                if( versions.size() == 0 ) {
                    fail( "No versions found at that address." );
                    }
                else {
                    state = SYNC_VERSIONS_READY;
                    status = "";

                    if( installDir.size() > 0 ) {
                        syncStartDownload( 0 );
                        }
                    }
                }
            }
        }
    else if( state == SYNC_UNPACKING ) {
        while( state == SYNC_UNPACKING &&
               game_getCurrentTime() - startTime < STEP_TIME ) {
            if( unpackOne() ) {
                finishUnpack();
                }
            }
        }
    else if( state == SYNC_COMPARING ) {
        if( compare.step() ) {
            finishCompare();
            }
        }
    else if( state == SYNC_REPLACING ) {
        while( planNext < plan.size() ) {
            if( ! replaceOne( plan[ planNext ] ) ) {
                return state;
                }
            planNext++;

            if( game_getCurrentTime() - startTime > STEP_TIME ) {
                return state;
                }
            }
        finishReplace();
        }
    else if( state == SYNC_CLEANING ) {
        size_t total = cleanFiles.size() + cleanDirs.size();

        while( cleanNext < total ) {
            if( cleanNext < cleanFiles.size() ) {
                remove( cleanFiles[ cleanNext ].c_str() );
                }
            else {
                // listed deepest first
                File dir( NULL,
                          cleanDirs[ cleanNext - cleanFiles.size() ].c_str() );
                dir.remove();
                }
            cleanNext++;

            if( game_getCurrentTime() - startTime > STEP_TIME ) {
                return state;
                }
            }
        if( afterCleaning == SYNC_DOWNLOADING ) {
            beginDownload();
            }
        else {
            state = afterCleaning;
            status = "Done.";
            }
        }
    return state;
    }



int syncGetState() {
    return state;
    }



char syncStartInstall( int inSource, const char *inDir ) {
    if( ! syncStartFetchVersions( inSource ) ) {
        return false;
        }
    installDir = inDir;
    installVersion.clear();
    status = "Finding the newest version";
    return true;
    }



char syncStartRemove( const char *inDir ) {
    if( state == SYNC_REPLACING || state == SYNC_CLEANING || dataReplaced ) {
        return false;
        }
    syncCancel();
    std::string dir = inDir;
    // first, so a removal cut short reads as not downloaded
    remove( ( dir + "/dataVersionNumber.txt" ).c_str() );

    static const char *data[] = {
        "animations", "categories", "contentSettings", "faces", "ground",
        "groundTileCache", "music", "objects", "overlays", "reverbCache",
        "scenes", "sounds", "sprites", "transitions", "tutorialMaps",
        "isAHAP.txt" };
    cleanFiles.clear();
    cleanDirs.clear();
    cleanNext = 0;
    afterCleaning = SYNC_DONE;
    for( const char *name : data ) {
        std::string path = dir + "/" + name;
        if( isDirectory( path ) ) {
            listTree( "", path, &cleanFiles, &cleanDirs, true );
            cleanDirs.push_back( path );
            }
        else if( pathExists( path ) ) {
            cleanFiles.push_back( path );
            }
        }
    state = SYNC_CLEANING;
    status = "Removing the game data";
    return true;
    }



long syncGetDownloadedBytes() {
    return state == SYNC_DOWNLOADING ? getFileSize( SYNC_ARCHIVE ) : 0;
    }



float syncGetProgress() {
    if( state == SYNC_UNPACKING && archiveSize > 0 ) {
        return (float)gzoffset( archive ) / archiveSize;
        }
    if( state == SYNC_COMPARING ) {
        return compare.getProgress();
        }
    if( state == SYNC_REPLACING && plan.size() > 0 ) {
        return (float)planNext / plan.size();
        }
    return -1;
    }



std::string syncGetStatus() {
    if( state == SYNC_DOWNLOADING ) {
        char *text = autoSprintf( "%s   %.1f MB", status.c_str(),
                                  getFileSize( SYNC_ARCHIVE ) / 1048576.0 );
        std::string result = text;
        delete [] text;
        return result;
        }
    return status;
    }



int syncGetPlanUpdated() {
    return planUpdated;
    }

int syncGetPlanAdded() {
    return planAdded;
    }

int syncGetPlanRemoved() {
    return planRemoved;
    }

int syncGetPlanYours() {
    return planYours;
    }

int syncGetPlanSource() {
    return planSource;
    }

std::string syncGetPlanTag() {
    return planTag;
    }

std::string syncGetBackupDir() {
    return backupDir;
    }

char syncWasDataReplaced() {
    return dataReplaced;
    }
