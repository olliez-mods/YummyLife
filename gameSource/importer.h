#ifndef IMPORTER_INCLUDED
#define IMPORTER_INCLUDED


#include "minorGems/util/SimpleVector.h"


// Mod-loader functions assume that sprite, sound, object, and animation
// banks have already been loaded.

// Mods are loaded into RAM without impacting the disk

// returns number of mod blocks to load
int initModLoaderStart();

// returns progress... ready for Finish when progress == 1.0
float initModLoaderStep();

void initModLoaderFinish();



// Bump when the bundle format or its meaning changes, not on every
// editor update.  Bundles without a meta block are format 0 (vanilla).
#define YUMMY_EXPORT_FORMAT_VERSION 1


// what to do with one object from a bundle
#define IMPORT_ACTION_ADD 0
#define IMPORT_ACTION_REPLACE 1
#define IMPORT_ACTION_SKIP 2


// how a bundle object compares to the live object with the same ID
#define IMPORT_STATE_NEW 0
#define IMPORT_STATE_IDENTICAL 1
#define IMPORT_STATE_SAME_NAME 2
#define IMPORT_STATE_DIFFERENT 3


// what the exporter asked for, when the bundle says
#define IMPORT_FLAG_NONE 0
#define IMPORT_FLAG_NEW 1
#define IMPORT_FLAG_REPLACE 2
// only in the bundle because a transition uses it
#define IMPORT_FLAG_REF 3


// lines in the transition list of a bundle
#define IMPORT_TRANS_NEW 0
#define IMPORT_TRANS_IDENTICAL 1
#define IMPORT_TRANS_DIFFERS 2
// points at an object that won't be there after the import
#define IMPORT_TRANS_UNRESOLVED 3
// local transition of a replaced object that the bundle doesn't have
#define IMPORT_TRANS_REMOVE 4


typedef struct ImportTransRow {
        int kind;

        // false if the import leaves it alone
        char enabled;

        // index into the bundle's transitions, -1 for a removal
        int bundleIndex;

        // for a removal, true if it involves an object not in the bundle
        char outsideBundle;

        // file name without .txt
        char *fileName;

        char *text;
    } ImportTransRow;


// Import page support.
//
// Bundles are never imported automatically.  importScanFolders() lists
// the .oxz files in import_add and import_replace without importing them.
//
// Importing needs the sprite and sound banks loaded.  New sprites and
// sounds go live at once, but objects and animations are only saved to
// disk, so they appear after the editor is restarted.

class ImportFileInfo {
    public:
        ImportFileInfo( const char *inDirName, const char *inFileName,
                        char inFolderIsReplace );
        ~ImportFileInfo();

        char *mDirName;
        char *mFileName;

        // true if the file sits in import_replace
        char mFolderIsReplace;

        // false if unreadable, or the hash in the file name is wrong
        char mScanned;

        // from the meta block, NULL / 0 if the bundle has none
        char *mTitle;
        char *mDescription;
        int mFormatVersion;

        int mNumBlocks;

        int mNumSprites;
        int mNumSpritesPresent;
        int mNumSounds;
        int mNumSoundsPresent;
        int mNumAnimations;

        SimpleVector<int> mObjectIDs;
        SimpleVector<char*> mObjectNames;

        // IMPORT_ACTION_* for each object, same order as mObjectIDs
        SimpleVector<int> mObjectActions;

        // what the import picked on its own, before any clicks
        SimpleVector<int> mObjectDefaultActions;

        // description of the object with the same ID in the live bank,
        // "" if there is none
        SimpleVector<char*> mLocalNames;

        // IMPORT_STATE_* for each object
        SimpleVector<int> mObjectStates;

        // IMPORT_FLAG_* for each object, from the bundle
        SimpleVector<int> mObjectFlags;

        // true if the exporter collected transitions, only then are local
        // ones removed
        char mHasTransitions;

        // from the bundle, name without .txt and file text
        SimpleVector<char*> mTransNames;
        SimpleVector<char*> mTransData;
        SimpleVector<int> mTransEnabled;

        // removals the user chose to keep
        SimpleVector<char*> mKeptRemovals;

        SimpleVector<ImportTransRow> mTransRows;
    };



// rescans both folders, returns number of files found
int importScanFolders();

// number of files in the list from the last importScanFolders call
int importGetNumFiles();

// index is into the list from the last importScanFolders call
// NULL if out of range
ImportFileInfo *importGetFileInfo( int inIndex );

// step until 1.0 is returned
void importStartFile( int inIndex, char inReplace );
float importStepFile();
void importFinishFile();

// moves file into the imported folder, and drops it from the list
char importMoveFileToImported( int inIndex );

// deletes the file, and drops it from the list
char importDeleteFile( int inIndex );



// sets every object of a file: replace where an object with the same ID
// exists locally and inReplace is true, add otherwise
void importSetAllActions( int inIndex, char inReplace );


// lines about what the last import did, such as "ADD  30 => 6040  Name"
// rows depend on the object actions, so call this after changing them
void importUpdateTransRows( int inIndex );
void importToggleTransRow( int inIndex, int inRow );

// from the last import
int importGetNumTransWritten();
int importGetNumTransRemoved();


int importGetNumReportLines();
const char *importGetReportLine( int inIndex );

// folder inside importBackups used by the last import, NULL if none
const char *importGetBackupName();


// Each import is backed up first.  Undo removes the files the newest
// import created and puts back the ones it overwrote.  Like the import
// itself, it only takes effect in the live editor after a restart.
char importHasUndo();

// destroyed by caller, NULL if there is nothing to undo
char *importGetUndoDescription();

char importUndoLast();



void freeImporter();



#endif
