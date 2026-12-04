#include "EditorCategoryTestPage.h"

#include <math.h>
#include <ctype.h>
#include <string.h>

#include "minorGems/game/game.h"
#include "minorGems/game/Font.h"
#include "minorGems/game/drawUtils.h"

#include "minorGems/util/stringUtils.h"

#include "TextField.h"
#include "ObjectPickable.h"

#include "objectBank.h"
#include "categoryBank.h"
#include "importer.h"


extern Font *mainFont;
extern Font *smallFont;


static ObjectPickable objectPickable;


// a bit smaller than mainFont, for the top row
static Font *topFont = NULL;

static Font *getTopFont() {
    if( topFont == NULL ) {
        topFont = new Font( getFontTGAFileName(), 5, 13, false, 13 );
        topFont->setMinimumPositionPrecision( 1 );
        }
    return topFont;
    }


#define TAB_RESULTS 0
#define TAB_TRY 1
#define TAB_WARNINGS 2

#define KIND_OWN 0
#define KIND_MADE 1
#define KIND_REPLACES 2
#define KIND_SKIPPED 3
#define KIND_ROLLS 4

#define FILTER_ALL 0
#define FILTER_MADE 1
#define FILTER_SKIPPED 2

#define LIST_LEFT -630
#define LIST_RIGHT 630
#define LIST_TOP 228
#define LIST_BOTTOM -312
#define ROW_HIGH 52
#define WARN_ROW_HIGH 40
#define FOOTER_Y -334

#define TOP_ROW_Y 300
#define HEADER_Y 258

#define TRY_CELL_Y 150
#define TRY_CELL_HALF 52
#define TRY_TEXT_LEFT -620
#define TRY_TEXT_RIGHT 390

// no object in a try slot
#define TRY_NONE -10

#define NUM_ROLLS 10000



static uint64_t pairKey( int inActor, int inTarget,
                         char inLastUseActor, char inLastUseTarget ) {
    return ( (uint64_t)(uint32_t)( inActor + 2 ) << 34 ) |
           ( (uint64_t)(uint32_t)( inTarget + 2 ) << 2 ) |
           ( inLastUseActor ? 2 : 0 ) | ( inLastUseTarget ? 1 : 0 );
    }



// object names are wrapped in these so drawRich can set them apart
#define NAME_START '\x01'
#define NAME_END '\x02'


static std::string objName( int inID ) {
    ObjectRecord *o = getObject( inID, true );

    if( o == NULL || o->description == NULL ) {
        char *s = autoSprintf( "missing object (%d)", inID );
        std::string name = s;
        delete [] s;
        return name;
        }

    std::string name = o->description;

    while( name.size() > 0 && name[ name.size() - 1 ] == ' ' ) {
        name.erase( name.size() - 1 );
        }
    return std::string( 1, NAME_START ) + name + NAME_END;
    }



static std::string slotName( int inID, int inSlot, int inNewTarget ) {
    if( inID <= 0 ) {
        return importGetTransSlotWord( inID, inSlot, inNewTarget );
        }
    return objName( inID );
    }



static std::string transNames( TransRecord *inT ) {
    return slotName( inT->actor, 0, inT->newTarget ) + " + " +
        slotName( inT->target, 1, inT->newTarget ) + "  =  " +
        slotName( inT->newActor, 2, inT->newTarget ) + " + " +
        slotName( inT->newTarget, 3, inT->newTarget );
    }



static std::string pairNames( int inActor, int inTarget ) {
    return slotName( inActor, 0, 1 ) + " + " + slotName( inTarget, 1, 1 );
    }



static std::string intString( int inValue ) {
    char *s = autoSprintf( "%d", inValue );
    std::string out = s;
    delete [] s;
    return out;
    }



static char sameResult( TransRecord *inA, TransRecord *inB ) {
    return inA->newActor == inB->newActor &&
        inA->newTarget == inB->newTarget &&
        inA->autoDecaySeconds == inB->autoDecaySeconds &&
        inA->reverseUseActor == inB->reverseUseActor &&
        inA->reverseUseTarget == inB->reverseUseTarget &&
        inA->noUseActor == inB->noUseActor &&
        inA->noUseTarget == inB->noUseTarget &&
        inA->move == inB->move;
    }



static std::string sourceText( SimpleVector<CategoryGenStep> *inSteps,
                               CategoryGenStep *inStep ) {
    std::string text = "From  " + transNames( &( inStep->source ) );

    if( inStep->sourceStep == -1 ) {
        text += "   (authored)";
        }
    else {
        text += "   (itself made from " +
            objName( inSteps->getElementDirect( inStep->sourceStep ).
                     categoryID ) + ")";
        }
    return text;
    }



// why a blocked step wasn't made
static std::string blockedReason( SimpleVector<CategoryGenStep> *inSteps,
                                  CategoryGenStep *inStep ) {
    std::string pair = pairNames( inStep->otherActor, inStep->otherTarget );

    if( inStep->otherStep == -1 ) {
        return pair + " already has an authored transition";
        }

    int otherCat = inSteps->getElementDirect( inStep->otherStep ).categoryID;

    if( otherCat == inStep->categoryID ) {
        return "this category already made " + pair;
        }
    return objName( otherCat ) + " already made " + pair;
    }



static std::string stepReason( SimpleVector<CategoryGenStep> *inSteps,
                               int inIndex, char inObjectView ) {
    CategoryGenStep *s = inSteps->getElement( inIndex );

    std::string text;

    if( inObjectView ) {
        text = "from " + objName( s->categoryID );
        if( s->patternIndex != -1 ) {
            text += ", pattern slot " + intString( s->patternIndex );
            }
        }
    else if( s->patternIndex != -1 ) {
        text = "pattern slot " + intString( s->patternIndex ) + ": " +
            objName( s->memberID );
        }
    else {
        text = "for " + objName( s->memberID );
        }

    if( s->outcome == CATGEN_REPLACED ) {
        if( s->otherStep == -1 ) {
            text += ", overwrites the transition authored for this pair";
            }
        else {
            text += ", overwrites the one made from " +
                objName( inSteps->getElementDirect( s->otherStep ).
                         categoryID );
            }
        }
    else if( s->outcome == CATGEN_BLOCKED ) {
        text += ",  skipped: " + blockedReason( inSteps, s );
        }
    return text;
    }



static int stepKind( CategoryGenStep *inStep ) {
    if( inStep->outcome == CATGEN_REPLACED ) {
        return KIND_REPLACES;
        }
    if( inStep->outcome == CATGEN_BLOCKED ) {
        return KIND_SKIPPED;
        }
    return KIND_MADE;
    }



static void setIDs( CatTestRow *inRow, TransRecord *inT ) {
    inRow->ids[0] = inT->actor;
    inRow->ids[1] = inT->target;
    inRow->ids[2] = inT->newActor;
    inRow->ids[3] = inT->newTarget;
    }



static CatTestRow stepRow( SimpleVector<CategoryGenStep> *inSteps,
                           int inIndex, char inObjectView ) {
    CategoryGenStep *s = inSteps->getElement( inIndex );

    CatTestRow r;
    setIDs( &r, &( s->trans ) );
    r.kind = stepKind( s );
    r.step = inIndex;
    r.names = transNames( &( s->trans ) );
    r.reason = stepReason( inSteps, inIndex, inObjectView );
    r.detail = sourceText( inSteps, s );
    return r;
    }



