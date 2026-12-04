#ifndef YUMMY_LIFE_INCLUDED
#define YUMMY_LIFE_INCLUDED

#include <vector>
#include <string>

#include "minorGems/game/game.h"

// Returns a translation of the key if avaliable, otherwise returns inDefault
const char* translateWithDefault(const char* inTranslationKey, const char* inDefault = nullptr);

class YummyLife {
    public:
        static void gameStep();
        static void drawLeaderboardName(doublePair pos);

        static void livingLifeStep();
        static void livingLifeDraw();
        static bool handlePlayerCommand(char* inCommand);

        // Chat "/" hint popup: return true if the key was consumed
        static bool chatHintKeyDown(unsigned char inASCII);        // Tab completes
        static bool chatHintSpecialKeyDown(int inKeyCode);         // Up/Down selects

        class Gallery{
            public:
                static void initGallery(const char* galleryDirPath);
                static void drawGallery(doublePair pos);
                static void setGalleryMaxDimensions(int maxWidth, int maxHeight);
                static void setGalleryMaxDimensions(doublePair maxDimentions);
                static void loadGalleryIndex(int index);
                static int getGalleryImageIndex();
                static int loadNextGalleryImage();
                static int loadPreviousGalleryImage();
                static int loadRandomGalleryImage(int excludeIndex = -1);
                static int getGallerySize();
                ~Gallery();
        };

        class API{
            static const char* getValueFromJSON(const char* json, const char* key);
            public:
                // Github version functions
                static const char* getLatestVersionTag(const char* repoTag); // Calls a web API - Expect delays
                static void parseVersionTag(const char* versionTag, int* major, int* minor);
                static const char* getGitHubRepoURL(); // Unused
        };

        class AFK{
            static bool is_afk;

            static int numCycles;

            static int timesEaten;

            static doublePair startAfkPos;
            static time_t startAfkTime;

            static bool is_enabled;
            static const char* statusMessage;


            static time_t waitStartTime;
            static float waitingSeconds;
            static bool bIsWaiting;
            static void wait(float seconds);
            static void stopWaiting();
            static bool updateWaitingStatus();
            static int secondsWaited();

            public:
                static void step();
                static void setAFK(bool afk, const char* msg = nullptr);
                static void setEnabled(bool disable, const char* msg = nullptr);
                static bool isEnabled(){return is_enabled;}
                static const char* getStatusMessage(){return statusMessage;}
                static time_t getStartAfkTime(){return startAfkTime;}
                static bool isAFK(){return is_afk;}
                static bool isWaiting(){return bIsWaiting;}
                static int getTimesEaten(){return timesEaten;}
        };

        // Handles the downloading of live resources (e.g. images) from the GitHub repo
        class LiveResources {
            public:
                static const char* getGitHubLiveResourcesPath();
                static bool ensureDirectoriesExistForFile(const char* filepath);
                static bool downloadLiveResourceFile(const char* path, const char* localPath);
                static void initLiveResources(const char* clientVersionTag); // Downloads/updates all live resources
        };

        // Handles local and shared account data
        class AccountManager {
            public:
                struct Account {
                    enum Type {
                        LOCAL,
                        SHARED
                    };
                    public:
                        Type type;

                        std::string leaderboardName;
                        std::string notes; // May be empty

                        // Local accounts have these fields
                        std::string email;
                        std::string key;

                        // Shared accounts have these fields
                        bool isOwner = false;
                        std::string account_access_token;
                        std::string owner_access_token; // May be empty

                };
                static void loadSavedAccounts(); // Reads accounts from disk
                static void saveAccounts(); // Saves accounts to disk
                static int addAccountLocal(const char* email, const char* key, const char* notes, const char* leaderboardName = nullptr);
                static int addAccountShared(const char* account_access_token, const char* notes, const char* leaderboardName, const char* owner_access_token = nullptr);
                static bool deleteAccountAtIndex(int index); // Returns true on success
                static int findAccountByIndex(int index, Account* outAccount);
                static int findMatchingLocalAccount(const char* email, const char* key, Account* outAccount = nullptr);

                // OHOLCurse API functions for shared accounts
                static const char* standerdizeToken(const char* token);
                static bool createSharedAccount(const char* email, const char* key, const char* lb_name, int& account_index_out); // Create a shared account
                static bool fetchSharedAccountInfo(const char* account_access_token, std::string& out_email, std::string& out_leaderboardName, int& uses_left, double& expiration);
                static bool loginSharedAccount(const char* account_access_token, const char* challenge, std::string& out_hashed_challenge, std::string& out_email);
                static bool editSharedAccount(const char* account_owner_token, const char* action, const char* value = nullptr);

                static std::vector<Account> accounts;
                static int loginSharedAccountIndex;
        };

        class FriendCodeSharing {

            static std::string lastSessionToken;
            static std::string lastChallenge;

            public:
                static bool isSharedFriendToken(const char* twinCode);
                static const char* begin(const char* friendToken); // Sends API request and returns the challenge hash
                static bool complete(const char* email, const char* hashedChallenge); // Completes the login process with the challenge response
        };

