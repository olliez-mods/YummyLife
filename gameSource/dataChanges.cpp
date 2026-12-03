#include "dataChanges.h"

#include <map>
#include <set>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "minorGems/io/file/File.h"
#include "minorGems/util/stringUtils.h"

#include "dataSync.h"
#include "exporter.h"
#include "importer.h"
#include "objectBank.h"


static DataCompare compare;
static char comparing = false;
static char ready = false;

static std::vector<DataChange> changes;
static int numNewSprites = 0;
static int numNewSounds = 0;

// single lines ticked into the export, and lines kept out although a picked
// object would bring them
static std::map<std::string, DataChange> loose;
static std::set<std::string> excluded;
// mirror they were ticked against
static std::string selectionTag;





static std::string getLine( const std::string &inText, int inIndex ) {
    size_t start = 0;

    for( int i=0; i<inIndex; i++ ) {
        start = inText.find( '\n', start );

        if( start == std::string::npos ) {
            return "";
            }
        start++;
        }
    size_t end = inText.find( '\n', start );

    if( end == std::string::npos ) {
        end = inText.size();
        }
    std::string line = inText.substr( start, end - start );

    if( line.size() > 0 && line[ line.size() - 1 ] == '\r' ) {
        line.erase( line.size() - 1 );
        }
    return line;
    }



static std::string intString( int inValue ) {
    char *text = autoSprintf( "%d", inValue );
    std::string result = text;
    delete [] text;
    return result;
    }



// from the data here, else from the mirror
static std::string getObjectName( int inID, char inMirrorFirst = false ) {
    std::string file = "objects/" + intString( inID ) + ".txt";
    std::string mirror = std::string( SYNC_MIRROR_DIR ) + "/" + file;

    std::string data;

    if( syncReadFile( inMirrorFirst ? mirror : file, &data ) ||
        syncReadFile( inMirrorFirst ? file : mirror, &data ) ) {
        return getLine( data, 1 );
        }
    return intString( inID );
    }



static std::string getSlotName( int inID, int inSlot, int inNewTarget,
                                char inMirrorFirst ) {
    if( inID <= 0 ) {
        return importGetTransSlotWord( inID, inSlot, inNewTarget );
        }
    std::string name = getObjectName( inID, inMirrorFirst );

    if( name.size() > 18 ) {
        name = name.substr( 0, 16 ) + "..";
        }
    return name;
    }



static std::string describeTransition( const std::string &inName,
                                       int inStatus ) {
    char removed = ( inStatus == DIFF_REMOVED );

    std::string path = "transitions/" + inName + ".txt";

    if( removed ) {
        path = std::string( SYNC_MIRROR_DIR ) + "/" + path;
        }
    std::string data;
    syncReadFile( path, &data );

    int actor = 0, target = 0, newActor = 0, newTarget = 0;
    sscanf( inName.c_str(), "%d_%d", &actor, &target );
    sscanf( data.c_str(), "%d %d", &newActor, &newTarget );

    return getSlotName( actor, 0, newTarget, removed ) + " + " +
        getSlotName( target, 1, newTarget, removed ) + " = " +
        getSlotName( newActor, 2, newTarget, removed ) + " + " +
        getSlotName( newTarget, 3, newTarget, removed );
    }



typedef struct CategoryFile {
        // "plain", "pattern" or "probSet"
        std::string type;
        std::vector<int> ids;
        std::vector<float> weights;
    } CategoryFile;



static CategoryFile readCategoryFile( const std::string &inPath ) {
    CategoryFile c;
    c.type = "plain";

    std::string data;
    syncReadFile( inPath, &data );

    char inList = false;

    for( int i=0; ; i++ ) {
        std::string line = getLine( data, i );

        if( line.size() == 0 ) {
            if( i > 3 ) {
                break;
                }
            continue;
            }
        int id = 0;
        float weight = 0;

        if( line.compare( 0, 11, "numObjects=" ) == 0 ) {
            inList = true;
            }
        else if( ! inList ) {
            if( line == "pattern" || line == "probSet" ) {
                c.type = line;
                }
            }
        else if( sscanf( line.c_str(), "%d %f", &id, &weight ) >= 1 &&
                 id > 0 ) {
            c.ids.push_back( id );
            c.weights.push_back( weight );
            }
        }
    return c;
    }



static char categoryHas( const CategoryFile &inFile, int inID ) {
    for( size_t i=0; i<inFile.ids.size(); i++ ) {
        if( inFile.ids[i] == inID ) {
            return true;
            }
        }
    return false;
    }