static CatTestRow authoredRow( TransRecord *inT, int inKind,
                               const char *inReason ) {
    CatTestRow r;
    setIDs( &r, inT );
    r.kind = inKind;
    r.step = -1;
    r.names = transNames( inT );
    r.reason = inReason;
    r.detail = "Authored:  " + transNames( inT );
    return r;
    }



// everything categories add up to in the editor's bank, for listing them
static void getAllCategoryIDs( std::vector<int> *outIDs ) {
    int numObjects;
    ObjectRecord **objects = getAllObjects( &numObjects );

    for( int i=0; i<numObjects; i++ ) {
        CategoryRecord *c = getCategory( objects[i]->id );

        if( c != NULL && c->objectIDSet.size() > 0 ) {
            outIDs->push_back( objects[i]->id );
            }
        }
    delete [] objects;
    }



static std::string categoryKindName( CategoryRecord *inCat ) {
    if( inCat->isPattern ) {
        return "pattern";
        }
    if( inCat->isProbabilitySet ) {
        return "prob set";
        }
    return "category";
    }



static char isAbstract( int inID ) {
    ObjectRecord *o = getObject( inID, true );
    return o != NULL && o->description != NULL && o->description[0] == '@';
    }



EditorCategoryTestPage::EditorCategoryTestPage()
        : mObjectPicker( &objectPickable, +510, 60 ),
          mBackButton( getTopFont(), -470, TOP_ROW_Y, "Categories" ),
          mResultsTabButton( getTopFont(), -250, TOP_ROW_Y, "Results" ),
          mTryTabButton( getTopFont(), -137, TOP_ROW_Y, "Try it" ),
          mWarningsTabButton( getTopFont(), 22, TOP_ROW_Y, "Warnings" ),
          mFilterButton( smallFont, 330, HEADER_Y, "Show: all" ),
          mSearchField( smallFont, 205, HEADER_Y, 7, false, "Search" ),
          mAllWarningsButton( smallFont, 330, HEADER_Y,
                              "Show: all categories" ),
          mPrevButton( smallFont, 480, HEADER_Y, "Prev" ),
          mNextButton( smallFont, 560, HEADER_Y, "Next" ),
          mEmptyHandButton( smallFont, -560, 50, "Empty hand" ),
          mTimeButton( smallFont, -450, 50, "Time" ),
          mSwapButton( smallFont, -380, 50, "Swap" ),
          mClearButton( smallFont, -305, 50, "Clear" ),
          mTab( TAB_RESULTS ),
          mCategoryID( -1 ),
          mObjectID( -1 ),
          mFilter( FILTER_ALL ),
          mShowAllWarnings( false ),
          mScroll( 0 ),
          mHoverRow( -1 ),
          mTryActor( TRY_NONE ),
          mTryTarget( TRY_NONE ),
          mTrySlot( 0 ) {

    addComponent( &mObjectPicker );
    addComponent( &mBackButton );
    addComponent( &mResultsTabButton );
    addComponent( &mTryTabButton );
    addComponent( &mWarningsTabButton );
    addComponent( &mFilterButton );
    addComponent( &mSearchField );
    addComponent( &mAllWarningsButton );
    addComponent( &mPrevButton );
    addComponent( &mNextButton );
    addComponent( &mEmptyHandButton );
    addComponent( &mTimeButton );
    addComponent( &mSwapButton );
    addComponent( &mClearButton );

    mObjectPicker.addActionListener( this );
    mBackButton.addActionListener( this );
    mResultsTabButton.addActionListener( this );
    mTryTabButton.addActionListener( this );
    mWarningsTabButton.addActionListener( this );
    mFilterButton.addActionListener( this );
    mSearchField.addActionListener( this );
    mSearchField.setFireOnAnyTextChange( true );
    mAllWarningsButton.addActionListener( this );
    mPrevButton.addActionListener( this );
    mNextButton.addActionListener( this );
    mEmptyHandButton.addActionListener( this );
    mTimeButton.addActionListener( this );
    mSwapButton.addActionListener( this );
    mClearButton.addActionListener( this );

    updateVisible();
    }



EditorCategoryTestPage::~EditorCategoryTestPage() {
    if( topFont != NULL ) {
        delete topFont;
        topFont = NULL;
        }
    }



void EditorCategoryTestPage::setSubject( int inCategoryID, int inObjectID ) {
    if( inCategoryID != mCategoryID || inObjectID != mObjectID ) {
        mScroll = 0;
        mSearchField.setText( "" );
        }
    mCategoryID = inCategoryID;
    mObjectID = inObjectID;

    if( mObjectID != -1 ) {
        mCategoryID = -1;
        }
    }



void EditorCategoryTestPage::makeActive( char inFresh ) {
    if( !inFresh ) {
        return;
        }

    if( mTryActor > 0 && getObject( mTryActor, true ) == NULL ) {
        mTryActor = TRY_NONE;
        }
    if( mTryTarget > 0 && getObject( mTryTarget, true ) == NULL ) {
        mTryTarget = TRY_NONE;
        }

    rebuild();

    mObjectPicker.redoSearch( false );
    updateVisible();
    }



void EditorCategoryTestPage::rebuild() {
    mSteps.deleteAll();
    mMadeByKey.clear();
    mBlockedByKey.clear();

    simulateCategoryTransitions( &mSteps );

    for( int i=0; i<mSteps.size(); i++ ) {
        TransRecord *t = &( mSteps.getElement( i )->trans );

        uint64_t key = pairKey( t->actor, t->target,
                                t->lastUseActor, t->lastUseTarget );

        if( mSteps.getElementDirect( i ).outcome == CATGEN_BLOCKED ) {
            mBlockedByKey[ key ].push_back( i );
            }
        else {
            mMadeByKey[ key ] = i;
            }
        }

    buildRows();
    buildWarnings();
    }



