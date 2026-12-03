#ifndef DATA_CHANGES_INCLUDED
#define DATA_CHANGES_INCLUDED


#include <string>
#include <vector>


// What differs between the data here and the mirror from the last sync,
// and a bundle holding those differences.


#define CHANGE_OBJECT 0
#define CHANGE_TRANSITION 1
#define CHANGE_CATEGORY 2
// not something a bundle can carry
#define CHANGE_OTHER 3


typedef struct DataChange {
        int kind;
        // DIFF_*
        int status;
        // object or category parent, 0 if neither
        int id;

        // transition file name without .txt
        std::string name;

        std::string label;
        std::string detail;

        // false if a bundle can't hold it
        char carried;
    } DataChange;


#define LINE_OUT 0
#define LINE_IN 1
// not ticked, but goes along because something in the export needs it
#define LINE_NEEDED 2


// false if there is no mirror
char changesStart();

// true when the list is ready
char changesStep();

char changesAreReady();

float changesGetProgress();

const std::vector<DataChange> &changesGet();

// new sprites and sounds, which travel with the objects that use them
int changesGetNumNewSprites();
int changesGetNumNewSounds();


// There is one export list: the picked objects, held by the exporter, plus
// single transitions and categories ticked here.

// call after the data or the picked objects changed elsewhere
void changesRefreshState();

// LINE_*
int changesGetState( int inIndex );

// ticking a changed object picks it, with all of its wiring
void changesToggle( int inIndex, std::string *outNote );

void changesSetAll( char inIncluded );

int changesGetNumInExport();

// changes in the export that were neither picked nor ticked on their own,
// as indices into changesGet
void changesGetAlong( std::vector<int> *outIndices );

// single lines in the export that no picked object brings
int changesGetNumLoose();
const DataChange *changesGetLoose( int inIndex );
void changesRemoveLoose( int inIndex );

void changesClearSelection();


// writes the export list, outMessage says what was written, or why not
char changesExport( const char *inTitle, const char *inDescription,
                    std::string *outMessage );


#endif