static std::string describeCategory( int inID, int inStatus ) {
    std::string file = "categories/" + intString( inID ) + ".txt";

    CategoryFile here = readCategoryFile( file );
    CategoryFile there =
        readCategoryFile( std::string( SYNC_MIRROR_DIR ) + "/" + file );

    int added = 0;
    int removed = 0;

    for( size_t i=0; i<here.ids.size(); i++ ) {
        if( ! categoryHas( there, here.ids[i] ) ) {
            added++;
            }
        }
    for( size_t i=0; i<there.ids.size(); i++ ) {
        if( ! categoryHas( here, there.ids[i] ) ) {
            removed++;
            }
        }
    if( inStatus == DIFF_ADDED ) {
        return intString( (int)here.ids.size() ) + " members";
        }
    if( inStatus == DIFF_REMOVED ) {
        return "had " + intString( (int)there.ids.size() ) + " members";
        }
    if( added == 0 && removed == 0 ) {
        return "settings or order changed";
        }
    return "+" + intString( added ) + " members, -" + intString( removed );
    }



static void addObjectChange( std::map<int, DataChange> *ioObjects, int inID,
                             int inStatus, const char *inDetail ) {
    if( ioObjects->count( inID ) > 0 ) {
        return;
        }
    DataChange c;
    c.kind = CHANGE_OBJECT;
    c.status = inStatus;
    c.id = inID;
    c.label = getObjectName( inID );
    c.detail = inDetail;
    c.carried = ( inStatus != DIFF_REMOVED );

    ( *ioObjects )[ inID ] = c;
    }



static char soundUses( SoundUsage *inUsage, const std::set<int> &inIDs ) {
    for( int i=0; i<inUsage->numSubSounds; i++ ) {
        if( inIDs.count( inUsage->ids[i] ) > 0 ) {
            return true;
            }
        }
    return false;
    }



static void buildList() {
    changes.clear();
    numNewSprites = 0;
    numNewSounds = 0;

    std::map<int, DataChange> objects;
    std::vector<DataChange> transitions;
    std::vector<DataChange> categories;
    std::map<std::string, int> others;

    std::set<int> changedSprites;
    std::set<int> changedSounds;
    std::vector< std::pair<int, std::string> > animChanges;

    for( size_t i=0; i<compare.mDiffs.size(); i++ ) {
        const std::string &path = compare.mDiffs[i].path;
        int status = compare.mDiffs[i].status;

        size_t slash = path.find( '/' );

        if( slash == std::string::npos ) {
            continue;
            }
        std::string dir = path.substr( 0, slash );
        std::string file = path.substr( slash + 1 );

        // ID counters
        if( file.compare( 0, 4, "next" ) == 0 ) {
            continue;
            }
        int id = 0;
        int length = 0;
        char isText = ( file.size() > 4 &&
                        file.compare( file.size() - 4, 4, ".txt" ) == 0 );

        char numbered = ( sscanf( file.c_str(), "%d%n", &id, &length ) == 1 );

        if( dir == "objects" && numbered && isText &&
            length == (int)file.size() - 4 ) {
            addObjectChange( &objects, id, status, "" );
            }
        else if( dir == "animations" && numbered && isText &&
                 length + 5 < (int)file.size() && file[ length ] == '_' ) {
            std::string slot =
                file.substr( length + 1, file.size() - length - 5 );
            animChanges.push_back( std::make_pair( id, slot ) );
            }
        else if( dir == "transitions" && isText ) {
            DataChange c;
            c.kind = CHANGE_TRANSITION;
            c.status = status;
            c.id = 0;
            c.name = file.substr( 0, file.size() - 4 );
            c.label = describeTransition( c.name, status );
            c.detail = c.name;
            c.carried = true;
            transitions.push_back( c );
            }
        else if( dir == "categories" && numbered && isText &&
                 length == (int)file.size() - 4 ) {
            DataChange c;
            c.kind = CHANGE_CATEGORY;
            c.status = status;
            c.id = id;
            c.label = getObjectName( id );
            c.detail = describeCategory( id, status );
            c.carried = true;
            categories.push_back( c );
            }
        else if( dir == "sprites" && numbered ) {
            if( status == DIFF_MODIFIED ) {
                changedSprites.insert( id );
                }
            else if( status == DIFF_ADDED && isText ) {
                numNewSprites++;
                }
            }
        else if( dir == "sounds" && numbered ) {
            if( status == DIFF_MODIFIED && ! isText ) {
                changedSounds.insert( id );
                }
            else if( status == DIFF_ADDED && ! isText ) {
                numNewSounds++;
                }
            }
        else if( dir != "soundsRaw" ) {
            others[ dir ]++;
            }
        }

    // an edited sprite or sound changes every object that uses it
    if( changedSprites.size() > 0 || changedSounds.size() > 0 ) {
        int max = getMaxObjectID();

        for( int id=1; id<=max; id++ ) {
            ObjectRecord *o = getObject( id, true );

            if( o == NULL || o->isUseDummy || o->isVariableDummy ) {
                continue;
                }
            for( int s=0; s<o->numSprites; s++ ) {
                if( changedSprites.count( o->sprites[s] ) > 0 ) {
                    addObjectChange( &objects, id, DIFF_MODIFIED,
                                     "sprite edited" );
                    break;
                    }
                }
            if( soundUses( &( o->creationSound ), changedSounds ) ||
                soundUses( &( o->usingSound ), changedSounds ) ||
                soundUses( &( o->eatingSound ), changedSounds ) ||
                soundUses( &( o->decaySound ), changedSounds ) ) {
                addObjectChange( &objects, id, DIFF_MODIFIED,
                                 "sound edited" );
                }
            }
        }

    for( size_t i=0; i<animChanges.size(); i++ ) {
        int id = animChanges[i].first;

        std::string data;

        // animations of a deleted object go with it
        if( ! syncReadFile( "objects/" + intString( id ) + ".txt", &data ) ) {
            continue;
            }
        addObjectChange( &objects, id, DIFF_MODIFIED, "animation changed" );
        }

    for( std::map<int, DataChange>::iterator it = objects.begin();
         it != objects.end(); it++ ) {
        changes.push_back( it->second );
        }
    changes.insert( changes.end(), transitions.begin(), transitions.end() );
    changes.insert( changes.end(), categories.begin(), categories.end() );

    for( std::map<std::string, int>::iterator it = others.begin();
         it != others.end(); it++ ) {
        DataChange c;
        c.kind = CHANGE_OTHER;
        c.status = DIFF_MODIFIED;
        c.id = 0;
        c.label = it->first + " folder";
        c.detail = intString( it->second ) + " files differ";
        c.carried = false;
        changes.push_back( c );
        }
    }