void EditorCategoryTestPage::buildRows() {
    mAllRows.clear();
    mSummary = "";

    if( mObjectID != -1 && getObject( mObjectID, true ) != NULL ) {
        int own = 0;
        int made = 0;
        int skipped = 0;

        SimpleVector<TransRecord*> *uses = getAllUses( mObjectID );

        if( uses != NULL ) {
            for( int i=0; i<uses->size(); i++ ) {
                mAllRows.push_back(
                    authoredRow( uses->getElementDirect( i ), KIND_OWN,
                                 "its own transition" ) );
                own++;
                }
            }

        for( int i=0; i<mSteps.size(); i++ ) {
            TransRecord *t = &( mSteps.getElement( i )->trans );

            if( t->actor == mObjectID || t->target == mObjectID ) {
                mAllRows.push_back( stepRow( &mSteps, i, true ) );

                if( mSteps.getElementDirect( i ).outcome == CATGEN_BLOCKED ) {
                    skipped++;
                    }
                else {
                    made++;
                    }
                }
            }

        mSummary = objName( mObjectID ) + ":  " + intString( own ) +
            " own,  " + intString( made ) + " from categories,  " +
            intString( skipped ) + " skipped.";

        int numCats = getNumCategoriesForObject( mObjectID );

        if( numCats > 0 ) {
            mSummary += "   In: ";
            for( int c=0; c<numCats; c++ ) {
                if( c > 0 ) {
                    mSummary += ", ";
                    }
                mSummary += objName( getCategoryForObject( mObjectID, c ) );
                }
            }
        }
    else if( mCategoryID != -1 && getCategory( mCategoryID ) != NULL &&
             getCategory( mCategoryID )->objectIDSet.size() > 0 ) {

        CategoryRecord *cat = getCategory( mCategoryID );

        if( cat->isProbabilitySet ) {
            SimpleVector<TransRecord*> *produces =
                getAllProduces( mCategoryID );

            if( produces != NULL ) {
                for( int i=0; i<produces->size(); i++ ) {
                    TransRecord *t = produces->getElementDirect( i );

                    if( t->newActor == mCategoryID ||
                        t->newTarget == mCategoryID ) {
                        mAllRows.push_back(
                            authoredRow( t, KIND_ROLLS,
                                         "the result is rolled from this "
                                         "set, see Try it for the odds" ) );
                        }
                    }
                }

            mSummary = objName( mCategoryID ) + ":  prob set,  " +
                intString( cat->objectIDSet.size() ) + " members,  " +
                "a result in " + intString( (int)mAllRows.size() ) +
                " transitions.";
            }
        else {
            int made = 0;
            int replaced = 0;
            int skipped = 0;

            for( int i=0; i<mSteps.size(); i++ ) {
                CategoryGenStep *s = mSteps.getElement( i );

                char include = false;

                if( cat->isPattern ) {
                    include = s->patternIndex != -1 &&
                        ( s->source.actor == mCategoryID ||
                          s->source.target == mCategoryID ||
                          s->source.newActor == mCategoryID ||
                          s->source.newTarget == mCategoryID );
                    }
                else {
                    include = s->patternIndex == -1 &&
                        s->categoryID == mCategoryID;
                    }

                if( include ) {
                    mAllRows.push_back( stepRow( &mSteps, i, false ) );

                    if( s->outcome == CATGEN_ADDED ) {
                        made++;
                        }
                    else if( s->outcome == CATGEN_REPLACED ) {
                        replaced++;
                        }
                    else {
                        skipped++;
                        }
                    }
                }

            int numUses = 0;
            SimpleVector<TransRecord*> *uses = getAllUses( mCategoryID );
            if( uses != NULL ) {
                numUses = uses->size();
                }

            mSummary = objName( mCategoryID ) + ":  " +
                categoryKindName( cat ) + ",  " +
                intString( cat->objectIDSet.size() ) + " members,  " +
                intString( numUses ) + " transitions.  Made " +
                intString( made ) + ",  overwrote " + intString( replaced ) +
                ",  skipped " + intString( skipped ) + ".";
            }
        }
    else {
        mSummary = "Pick a category or an object on the category page "
            "to see what it makes.";
        }

    applyFilter();
    }



static std::string toLowerPlain( const std::string &inText ) {
    std::string out;
    for( size_t i=0; i<inText.size(); i++ ) {
        char c = inText[i];
        if( c == NAME_START || c == NAME_END ) {
            continue;
            }
        out += (char)tolower( (unsigned char)c );
        }
    return out;
    }



void EditorCategoryTestPage::applyFilter() {
    mRows.clear();

    char *searchText = mSearchField.getText();
    std::string search = toLowerPlain( searchText );
    delete [] searchText;

    while( search.size() > 0 && search[ search.size() - 1 ] == ' ' ) {
        search.erase( search.size() - 1 );
        }

    for( size_t i=0; i<mAllRows.size(); i++ ) {
        int kind = mAllRows[i].kind;

        char show = true;

        if( mFilter == FILTER_MADE ) {
            show = ( kind != KIND_SKIPPED );
            }
        else if( mFilter == FILTER_SKIPPED ) {
            show = ( kind == KIND_SKIPPED || kind == KIND_REPLACES );
            }

        if( show && search.size() > 0 ) {
            CatTestRow *r = &( mAllRows[i] );

            std::string text = toLowerPlain( r->names + " " + r->reason );
            for( int k=0; k<4; k++ ) {
                text += " " + intString( r->ids[k] );
                }
            show = ( text.find( search ) != std::string::npos );
            }

        if( show ) {
            mRows.push_back( mAllRows[i] );
            }
        }

    const char *labels[3] =
        { "Show: all", "Show: made", "Show: skipped" };
    mFilterButton.setLabelText( labels[ mFilter ] );

    if( mScroll > (int)mRows.size() - 1 ) {
        mScroll = 0;
        }
    }



static void addWarning( std::vector<CatTestWarning> *inList,
                        char inSerious, std::string inText,
                        int inIDA, int inIDB = -1, int inIDC = -1 ) {
    CatTestWarning w;
    w.serious = inSerious;
    w.text = inText;
    w.ids.push_back( inIDA );
    if( inIDB != -1 ) {
        w.ids.push_back( inIDB );
        }
    if( inIDC != -1 ) {
        w.ids.push_back( inIDC );
        }
    inList->push_back( w );
    }



