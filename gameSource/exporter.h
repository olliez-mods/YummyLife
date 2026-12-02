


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




// finalizes and saves the bundle as an .oxp or .oxz file in the exports folder
// depending on settings/compressExports.ini
//
// clears objects from export bundle (next call to addExportObject will add
// an object to an empty bundle)
// 
// Returns true on success, false on failure
char finalizeExportBundle( const char *inTitle, const char *inDescription );
