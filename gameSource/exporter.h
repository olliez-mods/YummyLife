#ifndef EXPORTER_INCLUDED
#define EXPORTER_INCLUDED


#include <map>
#include <set>
#include <string>
#include <vector>

#include "minorGems/util/SimpleVector.h"




// adds an object to the currrent export bundle
void addExportObject( int inObjectID );

// remove an already-added object from the current export bundle
void removeExportObject( int inObjectID );


char doesExportContain( int inObjectID );

// An object in the bundle either replaces the receiver's object with the
// same ID, or is added as a new object.  New is the default.
void setExportObjectReplace( int inObjectID, char inReplace );
char isExportObjectReplace( int inObjectID );

// Objects that the exported transitions use but that aren't in the export
// themselves.  They travel in the bundle as mode=ref, so the importer
// can skip them if the receiver already has them.
// sorted, owned by the exporter
SimpleVector<int> *getExportReferenceObjects();

// transitions that go in the bundle, any that involve an exported object
int getExportTransitionCount();

// categories that go in the bundle: ones an exported object is in or is the
// parent of, and ones the transitions use
int getExportCategoryCount();

// export objects plus reference objects, sorted
void getFullExportList( SimpleVector<int> *outList );

// transition file names and category parents that go with the picked objects
void getExportWiring( std::vector<std::string> *outTransNames,
                      std::set<int> *outCategoryIDs );

// call after the transitions or objects changed behind the exporter's back
void refreshExportExtras();


// clears all previously-added objects from the current export bundle
// without saving it.
void clearExportBundle();



// returned vector is maintained internally
// NOT destroyed by caller
SimpleVector<int> *getCurrentExportList();


// gets the hash value for the current working bundle list
// destroyed by caller
char *getCurrentBundleHash();


// gets the hash value for a list of object IDs.
// inIDList must be pre-sorted
// inIDList destroyed by caller
//
// return value destroyed by caller
char *getObjectIDListHash( SimpleVector<int> *inIDList );




// everything that differs from a clean copy of the data, listed exactly,
// so importing it doesn't rebuild the wiring of replaced objects
typedef struct ExportChanges {
        std::set<int> newIDs;
        std::set<int> replaceIDs;

        // category parents and members that the importer has to match
        std::set<int> neededIDs;

        // added or edited transitions, file names without .txt
        std::vector<std::string> transNames;

        // parent ID and category block body
        std::vector< std::pair<int, std::string> > categories;

        // removals
        std::vector<std::string> metaLines;

        // edits that are left out: object file text to send instead, in
        // case the object is needed
        std::map<int, std::string> originalObjects;
    } ExportChanges;


// leaves the current export bundle as it was
char exportChangesBundle( const char *inTitle, const char *inDescription,
                          const ExportChanges &inChanges,
                          std::string *outFileName );


#endif