void EditorCategoryTestPage::buildWarnings() {
    mWarnings.clear();

    std::vector<CatTestWarning> list;

    std::vector<int> catIDs;
    getAllCategoryIDs( &catIDs );

    // transitions that involve a pattern, checked once each
    std::vector<TransRecord*> patternTrans;
    std::unordered_map<TransRecord*, char> seenTrans;

    for( size_t c=0; c<catIDs.size(); c++ ) {
        int p = catIDs[c];
        CategoryRecord *cat = getCategory( p );
        std::string name = objName( p );

        SimpleVector<TransRecord*> *uses = getAllUses( p );
        SimpleVector<TransRecord*> *produces = getAllProduces( p );

        int numAsInput = 0;
        if( uses != NULL ) {
            for( int i=0; i<uses->size(); i++ ) {
                TransRecord *t = uses->getElementDirect( i );
                if( t->actor == p || t->target == p ) {
                    numAsInput++;
                    }
                }
            }

        int numAsResult = 0;
        if( produces != NULL ) {
            for( int i=0; i<produces->size(); i++ ) {
                TransRecord *t = produces->getElementDirect( i );
                if( t->newActor == p || t->newTarget == p ) {
                    numAsResult++;

                    if( ! cat->isPattern && ! cat->isProbabilitySet &&
                        t->actor != p && t->target != p &&
                        isAbstract( p ) ) {
                        addWarning(
                            &list, true,
                            transNames( t ) + ":  the result is the "
                            "abstract object " + name + " itself, "
                            "the category does not swap it for a member.",
                            p );
                        }
                    }
                }
            }

        if( cat->isProbabilitySet ) {
            if( numAsInput > 0 ) {
                addWarning( &list, true,
                            name + " is a prob set, but " +
                            intString( numAsInput ) +
                            " transitions use it as actor or target. "
                            "Prob sets only work as results, so these "
                            "never apply to its members.", p );
                }
            if( numAsResult == 0 ) {
                addWarning( &list, false,
                            name + " is a prob set, but no transition "
                            "has it as a result, so it is never rolled.",
                            p );
                }

            float sum = 0;
            for( int i=0; i<cat->objectWeights.size(); i++ ) {
                float w = cat->objectWeights.getElementDirect( i );
                sum += w;

                if( w <= 0 ) {
                    addWarning( &list, false,
                                objName( cat->objectIDSet.
                                         getElementDirect( i ) ) +
                                " has weight 0 in " + name +
                                ", so it is never picked.",
                                p, cat->objectIDSet.getElementDirect( i ) );
                    }
                }

            if( fabs( sum - 1.0f ) > 0.001f ) {
                char *s = autoSprintf( "%.3f", sum );
                addWarning( &list, true,
                            name + ":  weights add up to " + s +
                            ", not 1.  Rolls past the total fall back to "
                            "the parent object itself.", p );
                delete [] s;
                }
            }
        else if( cat->isPattern ) {
            if( numAsInput == 0 ) {
                addWarning( &list, false,
                            name + " is a pattern, but no transition uses "
                            "it as actor or target, so nothing is made "
                            "from it.", p );
                }
            }
        else if( numAsInput == 0 ) {
            addWarning( &list, false,
                        name + " has no transitions of its own, so "
                        "this category makes nothing.", p );
            }

        if( ! cat->isPattern ) {
            for( int i=0; i<cat->objectIDSet.size(); i++ ) {
                int m = cat->objectIDSet.getElementDirect( i );
                CategoryRecord *mCat = getCategory( m );

                if( mCat != NULL && ! mCat->isPattern &&
                    mCat->objectIDSet.size() > 0 ) {
                    addWarning( &list, true,
                                objName( m ) + " is a member of " + name +
                                " but is a category itself.  Categories "
                                "don't nest, its own members get nothing "
                                "from " + name + ".", p, m );
                    }
                }
            }

        if( cat->isPattern ) {
            SimpleVector<TransRecord*> *lists[2] = { uses, produces };

            for( int l=0; l<2; l++ ) {
                if( lists[l] == NULL ) {
                    continue;
                    }
                for( int i=0; i<lists[l]->size(); i++ ) {
                    TransRecord *t = lists[l]->getElementDirect( i );
                    if( seenTrans.find( t ) == seenTrans.end() ) {
                        seenTrans[ t ] = true;
                        patternTrans.push_back( t );
                        }
                    }
                }
            }
        }


    // the same checks the game makes before filling out a pattern
    for( size_t i=0; i<patternTrans.size(); i++ ) {
        TransRecord *t = patternTrans[i];

        int ids[4] = { t->actor, t->target, t->newActor, t->newTarget };

        CategoryRecord *firstCat = NULL;
        int firstID = -1;
        char inputApplies = false;
        char anyPattern = false;

        for( int n=0; n<4; n++ ) {
            if( ids[n] <= 0 ) {
                continue;
                }
            CategoryRecord *c = getCategory( ids[n] );

            if( c == NULL || ! c->isPattern ) {
                continue;
                }
            anyPattern = true;

            if( firstCat == NULL ) {
                firstCat = c;
                firstID = ids[n];
                }
            else if( c->objectIDSet.size() != firstCat->objectIDSet.size() ) {
                addWarning( &list, true,
                            transNames( t ) + ":  pattern " +
                            objName( ids[n] ) + " has " +
                            intString( c->objectIDSet.size() ) +
                            " members but " + objName( firstID ) + " has " +
                            intString( firstCat->objectIDSet.size() ) +
                            ", so " + objName( ids[n] ) +
                            " is left as it is.",
                            ids[n], firstID );
                continue;
                }

            if( n < 2 ) {
                inputApplies = true;
                }
            }

        if( anyPattern && ! inputApplies ) {
            addWarning( &list, false,
                        transNames( t ) + ":  a pattern is only in the "
                        "result, so nothing is made from it.", firstID );
            }
        }


    // from the expansion itself
    std::unordered_map<std::string, char> seenShadow;

    for( int i=0; i<mSteps.size(); i++ ) {
        CategoryGenStep *s = mSteps.getElement( i );

        if( s->otherStep == -1 ) {
            if( s->outcome == CATGEN_REPLACED ) {
                addWarning( &list, true,
                            objName( s->categoryID ) + " overwrites the "
                            "transition authored for " +
                            pairNames( s->trans.actor, s->trans.target ) +
                            ", made from  " +
                            transNames( &( s->source ) ) + ".",
                            s->categoryID, s->memberID );
                }
            continue;
            }

        if( s->outcome == CATGEN_ADDED ) {
            continue;
            }

        CategoryGenStep *other = mSteps.getElement( s->otherStep );

        if( other->categoryID == s->categoryID ||
            sameResult( &( s->trans ), &( other->trans ) ) ) {
            continue;
            }

        if( s->outcome == CATGEN_REPLACED ) {
            addWarning( &list, true,
                        objName( s->categoryID ) + " overwrites the " +
                        pairNames( s->trans.actor, s->trans.target ) +
                        " transition made from " +
                        objName( other->categoryID ) + ".",
                        s->categoryID, other->categoryID, s->memberID );
            continue;
            }

        // blocked by another category's result:  first one in wins
        std::string key = intString( s->memberID ) + "_" +
            intString( s->categoryID ) + "_" +
            intString( other->categoryID );

        if( seenShadow.find( key ) != seenShadow.end() ) {
            continue;
            }
        seenShadow[ key ] = true;

        addWarning( &list, true,
                    objName( s->memberID ) + " gets " +
                    pairNames( other->trans.actor, other->trans.target ) +
                    " from both " + objName( other->categoryID ) +
                    " and " + objName( s->categoryID ) +
                    " with different results.  " +
                    objName( other->categoryID ) + " wins now, but which "
                    "one wins depends on the order category files load.",
                    s->categoryID, other->categoryID, s->memberID );
        }


    for( int pass=0; pass<2; pass++ ) {
        for( size_t i=0; i<list.size(); i++ ) {
            if( list[i].serious == ( pass == 0 ) ) {
                mWarnings.push_back( list[i] );
                }
            }
        }

    mShownWarnings.clear();

    int subject = mObjectID != -1 ? mObjectID : mCategoryID;

    for( size_t i=0; i<mWarnings.size(); i++ ) {
        char show = mShowAllWarnings || subject == -1;

        for( size_t k=0; !show && k<mWarnings[i].ids.size(); k++ ) {
            if( mWarnings[i].ids[k] == subject ) {
                show = true;
                }
            }
        if( show ) {
            mShownWarnings.push_back( i );
            }
        }

    char *label = autoSprintf( "Warnings (%d)", (int)mShownWarnings.size() );
    mWarningsTabButton.setLabelText( label );
    delete [] label;

    mAllWarningsButton.setLabelText(
        mShowAllWarnings ? "Show: all categories" : "Show: this one" );
    }



void EditorCategoryTestPage::updateVisible() {
    mObjectPicker.setVisible( mTab == TAB_TRY );
    mEmptyHandButton.setVisible( mTab == TAB_TRY );
    mTimeButton.setVisible( mTab == TAB_TRY );
    mSwapButton.setVisible( mTab == TAB_TRY );
    mClearButton.setVisible( mTab == TAB_TRY );

    mFilterButton.setVisible( mTab == TAB_RESULTS );
    mSearchField.setVisible( mTab == TAB_RESULTS );
    if( mTab != TAB_RESULTS && mSearchField.isFocused() ) {
        mSearchField.unfocus();
        }
    mAllWarningsButton.setVisible( mTab == TAB_WARNINGS );

    char list = ( mTab != TAB_TRY );
    mPrevButton.setVisible( list && mScroll > 0 );
    mNextButton.setVisible( list &&
                            mScroll + getRowsPerPage() < getNumListed() );
    }



