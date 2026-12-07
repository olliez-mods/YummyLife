#include "EditorTransitionPage.h"

#include "minorGems/game/game.h"
#include "minorGems/game/Font.h"
#include "minorGems/game/drawUtils.h"

#include "minorGems/util/stringUtils.h"
#include "minorGems/util/SettingsManager.h"

#include "minorGems/graphics/converters/PNGImageConverter.h"

#include "minorGems/io/file/FileInputStream.h"



#include "message.h"

#include "categoryBank.h"


// label distance from checkboxes
static int checkboxSep = 12;


// centre of the editor, and of its two columns
#define CENTER_X 20
#define ACTOR_X -100
#define TARGET_X 140
#define TOP_Y 205
#define BOTTOM_Y -40

#define LIST_LEFT 332
#define LIST_WIDE 304
#define LIST_ROW 56


#define STATE_INCOMPLETE 0
#define STATE_NEW 1
#define STATE_SAVED 2
#define STATE_EDITED 3
#define STATE_MOVED 4
#define STATE_EXISTS 5


#define ACT_SAVE 0
#define ACT_REVERT 1
#define ACT_DELETE 2
#define ACT_MOVE 4
#define ACT_SAVE_NEW 5
#define ACT_OVERWRITE 6
#define ACT_VIEW 7
#define ACT_BLANK 8
#define ACT_MOVEMENT 9
#define ACT_ROW 10
#define ACT_PAGE 11



static int getObjectByIndex( TransRecord *inRecord, int inIndex ) {

    switch( inIndex ) {
        case 0:
            return inRecord->actor;
        case 1:
            return inRecord->target;
        case 2:
            return inRecord->newActor;
        case 3:
            return inRecord->newTarget;
        default:
            return -1;
        }
    }


static void setObjectByIndex( TransRecord *inRecord, int inIndex, int inID ) {

    switch( inIndex ) {
        case 0:
            inRecord->actor = inID;
            break;
        case 1:
            inRecord->target = inID;
            break;
        case 2:
            inRecord->newActor = inID;
            break;
        case 3:
            inRecord->newTarget = inID;
            break;
        }
    }



extern Font *mainFont;
extern Font *smallFont;



#include "ObjectPickable.h"

static ObjectPickable objectPickable;
static ObjectPickable objectPickableAlt;


#define NUM_MOVE_BUTTONS 8
static const char *moveButtonNames[NUM_MOVE_BUTTONS] =
{ "None", "Chase", "Flee", "Random", "North", "South", "East", "West" };



static char isPerson( int inID ) {
    ObjectRecord *r = inID > 0 ? getObject( inID ) : NULL;
    return r != NULL && r->person;
    }


static int getFoodValue( int inID ) {
    ObjectRecord *r = inID > 0 ? getObject( inID ) : NULL;
    return r != NULL ? r->foodValue : 0;
    }



// the most uses of an object, or of any member of a category or pattern
static int getNumUses( int inID ) {
    if( inID <= 0 ) {
        return 0;
        }

    int most = 0;

    ObjectRecord *r = getObject( inID );
    if( r != NULL && r->numUses > 1 ) {
        most = r->numUses;
        }

    CategoryRecord *c = getCategory( inID );
    if( c != NULL ) {
        for( int i=0; i<c->objectIDSet.size(); i++ ) {
            ObjectRecord *member =
                getObject( c->objectIDSet.getElementDirect( i ) );

            if( member != NULL && member->numUses > 1 &&
                member->numUses > most ) {
                most = member->numUses;
                }
            }
        }
    return most;
    }



static char sameKey( TransKey inA, TransKey inB ) {
    return inA.actor == inB.actor && inA.target == inB.target &&
        inA.lastUseActor == inB.lastUseActor &&
        inA.lastUseTarget == inB.lastUseTarget;
    }


static char sameValues( const TransValues &inA, const TransValues &inB ) {
    return sameKey( inA.key, inB.key ) &&
        inA.newActor == inB.newActor &&
        inA.newTarget == inB.newTarget &&
        inA.reverseUseActor == inB.reverseUseActor &&
        inA.reverseUseTarget == inB.reverseUseTarget &&
        inA.noUseActor == inB.noUseActor &&
        inA.noUseTarget == inB.noUseTarget &&
        inA.decay == inB.decay &&
        inA.move == inB.move &&
        inA.moveDist == inB.moveDist &&
        inA.actorFraction == inB.actorFraction &&
        inA.targetFraction == inB.targetFraction &&
        inA.comment == inB.comment;
    }


static TransRecord *getSaved( TransKey inKey ) {
    return getTrans( inKey.actor, inKey.target,
                     inKey.lastUseActor, inKey.lastUseTarget );
    }