        // Chat scrollback: history of recent nearby speech, toggled with a
        // key. Lines that mention our first name are highlighted.
        class ChatLog {
            public:
                struct Entry {
                    enum Kind { SPEECH, MENTION };
                    Kind kind;
                    std::string name;
                    std::string text;
                    doublePair pos; // Position associated with this entry
                    float distanceToUs; // Distance from our character to this entry
                    time_t timestamp; // When this entry was added
                };
            private:

            static std::vector<Entry> entries;
            static int scrollPos;   // -1 = stuck to bottom; >= 0 = index of top visible line
            static doublePair lastDistanceCalcPos;
            // whole-word match of our first name in (all-caps) speech
            static bool mentionsUs(const char* speech);
            static void refreshDistancesForCurrentPosition();

            public:
                static int filterLevel; // inf, 5, 10, 15
                static int indexChatHovered; // index of the currently hovered chat entry, -1 if none

                static void add(const char* speakerName, const char* text, bool isSelf,  time_t timestamp, const doublePair& pos);
                static Entry* getHoveredEntry();
                // wheel scrolling while the panel is open; dir +1 = up (back
                // in time), -1 = down
                static void scroll(int dir);
                // snap back to the newest lines
                static void resetScroll();
                static void draw();     // call from livingLifeDraw when bShow
                static void newLife();
        };

        static void cleanUp();
        static void takingScreenshot();

        // OneLife ships otherSounds/tutorialChime.aiff, 2HOL only has chime.aiff
        static SoundSpriteHandle loadChimeSound();


        static void yumEaten(int objectID, int lifeID);
        static std::vector<int> getLastYums(int lifeID);
        static void clearLastYums();

    protected:
        static SoundSpriteHandle screenshotSound;

    private:

        static std::vector<int> lastYums;
        static int lastYumsLifeID;

        static void readLastYumsFile();
        static bool appendLastYumsFile(int itemID);
        static bool setupLastYumsFile(int lifeID);
        static bool deleteLastYumsFile();
};


// ---------------------------------------------------------------------------
// YummyLife decay timer system — stores per-world-tile ETA in world coords
// so timers survive rolling-buffer resets and chunk reloads.
// ---------------------------------------------------------------------------

// Returns true if this objectID should be tracked at all:
//   - has autoDecaySeconds > 0 and is not epoch-based
//
// Held objects used to be excluded here, because a player can carry one for
// most of its life and set it down looking brand new. That is now handled
// precisely instead: yumOnMapChange carries the ETA into the player's hand on
// pickup and back out on set-down, so a carried object keeps its real ETA and
// one we never saw picked up gets no timer at all.
bool yumIsDecayTrackable( int objectID );

// Returns true if the timer is reliable across chunk reloads:
//   - object cannot be held in hand / ridden, AND
//   - no interaction leaves the object as the same target ID
//     (all interactions either change it or leave it to decay naturally)
bool yumDecaySurvivesChunkReload( int objectID );

// Called from MAP_CHANGE handler.
// newID / oldID are what's at the cell now vs before the message.
// worldX / worldY are the full world-coordinate tile position.
//
// inResponsiblePlayerID is the MAP_CHANGE responsible-player field, with the
// server's sign convention (see LivingLifePage.cpp MX handling):
//    -1  no player — the object auto-decayed into place, ETA is fresh
//   < -1 player -inResponsiblePlayerID ran a transition here, ETA is fresh
//   > 0  that player SET AN OBJECT DOWN — the ETA came out of their hand
// inResponsibleHoldingID is that player's holdingID as of this message (0 if
// there is no responsible player or they are not currently tracked), which is
// what tells us a vanished object went into a hand rather than being consumed.
void yumOnMapChange( int worldX, int worldY, int newID, int oldID,
                     int inResponsiblePlayerID, int inResponsibleHoldingID );

// Called from PLAYER_UPDATE when a tracked player's held object changes.
// Objects like firebrands and hot metal in tongs are created by a transition
// while already in someone's hand and never touch the map, so their decay has
// to start here or they would only ever be set down with an unknown age.
// Ground pickups (inOldHeldID <= 0) are deliberately ignored — yumOnMapChange
// already moves the real ETA off the map for those, and starting a fresh one
// here would clobber it depending on message order.
void yumOnPlayerHoldingChange( int playerID, int inOldHeldID, int inNewHeldID );

// Called from MAP_CHUNK cell handler.
// newID / oldID are chart-based: newID is from the chunk, oldID was in mMap.
void yumOnMapChunkCell( int worldX, int worldY, int newID );

// Returns the decay ETA (absolute game_getCurrentTime() seconds) for a cell,
// or 0.0 if no timer is tracked.
double yumGetDecayETA( int worldX, int worldY );

// Explicitly clears any timer at this world position.
void yumClearDecayTimer( int worldX, int worldY );

// Clears all decay timers (called when the local map is reset).
void yumClearAllDecayTimers();


#endif