int EditorCategoryTestPage::getNumListed() {
    if( mTab == TAB_WARNINGS ) {
        return (int)mShownWarnings.size();
        }
    return (int)mRows.size();
    }



int EditorCategoryTestPage::getRowsPerPage() {
    int high = ( mTab == TAB_WARNINGS ) ? WARN_ROW_HIGH : ROW_HIGH;
    return ( LIST_TOP - LIST_BOTTOM ) / high;
    }



void EditorCategoryTestPage::scrollBy( int inAmount ) {
    mScroll += inAmount;

    int max = getNumListed() - getRowsPerPage();
    if( mScroll > max ) {
        mScroll = max;
        }
    if( mScroll < 0 ) {
        mScroll = 0;
        }
    updateVisible();
    }



void EditorCategoryTestPage::actionPerformed( GUIComponent *inTarget ) {
    if( inTarget == &mBackButton ) {
        setSignal( "categoryEditor" );
        }
    else if( inTarget == &mResultsTabButton ||
             inTarget == &mTryTabButton ||
             inTarget == &mWarningsTabButton ) {
        if( inTarget == &mResultsTabButton ) {
            mTab = TAB_RESULTS;
            }
        else if( inTarget == &mTryTabButton ) {
            mTab = TAB_TRY;
            }
        else {
            mTab = TAB_WARNINGS;
            }
        mScroll = 0;
        mHoverRow = -1;
        updateVisible();
        }
    else if( inTarget == &mSearchField ) {
        mScroll = 0;
        mHoverRow = -1;
        applyFilter();
        updateVisible();
        }
    else if( inTarget == &mFilterButton ) {
        mFilter = ( mFilter + 1 ) % 3;
        mScroll = 0;
        applyFilter();
        updateVisible();
        }
    else if( inTarget == &mAllWarningsButton ) {
        mShowAllWarnings = ! mShowAllWarnings;
        mScroll = 0;
        buildWarnings();
        updateVisible();
        }
    else if( inTarget == &mPrevButton ) {
        scrollBy( - getRowsPerPage() );
        }
    else if( inTarget == &mNextButton ) {
        scrollBy( getRowsPerPage() );
        }
    else if( inTarget == &mObjectPicker ) {
        int id = mObjectPicker.getSelectedObject();

        if( id != -1 ) {
            if( mTrySlot == 0 ) {
                mTryActor = id;
                mTrySlot = 1;
                }
            else {
                mTryTarget = id;
                }
            }
        }
    else if( inTarget == &mEmptyHandButton ) {
        mTryActor = 0;
        mTrySlot = 1;
        }
    else if( inTarget == &mTimeButton ) {
        mTryActor = -1;
        mTrySlot = 1;
        }
    else if( inTarget == &mSwapButton ) {
        if( mTryActor > 0 || mTryActor == TRY_NONE ) {
            int temp = mTryActor;
            mTryActor = mTryTarget;
            mTryTarget = temp;
            }
        }
    else if( inTarget == &mClearButton ) {
        mTryActor = TRY_NONE;
        mTryTarget = TRY_NONE;
        mTrySlot = 0;
        }
    }



static void drawText( const char *inText, double inX, double inY,
                      TextAlignment inAlign = alignLeft ) {
    doublePair pos = { inX, inY };
    smallFont->drawString( inText, pos, inAlign );
    }



static FloatColor textColor = { 1, 1, 1, 1 };

// for UI text, remembered so drawRich can switch back after a name
static void setTextColor( float inR, float inG, float inB, float inA ) {
    textColor.r = inR;
    textColor.g = inG;
    textColor.b = inB;
    textColor.a = inA;
    setDrawColor( inR, inG, inB, inA );
    }



typedef struct RichToken {
        std::string text;
        char isName;
        char spaceBefore;
        double width;
    } RichToken;


static void tokenize( const std::string &inText,
                      std::vector<RichToken> *outTokens ) {
    RichToken t = { "", false, false, 0 };
    char inName = false;
    char space = false;

    for( size_t i=0; i<=inText.size(); i++ ) {
        char c = ( i < inText.size() ) ? inText[i] : ' ';

        if( c == ' ' || c == NAME_START || c == NAME_END ) {
            if( t.text.size() > 0 ) {
                t.width = smallFont->measureString( t.text.c_str() );
                outTokens->push_back( t );
                }
            t.text = "";
            t.isName = inName;
            t.spaceBefore = space;

            if( c == ' ' ) {
                space = true;
                t.spaceBefore = true;
                }
            else {
                inName = ( c == NAME_START );
                t.isName = inName;
                }
            continue;
            }

        if( t.text.size() == 0 ) {
            t.isName = inName;
            t.spaceBefore = space;
            }
        t.text += c;
        space = false;
        }
    }


static double getSpaceWidth() {
    return smallFont->measureString( "a a" ) - smallFont->measureString( "aa" );
    }



// space before inT on a line, a little extra where a chip meets text
static double tokenGap( RichToken *inPrev, RichToken *inT,
                        double inSpaceWidth ) {
    if( inPrev == NULL ) {
        return 0;
        }
    if( inT->spaceBefore ) {
        return inSpaceWidth;
        }
    if( inPrev->isName != inT->isName ) {
        return 6;
        }
    return 0;
    }