EditorTransitionPage::EditorTransitionPage()
        : mAutoDecayTimeField( smallFont,
                               30,  -165, 6,
                               false,
                               "AutoDecay Seconds", "-0123456789", NULL ),
          mLastUseActorCheckbox( ACTOR_X - 35, 135, 2 ),
          mLastUseTargetCheckbox( TARGET_X - 35, 135, 2 ),
          mReverseUseActorCheckbox( ACTOR_X - 35, -108, 2 ),
          mReverseUseTargetCheckbox( TARGET_X - 35, -108, 2 ),
          mNoUseActorCheckbox( ACTOR_X - 35, -130, 2 ),
          mNoUseTargetCheckbox( TARGET_X - 35, -130, 2 ),
          mDesiredMoveDistField( smallFont,
                                 220, -165, 4,
                                 false,
                                 "Dist", "0123456789", NULL ),
          mActorMinUseFractionField( smallFont,
                                     ACTOR_X + 40,  108, 4,
                                     false,
                                     "Min Use Fraction", "0123456789.", NULL ),
          mTargetMinUseFractionField( smallFont,
                                      TARGET_X + 40,  108, 4,
                                      false,
                                      "Min Use Fraction", "0123456789.",
                                      NULL ),
          mObjectPicker( &objectPickable, -550, 75 ),
          mObjectPickerAlt( &objectPickableAlt, -372, 75 ),
          mObjectEditorButton( mainFont, -460, 322, "Objects" ),
          mCategoryEditorButton( mainFont, -460, 252, "Categories" ),
          mSwapActorButton( "swapButton.tga", ACTOR_X, 75 ),
          mSwapTargetButton( "swapButton.tga", TARGET_X, 75 ),
          mSwapTopButton( "swapButtonH.tga", CENTER_X, TOP_Y + 40 ),
          mSwapBottomButton( "swapButtonH.tga", CENTER_X, BOTTOM_Y - 40 ),
          mCommentField( smallFont,
                         50,  -245, 26,
                         false,
                         "Comment", NULL, NULL ) {

    mSwapActorButton.setPixelSize( 2 );
    mSwapTargetButton.setPixelSize( 2 );

    mSwapTopButton.setPixelSize( 2 );
    mSwapBottomButton.setPixelSize( 2 );

    addComponent( &mAutoDecayTimeField );
    mAutoDecayTimeField.setVisible( false );

    CheckboxButton *checkboxes[6] = {
        &mLastUseActorCheckbox, &mLastUseTargetCheckbox,
        &mReverseUseActorCheckbox, &mReverseUseTargetCheckbox,
        &mNoUseActorCheckbox, &mNoUseTargetCheckbox };

    for( int i=0; i<6; i++ ) {
        addComponent( checkboxes[i] );
        checkboxes[i]->addActionListener( this );
        }

    addComponent( &mDesiredMoveDistField );
    mDesiredMoveDistField.setVisible( false );
    mDesiredMoveDistField.setInt( 1 );

    mActorMinUseFractionField.setFloat( 0, -1, true );
    mTargetMinUseFractionField.setFloat( 0, -1, true );

    addComponent( &mActorMinUseFractionField );
    addComponent( &mTargetMinUseFractionField );

    addComponent( &mObjectPicker );
    addComponent( &mObjectPickerAlt );
    addComponent( &mObjectEditorButton );
    addComponent( &mCategoryEditorButton );

    addComponent( &mSwapActorButton );
    addComponent( &mSwapTargetButton );

    addComponent( &mSwapTopButton );
    addComponent( &mSwapBottomButton );

    mCommentField.usePasteShortcut( true );

    addComponent( &mCommentField );


    mObjectEditorButton.addActionListener( this );
    mCategoryEditorButton.addActionListener( this );

    mObjectPicker.addActionListener( this );
    mObjectPickerAlt.addActionListener( this );

    mSwapActorButton.addActionListener( this );
    mSwapTargetButton.addActionListener( this );

    mSwapTopButton.addActionListener( this );
    mSwapBottomButton.addActionListener( this );


    for( int i=0; i<4; i++ ) {
        int x = ( i % 2 == 0 ) ? ACTOR_X : TARGET_X;
        int y = ( i < 2 ) ? TOP_Y : BOTTOM_Y;

        // buttons hiding under displays to register clicks
        mPickButtons[i] = new Button( x, y, 100, 100, 1 );

        addComponent( mPickButtons[i] );

        mPickButtons[i]->addActionListener( this );

        int offset = ( i % 2 == 0 ) ? -80 : 80;

        mClearButtons[i] =
            new TextButton( smallFont, x + offset, y, "X" );

        addComponent( mClearButtons[i] );
        mClearButtons[i]->addActionListener( this );
        }

    for( int i=0; i<2; i++ ) {
        mLists[i].num = 0;
        mLists[i].skip = 0;
        mLists[i].total = 0;
        }

    mCurrentTransition.actor = 0;
    mCurrentTransition.target = 0;
    mCurrentTransition.newActor = 0;
    mCurrentTransition.newTarget = 0;

    mCommentCopy = NULL;
    mLastSearchID = -1;

    mMouseX = -10000;
    mMouseY = -10000;

    blank();
    }



EditorTransitionPage::~EditorTransitionPage() {
    delete [] mCommentCopy;

    for( int i=0; i<4; i++ ) {
        delete mPickButtons[i];
        delete mClearButtons[i];
        }
    }



void EditorTransitionPage::blank() {
    TransRecord *t = &mCurrentTransition;

    t->actor = 0;
    t->target = 0;
    t->newActor = 0;
    t->newTarget = 0;
    t->autoDecaySeconds = 0;
    t->lastUseActor = false;
    t->lastUseTarget = false;
    t->reverseUseActor = false;
    t->reverseUseTarget = false;
    t->noUseActor = false;
    t->noUseTarget = false;
    t->actorMinUseFraction = 0;
    t->targetMinUseFraction = 0;
    t->move = 0;
    t->desiredMoveDist = 1;

    holdComment( "" );

    mCurrentlyReplacing = 0;
    mLoaded = false;
    mConfirm = -1;
    mClearUseOnChange = false;
    mNote = NULL;

    mObjectPicker.unselectObject();
    mObjectPickerAlt.unselectObject();

    checkIfSaveVisible();
    }



void EditorTransitionPage::clearUseOfObject( int inObjectID ) {
    for( int i=0; i<4; i++ ) {
        if( getObjectByIndex( &mCurrentTransition, i ) == inObjectID ) {

            setObjectByIndex( &mCurrentTransition, i, 0 );
            mLoaded = false;
            }
        }
    checkIfSaveVisible();

    if( mLastSearchID == inObjectID ) {
        mLastSearchID = -1;
        }
    redoTransSearches( mLastSearchID, true );
    }



void EditorTransitionPage::holdComment( const char *inComment ) {
    char *copy = stringDuplicate( inComment );

    delete [] mCommentCopy;
    mCommentCopy = copy;
    mCurrentTransition.comment = copy;
    }



// keeps typed values from being lost when the page refreshes its fields
void EditorTransitionPage::readFields() {
    char *comment = mCommentField.getText();
    holdComment( comment );
    delete [] comment;

    mCurrentTransition.actorMinUseFraction =
        mActorMinUseFractionField.getFloat();
    mCurrentTransition.targetMinUseFraction =
        mTargetMinUseFractionField.getFloat();

    if( mAutoDecayTimeField.isVisible() ) {
        int decayTime = 0;
        char *decayText = mAutoDecayTimeField.getText();
        sscanf( decayText, "%d", &decayTime );
        delete [] decayText;

        mCurrentTransition.autoDecaySeconds = decayTime;
        }
    if( mDesiredMoveDistField.isVisible() ) {
        mCurrentTransition.desiredMoveDist = mDesiredMoveDistField.getInt();
        }
    }



void EditorTransitionPage::clearUseIfNewRecipe() {
    if( ! mClearUseOnChange ) {
        return;
        }

    char changed = false;
    for( int i=0; i<4; i++ ) {
        if( getObjectByIndex( &mCurrentTransition, i ) != mSavedSlots[i] ) {
            changed = true;
            }
        }
    if( ! changed ) {
        return;
        }
    mClearUseOnChange = false;

    TransRecord *t = &mCurrentTransition;

    // a newly typed fraction is meant for this transition, keep it all
    if( t->actorMinUseFraction != mSavedFractions[0] ||
        t->targetMinUseFraction != mSavedFractions[1] ) {
        return;
        }

    if( t->lastUseActor || t->lastUseTarget ||
        t->reverseUseActor || t->reverseUseTarget ||
        t->noUseActor || t->noUseTarget ||
        t->actorMinUseFraction != 0 || t->targetMinUseFraction != 0 ) {

        mNote = "Use settings cleared";
        }

    t->lastUseActor = false;
    t->lastUseTarget = false;
    t->reverseUseActor = false;
    t->reverseUseTarget = false;
    t->noUseActor = false;
    t->noUseTarget = false;
    t->actorMinUseFraction = 0;
    t->targetMinUseFraction = 0;
    }



