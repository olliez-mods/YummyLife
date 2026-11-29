#include "yummyBow.h"
#include "hetuwmod.h"
#include "LivingLifePage.h"
#include "objectBank.h"

#include <cstdarg>
#include <cstdio>

bool QuickBow::enabled = true;

namespace {

const int BOW = 151, ARROW = 148, BOW_AND_ARROW = 152;
const int BACKPACK = 198, BACKPACK_WITH_BOW = 4147;
const int QUIVER = 874, QUIVER_WITH_ARROWS = 3948, QUIVER_WITH_BOW = 4151;
const int BACKPACK_SLOT = 5;

// Where the loaded arrow came from, so it can be put back
enum OriginType { NONE, SLOT, FLOOR, QUIVER_ORIGIN };
struct { OriginType type; int slot, x, y, lifeID; } origin = { NONE, -1, 0, 0, -1 };

// A press while moving waits for the tile we are walking to
bool queued = false;
int queuedX = 0, queuedY = 0;

// Tile in server coordinates
struct Tile { int x, y; bool own; };

LiveObject *me() { return HetuwMod::ourLiveObject; }

void send(const char *fmt, ...) {
    char msg[64];
    va_list args;
    va_start(args, fmt);
    vsnprintf(msg, sizeof(msg), fmt, args);
    va_end(args);
    HetuwMod::livingLifePage->sendToServerSocket(msg);
}

Tile ourTile() {
    Tile t;
    HetuwMod::setOurSendPosXY(t.x, t.y);
    t.own = true;
    return t;
}

void self(int slot) { Tile t = ourTile(); send("SELF %d %d %d#", t.x, t.y, slot); }
void take(int slot, int index) { Tile t = ourTile(); send("SREMV %d %d %d %d#", t.x, t.y, slot, index); }
void use(Tile t) { send("USE %d %d#", t.x, t.y); }
void drop(Tile t) { send("DROP %d %d -1#", t.x, t.y); }

// slot of the worn clothing with this id, -1 if there is none
int wornSlot(int id) {
    for (int s = 0; s < NUM_CLOTHING_PIECES; s++) {
        ObjectRecord *c = clothingByIndex(me()->clothing, s);
        if (c && c->id == id) return s;
    }
    return -1;
}

bool hasRoom(int s) {
    ObjectRecord *c = clothingByIndex(me()->clothing, s);
    return c && c->numSlots > 0 && me()->clothingContained[s].size() < c->numSlots;
}

bool findArrow(int &slot, int &index) {
    for (int s = 0; s < NUM_CLOTHING_PIECES; s++) {
        ObjectRecord *c = clothingByIndex(me()->clothing, s);
        if (!c || c->numSlots <= 0) continue;
        for (int i = 0; i < me()->clothingContained[s].size(); i++) {
            if (me()->clothingContained[s].getElementDirect(i) == ARROW) {
                slot = s;
                index = i;
                return true;
            }
        }
    }
    return false;
}

// Empty tiles (no object), ours first
int freeTiles(Tile out[5]) {
    const int offsets[5][2] = { {0,0}, {0,1}, {1,0}, {0,-1}, {-1,0} };
    int n = 0;
    for (int i = 0; i < 5; i++) {
        int x = me()->xd + offsets[i][0], y = me()->yd + offsets[i][1];
        if (HetuwMod::livingLifePage->hetuwGetObjId(x, y) != 0) continue;
        out[n].x = HetuwMod::livingLifePage->sendX(x);
        out[n].y = HetuwMod::livingLifePage->sendY(y);
        out[n].own = (i == 0);
        n++;
    }
    return n;
}

} // namespace

void QuickBow::load() {
    int held = me()->holdingID;
    if (held != 0 && held != BOW) return;
    origin = { NONE, -1, 0, 0, me()->id };

    // quiver on the body: one click loads the bow
    int quiver = wornSlot(held == 0 ? QUIVER_WITH_BOW : QUIVER_WITH_ARROWS);
    if (quiver >= 0) {
        origin.type = QUIVER_ORIGIN;
        self(quiver);
        return;
    }

    // slot of the backpack the bow is on, or will be stowed in
    int bowSlot = wornSlot(held == 0 ? BACKPACK_WITH_BOW : BACKPACK);

    // arrow on our tile
    if (HetuwMod::livingLifePage->hetuwGetObjId(me()->xd, me()->yd) == ARROW) {
        if (held == 0) {
            if (bowSlot < 0) return;
            self(bowSlot);
        }
        origin = { FLOOR, -1, me()->xd, me()->yd, me()->id };
        use(ourTile());
        return;
    }

    // arrow in a container: take it out, drop it, take the bow, use it on the arrow
    int arrowSlot, arrowIndex;
    Tile tiles[5];
    if (bowSlot < 0 || !findArrow(arrowSlot, arrowIndex) || freeTiles(tiles) < 1) return;

    origin = { SLOT, arrowSlot, 0, 0, me()->id };
    if (held == BOW) self(bowSlot);
    take(arrowSlot, arrowIndex);
    drop(tiles[0]);
    self(bowSlot);
    use(tiles[0]);
}

void QuickBow::unload() {
    bool known = origin.type != NONE && origin.lifeID == me()->id;

    int quiver = wornSlot(QUIVER);
    if (quiver < 0) quiver = wornSlot(QUIVER_WITH_ARROWS);
    if (known && origin.type == QUIVER_ORIGIN && quiver >= 0) {
        self(quiver);
        origin.type = NONE;
        return;
    }

    // where the arrow goes: remembered spot, backpack, any container, else the floor
    bool toOwnTile = known && origin.type == FLOOR && origin.x == me()->xd && origin.y == me()->yd;
    int dest = -1;
    if (!toOwnTile) {
        int preferred[] = { known && origin.type == SLOT ? origin.slot : -1, BACKPACK_SLOT };
        for (int s : preferred) {
            if (s >= 0 && hasRoom(s)) { dest = s; break; }
        }
        for (int s = 0; dest < 0 && s < NUM_CLOTHING_PIECES; s++) {
            if (hasRoom(s)) dest = s;
        }
    }

    // the bow goes on its own tile, and so does the arrow when it stays on the floor
    Tile tiles[5];
    int n = freeTiles(tiles);
    if (dest >= 0 ? n < 1 : (n < 2 || (toOwnTile && !tiles[0].own))) return;
    Tile bowTile = dest >= 0 ? tiles[0] : tiles[1];

    drop(bowTile);
    use(bowTile); // empty hand: bow and arrow split, arrow in hand, bow on the floor
    if (dest >= 0) self(dest); // adds to the container, doesn't swap like DROP does
    else drop(tiles[0]);
    use(bowTile); // pick the bow up
    int pack = wornSlot(BACKPACK);
    if (pack >= 0) self(pack);
    origin.type = NONE;
}

void QuickBow::press() {
    if (!enabled || !me()) return;
    LiveObject *o = me();

    if (o->inMotion) {
        queued = true;
        queuedX = o->xd;
        queuedY = o->yd;
        return;
    }
    queued = false;
    if (o->xd != o->xServer || o->yd != o->yServer) return;

    if (o->holdingID == BOW_AND_ARROW) unload();
    else load();
}

void QuickBow::step() {
    if (!queued || !me()) return;
    LiveObject *o = me();

    // destination changed, the queued press no longer applies
    if (o->xd != queuedX || o->yd != queuedY) {
        queued = false;
        return;
    }
    if (o->inMotion || o->xServer != queuedX || o->yServer != queuedY) return;
    press();
}