// text with object names on a chip, wrapped to at most inMaxLines lines
// of inWidth, the last one cut short with ..
// returns the number of lines drawn
static int drawRich( const std::string &inText, double inX, double inY,
                     double inWidth, int inMaxLines,
                     double inLineHeight = 16, char inDraw = true ) {
    std::vector<RichToken> tokens;
    tokenize( inText, &tokens );

    double spaceWidth = getSpaceWidth();
    double dotsWidth = smallFont->measureString( ".." );

    // split into lines
    std::vector< std::vector<RichToken> > lines;
    std::vector<RichToken> line;
    double x = 0;
    char cut = false;

    for( size_t i=0; i<tokens.size(); i++ ) {
        RichToken t = tokens[i];
        double gap = tokenGap( line.size() > 0 ? &( line.back() ) : NULL,
                               &t, spaceWidth );

        if( line.size() > 0 && x + gap + t.width > inWidth ) {
            if( (int)lines.size() == inMaxLines - 1 ) {
                cut = true;
                break;
                }
            lines.push_back( line );
            line.clear();
            x = 0;
            gap = 0;
            }
        line.push_back( t );
        x += gap + t.width;
        }
    if( line.size() > 0 ) {
        lines.push_back( line );
        }

    // shorten the last line if it ran over
    if( lines.size() > 0 ) {
        std::vector<RichToken> *last = &( lines[ lines.size() - 1 ] );

        double total = 0;
        for( size_t i=0; i<last->size(); i++ ) {
            total += tokenGap( i > 0 ? &( (*last)[i-1] ) : NULL,
                               &( (*last)[i] ), spaceWidth ) +
                (*last)[i].width;
            }

        if( cut || total > inWidth ) {
            while( last->size() > 0 && total + dotsWidth > inWidth ) {
                RichToken *t = &( (*last)[ last->size() - 1 ] );

                if( t->text.size() <= 1 ) {
                    total -= t->width +
                        tokenGap( last->size() > 1 ?
                                  &( (*last)[ last->size() - 2 ] ) : NULL,
                                  t, spaceWidth );
                    last->pop_back();
                    continue;
                    }
                t->text.erase( t->text.size() - 1 );
                double w = smallFont->measureString( t->text.c_str() );
                total -= t->width - w;
                t->width = w;
                }
            if( last->size() > 0 ) {
                (*last)[ last->size() - 1 ].text += "..";
                (*last)[ last->size() - 1 ].width += dotsWidth;
                }
            }
        }

    if( ! inDraw ) {
        return (int)lines.size();
        }

    double y = inY;

    for( size_t l=0; l<lines.size(); l++ ) {
        x = inX;

        for( size_t i=0; i<lines[l].size(); i++ ) {
            RichToken *t = &( lines[l][i] );

            double gap = tokenGap( i > 0 ? &( lines[l][i-1] ) : NULL,
                                   t, spaceWidth );

            if( t->isName ) {
                // one chip across a run of name words
                char joinsPrev = ( i > 0 && lines[l][i-1].isName );

                setDrawColor( 0.2, 0.27, 0.45, 1 );
                drawRect( joinsPrev ? x : x + gap - 3, y - 8,
                          x + gap + t->width + 3, y + 8 );

                setDrawColor( 1, 0.95, 0.75, 1 );
                }
            else {
                setDrawColor( textColor.r, textColor.g, textColor.b,
                              textColor.a );
                }

            doublePair pos = { x + gap, y };
            smallFont->drawString( t->text.c_str(), pos, alignLeft );

            x += gap + t->width;
            }
        y -= inLineHeight;
        }

    setDrawColor( textColor.r, textColor.g, textColor.b, textColor.a );

    return (int)lines.size();
    }



static void drawObjectInBox( int inID, doublePair inCenter, double inSize ) {
    ObjectRecord *o = getObject( inID, true );

    if( o == NULL ) {
        return;
        }

    double zoom = 1;
    int maxD = getMaxDiameter( o );

    if( maxD > inSize ) {
        zoom = inSize / maxD;
        }

    doublePair pos = sub( inCenter, mult( getObjectCenterOffset( o ), zoom ) );

    drawObject( o, 2, pos, 0, false, false, 20, 0, false, false,
                getEmptyClothingSet(), zoom );
    }



// a slot of a transition, special IDs drawn as words
static void drawCell( int inID, int inSlot, int inNewTarget,
                      doublePair inCenter, double inHalfW, double inHalfH,
                      char inHighlight = false ) {
    if( inHighlight ) {
        setTextColor( 1, 1, 0, 1 );
        }
    else {
        setTextColor( 0.45, 0.45, 0.45, 1 );
        }
    drawRect( inCenter, inHalfW, inHalfH );

    setTextColor( 0.7, 0.7, 0.7, 1 );
    drawRect( inCenter, inHalfW - 2, inHalfH - 2 );

    if( inID > 0 ) {
        drawObjectInBox( inID, inCenter, 2 * inHalfH - 4 );
        }
    else if( inID != TRY_NONE ) {
        setTextColor( 0, 0, 0, 1 );

        std::string word = importGetTransSlotWord( inID, inSlot, inNewTarget );
        size_t space = word.find( ' ' );

        if( space != std::string::npos &&
            smallFont->measureString( word.c_str() ) > 2 * inHalfW - 6 ) {
            // two lines in a small cell
            drawText( word.substr( 0, space ).c_str(),
                      inCenter.x, inCenter.y + 7, alignCenter );
            drawText( word.substr( space + 1 ).c_str(),
                      inCenter.x, inCenter.y - 7, alignCenter );
            }
        else {
            drawText( word.c_str(), inCenter.x, inCenter.y, alignCenter );
            }
        }
    }



static void setKindColor( int inKind ) {
    switch( inKind ) {
        case KIND_OWN:
            setTextColor( 0.6, 0.8, 1, 1 );
            break;
        case KIND_MADE:
            setTextColor( 0.5, 1, 0.5, 1 );
            break;
        case KIND_REPLACES:
            setTextColor( 1, 0.7, 0.3, 1 );
            break;
        case KIND_ROLLS:
            setTextColor( 0.85, 0.65, 1, 1 );
            break;
        default:
            setTextColor( 0.65, 0.65, 0.65, 1 );
            break;
        }
    }



static const char *kindLabel( int inKind ) {
    switch( inKind ) {
        case KIND_OWN:
            return "OWN";
        case KIND_MADE:
            return "MADE";
        case KIND_REPLACES:
            return "OVERWRITES";
        case KIND_ROLLS:
            return "ROLLS";
        default:
            return "SKIPPED";
        }
    }



void EditorCategoryTestPage::draw( doublePair inViewCenter,
                                   double inViewSize ) {
    // underline the open tab
    TextButton *tabs[3] =
        { &mResultsTabButton, &mTryTabButton, &mWarningsTabButton };

    doublePair tabPos = tabs[ mTab ]->getPosition();
    setTextColor( 1, 1, 0, 1 );
    drawRect( tabPos.x - tabs[ mTab ]->getWidth() / 2, tabPos.y - 21,
              tabPos.x + tabs[ mTab ]->getWidth() / 2, tabPos.y - 18 );

    if( mTab == TAB_RESULTS ) {
        drawResults();
        }
    else if( mTab == TAB_TRY ) {
        drawTry();
        }
    else {
        drawWarnings();
        }
    }



void EditorCategoryTestPage::drawResults() {
    setTextColor( 1, 1, 1, 1 );
    drawRich( mSummary, LIST_LEFT + 10, HEADER_Y, 680, 1 );

    if( mRows.size() == 0 ) {
        setTextColor( 0.7, 0.7, 0.7, 1 );
        drawText( mAllRows.size() == 0 ?
                  "Nothing to list." : "Nothing matches.",
                  LIST_LEFT + 10, LIST_TOP - 30 );
        return;
        }

    int perPage = getRowsPerPage();

    for( int i=0; i<perPage && mScroll + i < (int)mRows.size(); i++ ) {
        int index = mScroll + i;
        CatTestRow *r = &( mRows[ index ] );

        double y = LIST_TOP - i * ROW_HIGH - ROW_HIGH / 2;

        if( index == mHoverRow ) {
            setTextColor( 0.35, 0.35, 0.2, 1 );
            }
        else if( i % 2 == 0 ) {
            setTextColor( 0.2, 0.2, 0.2, 1 );
            }
        else {
            setTextColor( 0.26, 0.26, 0.26, 1 );
            }
        drawRect( LIST_LEFT, y - ROW_HIGH / 2 + 1,
                  LIST_RIGHT, y + ROW_HIGH / 2 - 1 );

        setKindColor( r->kind );
        drawText( kindLabel( r->kind ), LIST_LEFT + 10, y );

        for( int k=0; k<4; k++ ) {
            doublePair center = { -490.0 + k * 66, y };
            drawCell( r->ids[k], k, r->ids[3], center, 28, 23 );

            if( k < 3 ) {
                setTextColor( 1, 1, 1, 1 );
                drawText( k == 1 ? "=" : "+", center.x + 33, y,
                          alignCenter );
                }
            }

        double textLeft = -245;
        double width = LIST_RIGHT - 10 - textLeft;

        setTextColor( 1, 1, 1, 1 );
        drawRich( r->names, textLeft, y + 9, width, 1 );

        setKindColor( r->kind );
        drawRich( r->reason, textLeft, y - 10, width, 1 );
        }

    if( mHoverRow != -1 && mHoverRow < (int)mRows.size() ) {
        setTextColor( 0.8, 0.8, 0.8, 1 );
        drawRich( mRows[ mHoverRow ].detail + "     (click to try it)",
                  LIST_LEFT + 10, FOOTER_Y, 1240, 1 );
        }
    else {
        setTextColor( 0.6, 0.6, 0.6, 1 );
        drawText( "Up/Down, Pg Up/Down to scroll.  Click a row to try it.",
                  LIST_LEFT + 10, FOOTER_Y );
        }
    }