char EditorTransitionPage::isComplete() {
    TransRecord *t = &mCurrentTransition;

    return ( t->target != 0
             ||
             // eating or generic use
             ( t->actor > 0 && t->newActor != 0 && t->newTarget == 0 )
             ||
             // use on bare ground
             ( t->actor > 0 && getFoodValue( t->actor ) == 0 &&
               t->newTarget != 0 ) );
    }



// shows what is in mCurrentTransition
void EditorTransitionPage::checkIfSaveVisible() {
    clearUseIfNewRecipe();

    mLastUseActorCheckbox.setToggled( mCurrentTransition.lastUseActor );
    mLastUseTargetCheckbox.setToggled( mCurrentTransition.lastUseTarget );

    mReverseUseActorCheckbox.setToggled( mCurrentTransition.reverseUseActor );
    mReverseUseTargetCheckbox.setToggled( mCurrentTransition.reverseUseTarget );

    mNoUseActorCheckbox.setToggled( mCurrentTransition.noUseActor );
    mNoUseTargetCheckbox.setToggled( mCurrentTransition.noUseTarget );

    mActorMinUseFractionField.setFloat(
        mCurrentTransition.actorMinUseFraction, -1, true );

    mTargetMinUseFractionField.setFloat(
        mCurrentTransition.targetMinUseFraction, -1, true );

    mCommentField.setText( mCurrentTransition.comment );

    if( isComplete() &&
        getObjectByIndex( &mCurrentTransition, 0 ) <= 0 &&
        getObjectByIndex( &mCurrentTransition, 2 ) == 0 ) {
        // no actor, no new actor, but there's a target

        // can be auto-decay
        mAutoDecayTimeField.setVisible( true );

        if( mCurrentTransition.move > 0 ) {
            mDesiredMoveDistField.setVisible( true );
            mDesiredMoveDistField.setInt( mCurrentTransition.desiredMoveDist );
            }
        else {
            mDesiredMoveDistField.setVisible( false );
            }

        if( mCurrentTransition.autoDecaySeconds != 0 ) {
            char *decayString =
                autoSprintf( "%d", mCurrentTransition.autoDecaySeconds );

            mAutoDecayTimeField.setText( decayString );

            delete [] decayString;
            }
        else {
            mAutoDecayTimeField.setText( "" );
            }
        }
    else {
        mAutoDecayTimeField.setVisible( false );
        mAutoDecayTimeField.setText( "" );

        mDesiredMoveDistField.setInt( 1 );
        mDesiredMoveDistField.setVisible( false );
        }

    updateUseVisible();
    }



// use settings only show when they apply, or are already set
void EditorTransitionPage::updateUseVisible() {
    TransRecord *t = &mCurrentTransition;

    char actorUses = getNumUses( t->actor ) > 0;
    char targetUses = getNumUses( t->target ) > 0;
    char actorSideUses = actorUses || getNumUses( t->newActor ) > 0;
    char targetSideUses = targetUses || getNumUses( t->newTarget ) > 0;

    mLastUseActorCheckbox.setVisible(
        actorUses || mLastUseActorCheckbox.getToggled() );
    mLastUseTargetCheckbox.setVisible(
        targetUses || mLastUseTargetCheckbox.getToggled() );

    mActorMinUseFractionField.setVisible(
        actorUses || mActorMinUseFractionField.getFloat() != 0 );
    mTargetMinUseFractionField.setVisible(
        targetUses || mTargetMinUseFractionField.getFloat() != 0 );

    mReverseUseActorCheckbox.setVisible(
        actorSideUses || mReverseUseActorCheckbox.getToggled() );
    mReverseUseTargetCheckbox.setVisible(
        targetSideUses || mReverseUseTargetCheckbox.getToggled() );

    mNoUseActorCheckbox.setVisible(
        actorSideUses || mNoUseActorCheckbox.getToggled() );
    mNoUseTargetCheckbox.setVisible(
        targetSideUses || mNoUseTargetCheckbox.getToggled() );
    }



void EditorTransitionPage::getValues( TransValues *outValues ) {
    TransRecord *t = &mCurrentTransition;

    int decayTime = 0;
    char *decayText = mAutoDecayTimeField.getText();
    sscanf( decayText, "%d", &decayTime );
    delete [] decayText;

    int actor = t->actor;

    if( decayTime != 0 ) {
        // signal auto-delay
        actor = -1;
        }
    else if( actor == -1 ) {
        // correct it back to 0 for non-autoDecay transitions
        actor = 0;
        }

    int target = t->target;

    if( target != 0 && isPerson( target ) ) {
        // all transitions with person target define what happens
        // when this actor is used on ANY person target
        // (this specific person object is a placeholder)

        // use target 0 to inidicate this
        target = 0;
        }
    else if( target == 0 &&
             t->actor > 0 &&
             t->newActor != 0 &&
             t->newTarget == 0 ) {
        // food eaten or generic use transition
        target = -1;
        }
    else if( target == 0 &&
             t->actor > 0 &&
             t->newTarget != 0 &&
             getFoodValue( t->actor ) == 0 ) {
        // use on bare ground
        target = -1;
        }
    else if( target != 0 &&
             t->newActor == 0 &&
             t->actor > 0 &&
             isPerson( t->actor ) ) {
        // default transition
        actor = -2;
        }

    outValues->key.actor = actor;
    outValues->key.target = target;
    outValues->key.lastUseActor = mLastUseActorCheckbox.getToggled();
    outValues->key.lastUseTarget = mLastUseTargetCheckbox.getToggled();

    outValues->newActor = t->newActor;
    outValues->newTarget = t->newTarget;
    outValues->reverseUseActor = mReverseUseActorCheckbox.getToggled();
    outValues->reverseUseTarget = mReverseUseTargetCheckbox.getToggled();
    outValues->noUseActor = mNoUseActorCheckbox.getToggled();
    outValues->noUseTarget = mNoUseTargetCheckbox.getToggled();

    outValues->decay = decayTime;
    outValues->move = mAutoDecayTimeField.isVisible() ? t->move : 0;
    outValues->moveDist =
        outValues->move > 0 ? mDesiredMoveDistField.getInt() : 1;

    outValues->actorFraction = mActorMinUseFractionField.getFloat();
    outValues->targetFraction = mTargetMinUseFractionField.getFloat();

    char *comment = mCommentField.getText();
    outValues->comment = comment;
    delete [] comment;
    }



