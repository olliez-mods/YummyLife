// YummyLife: this file is new in YummyLife (not part of OneLife, AHAP or
// 2HOL).  A drop-down list widget, modeled on RadioButtonSet.

#ifndef DROP_DOWN_SET_INCLUDED
#define DROP_DOWN_SET_INCLUDED


#include "PageComponent.h"
#include "minorGems/game/Font.h"
#include "minorGems/ui/event/ActionListenerList.h"


// A simple drop-down list.
//
// Closed, it shows the currently selected item in a box with an arrow.
// Clicking it opens a list.  Clicking an item selects it
// (and fires an action), clicking anywhere else just closes the list.
//
// Items can be flagged as headers:  section labels that are drawn dimmed,
// can't be selected, and are skipped by the arrow keys.
//
// The list can open downward (default) or upward, for drop-downs that
// live near the bottom of the screen.
//
// While open, it hogs all mouse events so that nothing underneath gets
// clicked by accident.
//
// inX, inY is the center of the closed box.
class DropDownSet : public PageComponent, public ActionListenerList {

    public:

        // inWide <= 0 to auto-size to the widest item
        // inIsHeader can be NULL, or an array of inNumItems flags
        DropDownSet( Font *inDisplayFont, double inX, double inY,
                     int inNumItems, const char **inItemNames,
                     double inWide = -1,
                     const char *inIsHeader = NULL );


        ~DropDownSet();


        // Replaces all items.  Closes the list and clears the selection
        // (-1), so call setSelectedItem afterward.
        // inIsHeader can be NULL, or an array of inNumItems flags
        void setItems( int inNumItems, const char **inItemNames,
                       const char *inIsHeader = NULL );


        // -1 if nothing is selected
        int getSelectedItem();

        // -1 for nothing selected.  Headers can't be selected.
        // Does not fire an action
        void setSelectedItem( int inIndex );

        // text of selected item (or the placeholder if nothing is
        // selected), destroyed by DropDownSet
        const char *getSelectedItemName();

        // shown in the closed box when nothing is selected
        void setPlaceholder( const char *inPlaceholder );

        // If set, the closed box always shows this text (like "Select
        // preset") instead of the selected item, so it doesn't look like
        // a text field.  The open list still marks the selected item.
        // NULL to go back to showing the selected item.
        void setClosedLabel( const char *inLabel );


        // height of the closed box and of each row in the open list
        void setRowHeight( double inRowHeight );

        // true to have the list open above the box instead of below
        void setOpenUpward( char inOpenUpward ) {
            mOpenUpward = inOpenUpward;
            }


        char isOpen() {
            return mOpen;
            }

        void close();


        // By default the open list is drawn as part of draw(), so any
        // component added after this one (or anything the parent page
        // draws itself, like labels) can end up on top of it.
        //
        // Call setDeferListDraw( true ) and then call drawOpenList() as the
        // very last thing in the parent's draw() to guarantee the open list
        // is on top of everything.
        void setDeferListDraw( char inDefer ) {
            mDeferListDraw = inDefer;
            }

        void drawOpenList();


        virtual void setActive( char inActive );

        virtual char isActive();

        virtual void setVisible( char inIsVible );


        double getWidth() {
            return mWide;
            }
        double getHeight() {
            return mRowHigh;
            }


    protected:

        virtual void clearState();

        virtual void draw();

        virtual void pointerMove( float inX, float inY );
        virtual void pointerDown( float inX, float inY );

        virtual void keyDown( unsigned char inASCII );
        virtual void specialKeyDown( int inKeyCode );


        void open();

        void choose( int inIndex );


        // -1 for header (closed box), -2 for none, otherwise item index
        int getRowAt( float inX, float inY );

        // center y of a list row, relative to our center
        double getRowCenterY( int inIndex );

        // next selectable (non-header) item from inFrom, stepping by
        // inStep (+1 or -1), or -1 if there isn't one
        int findSelectable( int inFrom, int inStep );

        void freeItems();

        void computeAutoWidth();

        void drawList();


        Font *mDisplayFont;

        int mNumItems;

        char **mItemNames;
        char *mIsHeader;

        char *mPlaceholder;
        char *mClosedLabel;

        double mWide;
        char mAutoWide;

        double mRowHigh;
        double mPixWidth;

        char mActive;
        char mOpen;
        char mOpenUpward;

        int mSelectedItem;

        // row under pointer, or keyboard highlight, while open
        // -1 for none
        int mHighlightRow;

        // header hover
        char mHeaderHover;

        char mDeferListDraw;
    };



#endif