void EditorCategoryTestPage::drawWarnings() {
    setTextColor( 1, 1, 1, 1 );

    char *head;
    if( mShowAllWarnings || ( mCategoryID == -1 && mObjectID == -1 ) ) {
        head = autoSprintf( "%d warnings across all categories.",
                            (int)mWarnings.size() );
        }
    else {
        head = autoSprintf( "%d warnings about %s  (%d across all "
                            "categories).",
                            (int)mShownWarnings.size(),
                            objName( mObjectID != -1 ?
                                     mObjectID : mCategoryID ).c_str(),
                            (int)mWarnings.size() );
        }
    drawRich( head, LIST_LEFT + 10, HEADER_Y, 900, 1 );
    delete [] head;

    if( mShownWarnings.size() == 0 ) {
        setTextColor( 0.5, 1, 0.5, 1 );
        drawText( "No problems found.", LIST_LEFT + 10, LIST_TOP - 30 );
        return;
        }

    int perPage = getRowsPerPage();

    for( int i=0; i<perPage && mScroll + i < (int)mShownWarnings.size();
         i++ ) {

        CatTestWarning *w = &( mWarnings[ mShownWarnings[ mScroll + i ] ] );

        double y = LIST_TOP - i * WARN_ROW_HIGH - WARN_ROW_HIGH / 2;

        if( i % 2 == 0 ) {
            setTextColor( 0.2, 0.2, 0.2, 1 );
            }
        else {
            setTextColor( 0.26, 0.26, 0.26, 1 );
            }
        drawRect( LIST_LEFT, y - WARN_ROW_HIGH / 2 + 1,
                  LIST_RIGHT, y + WARN_ROW_HIGH / 2 - 1 );

        if( w->serious ) {
            setTextColor( 1, 0.7, 0.3, 1 );
            drawText( "WARN", LIST_LEFT + 10, y );
            }
        else {
            setTextColor( 0.6, 0.8, 1, 1 );
            drawText( "NOTE", LIST_LEFT + 10, y );
            }

        double width = LIST_RIGHT - 10 - ( LIST_LEFT + 70 );

        setTextColor( 1, 1, 1, 1 );

        int numLines = drawRich( w->text, 0, 0, width, 2, 16, false );

        drawRich( w->text, LIST_LEFT + 70, y + ( numLines > 1 ? 8 : 0 ),
                  width, 2 );
        }
    }



static void drawLine( std::string inText, double *ioY ) {
    int numLines = drawRich( inText, TRY_TEXT_LEFT, *ioY,
                             TRY_TEXT_RIGHT - TRY_TEXT_LEFT, 3, 18 );
    *ioY -= 18 * numLines;
    }



static std::string categoriesOf( int inID ) {
    std::string list;
    int num = getNumCategoriesForObject( inID );

    for( int c=0; c<num; c++ ) {
        if( c > 0 ) {
            list += ", ";
            }
        list += objName( getCategoryForObject( inID, c ) );
        }
    return list;
    }



static void drawRolls( int inSetID, double *ioY ) {
    CategoryRecord *cat = getCategory( inSetID );

    if( cat == NULL ) {
        return;
        }

    int num = cat->objectIDSet.size();

    std::vector<int> counts( num, 0 );
    int fallback = 0;

    for( int r=0; r<NUM_ROLLS; r++ ) {
        int picked = pickFromProbSet( inSetID );

        int index = cat->objectIDSet.getElementIndex( picked );
        if( index == -1 ) {
            fallback++;
            }
        else {
            counts[ index ]++;
            }
        }

    setTextColor( 0.85, 0.65, 1, 1 );
    char *head = autoSprintf( "%s is a prob set, %d test rolls:",
                              objName( inSetID ).c_str(), NUM_ROLLS );
    drawLine( head, ioY );
    delete [] head;

    *ioY -= 6;

    for( int i=0; i<num && *ioY > LIST_BOTTOM; i++ ) {
        int id = cat->objectIDSet.getElementDirect( i );

        doublePair center = { TRY_TEXT_LEFT + 20, *ioY };
        drawCell( id, 2, 1, center, 17, 14 );

        setTextColor( 1, 1, 1, 1 );
        char *line = autoSprintf(
            "%5.1f%%   weight %.3f   %s",
            100.0 * counts[i] / NUM_ROLLS,
            cat->objectWeights.getElementDirect( i ),
            objName( id ).c_str() );
        drawRich( line, TRY_TEXT_LEFT + 48, *ioY,
                  TRY_TEXT_RIGHT - TRY_TEXT_LEFT - 50, 1 );
        delete [] line;

        *ioY -= 32;
        }

    if( fallback > 0 ) {
        setTextColor( 1, 0.7, 0.3, 1 );
        char *line = autoSprintf(
            "%5.1f%%   the set's own object (weights don't reach 1)",
            100.0 * fallback / NUM_ROLLS );
        drawLine( line, ioY );
        delete [] line;
        }
    *ioY -= 8;
    }