// the loaded transition keeps its own key while its inputs are untouched
TransKey EditorTransitionPage::getKeyToWrite( const TransValues &inValues ) {
    if( mLoaded && sameKey( inValues.key, mLoadedSnapshot.values.key ) ) {
        return mLoadedSnapshot.bankKey;
        }
    return inValues.key;
    }



int EditorTransitionPage::getState( const TransValues &inValues ) {
    if( mLoaded && getSaved( mLoadedSnapshot.bankKey ) == NULL ) {
        // removed elsewhere
        mLoaded = false;
        }

    if( mLoaded ) {
        if( sameValues( inValues, mLoadedSnapshot.values ) ) {
            return STATE_SAVED;
            }
        }

    if( ! isComplete() ) {
        return STATE_INCOMPLETE;
        }

    if( mLoaded && sameKey( inValues.key, mLoadedSnapshot.values.key ) ) {
        return STATE_EDITED;
        }

    TransRecord *other = getSaved( inValues.key );

    if( other != NULL &&
        ! ( mLoaded && sameKey( inValues.key, mLoadedSnapshot.bankKey ) ) ) {
        return STATE_EXISTS;
        }

    return mLoaded ? STATE_MOVED : STATE_NEW;
    }



void EditorTransitionPage::takeSnapshot( TransSnapshot *outSnapshot,
                                         TransKey inBankKey ) {
    readFields();

    outSnapshot->bankKey = inBankKey;
    outSnapshot->screen = mCurrentTransition;
    // the comment is kept in values
    outSnapshot->screen.comment = NULL;
    getValues( &( outSnapshot->values ) );
    }



void EditorTransitionPage::showSnapshot( const TransSnapshot &inSnapshot ) {
    mCurrentTransition = inSnapshot.screen;
    holdComment( inSnapshot.values.comment.c_str() );
    mClearUseOnChange = false;
    checkIfSaveVisible();
    }



void EditorTransitionPage::loadRecord( const TransRecord &inShown,
                                       TransKey inBankKey ) {
    mCurrentTransition = inShown;
    holdComment( mCurrentTransition.comment );
    mClearUseOnChange = false;

    // -1 transition means blank target (eating)
    if( mCurrentTransition.target == -1 ) {
        mCurrentTransition.target = 0;
        }
    if( mCurrentTransition.actor < 0 ) {
        // auto-decay and default transition have blank actor
        mCurrentTransition.actor = 0;
        }

    // select the obj we were searching for when
    // we jump to this transition... thus, we don't redo search
    for( int j=0; j<4; j++ ) {
        if( getObjectByIndex( &mCurrentTransition, j ) == mLastSearchID ) {

            mCurrentlyReplacing = j;
            break;
            }
        }
    checkIfSaveVisible();

    mLoaded = true;
    takeSnapshot( &mLoadedSnapshot, inBankKey );
    }



void EditorTransitionPage::save( TransKey inKey ) {
    TransValues v;
    getValues( &v );

    addTrans( inKey.actor, inKey.target,
              v.newActor, v.newTarget,
              inKey.lastUseActor, inKey.lastUseTarget,
              v.reverseUseActor, v.reverseUseTarget,
              v.noUseActor, v.noUseTarget,
              v.decay,
              v.actorFraction, v.targetFraction,
              v.move, v.moveDist,
              v.comment.c_str() );

    mLoaded = true;
    takeSnapshot( &mLoadedSnapshot, inKey );

    mClearUseOnChange = true;
    for( int i=0; i<4; i++ ) {
        mSavedSlots[i] = getObjectByIndex( &mCurrentTransition, i );
        }
    mSavedFractions[0] = mCurrentTransition.actorMinUseFraction;
    mSavedFractions[1] = mCurrentTransition.targetMinUseFraction;
    }



// everything stays on screen, so it can be saved again or reworked
void EditorTransitionPage::deleteLoaded() {
    TransKey k = mLoadedSnapshot.bankKey;

    deleteTransFromBank( k.actor, k.target,
                         k.lastUseActor, k.lastUseTarget );

    mLoaded = false;
    mClearUseOnChange = false;
    mNote = "Deleted";
    }



//  inCatID doesn't necessarily have to point to a category object
// returns 0 if not
//         1 if in category
//         2 if in pattern
static int isObjectInCategory( int inCatID, int inObjectID ) {
    if( inCatID <= 0 ) {
        return 0;
        }

    CategoryRecord *catRec = getCategory( inCatID );

    if( catRec == NULL ){
        return 0;
        }

    for( int i=0; i< catRec->objectIDSet.size(); i++ ) {

        if( catRec->objectIDSet.getElementDirect( i ) == inObjectID ) {
            if( catRec->isPattern ) {
                return 2;
                }
            else {
                return 1;
                }
            }
        }

    return 0;
    }



// fills blanks that stand for any person
static void fillForShow( TransRecord *inRecord ) {
    if( inRecord->target == 0 ) {
        inRecord->target = getRandomPersonObject();

        if( inRecord->target == -1 ) {
            // no people in object bank?
            inRecord->target = 0;
            }
        }
    if( inRecord->actor == -2 ) {
        inRecord->actor = getRandomPersonObject();

        if( inRecord->actor == -1 ) {
            inRecord->actor = 0;
            }
        }
    if( inRecord->target == -1 ) {
        inRecord->target = 0;
        }
    }



static TransKey getRecordKey( const TransRecord *inRecord ) {
    TransKey k = { inRecord->actor, inRecord->target,
                   inRecord->lastUseActor, inRecord->lastUseTarget };
    return k;
    }