// the members a category block would carry
static std::vector<int> getAddedMembers( const CategoryFile &inHere,
                                         const CategoryFile &inThere,
                                         const std::set<int> &inPicked ) {
    std::vector<int> listed;

    for( size_t i=0; i<inHere.ids.size(); i++ ) {
        if( inPicked.count( inHere.ids[i] ) > 0 ||
            ! categoryHas( inThere, inHere.ids[i] ) ) {
            listed.push_back( (int)i );
            }
        }
    return listed;
    }



static std::string getKey( const DataChange &inChange ) {
    return intString( inChange.kind ) + ":" + intString( inChange.id ) +
        ":" + inChange.name;
    }



static std::string transKey( const std::string &inName ) {
    return intString( CHANGE_TRANSITION ) + ":0:" + inName;
    }



static std::string categoryKey( int inID ) {
    return intString( CHANGE_CATEGORY ) + ":" + intString( inID ) + ":";
    }



static char hasMirrorData() {
    int source;
    std::string tag;

    return syncGetMirrorInfo( &source, &tag );
    }



static std::string mirrorPath( const std::string &inPath ) {
    return std::string( SYNC_MIRROR_DIR ) + "/" + inPath;
    }



static char fileExists( const std::string &inPath ) {
    std::string text;
    return syncReadFile( inPath, &text );
    }



static char isSameAsMirror( const std::string &inPath ) {
    std::string here, there;

    return syncReadFile( inPath, &here ) &&
        syncReadFile( mirrorPath( inPath ), &there ) &&
        syncCleanText( here ) == syncCleanText( there );
    }



// an object the person made since the last sync
static char isNewObject( int inID ) {
    std::string file = "objects/" + intString( inID ) + ".txt";

    return inID > 0 && getObject( inID, true ) != NULL &&
        ! fileExists( mirrorPath( file ) );
    }



// actor, target and the two results, from a transition file
static void readTransIDs( const std::string &inDir, const std::string &inName,
                          int outIDs[4] ) {
    for( int k=0; k<4; k++ ) {
        outIDs[k] = 0;
        }
    sscanf( inName.c_str(), "%d_%d", &( outIDs[0] ), &( outIDs[1] ) );

    std::string data;

    if( syncReadFile( inDir + "transitions/" + inName + ".txt", &data ) ) {
        sscanf( data.c_str(), "%d %d", &( outIDs[2] ), &( outIDs[3] ) );
        }
    }



