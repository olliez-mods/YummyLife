#ifndef IMPORT_PREVIEW_INCLUDED
#define IMPORT_PREVIEW_INCLUDED


#include "minorGems/game/doublePair.h"

#include "importer.h"


// Still pictures and sounds for objects in a bundle, decoded into
// temporary sprites.  Nothing here touches the sprite or sound banks, so
// a preview can't make the importer think it already has something.


#define PREVIEW_SOUND_CREATE 0
#define PREVIEW_SOUND_USE 1
#define PREVIEW_SOUND_EAT 2
#define PREVIEW_SOUND_DECAY 3

#define PREVIEW_NUM_SOUND_SLOTS 4


// frees everything cached, call when the bundle list or selection changes
void clearImportPreview();


// draws the bundle's version of an object, fit into the box
void drawImportPreviewObject( ImportFileInfo *inInfo, int inObjectIndex,
                              doublePair inCenter,
                              double inWide, double inHigh );


// draws the object that is on disk here with the same ID
void drawLocalPreviewObject( int inID, doublePair inCenter,
                             double inWide, double inHigh );


// 0 if the object has no such sound, 1 if all of them are already here,
// 2 if any are new
int importPreviewSoundState( ImportFileInfo *inInfo, int inObjectIndex,
                             int inSlot );


// successive calls step through the sounds in the slot
void playImportPreviewSound( ImportFileInfo *inInfo, int inObjectIndex,
                             int inSlot );


#endif