void EditorTransitionPage::fillList( int inWhich, char inJumpToLoaded ) {
    TransList *list = &( mLists[inWhich] );

    list->num = 0;
    list->total = 0;

    if( mLastSearchID <= 0 ) {
        list->skip = 0;
        return;
        }

    int numResults = 0;
    int numLeft = 0;
    TransRecord **results;

    if( inWhich == 0 ) {
        results = searchProduces( mLastSearchID, 0, 1000000,
                                  &numResults, &numLeft );
        }
    else {
        results = searchUses( mLastSearchID, 0, 1000000,
                              &numResults, &numLeft );
        }

    if( results == NULL ) {
        list->skip = 0;
        return;
        }

    list->total = numResults;

    if( inJumpToLoaded && mLoaded ) {
        for( int i=0; i<numResults; i++ ) {
            if( sameKey( getRecordKey( results[i] ),
                         mLoadedSnapshot.bankKey ) ) {
                list->skip = i - i % NUM_TRANS_ROWS;
                break;
                }
            }
        }

    while( list->skip >= numResults && list->skip > 0 ) {
        list->skip -= NUM_TRANS_ROWS;
        }

    for( int i=0; i<NUM_TRANS_ROWS &&
             list->skip + i < numResults; i++ ) {

        TransRecord r = *( results[ list->skip + i ] );

        list->keys[i] = getRecordKey( &r );
        list->types[i] = 0;

        int a = inWhich == 0 ? r.newActor : r.actor;
        int b = inWhich == 0 ? r.newTarget : r.target;

        if( a != mLastSearchID && b != mLastSearchID ) {
            // must be a category transition
            list->types[i] = isObjectInCategory( a, mLastSearchID );

            if( list->types[i] == 0 ) {
                list->types[i] = isObjectInCategory( b, mLastSearchID );
                }
            }

        fillForShow( &r );
        list->records[i] = r;
        list->num++;
        }

    delete [] results;
    }



void EditorTransitionPage::redoTransSearches( int inObjectID,
                                              char inClearSkip ) {

    mLastSearchID = inObjectID;

    for( int i=0; i<2; i++ ) {
        if( inClearSkip ) {
            mLists[i].skip = 0;
            }
        fillList( i, inClearSkip );
        }
    }



void EditorTransitionPage::actionPerformed( GUIComponent *inTarget ) {

    mNote = NULL;
    mConfirm = -1;
    readFields();

    // ticking a box after Save means it is wanted for the next one
    if( inTarget == &mLastUseActorCheckbox ||
        inTarget == &mLastUseTargetCheckbox ||
        inTarget == &mReverseUseActorCheckbox ||
        inTarget == &mReverseUseTargetCheckbox ||
        inTarget == &mNoUseActorCheckbox ||
        inTarget == &mNoUseTargetCheckbox ) {

        mClearUseOnChange = false;
        }

    if( inTarget == &mObjectPicker ||
        inTarget == &mObjectPickerAlt ) {

        Picker *curPicker = (Picker*)inTarget;

        if( mCurrentlyReplacing != -1 ) {

            int objectID = curPicker->getSelectedObject();

            if( objectID != -1 ) {
                setObjectByIndex( &mCurrentTransition, mCurrentlyReplacing,
                                  objectID );

                checkIfSaveVisible();

                redoTransSearches( objectID, true );
                }
            }
        }
    else if( inTarget == &mLastUseActorCheckbox ) {
        mCurrentTransition.lastUseActor = mLastUseActorCheckbox.getToggled();
        }
    else if( inTarget == &mLastUseTargetCheckbox ) {
        mCurrentTransition.lastUseTarget = mLastUseTargetCheckbox.getToggled();
        }
    else if( inTarget == &mReverseUseActorCheckbox ) {
        mCurrentTransition.reverseUseActor =
            mReverseUseActorCheckbox.getToggled();
        }
    else if( inTarget == &mReverseUseTargetCheckbox ) {
        mCurrentTransition.reverseUseTarget =
            mReverseUseTargetCheckbox.getToggled();
        }
    else if( inTarget == &mNoUseActorCheckbox ) {
        mCurrentTransition.noUseActor =
            mNoUseActorCheckbox.getToggled();
        }
    else if( inTarget == &mNoUseTargetCheckbox ) {
        mCurrentTransition.noUseTarget =
            mNoUseTargetCheckbox.getToggled();
        }
    else if( inTarget == &mSwapActorButton ) {

        int temp = mCurrentTransition.actor;

        mCurrentTransition.actor = mCurrentTransition.newActor;
        mCurrentTransition.newActor = temp;

        if( mCurrentlyReplacing == 0 ) {
            mCurrentlyReplacing = 2;
            }
        else if( mCurrentlyReplacing == 2 ) {
            mCurrentlyReplacing = 0;
            }

        checkIfSaveVisible();
        }
    else if( inTarget == &mSwapTargetButton ) {

        int temp = mCurrentTransition.target;

        mCurrentTransition.target = mCurrentTransition.newTarget;
        mCurrentTransition.newTarget = temp;

        if( mCurrentlyReplacing == 1 ) {
            mCurrentlyReplacing = 3;
            }
        else if( mCurrentlyReplacing == 3 ) {
            mCurrentlyReplacing = 1;
            }

        checkIfSaveVisible();
        }
    else if( inTarget == &mSwapTopButton ) {

        int temp = mCurrentTransition.actor;

        mCurrentTransition.actor = mCurrentTransition.target;
        mCurrentTransition.target = temp;

        if( mCurrentTransition.target == -1 ) {
            mCurrentTransition.target = 0;
            }

        if( mCurrentlyReplacing == 0 ) {
            mCurrentlyReplacing = 1;
            }
        else if( mCurrentlyReplacing == 1 ) {
            mCurrentlyReplacing = 0;
            }

        checkIfSaveVisible();
        }
    else if( inTarget == &mSwapBottomButton ) {

        int temp = mCurrentTransition.newTarget;

        mCurrentTransition.newTarget = mCurrentTransition.newActor;
        mCurrentTransition.newActor = temp;

        if( mCurrentlyReplacing == 2 ) {
            mCurrentlyReplacing = 3;
            }
        else if( mCurrentlyReplacing == 3 ) {
            mCurrentlyReplacing = 2;
            }

        checkIfSaveVisible();
        }
    else if( inTarget == &mObjectEditorButton ) {
        setSignal( "objectEditor" );
        }
    else if( inTarget == &mCategoryEditorButton ) {
        setSignal( "categoryEditor" );
        }
    else {

        for( int i=0; i<4; i++ ) {
            if( inTarget == mPickButtons[i] ) {

                mCurrentlyReplacing = i;

                mObjectPicker.unselectObject();
                mObjectPickerAlt.unselectObject();


                int replacingID = getObjectByIndex( &mCurrentTransition,
                                                    mCurrentlyReplacing );

                if( replacingID > 0 ) {
                    redoTransSearches( replacingID, true );
                    }

                checkIfSaveVisible();
                return;
                }
            }

        for( int i=0; i<4; i++ ) {
            if( inTarget == mClearButtons[i] ) {

                setObjectByIndex( &mCurrentTransition, i, 0 );

                checkIfSaveVisible();
                return;
                }
            }
        }

    }