static char involvesAny( const int inIDs[4], const std::set<int> &inSet ) {
    for( int k=0; k<4; k++ ) {
        if( inIDs[k] > 0 && inSet.count( inIDs[k] ) > 0 ) {
            return true;
            }
        }
    return false;
    }



static std::set<std::string> listFileNames( const std::string &inDir ) {
    std::set<std::string> names;

    File dir( NULL, inDir.c_str() );

    if( ! dir.exists() || ! dir.isDirectory() ) {
        // mirror folders are below another one
        return names;
        }
    int num = 0;
    File **files = dir.getChildFiles( &num );

    for( int i=0; i<num; i++ ) {
        char *name = files[i]->getFileName();
        names.insert( name );
        delete [] name;
        delete files[i];
        }
    delete [] files;

    return names;
    }



// files in a mirror folder that we no longer have
static std::vector<std::string> listMissing( const std::string &inDir ) {
    File mirror( NULL, SYNC_MIRROR_DIR );
    File *sub = mirror.getChildFile( inDir.c_str() );

    std::vector<std::string> missing;

    if( sub->exists() && sub->isDirectory() ) {
        std::set<std::string> here = listFileNames( inDir );

        int num = 0;
        File **files = sub->getChildFiles( &num );

        for( int i=0; i<num; i++ ) {
            char *name = files[i]->getFileName();

            if( here.count( name ) == 0 ) {
                missing.push_back( name );
                }
            delete [] name;
            delete files[i];
            }
        delete [] files;
        }
    delete sub;

    return missing;
    }



static std::set<int> getPickedIDs( char inReplaceOnly = false ) {
    SimpleVector<int> *list = getCurrentExportList();

    std::set<int> picked;

    for( int i=0; i<list->size(); i++ ) {
        int id = list->getElementDirect( i );

        if( ! inReplaceOnly || isExportObjectReplace( id ) ) {
            picked.insert( id );
            }
        }
    return picked;
    }



// what the current selection amounts to, for showing the lines
static char stateDirty = true;

static std::set<std::string> wiringTrans;
static std::set<int> wiringCategories;
static std::set<int> replacePicked;
static std::set<int> neededObjects;
static std::set<int> neededCategories;



static void updateState() {
    if( ! stateDirty ) {
        return;
        }
    stateDirty = false;

    std::vector<std::string> names;
    getExportWiring( &names, &wiringCategories );

    wiringTrans.clear();
    wiringTrans.insert( names.begin(), names.end() );

    replacePicked = getPickedIDs( true );

    neededObjects.clear();
    neededCategories.clear();

    if( ! hasMirrorData() ) {
        return;
        }
    std::set<int> used;

    SimpleVector<int> *refs = getExportReferenceObjects();

    for( int i=0; i<refs->size(); i++ ) {
        used.insert( refs->getElementDirect( i ) );
        }

    for( std::map<std::string, DataChange>::iterator it = loose.begin();
         it != loose.end(); it++ ) {
        const DataChange &c = it->second;

        if( c.status == DIFF_REMOVED ) {
            continue;
            }
        if( c.kind == CHANGE_TRANSITION ) {
            int ids[4];
            readTransIDs( "", c.name, ids );

            for( int k=0; k<4; k++ ) {
                if( ids[k] <= 0 ) {
                    continue;
                    }
                used.insert( ids[k] );

                std::string file = "categories/" + intString( ids[k] ) +
                    ".txt";

                if( fileExists( file ) && ! fileExists( mirrorPath( file ) ) ) {
                    neededCategories.insert( ids[k] );
                    }
                }
            }
        else if( c.kind == CHANGE_CATEGORY ) {
            CategoryFile here = readCategoryFile(
                "categories/" + intString( c.id ) + ".txt" );

            used.insert( c.id );
            used.insert( here.ids.begin(), here.ids.end() );
            }
        }

    std::set<int> picked = getPickedIDs();

    for( std::set<int>::iterator it = used.begin(); it != used.end(); it++ ) {
        if( picked.count( *it ) == 0 && isNewObject( *it ) ) {
            neededObjects.insert( *it );
            }
        }
    }



void changesRefreshState() {
    refreshExportExtras();
    stateDirty = true;
    }



// true if a picked object brings this line along
static char comesWithPicks( const DataChange &inChange ) {
    if( inChange.kind == CHANGE_TRANSITION ) {
        if( inChange.status != DIFF_REMOVED ) {
            return wiringTrans.count( inChange.name ) > 0;
            }
        int ids[4];
        readTransIDs( mirrorPath( "" ), inChange.name, ids );

        return involvesAny( ids, replacePicked );
        }
    if( inChange.kind == CHANGE_CATEGORY ) {
        return wiringCategories.count( inChange.id ) > 0;
        }
    return false;
    }