void EditorCategoryTestPage::drawTry() {
    setTextColor( 1, 1, 1, 1 );
    drawText( "Pick an actor and a target from the list on the right.  "
              "Click a box to choose which one the list fills.",
              LIST_LEFT + 10, HEADER_Y );

    const char *labels[4] = { "Actor", "Target", "New actor", "New target" };
    double xs[4] = { -540, -400, -230, -90 };

    int actor = mTryActor;
    int target = mTryTarget;

    // a person as target stands for every person
    int lookupTarget = target;
    if( target > 0 && getObject( target, true ) != NULL &&
        getObject( target )->person ) {
        lookupTarget = 0;
        }

    char ready = ( actor != TRY_NONE && target != TRY_NONE );

    TransRecord found;
    int foundStep = -1;
    char haveFound = false;

    if( ready ) {
        auto made = mMadeByKey.find( pairKey( actor, lookupTarget,
                                              false, false ) );
        if( made != mMadeByKey.end() ) {
            foundStep = made->second;
            found = mSteps.getElementDirect( foundStep ).trans;
            haveFound = true;
            }
        else {
            TransRecord *t = getTrans( actor, lookupTarget );
            if( t != NULL ) {
                found = *t;
                haveFound = true;
                }
            }
        }

    int cellIDs[4] = { actor, target, TRY_NONE, TRY_NONE };
    if( haveFound ) {
        cellIDs[2] = found.newActor;
        cellIDs[3] = found.newTarget;
        }

    for( int k=0; k<4; k++ ) {
        setTextColor( 1, 1, 1, 1 );
        drawText( labels[k], xs[k], TRY_CELL_Y + TRY_CELL_HALF + 14,
                  alignCenter );

        doublePair center = { xs[k], TRY_CELL_Y };
        drawCell( cellIDs[k], k, cellIDs[3], center,
                  TRY_CELL_HALF, TRY_CELL_HALF,
                  k < 2 && k == mTrySlot );
        }

    setTextColor( 1, 1, 1, 1 );
    drawText( "+", -470, TRY_CELL_Y, alignCenter );
    drawText( "=", -315, TRY_CELL_Y, alignCenter );
    drawText( "+", -160, TRY_CELL_Y, alignCenter );

    double y = 10;

    if( ! ready ) {
        setTextColor( 0.7, 0.7, 0.7, 1 );
        drawLine( "Results show up here once both boxes are filled.", &y );
        return;
        }

    if( haveFound ) {
        setTextColor( 1, 1, 1, 1 );
        drawLine( transNames( &found ), &y );

        if( foundStep != -1 ) {
            CategoryGenStep *s = mSteps.getElement( foundStep );

            setTextColor( 0.5, 1, 0.5, 1 );
            std::string from = "Made from " + objName( s->categoryID );
            if( s->patternIndex != -1 ) {
                from += " (pattern slot " + intString( s->patternIndex ) +
                    ")";
                }
            drawLine( from + ".", &y );

            setTextColor( 0.8, 0.8, 0.8, 1 );
            drawLine( sourceText( &mSteps, s ), &y );
            }
        else {
            setTextColor( 0.6, 0.8, 1, 1 );
            drawLine( "Authored transition, categories don't touch it.", &y );
            }

        setTextColor( 0.8, 0.8, 0.8, 1 );
        if( found.autoDecaySeconds > 0 ) {
            drawLine( "Happens after " + intString( found.autoDecaySeconds ) +
                      " seconds.", &y );
            }
        else if( found.autoDecaySeconds < 0 ) {
            drawLine( "Happens after " +
                      intString( - found.autoDecaySeconds ) +
                      " epoch(s).", &y );
            }
        }
    else {
        setTextColor( 1, 0.7, 0.3, 1 );
        drawLine( "Nothing happens with these two.", &y );
        }

    // other ways the same pair can go
    const char *useNames[3] =
        { "On the actor's last use", "On the target's last use",
          "On both last uses" };
    char useFlags[3][2] = { { 1, 0 }, { 0, 1 }, { 1, 1 } };

    setTextColor( 0.8, 0.8, 0.8, 1 );
    for( int u=0; u<3; u++ ) {
        char la = useFlags[u][0];
        char lt = useFlags[u][1];

        TransRecord *t = NULL;
        auto made = mMadeByKey.find( pairKey( actor, lookupTarget, la, lt ) );
        if( made != mMadeByKey.end() ) {
            t = &( mSteps.getElement( made->second )->trans );
            }
        else {
            t = getTrans( actor, lookupTarget, la, lt );
            }
        if( t != NULL ) {
            drawLine( std::string( useNames[u] ) + ":  " +
                      slotName( t->newActor, 2, t->newTarget ) + " + " +
                      slotName( t->newTarget, 3, t->newTarget ), &y );
            }
        }

    // why a category didn't fill this in
    auto blocked = mBlockedByKey.find( pairKey( actor, lookupTarget,
                                                false, false ) );
    if( blocked != mBlockedByKey.end() ) {
        y -= 6;
        for( size_t i=0; i<blocked->second.size() && i < 3; i++ ) {
            int index = blocked->second[i];
            CategoryGenStep *s = mSteps.getElement( index );

            setTextColor( 0.65, 0.65, 0.65, 1 );
            drawLine( objName( s->categoryID ) + " would make  " +
                      transNames( &( s->trans ) ) + ",  skipped: " +
                      blockedReason( &mSteps, s ), &y );
            }
        }

    if( ! haveFound ) {
        setTextColor( 0.8, 0.8, 0.8, 1 );
        if( actor > 0 ) {
            std::string cats = categoriesOf( actor );
            drawLine( "Actor is in:  " +
                      ( cats.size() > 0 ? cats : std::string( "no categories" ) ),
                      &y );
            }
        if( target > 0 ) {
            std::string cats = categoriesOf( target );
            drawLine( "Target is in:  " +
                      ( cats.size() > 0 ? cats : std::string( "no categories" ) ),
                      &y );
            }
        setTextColor( 0.6, 0.6, 0.6, 1 );
        drawLine( "The game can still fall back to generic use and default "
                  "transitions, which aren't shown here.", &y );
        }

    if( haveFound ) {
        y -= 8;
        if( found.newActor > 0 && isProbabilitySet( found.newActor ) ) {
            drawRolls( found.newActor, &y );
            }
        if( found.newTarget > 0 && found.newTarget != found.newActor &&
            isProbabilitySet( found.newTarget ) ) {
            drawRolls( found.newTarget, &y );
            }
        }
    }



void EditorCategoryTestPage::pointerMove( float inX, float inY ) {
    mHoverRow = -1;

    if( mTab != TAB_RESULTS ) {
        return;
        }
    if( inX < LIST_LEFT || inX > LIST_RIGHT ||
        inY > LIST_TOP || inY < LIST_TOP - getRowsPerPage() * ROW_HIGH ) {
        return;
        }

    int index = mScroll + (int)( ( LIST_TOP - inY ) / ROW_HIGH );

    if( index < (int)mRows.size() ) {
        mHoverRow = index;
        }
    }



void EditorCategoryTestPage::pointerDown( float inX, float inY ) {
    if( mTab == TAB_RESULTS ) {
        pointerMove( inX, inY );

        if( mHoverRow != -1 ) {
            CatTestRow *r = &( mRows[ mHoverRow ] );

            mTryActor = r->ids[0];
            mTryTarget = r->ids[1];

            if( mTryActor < -1 ) {
                mTryActor = TRY_NONE;
                }
            mTrySlot = 0;

            mTab = TAB_TRY;
            mHoverRow = -1;
            updateVisible();
            }
        return;
        }

    if( mTab == TAB_TRY ) {
        double xs[2] = { -540, -400 };

        for( int k=0; k<2; k++ ) {
            if( fabs( inX - xs[k] ) < TRY_CELL_HALF &&
                fabs( inY - TRY_CELL_Y ) < TRY_CELL_HALF ) {
                mTrySlot = k;
                }
            }
        }
    }



void EditorCategoryTestPage::keyDown( unsigned char inASCII ) {
    }



void EditorCategoryTestPage::specialKeyDown( int inKeyCode ) {
    if( mTab == TAB_TRY || TextField::isAnyFocused() ) {
        return;
        }

    switch( inKeyCode ) {
        case MG_KEY_DOWN:
            scrollBy( 1 );
            break;
        case MG_KEY_UP:
            scrollBy( -1 );
            break;
        case MG_KEY_PAGE_DOWN:
            scrollBy( getRowsPerPage() );
            break;
        case MG_KEY_PAGE_UP:
            scrollBy( - getRowsPerPage() );
            break;
        }
    }