void EditorTransitionPage::doBoxAction( int inAction, int inArg ) {

    mNote = NULL;
    readFields();

    // these destroy something, so they take a second click
    if( ( inAction == ACT_DELETE || inAction == ACT_MOVE ||
          inAction == ACT_OVERWRITE ) &&
        mConfirm != inAction ) {

        mConfirm = inAction;
        return;
        }
    mConfirm = -1;

    TransValues v;
    getValues( &v );

    switch( inAction ) {
        case ACT_SAVE:
        case ACT_SAVE_NEW:
        case ACT_OVERWRITE:
            save( getKeyToWrite( v ) );
            redoTransSearches( mLastSearchID, true );
            break;
        case ACT_MOVE: {
            TransKey old = mLoadedSnapshot.bankKey;

            save( v.key );

            if( ! sameKey( old, v.key ) ) {
                deleteTransFromBank( old.actor, old.target,
                                     old.lastUseActor, old.lastUseTarget );
                }
            redoTransSearches( mLastSearchID, true );
            break;
            }
        case ACT_REVERT:
            showSnapshot( mLoadedSnapshot );
            break;
        case ACT_DELETE:
            deleteLoaded();
            redoTransSearches( mLastSearchID, true );
            break;
        case ACT_VIEW: {
            TransRecord *other = getSaved( v.key );

            if( other != NULL ) {
                TransKey k = getRecordKey( other );
                TransRecord shown = *other;
                fillForShow( &shown );

                loadRecord( shown, k );
                redoTransSearches( mLastSearchID, true );
                }
            break;
            }
        case ACT_BLANK:
            blank();
            break;
        case ACT_MOVEMENT:
            mCurrentTransition.move = inArg;

            if( inArg > 0 ) {
                mDesiredMoveDistField.setVisible( true );
                }
            else {
                mDesiredMoveDistField.setInt( 1 );
                mDesiredMoveDistField.setVisible( false );
                }
            break;
        case ACT_ROW: {
            int which = inArg / NUM_TRANS_ROWS;
            int row = inArg % NUM_TRANS_ROWS;

            if( row < mLists[which].num ) {
                loadRecord( mLists[which].records[row],
                            mLists[which].keys[row] );
                }
            break;
            }
        case ACT_PAGE: {
            // arg is list, then direction
            TransList *list = &( mLists[ inArg / 2 ] );

            list->skip += ( inArg % 2 ? 1 : -1 ) * NUM_TRANS_ROWS;
            if( list->skip < 0 ) {
                list->skip = 0;
                }
            fillList( inArg / 2, false );
            break;
            }
        }
    }



static void drawIcon( int inID, doublePair inPos, double inSize ) {
    ObjectRecord *r = inID > 0 ? getObject( inID ) : NULL;

    if( r != NULL ) {
        int maxD = getMaxDiameter( r );

        double zoom = 1;

        if( maxD > inSize ) {
            zoom = inSize / maxD;
            }

        inPos = sub( inPos, mult( getObjectCenterOffset( r ), zoom ) );

        setDrawColor( 1, 1, 1, 1 );
        drawObject( r, 2, inPos, 0, false, false, 20, 0, false,
                    false,
                    getEmptyClothingSet(), zoom );
        }
    }



static void drawText( const char *inText, double inX, double inY,
                      float inR, float inG, float inB,
                      TextAlignment inAlign = alignCenter ) {
    doublePair pos = { inX, inY };
    setDrawColor( inR, inG, inB, 1 );
    smallFont->drawString( inText, pos, inAlign );
    setDrawColor( 1, 1, 1, 1 );
    }



// cut with .. to fit
static char *getShortName( int inID, double inWide ) {
    ObjectRecord *r = inID > 0 ? getObject( inID ) : NULL;

    char *name = stringDuplicate( r != NULL ? r->description : "" );

    int len = strlen( name );

    while( len > 2 && smallFont->measureString( name ) > inWide ) {
        len--;
        name[len] = '\0';
        name[len - 1] = '.';
        name[len - 2] = '.';
        }
    return name;
    }



void EditorTransitionPage::drawRecipe() {
    TransRecord *t = &mCurrentTransition;

    const char *slotNames[4] = { "Actor", "Target",
                                 "New actor", "New target" };

    // only an actor in and out: eating, or a rule for every use of a tool
    char actorOnly = t->target == 0 && t->actor > 0 && t->newActor != 0 &&
        t->newTarget == 0;
    char eating = actorOnly && getFoodValue( t->actor ) > 0;
    char toolRule = actorOnly && ! eating;
    // time does it, so there's no hand
    char timed = mAutoDecayTimeField.isVisible() &&
        ( mAutoDecayTimeField.getInt() != 0 || t->move > 0 );

    for( int i=0; i<4; i++ ) {
        doublePair pos = mPickButtons[i]->getCenter();

        if( i == mCurrentlyReplacing ) {
            setDrawColor( 1, 1, 0, 1 );
            drawSquare( pos, 60 );
            }

        setDrawColor( 1, 1, 1, 1 );
        drawSquare( pos, 50 );

        int id = getObjectByIndex( t, i );

        if( id > 0 ) {
            drawIcon( id, pos, 128 );
            }
        else {
            const char *word = i % 2 == 0 ? "empty hand" : "nothing";

            if( i == 0 && timed ) {
                word = "time";
                }
            else if( i == 2 && timed ) {
                word = "nothing";
                }
            else if( i == 1 && toolRule ) {
                word = "anything";
                }
            else if( i == 1 && eating ) {
                word = "yourself";
                }
            else if( i == 1 && t->actor > 0 && t->newTarget != 0 ) {
                word = "ground";
                }
            else if( i == 3 && toolRule ) {
                word = "as usual";
                }
            drawText( word, pos.x, pos.y, 0.45, 0.45, 0.45 );
            }

        int uses = getNumUses( id );

        char *label = uses > 0
            ? autoSprintf( "%s (%d uses)", slotNames[i], uses )
            : stringDuplicate( slotNames[i] );

        drawText( label, pos.x, pos.y + 87, 0.6, 0.6, 0.6 );
        delete [] label;

        char *name = getShortName( id, 230 );
        drawText( name, pos.x, pos.y + 69, 1, 1, 1 );
        delete [] name;
        }

    setDrawColor( 1, 1, 1, 1 );
    doublePair plusA = { CENTER_X, TOP_Y };
    mainFont->drawString( "+", plusA, alignCenter );
    doublePair plusB = { CENTER_X, BOTTOM_Y };
    mainFont->drawString( "+", plusB, alignCenter );
    doublePair equals = { CENTER_X, 75 };
    mainFont->drawString( "=", equals, alignCenter );


    const char *kind = NULL;

    if( t->target != 0 && isPerson( t->target ) ) {
        kind = "Generic on-person Transition";
        }
    else if( t->target != 0 && t->newActor == 0 && isPerson( t->actor ) ) {
        kind = "Default Transition";
        }
    else if( eating ) {
        kind = "Eating Transition";
        }
    else if( toolRule ) {
        kind = mLastUseActorCheckbox.getToggled() ?
            "Tool rule: covers every last use" :
            "Tool rule: covers every use";
        }
    else if( t->target == 0 && t->actor > 0 &&
             getFoodValue( t->actor ) == 0 && t->newTarget != 0 ) {
        kind = "Use on Bare Ground";
        }

    if( kind != NULL ) {
        drawText( kind, CENTER_X, 342, 1, 1, 1 );
        }
    if( mNote != NULL ) {
        drawText( mNote, CENTER_X, 320, 1, 1, 0 );
        }


    CheckboxButton *checkboxes[6] = {
        &mLastUseActorCheckbox, &mLastUseTargetCheckbox,
        &mReverseUseActorCheckbox, &mReverseUseTargetCheckbox,
        &mNoUseActorCheckbox, &mNoUseTargetCheckbox };
    const char *checkboxNames[3] = { "Last Use", "Reverse Use", "No Use" };

    for( int i=0; i<6; i++ ) {
        if( checkboxes[i]->isVisible() ) {
            doublePair pos = checkboxes[i]->getPosition();
            drawText( checkboxNames[i / 2], pos.x + checkboxSep, pos.y,
                      1, 1, 1, alignLeft );
            }
        }


    if( mAutoDecayTimeField.isVisible() ) {

        if( mAutoDecayTimeField.getInt() < 0 ) {
            int numEpocs = - mAutoDecayTimeField.getInt();

            doublePair pos = mAutoDecayTimeField.getPosition();

            char *displayString = autoSprintf( "(%d epoc%s)", numEpocs,
                                               numEpocs != 1 ? "s" : "" );

            drawText( displayString, pos.x + 38, pos.y, 1, 1, 1, alignLeft );
            delete [] displayString;
            }

        drawText( "Moves", -145, -190, 0.6, 0.6, 0.6, alignRight );

        for( int i=0; i<NUM_MOVE_BUTTONS; i++ ) {
            FloatColor white = { 1, 1, 1, 1 };
            FloatColor chosen = { 1, 0.85, 0.3, 1 };
            char on = ( t->move == i );

            mBoxes.draw( -135 + ( i % 4 ) * 82, -190 - ( i / 4 ) * 22,
                         78, 20, moveButtonNames[i],
                         on ? BOX_CHOSEN : BOX_PLAIN, on ? chosen : white,
                         ACT_MOVEMENT, i, "How it moves when time passes" );
            }
        }
    }