// filled for the removed lines once, reading them every frame is slow
static std::map<std::string, char> removedWithPicks;
static char removedDirty = true;



int changesGetState( int inIndex ) {
    if( ! ready || inIndex < 0 || inIndex >= (int)changes.size() ) {
        return LINE_OUT;
        }
    if( stateDirty ) {
        removedDirty = true;
        }
    updateState();

    if( removedDirty ) {
        removedDirty = false;
        removedWithPicks.clear();
        }
    const DataChange &c = changes[ inIndex ];

    if( ! c.carried ) {
        return LINE_OUT;
        }
    if( c.kind == CHANGE_OBJECT ) {
        if( doesExportContain( c.id ) ) {
            return LINE_IN;
            }
        return neededObjects.count( c.id ) > 0 ? LINE_NEEDED : LINE_OUT;
        }
    std::string key = getKey( c );

    if( excluded.count( key ) > 0 ) {
        return LINE_OUT;
        }
    if( loose.count( key ) > 0 ) {
        return LINE_IN;
        }
    char with;

    if( c.kind == CHANGE_TRANSITION && c.status == DIFF_REMOVED ) {
        std::map<std::string, char>::iterator it =
            removedWithPicks.find( key );

        if( it == removedWithPicks.end() ) {
            with = comesWithPicks( c );
            removedWithPicks[ key ] = with;
            }
        else {
            with = it->second;
            }
        }
    else {
        with = comesWithPicks( c );
        }
    if( with ) {
        return LINE_IN;
        }
    if( c.kind == CHANGE_CATEGORY && neededCategories.count( c.id ) > 0 ) {
        return LINE_NEEDED;
        }
    return LINE_OUT;
    }



static void putIn( const DataChange &inChange ) {
    if( inChange.kind == CHANGE_OBJECT ) {
        addExportObject( inChange.id );
        }
    else {
        excluded.erase( getKey( inChange ) );

        updateState();

        if( ! comesWithPicks( inChange ) ) {
            loose[ getKey( inChange ) ] = inChange;
            }
        }
    stateDirty = true;
    }



static void takeOut( const DataChange &inChange ) {
    if( inChange.kind == CHANGE_OBJECT ) {
        removeExportObject( inChange.id );
        }
    else {
        std::string key = getKey( inChange );
        loose.erase( key );

        stateDirty = true;
        updateState();

        if( comesWithPicks( inChange ) ) {
            // a picked object would bring it back
            excluded.insert( key );
            }
        }
    stateDirty = true;
    }



void changesToggle( int inIndex, std::string *outNote ) {
    *outNote = "";

    if( ! ready || inIndex < 0 || inIndex >= (int)changes.size() ||
        ! changes[ inIndex ].carried ) {
        return;
        }
    if( changesGetState( inIndex ) == LINE_IN ) {
        takeOut( changes[ inIndex ] );

        if( changesGetState( inIndex ) == LINE_NEEDED ) {
            *outNote = "Still comes along, something in the export needs it.";
            }
        }
    else {
        putIn( changes[ inIndex ] );
        }
    }



void changesSetAll( char inIncluded ) {
    if( ! ready ) {
        return;
        }
    // objects come first in the list, so their wiring is known after
    for( size_t i=0; i<changes.size(); i++ ) {
        const DataChange &c = changes[i];

        if( ! c.carried ) {
            continue;
            }
        if( inIncluded ) {
            putIn( c );
            }
        else if( c.kind == CHANGE_OBJECT ) {
            removeExportObject( c.id );
            }
        }
    if( ! inIncluded ) {
        loose.clear();
        excluded.clear();

        for( size_t i=0; i<changes.size(); i++ ) {
            // objects picked without being changed can still bring lines
            if( changes[i].carried && changes[i].kind != CHANGE_OBJECT ) {
                stateDirty = true;
                updateState();

                if( comesWithPicks( changes[i] ) ) {
                    excluded.insert( getKey( changes[i] ) );
                    }
                }
            }
        }
    stateDirty = true;
    }



int changesGetNumInExport() {
    int num = 0;

    for( size_t i=0; i<changes.size(); i++ ) {
        if( changesGetState( (int)i ) != LINE_OUT ) {
            num++;
            }
        }
    return num;
    }



