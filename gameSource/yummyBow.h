#ifndef YUMMYBOW_INCLUDED
#define YUMMYBOW_INCLUDED

// Shift + (take off backpack key): load the bow from an arrow on the floor, in
// a container or in a quiver, or put a loaded bow and arrow back where it came from
class QuickBow {
public:
    static bool enabled;

    static void press();
    static void step(); // runs a press that was queued while moving

private:
    static void load();
    static void unload();
};

#endif