void EditorTransitionPage::drawList( int inWhich, double inTop ) {
    TransList *list = &( mLists[inWhich] );

    FloatColor white = { 1, 1, 1, 1 };

    const char *title = inWhich == 0 ? "MAKES" : "USES";

    setDrawColor( 0.17, 0.2, 0.27, 1 );
    drawRect( LIST_LEFT - 6, inTop - 295,
              LIST_LEFT + LIST_WIDE + 4, inTop + 14 );
    setDrawColor( 1, 1, 1, 1 );

    if( mLastSearchID <= 0 ) {
        drawText( title, LIST_LEFT, inTop, 0.6, 0.6, 0.6, alignLeft );
        drawText( "Pick an object to see these", LIST_LEFT, inTop - 36,
                  0.45, 0.45, 0.45, alignLeft );
        return;
        }

    char *name = getShortName( mLastSearchID, 150 );
    char *heading = autoSprintf( "%s %s (%d)", title, name, list->total );
    delete [] name;

    drawText( heading, LIST_LEFT, inTop, 1, 1, 1, alignLeft );
    delete [] heading;

    if( list->total > NUM_TRANS_ROWS ) {
        mBoxes.draw( LIST_LEFT + LIST_WIDE - 52, inTop, 24, 20, "<",
                     list->skip > 0 ? BOX_PLAIN : BOX_UNUSABLE, white,
                     ACT_PAGE, inWhich * 2, "Earlier transitions" );
        mBoxes.draw( LIST_LEFT + LIST_WIDE - 24, inTop, 24, 20, ">",
                     list->skip + list->num < list->total ?
                     BOX_PLAIN : BOX_UNUSABLE, white,
                     ACT_PAGE, inWhich * 2 + 1, "More transitions" );
        }

    for( int i=0; i<list->num; i++ ) {
        double y = inTop - 40 - i * LIST_ROW;

        TransRecord *r = &( list->records[i] );
        TransKey k = list->keys[i];

        char current = mLoaded && sameKey( k, mLoadedSnapshot.bankKey );

        FloatColor fill = { 0.12, 0.12, 0.12, 1 };
        if( i % 2 == 1 ) {
            fill.r = fill.g = fill.b = 0.18;
            }
        FloatColor hover = { 0.3, 0.3, 0.3, 1 };

        if( current ) {
            fill.r = 0.5;
            fill.g = 0.45;
            fill.b = 0.05;
            hover = fill;
            }

        mBoxes.drawRow( LIST_LEFT, y, LIST_WIDE, LIST_ROW - 2, fill, hover,
                        ACT_ROW, inWhich * NUM_TRANS_ROWS + i,
                        "Click to work on this transition" );

        const double offsets[4] = { 26, 82, 170, 226 };

        for( int s=0; s<4; s++ ) {
            doublePair pos = { LIST_LEFT + offsets[s], y };

            if( list->types[i] == 1 ) {
                setDrawColor( 1, 1, 0.5, 1 );
                }
            else if( list->types[i] == 2 ) {
                setDrawColor( 1, 0.75, 0.75, 1 );
                }
            else {
                setDrawColor( 1, 1, 1, 1 );
                }
            drawSquare( pos, 23 );

            int id = getObjectByIndex( r, s );

            if( id > 0 ) {
                drawIcon( id, pos, 44 );

                if( fabs( mMouseX - pos.x ) <= 23 &&
                    fabs( mMouseY - pos.y ) <= 23 ) {

                    // the person shown stands for any of them
                    if( ( s == 1 && k.target == 0 ) ||
                        ( s == 0 && k.actor == -2 ) ) {
                        mHoverName = "any person";
                        }
                    else {
                        mHoverName = getObject( id )->description;
                        }
                    mHoverPos = pos;
                    }
                }
            else if( s == 0 ) {
                drawText( k.actor == -1 ? "time" : "hand", pos.x, pos.y,
                          0.45, 0.45, 0.45 );
                }
            }

        drawText( "+", LIST_LEFT + 54, y, 1, 1, 1 );
        drawText( "=", LIST_LEFT + 126, y, 1, 1, 1 );
        drawText( "+", LIST_LEFT + 198, y, 1, 1, 1 );

        // tells apart rows that look the same
        double tagY = y + 12;
        if( r->lastUseActor || r->lastUseTarget ) {
            drawText( "last", LIST_LEFT + 263, tagY, 1, 0.85, 0.3,
                      alignLeft );
            tagY -= 12;
            }
        if( r->reverseUseActor || r->reverseUseTarget ) {
            drawText( "rev", LIST_LEFT + 263, tagY, 0.55, 0.75, 1,
                      alignLeft );
            }
        }
    }