void changesGetAlong( std::vector<int> *outIndices ) {
    outIndices->clear();

    for( size_t i=0; i<changes.size(); i++ ) {
        const DataChange &c = changes[i];
        int state = changesGetState( (int)i );

        if( state == LINE_OUT ||
            ( c.kind == CHANGE_OBJECT && state == LINE_IN ) ||
            ( c.kind != CHANGE_OBJECT && loose.count( getKey( c ) ) > 0 ) ) {
            continue;
            }
        outIndices->push_back( (int)i );
        }
    }



int changesGetNumLoose() {
    return (int)loose.size();
    }



const DataChange *changesGetLoose( int inIndex ) {
    for( std::map<std::string, DataChange>::iterator it = loose.begin();
         it != loose.end(); it++ ) {
        if( inIndex-- == 0 ) {
            return &( it->second );
            }
        }
    return NULL;
    }



void changesRemoveLoose( int inIndex ) {
    const DataChange *c = changesGetLoose( inIndex );

    if( c != NULL ) {
        loose.erase( getKey( *c ) );
        stateDirty = true;
        }
    }



void changesClearSelection() {
    loose.clear();
    excluded.clear();
    stateDirty = true;
    }



char changesStart() {
    int source;
    std::string tag;

    changes.clear();
    ready = false;
    comparing = false;

    if( ! syncGetMirrorInfo( &source, &tag ) ) {
        return false;
        }
    if( tag != selectionTag ) {
        changesClearSelection();
        selectionTag = tag;
        }
    compare.start( SYNC_MIRROR_DIR );
    comparing = true;
    return true;
    }



char changesStep() {
    if( comparing && compare.step() ) {
        comparing = false;
        buildList();
        ready = true;
        changesRefreshState();
        }
    return ready;
    }



char changesAreReady() {
    return ready;
    }



float changesGetProgress() {
    return compare.getProgress();
    }



const std::vector<DataChange> &changesGet() {
    return changes;
    }



int changesGetNumNewSprites() {
    return numNewSprites;
    }



int changesGetNumNewSounds() {
    return numNewSounds;
    }



static std::string categoryBody( const CategoryFile &inFile,
                                 const std::vector<int> &inIndexes,
                                 const std::set<int> &inAsMirror ) {
    std::string body = "type=" + inFile.type + "\n";

    for( size_t i=0; i<inIndexes.size(); i++ ) {
        int id = inFile.ids[ inIndexes[i] ];

        char *line = autoSprintf(
            "%d %f %s\n", id, inFile.weights[ inIndexes[i] ],
            getObjectName( id, inAsMirror.count( id ) > 0 ).c_str() );
        body += line;
        delete [] line;
        }
    return body;
    }



static std::string memberRemovalLine( int inParent, int inMember ) {
    return "removeMember=" + intString( inParent ) + "\t" +
        intString( inMember ) + "\t" + getObjectName( inParent, true ) +
        "\t" + getObjectName( inMember, true );
    }



typedef struct ExportCounts {
        int edited;
        int untouched;
        int removed;
        int brought;
    } ExportCounts;



