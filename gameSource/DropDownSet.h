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
// Clicking it opens a list below the box.  Clicking an item selects it
// (and fires an action), clicking anywhere else just closes the list.
//
// While open, it hogs all mouse events so that nothing underneath gets
// clicked by accident.
//
// Draws its open list as part of its own draw() call, so add it to its
// parent AFTER any components that the open list might overlap.
//
// inX, inY is the center of the closed box.
class DropDownSet : public PageComponent, public ActionListenerList {

    public:

        // inWide <= 0 to auto-size to the widest item
        DropDownSet( Font *inDisplayFont, double inX, double inY,
                     int inNumItems, const char **inItemNames,
                     double inWide = -1 );


        ~DropDownSet();


        int getSelectedItem();

        // does not fire an action
        void setSelectedItem( int inIndex );

        // text of selected item, destroyed by DropDownSet
        const char *getSelectedItemName();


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


        Font *mDisplayFont;

        int mNumItems;

        char **mItemNames;

        double mWide;
        double mRowHigh;
        double mPixWidth;

        char mActive;
        char mOpen;

        int mSelectedItem;

        // row under pointer, or keyboard highlight, while open
        // -1 for none
        int mHighlightRow;

        // header hover
        char mHeaderHover;
        
        char mDeferListDraw;
        
        void drawList();
    };



#endif