typedef struct StatusButton {
        const char *label;
        int action;
        const char *hint;
    } StatusButton;



void EditorTransitionPage::drawStatus() {
    TransValues v;
    getValues( &v );

    int state = getState( v );

    const char *text = "";
    FloatColor color = { 1, 1, 1, 1 };

    StatusButton buttons[4];
    int num = 0;

    StatusButton revert = { "Revert", ACT_REVERT,
                            "Throw away your changes to this transition" };

    switch( state ) {
        case STATE_INCOMPLETE:
            text = "Pick objects to make a transition";
            color.r = color.g = color.b = 0.55;
            if( mLoaded ) {
                buttons[num++] = revert;
                }
            break;
        case STATE_NEW: {
            text = "New, not saved";
            StatusButton b = { "Save", ACT_SAVE,
                               "Save this as a new transition" };
            buttons[num++] = b;
            break;
            }
        case STATE_SAVED: {
            text = "Saved";
            color.r = 0.4;
            color.b = 0.4;
            StatusButton b = { "Delete", ACT_DELETE,
                               "Remove it, everything stays on screen" };
            buttons[num++] = b;
            break;
            }
        case STATE_EDITED: {
            text = "Edited, not saved";
            color.b = 0;
            StatusButton b = { "Update", ACT_SAVE,
                               "Save your changes to this one" };
            buttons[num++] = b;
            buttons[num++] = revert;
            break;
            }
        case STATE_MOVED: {
            text = "Inputs changed";
            color.b = 0;
            StatusButton a = { "Save as new", ACT_SAVE_NEW,
                               "Keep the old one and add this one" };
            StatusButton b = { "Replace", ACT_MOVE,
                               "Takes the place of the one you loaded" };
            buttons[num++] = a;
            buttons[num++] = b;
            buttons[num++] = revert;
            break;
            }
        case STATE_EXISTS: {
            text = "A transition with these inputs already exists";
            color.g = 0.6;
            color.b = 0.2;
            StatusButton a = { "View it", ACT_VIEW,
                               "Load the one that already uses these" };
            StatusButton b = { "Overwrite", ACT_OVERWRITE,
                               "Replace that one with what is shown" };
            buttons[num++] = a;
            buttons[num++] = b;
            if( mLoaded ) {
                buttons[num++] = revert;
                }
            break;
            }
        }

    drawText( text, CENTER_X, -272, color.r, color.g, color.b );

    TransRecord *t = &mCurrentTransition;

    for( int i=0; i<4; i++ ) {
        int id = getObjectByIndex( t, i );
        CategoryRecord *c = id > 0 ? getCategory( id ) : NULL;

        if( c != NULL && c->objectIDSet.size() > 0 ) {
            drawText( c->isPattern ?
                      "Leads a pattern: applies to its variants too" :
                      "Holds a category: affects every member",
                      CENTER_X, -291, 1, 0.75, 0.75 );
            break;
            }
        }

    StatusButton blankButton = { "Blank", ACT_BLANK,
                                 "Empty everything and start over" };
    buttons[num++] = blankButton;

    double wide = 118;
    double left = CENTER_X - num * ( wide + 6 ) / 2.0 + 3;

    for( int i=0; i<num; i++ ) {
        const char *label = buttons[i].label;
        int style = BOX_PLAIN;
        FloatColor c = { 1, 1, 1, 1 };

        if( mConfirm == buttons[i].action ) {
            label = "Really?";
            style = BOX_CALL;
            c.g = 0.45;
            c.b = 0.35;
            }

        mBoxes.draw( left + i * ( wide + 6 ), -320, wide, 28, label, style,
                     c, buttons[i].action, 0, buttons[i].hint );
        }
    }



void EditorTransitionPage::draw( doublePair inViewCenter,
                                 double inViewSize ) {
    mBoxes.start( true );
    mHoverName = "";

    drawRecipe();
    drawList( 0, 296 );
    drawList( 1, -20 );
    drawStatus();

    const char *hint = mBoxes.getHint();

    if( hint != NULL ) {
        drawText( hint, CENTER_X, -348, 1, 1, 0 );
        }

    // last, so it sits over everything
    drawHoverName();
    }



void EditorTransitionPage::drawHoverName() {
    if( mHoverName.size() == 0 ) {
        return;
        }

    double wide = smallFont->measureString( mHoverName.c_str() ) + 16;

    double left = mHoverPos.x - wide / 2;
    if( left + wide > 636 ) {
        left = 636 - wide;
        }
    double y = mHoverPos.y + 34;

    setDrawColor( 1, 0.85, 0.3, 1 );
    drawRect( left, y - 11, left + wide, y + 11 );
    setDrawColor( 0.08, 0.08, 0.08, 1 );
    drawRect( left + 1, y - 10, left + wide - 1, y + 10 );

    drawText( mHoverName.c_str(), left + 8, y, 1, 1, 1, alignLeft );
    }



void EditorTransitionPage::step() {
    updateUseVisible();

    mObjectPicker.setMarkedObject( mLastSearchID );
    mObjectPickerAlt.setMarkedObject( mLastSearchID );
    }



void EditorTransitionPage::makeActive( char inFresh ) {
    if( !inFresh ) {
        return;
        }

    mObjectPicker.redoSearch( false );
    mObjectPickerAlt.redoSearch( false );

    mConfirm = -1;

    // transitions may have changed elsewhere
    redoTransSearches( mLastSearchID, false );
    }



void EditorTransitionPage::pointerMove( float inX, float inY ) {
    mMouseX = inX;
    mMouseY = inY;
    mBoxes.pointerAt( inX, inY );
    }



void EditorTransitionPage::pointerDrag( float inX, float inY ) {
    pointerMove( inX, inY );
    }



void EditorTransitionPage::pointerDown( float inX, float inY ) {
    mBoxes.pointerAt( inX, inY );

    int action, arg;

    if( mBoxes.click( inX, inY, &action, &arg ) ) {
        doBoxAction( action, arg );
        }
    }