// turns the picked objects and loose lines into the contents of a bundle
static void buildPlan( ExportChanges *outPlan, ExportCounts *outCounts ) {
    char mirror = hasMirrorData();

    refreshExportExtras();

    std::set<int> picked = getPickedIDs();
    std::set<int> pickedReplace = getPickedIDs( true );

    for( std::set<int>::iterator it = picked.begin(); it != picked.end();
         it++ ) {
        if( pickedReplace.count( *it ) > 0 ) {
            outPlan->replaceIDs.insert( *it );
            }
        else {
            outPlan->newIDs.insert( *it );
            }
        }

    std::vector<std::string> wired;
    std::set<int> categoryIDs;
    getExportWiring( &wired, &categoryIDs );

    std::set<std::string> names;
    std::set<std::string> removals;

    for( size_t i=0; i<wired.size(); i++ ) {
        if( excluded.count( transKey( wired[i] ) ) == 0 ) {
            names.insert( wired[i] );
            }
        }
    for( std::map<std::string, DataChange>::iterator it = loose.begin();
         it != loose.end(); it++ ) {
        const DataChange &c = it->second;

        if( c.kind == CHANGE_TRANSITION ) {
            // the file says whether it is there now
            if( fileExists( "transitions/" + c.name + ".txt" ) ) {
                names.insert( c.name );
                }
            else if( mirror ) {
                removals.insert( c.name );
                }
            }
        else if( c.kind == CHANGE_CATEGORY ) {
            categoryIDs.insert( c.id );
            }
        }

    // wiring of replaced objects that was deleted since the sync
    if( mirror && pickedReplace.size() > 0 ) {
        std::vector<std::string> gone = listMissing( "transitions" );

        for( size_t i=0; i<gone.size(); i++ ) {
            if( gone[i].size() <= 4 ||
                gone[i].compare( gone[i].size() - 4, 4, ".txt" ) != 0 ) {
                continue;
                }
            std::string name = gone[i].substr( 0, gone[i].size() - 4 );

            int ids[4];
            readTransIDs( mirrorPath( "" ), name, ids );

            if( involvesAny( ids, pickedReplace ) &&
                excluded.count( transKey( name ) ) == 0 ) {
                removals.insert( name );
                }
            }
        }

    std::set<int> used;

    for( std::set<std::string>::iterator it = names.begin(); it != names.end();
         it++ ) {
        outPlan->transNames.push_back( *it );

        if( mirror && isSameAsMirror( "transitions/" + *it + ".txt" ) ) {
            outPlan->metaLines.push_back( "contextTrans=" + *it );
            outCounts->untouched++;
            }
        else {
            outCounts->edited++;
            }
        int ids[4];
        readTransIDs( "", *it, ids );

        for( int k=0; k<4; k++ ) {
            if( ids[k] <= 0 ) {
                continue;
                }
            used.insert( ids[k] );

            std::string file = "categories/" + intString( ids[k] ) + ".txt";

            if( mirror && fileExists( file ) &&
                ! fileExists( mirrorPath( file ) ) ) {
                categoryIDs.insert( ids[k] );
                }
            }
        }

    for( std::set<std::string>::iterator it = removals.begin();
         it != removals.end(); it++ ) {
        int actor = 0, target = 0;
        sscanf( it->c_str(), "%d_%d", &actor, &target );

        outPlan->metaLines.push_back(
            "removeTrans=" + *it + "\t" +
            ( actor > 0 ? getObjectName( actor, true ) : "" ) + "\t" +
            ( target > 0 ? getObjectName( target, true ) : "" ) );
        outCounts->removed++;
        }

    // category, the members it lists
    std::map<int, std::vector<int> > blocks;
    std::map<int, CategoryFile> blockFiles;
    std::set<std::string> removedMembers;

    for( std::set<int>::iterator it = categoryIDs.begin();
         it != categoryIDs.end(); it++ ) {
        int parent = *it;

        if( excluded.count( categoryKey( parent ) ) > 0 ) {
            continue;
            }
        std::string file = "categories/" + intString( parent ) + ".txt";

        CategoryFile here = readCategoryFile( file );
        CategoryFile there = readCategoryFile( mirrorPath( file ) );

        char haveHere = fileExists( file );
        char haveThere = mirror && fileExists( mirrorPath( file ) );
        char asked = loose.count( categoryKey( parent ) ) > 0;

        char whole = ! haveThere || here.type != there.type ||
            here.type != "plain" || picked.count( parent ) > 0;

        std::vector<int> listed;

        if( haveHere ) {
            if( whole ) {
                for( size_t i=0; i<here.ids.size(); i++ ) {
                    listed.push_back( (int)i );
                    }
                }
            else {
                listed = getAddedMembers( here, there, picked );
                }
            }
        if( listed.size() > 0 ) {
            blocks[ parent ] = listed;
            blockFiles[ parent ] = here;

            if( haveThere && here.type != "plain" &&
                isSameAsMirror( file ) ) {
                outPlan->metaLines.push_back(
                    "contextCategory=" + intString( parent ) );
                }
            }
        // a whole pattern or probability set is rewritten, removals and all
        if( ! haveThere || ( haveHere && here.type != "plain" ) ) {
            continue;
            }
        for( size_t i=0; i<there.ids.size(); i++ ) {
            int member = there.ids[i];

            if( haveHere && categoryHas( here, member ) ) {
                continue;
                }
            if( asked || pickedReplace.count( parent ) > 0 ||
                pickedReplace.count( member ) > 0 ) {
                std::string line = memberRemovalLine( parent, member );

                if( removedMembers.insert( line ).second ) {
                    outPlan->metaLines.push_back( line );
                    outCounts->removed++;
                    }
                }
            }
        }

    // categories a replaced object has left, which nothing above covers
    if( mirror && pickedReplace.size() > 0 ) {
        std::set<std::string> files = listFileNames( "categories" );
        std::vector<std::string> gone = listMissing( "categories" );
        files.insert( gone.begin(), gone.end() );

        for( std::set<std::string>::iterator it = files.begin();
             it != files.end(); it++ ) {
            int parent = 0;
            int length = 0;

            if( sscanf( it->c_str(), "%d.txt%n", &parent, &length ) != 1 ||
                length != (int)it->size() ||
                categoryIDs.count( parent ) > 0 ||
                excluded.count( categoryKey( parent ) ) > 0 ) {
                continue;
                }
            std::string file = "categories/" + *it;

            CategoryFile there = readCategoryFile( mirrorPath( file ) );
            CategoryFile here = readCategoryFile( file );

            for( size_t i=0; i<there.ids.size(); i++ ) {
                if( pickedReplace.count( there.ids[i] ) > 0 &&
                    ! categoryHas( here, there.ids[i] ) ) {
                    outPlan->metaLines.push_back(
                        memberRemovalLine( parent, there.ids[i] ) );
                    outCounts->removed++;
                    }
                }
            }
        }

    for( std::map<int, std::vector<int> >::iterator it = blocks.begin();
         it != blocks.end(); it++ ) {
        used.insert( it->first );

        for( size_t i=0; i<it->second.size(); i++ ) {
            used.insert( blockFiles[ it->first ].ids[ it->second[i] ] );
            }
        }
    // what the wiring needed anyway
    SimpleVector<int> *refs = getExportReferenceObjects();

    for( int i=0; i<refs->size(); i++ ) {
        used.insert( refs->getElementDirect( i ) );
        }

    // new objects can't be left to chance on the other side, and edits that
    // weren't picked travel as they were
    std::set<int> asMirror;

    for( std::set<int>::iterator it = used.begin(); it != used.end(); it++ ) {
        if( picked.count( *it ) > 0 || ! mirror ) {
            continue;
            }
        if( isNewObject( *it ) ) {
            outPlan->newIDs.insert( *it );
            outCounts->brought++;
            continue;
            }
        std::string file = "objects/" + intString( *it ) + ".txt";
        std::string text;

        if( ! isSameAsMirror( file ) &&
            syncReadFile( mirrorPath( file ), &text ) ) {
            asMirror.insert( *it );
            outPlan->originalObjects[ *it ] = text;
            }
        }
    outPlan->neededIDs = used;

    for( std::map<int, std::vector<int> >::iterator it = blocks.begin();
         it != blocks.end(); it++ ) {
        outPlan->categories.push_back(
            std::make_pair( it->first,
                            categoryBody( blockFiles[ it->first ], it->second,
                                          asMirror ) ) );
        }

    // animation slots deleted from replaced objects
    if( mirror && pickedReplace.size() > 0 ) {
        std::vector<std::string> gone = listMissing( "animations" );

        for( size_t i=0; i<gone.size(); i++ ) {
            int id = 0;
            char slot[20];

            if( sscanf( gone[i].c_str(), "%d_%19[0-9x].txt", &id, slot ) == 2 &&
                pickedReplace.count( id ) > 0 ) {
                outPlan->metaLines.push_back(
                    "removeAnim=" + intString( id ) + "\t" + slot );
                outCounts->removed++;
                }
            }
        }
    }



