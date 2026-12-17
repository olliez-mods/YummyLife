#ifndef DATA_SYNC_INCLUDED
#define DATA_SYNC_INCLUDED


#include <string>
#include <vector>
#include <set>
#include <map>


// Replaces the data folders with a downloaded version of the game's data.
// A clean copy of that version stays in sync/mirror, so later changes can be
// told apart.  The mirror only changes together with the data.

#define SYNC_MIRROR_DIR "sync/mirror"


#define SYNC_SOURCE_OHOL 0
#define SYNC_SOURCE_AHAP 1
#define SYNC_SOURCE_CUSTOM 2
#define SYNC_SOURCE_2HOL 3


#define SYNC_IDLE 0
#define SYNC_FETCHING 1
#define SYNC_VERSIONS_READY 2
#define SYNC_DOWNLOADING 3
#define SYNC_UNPACKING 4
#define SYNC_COMPARING 5
#define SYNC_PLAN_READY 6
#define SYNC_REPLACING 7
#define SYNC_CLEANING 8
#define SYNC_DONE 9
#define SYNC_FAILED 10


// how a file differs from the other copy
#define DIFF_ADDED 0
#define DIFF_MODIFIED 1
// only the other copy has it
#define DIFF_REMOVED 2


typedef struct DataDiff {
        // relative, with / separators
        std::string path;
        int status;
    } DataDiff;


// compares the data folders here with a copy under another folder,
// a little at a time
class DataCompare {
    public:
        DataCompare();

        void start( const char *inOtherRoot );

        // true when finished
        char step();

        float getProgress();

        std::vector<DataDiff> mDiffs;

    protected:
        std::string mRoot;
        std::vector<std::string> mDirs;
        size_t mNextDir;

        // 1 here, 2 there, 3 both
        std::map<std::string, int> mFiles;

        char mListed;
        std::map<std::string, int>::iterator mNextFile;
        size_t mNumDone;
    };


char syncReadFile( const std::string &inPath, std::string *outData );

// text without carriage returns or trailing white space
std::string syncCleanText( const std::string &inText );

// true if two .txt data files mean the same, inPath says what kind they are
char syncSameText( const std::string &inPath, const std::string &inA,
                   const std::string &inB );


typedef struct SyncVersion {
        std::string tag;
        int number;
        // seconds since 1970, 0 if not known yet
        double time;
    } SyncVersion;


const char *syncGetSourceName( int inSource );

std::string syncGetCustomRepo();
void syncSetCustomRepo( const char *inURL );

// the mirror's source, else what the data says it is
int syncDetectSource();

// -1 if unknown
int syncGetLocalVersion();

// false if there has been no sync
char syncGetMirrorInfo( int *outSource, std::string *outTag );


char syncStartFetchVersions( int inSource );

// newest first, for the source of the last fetch
const std::vector<SyncVersion> &syncGetVersions();

// call every frame, fetches the dates of the versions on screen
void syncStepDates( int inFirst, int inCount );

// downloads and unpacks one version, then works out what would change
char syncStartDownload( int inVersionIndex );

// works out what going back to the mirror would change, nothing is
// downloaded
char syncStartFromMirror();

// only valid from SYNC_PLAN_READY
char syncStartReplace();

// compares a waiting download again, the data may have been edited since
void syncRecheckPlan();

// a fresh copy of the newest version in inDir, without the mirror: finds the
// version, downloads, unpacks and ends in SYNC_DONE
char syncStartInstall( int inSource, const char *inDir );

// removes what syncStartInstall put in inDir, apart from the settings, and ends in SYNC_DONE
char syncStartRemove( const char *inDir );

// how much of the download has arrived
long syncGetDownloadedBytes();

// not while replacing
void syncCancel();

// returns SYNC_*
int syncStep();
int syncGetState();

// -1 if unknown
float syncGetProgress();

std::string syncGetStatus();


// what the replace would do
int syncGetPlanUpdated();
int syncGetPlanAdded();
int syncGetPlanRemoved();
// files that differ from the last sync, -1 if there was none
int syncGetPlanYours();
int syncGetPlanSource();
std::string syncGetPlanTag();

std::string syncGetBackupDir();

// the live editor no longer matches the disk, and needs a restart
char syncWasDataReplaced();


#endif