char changesExport( const char *inTitle, const char *inDescription,
                    std::string *outMessage ) {
    if( getCurrentExportList()->size() == 0 && loose.size() == 0 ) {
        *outMessage = "The export list is empty.";
        return false;
        }
    ExportChanges bundle;
    ExportCounts counts = { 0, 0, 0, 0 };

    buildPlan( &bundle, &counts );
    stateDirty = true;

    std::set<int> objects = bundle.newIDs;
    objects.insert( bundle.replaceIDs.begin(), bundle.replaceIDs.end() );

    for( std::set<int>::iterator it = objects.begin(); it != objects.end();
         it++ ) {
        if( getObject( *it, true ) == NULL ) {
            *outMessage = "Object " + intString( *it ) +
                " isn't loaded, restart the editor first.";
            return false;
            }
        }
    if( objects.size() == 0 && bundle.transNames.size() == 0 &&
        bundle.categories.size() == 0 && bundle.metaLines.size() == 0 ) {
        *outMessage = "There is nothing a bundle can carry.";
        return false;
        }

    std::string fileName;

    if( ! exportChangesBundle( inTitle, inDescription, bundle, &fileName ) ) {
        *outMessage = "Export failed, see the console.";
        return false;
        }
    *outMessage = "Wrote exports/" + fileName + "   transitions: " +
        intString( counts.edited ) + " yours, " +
        intString( counts.untouched ) + " untouched   removals: " +
        intString( counts.removed );

    if( counts.brought > 0 ) {
        *outMessage += "   +" + intString( counts.brought ) + " new needed";
        }
    if( ! hasMirrorData() ) {
        *outMessage += "   (no sync, all counted as yours)";
        }
    return true;
    }
