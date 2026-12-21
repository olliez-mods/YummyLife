#include "yummyLife.h"

#include <stdio.h>
#include <ctype.h>
#include <fstream>
#include <string>
using std::string;

#include <CPP-HTTPLib/httplib.h>
#include <openssl/sha.h>
#include <openssl/evp.h>
#include <nlohmann/json.hpp>
using json = nlohmann::json;

#include <atomic>
#include <mutex>
#include <thread>
#include <cerrno>

// for the updater's file swap, see YummyLife::Updater at the bottom
#ifdef WIN32
    #include <windows.h>
#else
    #include <unistd.h>
    #include <sys/stat.h>
    #include <limits.h>
#endif
#ifdef __mac__
    #include <mach-o/dyld.h>
    #include <dirent.h>
    #include <spawn.h>
    #include <sys/wait.h>
    extern char **environ;
#endif

#include "minorGems/io/file/File.h"

#include "hetuwmod.h"
#include "emotion.h"
#include "minitech.h"
#include "minorGems/game/drawUtils.h"

#include "minorGems/game/gameGraphics.h"

#include "minorGems/util/random/JenkinsRandomSource.h"

#include "fitnessScore.h"
#include "soundBank.h"
#include "objectBank.h"
#include "transitionBank.h"
#include "message.h"
#include "minorGems/util/SimpleVector.h"

#include "minorGems/util/SettingsManager.h"

#include <iostream>

#define SAVED_ACCOUNTS_FILE "accounts.txt"
#define LAST_YUMS_FILE "lastYums.txt"
#define ONLY_ADD_UNIQUE_YUMS true

JenkinsRandomSource jRand;

extern doublePair lastScreenViewCenter;

int YummyLife::AFK::numCycles = 0;
bool YummyLife::AFK::is_afk = false;
bool YummyLife::AFK::bIsWaiting = false;
float YummyLife::AFK::waitingSeconds = 0;
bool YummyLife::AFK::is_enabled = false;
const char* YummyLife::AFK::statusMessage = nullptr;
time_t YummyLife::AFK::waitStartTime = 0;
time_t YummyLife::AFK::startAfkTime = 0;
doublePair YummyLife::AFK::startAfkPos = {0, 0};
int YummyLife::AFK::timesEaten = 0;

int YummyLife::AccountManager::loginSharedAccountIndex = -1;

std::string YummyLife::FriendCodeSharing::lastSessionToken = "";
std::string YummyLife::FriendCodeSharing::lastChallenge = "";

std::vector<string> galleryFileNames;
int galleryImageIndex = -1;
int gallerySize = 0;

doublePair maxGalleryImageDim = {500, 500};

float galleryImageScale;
SpriteHandle galleryImageSprite;

SoundSpriteHandle YummyLife::screenshotSound;

extern char tholCompat;

std::vector<int> YummyLife::lastYums;
int YummyLife::lastYumsLifeID = -1; // Life ID's can't be below 0 (or 1 maybe)

std::vector<YummyLife::AccountManager::Account> YummyLife::AccountManager::accounts;

const char* translateWithDefault(const char* inTranslationKey, const char* inDefault){
    const char* tResult = translate(inTranslationKey);

    if(inDefault && strcmp(tResult, inTranslationKey) == 0) {
        return inDefault;
    }
    return tResult;
}

template <typename T>
void freePointerArray(T** array, int size) {
    if (array != nullptr) {
        for (int i = 0; i < size; ++i) {
            delete[] array[i];  // Free each sub-array (T* element)
        }
        delete[] array;  // Free the main array (T**)
        array = nullptr; // Optional: Set pointer to nullptr to avoid dangling pointer
    }
}

// Returns a list of files inside a given directory
File** getDirectoryFiles(const char* directoryName, int* inNumResults){
    File dir(NULL, directoryName);
    return dir.getChildFiles(inNumResults);
}

// Does a given fileName or path end in '.tga'
bool isTgaFileName(string fileName) {
    // Check if the filename is at least 4 characters long
    if (fileName.size() < 4)
        return false;

    // Get the last 4 characters of the filename
    string extension = fileName.substr(fileName.size() - 4);

    // Compare the extracted part with ".tga"
    return extension == ".tga";
}

// Called every game step
void YummyLife::gameStep() {

}

// Called every frame during living life
// ---------------------------------------------------------------------------
// YummyLife::ChatLog — scrollback of recent nearby speech
// ---------------------------------------------------------------------------

// visible lines in the panel; shared by draw() and scroll()
static const int chatLogMaxLines = 16;
// oldest entries are dropped past this so a long, chatty life cannot grow
// the log without bound
static const int chatLogMaxEntries = 500;

std::vector<YummyLife::ChatLog::Entry> YummyLife::ChatLog::entries;
int YummyLife::ChatLog::filterLevel = 0; // 0 = all messages
int YummyLife::ChatLog::scrollPos = -1;
int YummyLife::ChatLog::indexChatHovered = -1;
doublePair YummyLife::ChatLog::lastDistanceCalcPos = {0, 0};

// Checks if the given speech mentions our character's first name as a whole word
bool YummyLife::ChatLog::mentionsUs(const char* speech) {
    LiveObject *us = HetuwMod::ourLiveObject;
    if (us == NULL || us->name == NULL || speech == NULL) return false;

    char firstName[64];
    snprintf(firstName, sizeof(firstName), "%s", us->name);
    char *space = strchr(firstName, ' ');
    if (space) *space = '\0';
    size_t nameLen = strlen(firstName);
    if (nameLen < 2) return false; // 1-letter names give too many false hits

    const char *pos = speech;
    while ((pos = strstr(pos, firstName)) != NULL) {
        bool startOk = (pos == speech) || !isalpha((unsigned char)pos[-1]);
        bool endOk = !isalpha((unsigned char)pos[nameLen]);
        if (startOk && endOk) return true;
        pos += 1;
    }
    return false;
}

void YummyLife::ChatLog::refreshDistancesForCurrentPosition() {
    LiveObject *us = HetuwMod::ourLiveObject;
    if (us == NULL) return;

    doublePair currentPos = { (double)us->xd, (double)us->yd };
    if (lastDistanceCalcPos.x == currentPos.x &&
        lastDistanceCalcPos.y == currentPos.y) {
        return;
    }

    for (Entry &e : entries) {
        e.distanceToUs = sqrt((e.pos.x - currentPos.x) * (e.pos.x - currentPos.x) +
                             (e.pos.y - currentPos.y) * (e.pos.y - currentPos.y));
    }

    lastDistanceCalcPos = currentPos;
}

YummyLife::ChatLog::Entry* YummyLife::ChatLog::getHoveredEntry() {
    if (indexChatHovered < 0 || indexChatHovered >= (int)entries.size()) return nullptr;
    return &entries[indexChatHovered];
}

void YummyLife::ChatLog::add(const char* speakerName, const char* text, bool isSelf,  time_t timestamp, const doublePair& pos) {
    if (text == NULL || text[0] == '\0') return;

    // If message starts with '+' with no space after it, mark it as a forced message
    bool isForcedMesages = (text[0] == '+' && (text[1] == '\0' || text[1] != ' '));
    if(isForcedMesages) return; // Skip adding forced messages to the chat log for now

    Entry e;
    e.kind = (!isSelf && mentionsUs(text)) ? Entry::MENTION : Entry::SPEECH;
    if (isSelf) {
        e.name = "YOU";
    } else if (speakerName != NULL && speakerName[0] != '\0') {
        // first name only
        e.name = speakerName;
        size_t space = e.name.find(' ');
        if (space != std::string::npos) e.name = e.name.substr(0, space);
    } else {
        e.name = "???";
    }
    e.text = text;
    e.timestamp = timestamp;

    e.pos = pos; // Position of the speaker when this entry was added
    LiveObject *us = HetuwMod::ourLiveObject;
    if (us != NULL) {
        e.distanceToUs = sqrt((e.pos.x - us->xd) * (e.pos.x - us->xd) +
                             (e.pos.y - us->yd) * (e.pos.y - us->yd));
    } else e.distanceToUs = -1; // Unknown distance

    // own speech may still carry trailing map metadata at this point
    size_t meta = e.text.find(" *map");
    if (meta != std::string::npos) e.text = e.text.substr(0, meta);
    if (e.text.empty()) return;
    if (HetuwMod::bPrintChatLogToFile) {
        HetuwMod::writeLineToLogs(isSelf ? "say_self" : "say",
                e.name + hetuwLogSeperator + e.text);
    }
    if (e.text.size() > 48) e.text = e.text.substr(0, 46) + "..";

    entries.push_back(e);
    if ((int)entries.size() > chatLogMaxEntries) {
        entries.erase(entries.begin());
        // keep the same lines visible while scrolled back
        if (scrollPos > 0) scrollPos--;
    }
}

void YummyLife::ChatLog::scroll(int dir) {
    int size = (int)entries.size();
    if (size <= chatLogMaxLines) return;    // nothing to scroll

    if (dir > 0) {
        // wheel up = back in time
        if (scrollPos < 0) scrollPos = size - chatLogMaxLines;
        scrollPos--;
        if (scrollPos < 0) scrollPos = 0;
    } else {
        // wheel down = forward in time
        if (scrollPos < 0) return;          // already at the bottom
        scrollPos++;
        if (scrollPos + chatLogMaxLines >= size) scrollPos = -1;   // re-stick
    }
}

void YummyLife::ChatLog::resetScroll() {
    scrollPos = -1;
}

void YummyLife::ChatLog::draw() {
    indexChatHovered = -1; // Always reset, even if the chat log is not drawn, prevent out-of-bounds hover index
    if (!HetuwMod::bShowChatLog) return;

    refreshDistancesForCurrentPosition();

    HetuwFont *customFont = HetuwMod::customFont;
    double scale = customFont->hetuwGetScaleFactor();
    customFont->hetuwSetScaleFactor(scale * HetuwMod::guiScale * HetuwMod::getQolTextScale());

    doublePair drawPos = lastScreenViewCenter;
    drawPos.x -= HetuwMod::viewWidth/2 - 40*HetuwMod::guiScale;
    drawPos.y += HetuwMod::viewHeight/2 - 300*HetuwMod::guiScale;

    if (entries.empty()) {
        drawPos = HetuwMod::drawLeftTextWithBckgr(drawPos, "CHAT LOG", 1, 1, 0.4);
        HetuwMod::drawLeftTextWithBckgr(drawPos, "(NOTHING SAID YET)", 0.7, 0.7, 0.7);
    } else {
        int size = (int)entries.size();
        // clamp defensively: a stale scrollPos must never index out of range
        int start = scrollPos;
        if (start < 0 || start > size - chatLogMaxLines) {
            start = size > chatLogMaxLines ? size - chatLogMaxLines : 0;
        }
        if (start < 0) start = 0;
        int end = start + chatLogMaxLines;
        if (end > size) end = size;

        char header[64];
        snprintf(header, sizeof(header), "CHAT LOG [%d-%d of %d]",
                start + 1, end, size);
        drawPos = HetuwMod::drawLeftTextWithBckgr(drawPos, header, 1, 1, 0.4);

        char filterInfo[128];
        snprintf(filterInfo, sizeof(filterInfo), "FILTER DIST.  %s  %s  %s  %s",
                YummyLife::ChatLog::filterLevel == 0 ? "[ALL]" : "ALL",
                YummyLife::ChatLog::filterLevel == 5 ? "[5]" : "5",
                YummyLife::ChatLog::filterLevel == 10 ? "[10]" : "10",
                YummyLife::ChatLog::filterLevel == 15 ? "[15]" : "15");
        drawPos = HetuwMod::drawLeftTextWithBckgr(drawPos, filterInfo, 0.7, 0.7, 0.7);

        char line[128];
        int visibleCount = 0;

        int mouseX = 0;
        int mouseY = 0;
        HetuwMod::getMouseXY(mouseX, mouseY);

        for (int i = start; i < size && visibleCount < chatLogMaxLines; i++) {
            const Entry &e = entries[i];

            // Filter by distance
            if (YummyLife::ChatLog::filterLevel > 0 &&
                e.distanceToUs > YummyLife::ChatLog::filterLevel) {
                continue;
            }

            // Filter by search word
            if(HetuwMod::searchWordList.size() > 0) {
                bool isMatch = false;
                for (const auto& word : HetuwMod::searchWordList) {
                    // Lowercase for case-insensitive comparison
                    // TODO: Optimize by caching lowercase conversions if needed?
                    std::string strWord = word;
                    std::string strName = e.name;
                    std::string strText = e.text;
                    std::transform(strName.begin(), strName.end(), strName.begin(), ::tolower);
                    std::transform(strWord.begin(), strWord.end(), strWord.begin(), ::tolower);
                    std::transform(strText.begin(), strText.end(), strText.begin(), ::tolower);

                    if (strWord.empty() || strName.empty() || strText.empty()) continue;

                    // Word ends with ':' match against name only

                    bool onlyCheckAgainstName = false;
                    if (strWord.back() == ':') {
                        onlyCheckAgainstName = true;
                        strWord = strWord.substr(0, strWord.size() - 1); // Remove ':' for further processing
                    }

                    bool matchesName = strName.find(strWord) != std::string::npos;
                    bool matchesText = strText.find(strWord) != std::string::npos;

                    // Check if the word matches either the name or the text (depending on onlyCheckAgainstName)
                    if(matchesName || ( !onlyCheckAgainstName && matchesText)) {
                        isMatch = true;
                        break;
                    }
                }
                if (!isMatch) continue;
            }

            doublePair linePos = drawPos;
            float lineHeight = customFont->getFontHeight() * 1.1f;
            float lineGap = lineHeight * 0.06f; // Add gap between lines

            float lineWidth = 450.0f * HetuwMod::guiScale; // Hardcoded line width for chat log - I don't want to deal with dynamic width

            bool thisLineHovered = false;

            if (mouseY < linePos.y + lineHeight/2 - lineGap && mouseY > linePos.y - lineHeight/2 + lineGap &&
                mouseX >= linePos.x && mouseX <= linePos.x + lineWidth) {
                thisLineHovered = true;
                indexChatHovered = i;
            }

            char distanceStr[32];
            time_t secondsAgo = HetuwMod::curStepSecondsSince1970 - e.timestamp;
            if (secondsAgo >= 0) {
                if (secondsAgo < 60) snprintf(distanceStr, sizeof(distanceStr), "(< 1m) ");
                else snprintf(distanceStr, sizeof(distanceStr), "(%ldm) ", secondsAgo / 60);
            } else snprintf(distanceStr, sizeof(distanceStr), "(?t) ");

            float r, g, b; r = g = b = 1.0f; // default color (white)

            if(e.kind == Entry::MENTION) {
                r = 1.0f;
                g = 0.9f;
                b = 0.2f;
                snprintf(line, sizeof(line), "> %s %s: %s",
                        distanceStr, e.name.c_str(), e.text.c_str());
            } else {
                if(e.name == "YOU") {
                    r = 0.4f;
                    g = 0.9f;
                    b = 1.0f;
                }
                snprintf(line, sizeof(line), "  %s %s: %s",
                        distanceStr, e.name.c_str(), e.text.c_str());
            }

            if(thisLineHovered) {
                r = 0.9f * r;
                g = 0.5f * g;
                b = 0.5f * b;
            }

            drawPos = HetuwMod::drawLeftTextWithBckgr(drawPos, line, r, g, b);

            visibleCount++;
        }
    }
    customFont->hetuwSetScaleFactor(scale);
}

void YummyLife::ChatLog::newLife() {
    entries.clear();
    scrollPos = -1;
    lastDistanceCalcPos = {0, 0};
}


void YummyLife::livingLifeStep(){
    AFK::step();
    stepActiveRequest();
}

// Chat command hints: while typing "/...", list matching commands above the
// chat box; if no command matches, list matching items (same search as the
// minitech hint panel). Tab completes the selected line, Up/Down moves it.
static const int HINT_MAX_LINES = 7;
struct HintLine {
    std::string label;
    std::string completion;
    std::string extended; // what a second Tab turns the completion into
};
static std::string hintLastText;
static std::vector<HintLine> hintLines;
static int hintTop = 0; // first visible row of the scrolling window
static std::string hintHeader; // e.g. "items:", empty for none
static int hintSel = 0;
// Text that arrived via Up/Down chat history (not typed) gets no popup until edited
static std::string hintRecalledText;
static bool hintArrowPending = false;
static std::string hintTextBeforeArrow;
static bool hintPicked = false; // user moved the selection with Up/Down
static std::string hintTabDone, hintTabExtend; // Tab Tab: first name, then full name

// True if the word being typed at the end of the text starts with '@'
static bool findAtToken(const std::string& typed, size_t& start) {
    size_t sp = typed.find_last_of(' ');
    start = (sp == std::string::npos) ? 0 : sp + 1;
    return start < typed.size() && typed[start] == '@';
}

static std::string upperCopy(std::string s) {
    for(char& c : s) c = (char)toupper((unsigned char)c);
    return s;
}

// "@al" lists nearby players whose name has a word starting with "al", closest first
static void buildPlayerHints(const std::string& typed, size_t atStart) {
    LiveObject* us = HetuwMod::ourLiveObject;
    if(us == NULL || HetuwMod::gameObjects == NULL) return;
    std::string query = upperCopy(typed.substr(atStart + 1));
    std::string before = typed.substr(0, atStart);

    struct Cand { std::string name; double dist; bool fam; };
    std::vector<Cand> cands;
    for(int i = 0; i < HetuwMod::gameObjects->size(); i++) {
        LiveObject* o = HetuwMod::gameObjects->getElement(i);
        if(o == NULL || o == us || o->name == NULL || o->name[0] == '\0') continue;
        std::string name = upperCopy(o->name);
        bool match = query.empty();
        for(size_t w = 0; !match && w < name.size(); w++) {
            if((w == 0 || name[w - 1] == ' ') && name.compare(w, query.size(), query) == 0) match = true;
        }
        if(!match) continue;
        bool remote = o->outOfRange;
        if(remote && o->lineageEveID != us->lineageEveID) continue;
        cands.push_back({ name, hypot((double)(o->xd - us->xd), (double)(o->yd - us->yd)), remote });
    }
    std::sort(cands.begin(), cands.end(), [](const Cand& a, const Cand& b) {
        if(a.fam != b.fam) return !a.fam;
        if(a.fam) return a.name < b.name;
        return a.dist < b.dist;
    });

    hintHeader = "players:";
    for(const Cand& c : cands) {
        std::string first = c.name.substr(0, c.name.find(' '));
        hintLines.push_back({ c.name + (c.fam ? std::string(" (FAM)") : " (" + std::to_string((int)(c.dist + 0.5)) + ")"), before + first, before + c.name });
    }
}

static void rebuildCommandHints(const std::string& typed) {
    hintLines.clear();
    hintTop = 0;
    hintHeader.clear();
    hintSel = 0;
    hintPicked = false;

    size_t atStart;
    if(findAtToken(typed, atStart)) {
        buildPlayerHints(typed, atStart);
        return;
    }

    std::vector<std::string> cmds;
    static const char* transKeys[] = {
        "dieCommand", "fpsCommand", "netCommand", "pingCommand",
        "disconnectCommand", "familyCommand", "leaderCommand",
        "followerCommand", "allyCommand", "unfollowCommand",
        "propertyCommand", "orderCommand", "motherCommand",
        "blacklistCommand", "noChatCommand", "yesChatCommand" };
    for(const char* key : transKeys) cmds.push_back(translate(key));
    for(const char* c : { "/REBORN", "/TUTORIAL", "/GPS", "/AFK" }) cmds.push_back(c);

    SimpleVector<Emotion> emots = hetuwGetEmotions();
    for(int i = 0; i < emots.size(); i++) {
        const char* w = emots.getElementDirect(i).triggerWord;
        if(w != NULL && w[0] == '/') cmds.push_back(w);
    }

    std::vector<std::string> hits;
    for(const std::string& c : cmds) {
        bool prefix = c.compare(0, typed.size(), typed) == 0;
        bool hasArgs = typed.size() > c.size() && typed.compare(0, c.size(), c) == 0 && typed[c.size()] == ' ';
        if(prefix || hasArgs) hits.push_back(c);
    }

    if(!hits.empty() || typed.size() < 2) {
        for(const std::string& h : hits) hintLines.push_back({ h, h });
        return;
    }

    // not a command anymore, so it's an item search
    std::string search = typed.substr(1);
    size_t b = search.find_first_not_of(' ');
    size_t e = search.find_last_not_of(' ');
    if(b == std::string::npos) return;
    search = search.substr(b, e - b + 1);

    std::vector<ObjectRecord*> found = minitech::searchHintObjects(search);
    hintHeader = "items:";
    for(ObjectRecord* o : found) {
        std::string name = HetuwMod::livingLifePage->minitechGetDisplayObjectDescription(o->id);
        hintLines.push_back({ name, "/" + name });
    }
}

// Syncs hint state with the say field, returns true if a hint list is showing
static bool refreshCommandHints() {
    LivingLifePage* page = HetuwMod::livingLifePage;
    if(page == NULL || !HetuwMod::bChatCommandHints || !page->hetuwSayFieldIsFocused()) {
        hintLastText.clear();
        hintLines.clear();
        hintRecalledText.clear();
        return false;
    }

    char* raw = page->yummySayFieldText();
    std::string typed = raw;
    delete [] raw;

    if(hintArrowPending) {
        hintArrowPending = false;
        if(typed != hintTextBeforeArrow) hintRecalledText = typed;
    }
    if(typed.empty()) hintRecalledText.clear();

    size_t atStart;
    bool hasAt = !typed.empty() && findAtToken(typed, atStart);
    if(typed.empty() || (typed[0] != '/' && !hasAt) || typed == hintRecalledText) {
        hintLastText.clear();
        hintLines.clear();
        return false;
    }

    if(typed != hintLastText) {
        hintLastText = typed;
        rebuildCommandHints(typed);
    }
    return !hintLines.empty();
}

// Tab completes the selected hint (key consumed). Enter on a hint the user
// picked replaces the chat text with it, then falls through so it's submitted.
bool YummyLife::chatHintKeyDown(unsigned char inASCII) {
    if(inASCII != 9 && inASCII != 13) return false;
    LivingLifePage* page = HetuwMod::livingLifePage;
    if(inASCII == 9 && !hintTabExtend.empty() && page != NULL && HetuwMod::bChatCommandHints && page->hetuwSayFieldIsFocused()) {
        char* raw = page->yummySayFieldText();
        bool again = hintTabDone == raw;
        delete [] raw;
        std::string full = hintTabExtend;
        hintTabDone.clear();
        hintTabExtend.clear();
        if(again) {
            page->yummySetSayFieldText(full.c_str());
            return true;
        }
    }
    if(inASCII == 13 && !hintPicked) return false;
    if(!refreshCommandHints()) return false;
    if(hintSel >= (int)hintLines.size()) hintSel = 0;
    const HintLine& l = hintLines[hintSel];
    page->yummySetSayFieldText(l.completion.c_str());
    if(inASCII == 9 && !l.extended.empty() && l.extended != l.completion) {
        hintTabDone = l.completion;
        hintTabExtend = l.extended;
    }
    return inASCII == 9;
}

// Up/Down moves the hint selection. Returns true if the key was used.
// Up on the first hint, or Down when there's nothing to move to, is left
// alone so the normal chat history navigation still works.
static bool moveHintSelection(int inKeyCode);

bool YummyLife::chatHintSpecialKeyDown(int inKeyCode) {
    if(inKeyCode != MG_KEY_UP && inKeyCode != MG_KEY_DOWN) return false;
    if(moveHintSelection(inKeyCode)) return true;

    // the game will now step through chat history, remember what was there
    LivingLifePage* page = HetuwMod::livingLifePage;
    hintTextBeforeArrow.clear();
    if(page != NULL && page->hetuwSayFieldIsFocused()) {
        char* raw = page->yummySayFieldText();
        hintTextBeforeArrow = raw;
        delete [] raw;
    }
    hintArrowPending = true;
    return false;
}

static bool moveHintSelection(int inKeyCode) {
    if(!refreshCommandHints()) return false;
    int n = (int)hintLines.size();
    if(inKeyCode == MG_KEY_UP) {
        if(hintSel <= 0) return false;
        hintSel--;
    } else {
        if(n <= 1) return false;
        if(hintSel < n - 1) hintSel++;
    }
    hintPicked = true;
    if(hintSel < hintTop) hintTop = hintSel;
    if(hintSel >= hintTop + HINT_MAX_LINES) hintTop = hintSel - HINT_MAX_LINES + 1;
    return true;
}

static void drawCommandHints() {
    if(!refreshCommandHints()) return;
    LivingLifePage* page = HetuwMod::livingLifePage;

    std::vector<std::string> lines;
    if(!hintHeader.empty()) lines.push_back(hintHeader);
    int total = (int)hintLines.size();
    int end = std::min(total, hintTop + HINT_MAX_LINES);
    if(hintTop > 0) lines.push_back(std::to_string(hintTop) + " above");
    int firstHintRow = (int)lines.size() - hintTop; // row index of hint 0
    for(int i = hintTop; i < end; i++) lines.push_back(hintLines[i].label);
    if(end < total) lines.push_back("+" + std::to_string(total - end) + " more");

    HetuwFont* font = HetuwMod::customFont;
    double scale = font->hetuwGetScaleFactor();
    font->hetuwSetScaleFactor(scale * HetuwMod::guiScale);
    double lineHeight = font->getFontHeight() * 1.1;
    double pad = font->hetuwGetSpaceWidth() * 2;

    double maxWidth = 0;
    for(const std::string& l : lines) maxWidth = std::max(maxWidth, (double)font->measureString(l.c_str()));

    // left edge lines up with where the chat text starts
    doublePair paperPos = add(page->yummyNotePaperPos(), lastScreenViewCenter);
    double left = paperPos.x - 160;
    double bottom = paperPos.y + 150;

    for(size_t i = 0; i < lines.size(); i++) {
        doublePair pos = { left, bottom + lineHeight * (lines.size() - 1 - i) };
        bool selected = (int)i - firstHintRow == hintSel;
        if(selected) setDrawColor(0.25, 0.25, 0.25, 0.9);
        else         setDrawColor(0, 0, 0, 0.8);
        drawRect({ left + maxWidth / 2, pos.y }, maxWidth / 2 + pad, lineHeight / 2);
        setDrawColor(1, 1, 1, 1);
        font->drawString(lines[i].c_str(), { left, pos.y }, alignLeft);
    }
    font->hetuwSetScaleFactor(scale);
}

void YummyLife::livingLifeDraw(){
    drawCommandHints();
    ChatLog::draw();
    if(AFK::isAFK()){
        HetuwFont *customFont = HetuwMod::customFont;
        double scale = customFont->hetuwGetScaleFactor();
	    customFont->hetuwSetScaleFactor(scale * HetuwMod::guiScale * 1.4);
	    doublePair drawPos = lastScreenViewCenter;
        int afkDuration = HetuwMod::curStepSecondsSince1970 - AFK::getStartAfkTime();
        char afkDurationStr[50];
        if (afkDuration >= 60) {
            snprintf(afkDurationStr, sizeof(afkDurationStr), " (%.1f min)", afkDuration / 60.0);
        } else {
            snprintf(afkDurationStr, sizeof(afkDurationStr), " (%d sec)", afkDuration);
        }
        char afkMessage[100];
        snprintf(afkMessage, sizeof(afkMessage), "You are AFK%s", afkDurationStr);
        drawPos = HetuwMod::drawCustomTextWithBckgr(drawPos, afkMessage);
        char timesEatenStr[50];
        snprintf(timesEatenStr, sizeof(timesEatenStr), "Eaten %d times", AFK::getTimesEaten());
        drawPos = HetuwMod::drawCustomTextWithBckgr(drawPos, timesEatenStr);
        if(AFK::isEnabled()) {
            drawPos = HetuwMod::drawCustomTextWithBckgr(drawPos, "Status: Running");
        }else{
            drawPos = HetuwMod::drawCustomTextWithBckgr(drawPos, "Status: Disabled"); 
            if(AFK::getStatusMessage()) {
                drawPos = HetuwMod::drawCustomTextWithBckgr(drawPos, AFK::getStatusMessage());
            }
            drawPos = HetuwMod::drawCustomTextWithBckgr(drawPos, "Please turn AFK off, then on to re-enable");
        }
	    customFont->hetuwSetScaleFactor(scale);
    }
}

// Return true to block command from being proccessed
bool YummyLife::handlePlayerCommand(char* inCommand){
    if(strcmp(inCommand, "/AFK") == 0){
        if(!AFK::isAFK()) AFK::setAFK(true);
        else              AFK::setAFK(false);
        return true;
    }
    return false;
}

// Draws the players leaderboars name (if avaliable) at a given position
void YummyLife::drawLeaderboardName(doublePair pos){
    const char* leaderboardName = getLeaderboardName();
    if(leaderboardName == NULL) return;
    //char* message = new char[strlen(leaderboardName) + 10]; // 10 is for "LB Name: "
    //sprintf(message, "LB Name: %s", leaderboardName);
    drawMessage(leaderboardName, pos);
    //delete[] message;
}

// Final cleanup, make sure everything is freed, etc.
void YummyLife::cleanUp() {
    if(screenshotSound != NULL)
        freeSoundSprite(screenshotSound);
}

SoundSpriteHandle YummyLife::loadChimeSound() {
    return loadSoundSprite("otherSounds", tholCompat ? "chime.aiff" : "tutorialChime.aiff");
}

void YummyLife::takingScreenshot() {
    if(screenshotSound == NULL) screenshotSound = loadChimeSound();
    if(screenshotSound != NULL) playSoundSprite(screenshotSound, 0.1 * getSoundEffectsLoudness());
}


void YummyLife::yumEaten(int objectID, int lifeID){
    if(!HetuwMod::bStoreEatenYums) return;

    // Cleanup, then start a new file if we need to
    if(lastYumsLifeID == -1 || lastYumsLifeID != lifeID) {
        clearLastYums();
        lastYumsLifeID = lifeID;

        bool result = setupLastYumsFile(lifeID);
        if(!result) {
            clearLastYums();
            return;
        }
    }

    // Don't add food to text file if it's not unique
    if(ONLY_ADD_UNIQUE_YUMS)
    for(unsigned int i = 0; i < lastYums.size(); i++)
        if(objectID == lastYums[i]) return;

    appendLastYumsFile(objectID);
    lastYums.push_back(objectID);
}

std::vector<int> YummyLife::getLastYums(int lifeID){
    if(!HetuwMod::bStoreEatenYums) return {};

    // lastYums.txt hasn't been read yet
    if(lastYumsLifeID == -1) {
        readLastYumsFile();
    }

    // No info from lastYums.txt (it's still -1)
    if(lastYumsLifeID == -1) return {};

    // The stashed lifeID is different then our current one, wiping information
    if(lastYumsLifeID != lifeID) {
        clearLastYums();
        return {};
    }

    return lastYums;
}

void YummyLife::clearLastYums(){
    if(!HetuwMod::bStoreEatenYums) return;

    lastYumsLifeID = -1;
    lastYums.clear();
    deleteLastYumsFile();
}

void YummyLife::readLastYumsFile() {
    std::ifstream lyFile(LAST_YUMS_FILE);

    if(!lyFile) {
        printf("'%s' was not found\n", LAST_YUMS_FILE);
        return;
    }

    string firstLine;
    if(!std::getline(lyFile, firstLine)) {
        printf("No first line in '%s', deleting...\n", LAST_YUMS_FILE);
        lyFile.close();
        deleteLastYumsFile();
        return;
    }

    const string firstLinePrefix = "lifeid:";
    if(firstLine.rfind(firstLinePrefix, 0) != 0) {
        printf("First line in '%s' is wrong format ('%s'), deleting...\n", LAST_YUMS_FILE, firstLine.c_str());
        lyFile.close();
        deleteLastYumsFile();
        return;
    }

    int readLifeID = 0;
    try {
        readLifeID = std::stoi(firstLine.substr(firstLinePrefix.size()));
    } catch (...) {}

    if(readLifeID <= 0) {
        printf("LifeID in '%s' is wrong format ('%s'), deleting...\n", LAST_YUMS_FILE, firstLine.c_str());
        lyFile.close();
        deleteLastYumsFile();
        return;
    }
    lastYumsLifeID = readLifeID;

    lastYums.clear();
    string line;
    while(std::getline(lyFile, line)) {
        try {
            int val = std::stoi(line);
            lastYums.push_back(val);
        } catch (...) {}
    }

    printf("Loaded %d eaten food from '%s' with LifeID:%d\n", lastYums.size(), LAST_YUMS_FILE, lastYumsLifeID);

    lyFile.close();
}

bool YummyLife::appendLastYumsFile(int itemID){
    std::fstream lyFile(LAST_YUMS_FILE, std::ios::in | std::ios::out | std::ios::ate);

    if(!lyFile) {
        printf("Error opening '%s' for appending\n", LAST_YUMS_FILE);
        return false;
    }

    if (lyFile.tellg() > 0) {
        lyFile.seekg(-1, std::ios::end);
        char lastChar;
        lyFile.get(lastChar);

        if (lastChar != '\n') {
            lyFile.clear();
            lyFile.seekp(0, std::ios::end);
            lyFile << '\n';
        }
    }

    lyFile.clear();
    lyFile.seekp(0, std::ios::end);
    lyFile << itemID << "\n";

    lyFile.close();
    return true;
}

bool YummyLife::deleteLastYumsFile(){
    return (std::remove(LAST_YUMS_FILE) == 0);
}

bool YummyLife::setupLastYumsFile(int lifeID){
    std::ofstream lyFile(LAST_YUMS_FILE, std::ios::trunc);

    if (!lyFile) {
        printf("Error creating or clearing '%s'\n", LAST_YUMS_FILE);
        return false;
    }

    // Write the first line to the file
    lyFile << "lifeid:" << lifeID << "\n";
    lyFile.close();

    return true;
}


void YummyLife::Gallery::setGalleryMaxDimensions(doublePair maxDimentions){
    maxGalleryImageDim = maxDimentions;
}

void YummyLife::Gallery::setGalleryMaxDimensions(int maxWidth, int maxHeight){
    doublePair dPair;
    dPair.x = maxWidth;
    dPair.y = maxHeight;
    setGalleryMaxDimensions(dPair);
}

// Initilize the gallery's files and length, start at index 0
void YummyLife::Gallery::initGallery(const char* galleryDirPath){
    //initYummyPhexessories("YummyLiveResources/Phexessories");
    // If the Gallery is disabled, we will return instantly
    if(!HetuwMod::bGalleryEnabled) return;

    int numDirChildren;
    gallerySize = 0;

    // No index will be loaded
    galleryImageIndex = -1;

    File** files = getDirectoryFiles(galleryDirPath, &numDirChildren);

    if(!files) {
        printf("Failed to load gallery\n");
        return;
    }

    if(numDirChildren == 0){
        printf("No files in the gallery folder\n");
        return;
    }

    for (int i = 0; i < numDirChildren; i++){
        const char* fullFileName = files[i]->getFullFileName();
        if(isTgaFileName(fullFileName))
            galleryFileNames.push_back(fullFileName);
    }

    gallerySize = galleryFileNames.size();

    if(gallerySize == 0){
        printf("No files ending in '.tga' in gallery");
        return;
    }

    printf("found %d screenshots\n", gallerySize);
}

// Returns the current index of the selected image, -1 if none
int YummyLife::Gallery::getGalleryImageIndex() {
    return galleryImageIndex;
}

void YummyLife::Gallery::loadGalleryIndex(int inIndex) {
    // something happened
    if(inIndex == -1) {
        printf("Cannot load an index of -1\n");
        // Don't want to crash :(
        return;
    }

    if(inIndex < 0 || inIndex >= gallerySize) {
        std::cerr << "Index " << inIndex << " is out of bounds for gallerySize " << gallerySize << "\n";
        throw std::runtime_error("Passed in index below 0 or above gallerySize");
    }

    if(galleryImageSprite)
        freeSprite(galleryImageSprite);

    galleryImageIndex = inIndex;

    const string fileName = galleryFileNames[galleryImageIndex];

    if (isTgaFileName(fileName))
        galleryImageSprite = loadSpriteBase(fileName.c_str()); // Try to load .tga file
    else 
        // this shouldn't happen anymore, since I filter out non-tga files
        galleryImageSprite = loadSprite("swapButton.tga"); // Non-.tga files default to placeholder

    // Check if the image failed, try to load swapButton again
    if (!galleryImageSprite) {
        std::cerr << "Failed to load image: " << fileName 
                << ". Loading placeholder image instead.\n";
        galleryImageSprite = loadSprite("swapButton.tga");
    }

    // Final fallback in case the placeholder also fails
    if (!galleryImageSprite) {
        throw std::runtime_error("Failed to load both primary and placeholder images.");
    }

    int imageWidth = getSpriteWidth(galleryImageSprite);
    int imageHeight = getSpriteHeight(galleryImageSprite);

    float widthScale = (float)maxGalleryImageDim.x / imageWidth;
    float heightScale = (float)maxGalleryImageDim.x / imageHeight;

    galleryImageScale = std::min(widthScale, heightScale);

    std::cout << "Name: " << fileName << ", Scale: " << galleryImageScale << ", imgW: " << imageWidth << ", imgH: " << imageHeight <<  "\n";
}

void YummyLife::Gallery::drawGallery(doublePair pos){
    if (!galleryImageSprite) return;
    drawSprite(galleryImageSprite, pos, galleryImageScale);
}

int YummyLife::Gallery::loadNextGalleryImage(){
    if(gallerySize > 0){
        galleryImageIndex++;
        if(galleryImageIndex >= gallerySize) galleryImageIndex = 0;
        loadGalleryIndex(galleryImageIndex);
        return galleryImageIndex;
    }
    return -1;
}

int YummyLife::Gallery::loadPreviousGalleryImage(){
    if(gallerySize > 0){
        galleryImageIndex--;
        if(galleryImageIndex < 0) galleryImageIndex = gallerySize-1;
        loadGalleryIndex(galleryImageIndex);
        return galleryImageIndex;
    }
    return -1;
}

int getRandomGalleryIndex(int gallerySize, int excludeIndex = -1){
    if(gallerySize <= 0) return -1;
    if(gallerySize == 1) return 0;
    int cap = 0;
    int res;
    while(cap < 20){
        res = jRand.getRandomBoundedInt(0, gallerySize - 1);
        if(res != excludeIndex) return res;
        cap++;
    }
    return 0;
}

int YummyLife::Gallery::loadRandomGalleryImage(int excludeIndex){
    int newIndex = getRandomGalleryIndex(gallerySize, excludeIndex);
    std::cout << "rand: " << newIndex << "\n";
    loadGalleryIndex(newIndex);
    return newIndex;
}

int YummyLife::Gallery::getGallerySize(){
    return gallerySize;
}

YummyLife::Gallery::~Gallery() {
    if (galleryImageSprite)
        freeSprite(galleryImageSprite);
}

void YummyLife::API::parseVersionTag(const char* versionTag, int* major, int* minor) {
    *major = -1;
    *minor = -1;
    if (versionTag == nullptr) return;

    if (versionTag[0] == 'v')
        versionTag++;

    int parsedMinor = 0;
    sscanf(versionTag, "%d.%d", major, &parsedMinor);
    *minor = parsedMinor;
}

// Sets flags to wait until item we're holding has changed
void YummyLife::AFK::wait(float seconds){
    waitStartTime = HetuwMod::curStepSecondsSince1970;
    waitingSeconds = seconds;
    bIsWaiting = true;
}

int YummyLife::AFK::secondsWaited(){
    return HetuwMod::curStepSecondsSince1970 - waitStartTime;
}

void YummyLife::AFK::stopWaiting(){
    bIsWaiting = false;
}

// Check and update waiting status based on Ms timeout
bool YummyLife::AFK::updateWaitingStatus(){
    if(!bIsWaiting) return false; // Return early to prevent redundant checks
    if(HetuwMod::curStepSecondsSince1970 - waitStartTime >= waitingSeconds) bIsWaiting = false;
    return bIsWaiting;
}

void YummyLife::AFK::step(){
    if(!is_enabled || !is_afk) return;
    if(startAfkPos != HetuwMod::ourLiveObject->currentPos) setAFK(false, "Moved, AFK stopped");
    if (HetuwMod::curStepSecondsSince1970 - startAfkTime > (6000)) setEnabled(false, "AFK timeout after 100 minutes"); // 6000 seconds = 100 minutes
    if(updateWaitingStatus()) return; // If we're still waiting, skip the rest of the AFK logic
    if(!is_enabled || !is_afk) return;

    LiveObject *ourLiveObject = HetuwMod::ourLiveObject;
    if(!ourLiveObject) return setEnabled(false, "ERROR: No live object");

    // If we don't need to eat, nothing more needs to be done
    if(ourLiveObject->foodStore > ourLiveObject->foodCapacity - HetuwMod::iAfkHungerThreshold && ourLiveObject->foodStore >= 2) return;

    bool holdingItem = (ourLiveObject->holdingID > 0);
    bool edibleItem = false;
    float itemSize = 0;
    if(holdingItem){
        ObjectRecord* obj = getObject(ourLiveObject->holdingID, true);
        if(obj) {
            edibleItem = (obj->foodValue > 0);
            itemSize = obj->containSize;
            }
    }

    // Eat held item
    if (edibleItem) {
        HetuwMod::useOnSelf();
        timesEaten++;
        numCycles = 0;
        wait(5); // Wait 5 seconds before checking again to give time for the food to be eaten and hunger to update
        return;
    }

    if (!HetuwMod::weAreWearingABackpack()){ // Not wearing a backpack, so can't put item away, stop AFK
        setEnabled(false, "No backpack, can't cycle items");
        return;
    }

    ObjectRecord *backpackItem = ourLiveObject->clothing.backpack;
    if(numCycles > (backpackItem->numSlots*2)){ // We've tried cycling through all backpack slots twice (just to be safe), stop AFK
        setEnabled(false, "Cycled through all backpack slots, no food found");
        return;
    }

    if(itemSize > backpackItem->slotSize){
        // Item is too big for backpack, stop AFK
        setEnabled(false, "Item cannot fit in backpack");
        return;
    }

    // Cycle to the next item, hopefully it's food!
    HetuwMod::useBackpack(true, -1);
    numCycles++;
    wait(5);
}

void YummyLife::AFK::setAFK(bool afk, const char* msg){
    is_afk = afk;
    numCycles = 0;
    is_enabled = true;
    statusMessage = msg;
    startAfkPos = HetuwMod::ourLiveObject->currentPos;
    startAfkTime = HetuwMod::curStepSecondsSince1970;
    timesEaten = 0;
    if(msg) std::cout << msg << "\n";
}

void YummyLife::AFK::setEnabled(bool enable, const char* msg){
    is_enabled = enable;
    statusMessage = msg;
    if(msg) std::cout << msg << "\n";
}

const char* YummyLife::LiveResources::getGitHubLiveResourcesPath(){
    return "olliez-mods/YummyLife/master/yummyLifeLiveResources/";
}

bool YummyLife::LiveResources::ensureDirectoriesExistForFile(const char* filepath){
    if (filepath == nullptr || filepath[0] == '\0') return true;

    std::string path = filepath;
    std::replace(path.begin(), path.end(), '\\', '/'); // normalize
    size_t pos = path.find_last_of('/');
    if (pos == std::string::npos) return true; // no dirs to create

    std::string dirPath = path.substr(0, pos);
    size_t start = 0;
    while (start < dirPath.size()) {
        size_t slash = dirPath.find('/', start);
        std::string sub = (slash == std::string::npos) ? dirPath : dirPath.substr(0, slash);
        if (sub.empty()) { start = (slash == std::string::npos) ? dirPath.size() : slash + 1; continue; }

        File dir(NULL, sub.c_str());
        if (!dir.exists()) {
            if (!dir.makeDirectory()) {
                std::cout << "Failed to create directory: " << sub << "\n";
                return false;
            } else {
                std::cout << "Created directory: " << sub << "\n";
            }
        } else if (!dir.isDirectory()) {
            std::cout << "Path exists but is not a directory: " << sub << "\n";
            return false;
        }

        if (slash == std::string::npos) break;
        start = slash + 1;
    }
    return true;
}

bool YummyLife::LiveResources::downloadLiveResourceFile(const char* resourceName, const char* localPath){
    string fullPath = string(getGitHubLiveResourcesPath()) + resourceName;

    // Ensure path starts with a '/'
    if (fullPath[0] != '/') {
        string fixedPath = "/";
        fixedPath += fullPath;
        fullPath = fixedPath;
    }

    const char* host = "https://raw.githubusercontent.com";
    httplib::Client cli(host);
    cli.set_connection_timeout(5); // 5 second timeout

    std::cout << "Downloading resource from '" << host << fullPath << "' to '" << localPath << "'\n";
    auto res = cli.Get(fullPath.c_str());

    if (!res || res->status != 200) {
        std::cout << "Failed to download " << fullPath << " (status " 
                  << (res ? res->status : -1) << ")\n";
        return false;
    }

    if(!ensureDirectoriesExistForFile(localPath)) {
        std::cout << "Failed to ensure directories exist for file: " << localPath << "\n";
        return false;
    }

    std::ofstream outFile(localPath, std::ios::binary);
    if (!outFile) {
        std::cout << "Error creating file: " << localPath << "\n";
        return false;
    }
    outFile.write(res->body.c_str(), res->body.size());
    outFile.close();
    return true;
}

json fetchLiveResourcesConfig() {
    httplib::Client cli("https://raw.githubusercontent.com");
    cli.set_connection_timeout(5); // 5 second timeout

    string f_path = string(YummyLife::LiveResources::getGitHubLiveResourcesPath()) + "liveResources.json";
    auto res = cli.Get(f_path.c_str());

    if (!res || res->status != 200) {
        std::cout << "Failed to fetch live resources config (status " 
                  << (res ? res->status : -1) << ")\n";
        return json();
    }

    try {
        return json::parse(res->body);
    } catch (const json::parse_error& e) {
        std::cout << "JSON parse error: " << e.what() << "\n";
        return json();
    }
}

json readLocalResourceVersions() {
    std::ifstream versionsFile("YummyLiveResources/localResourceVersions.json");
    if (!versionsFile) {
        std::cout << "Failed to open 'YummyLiveResources/localResourceVersions.json' for reading\n";
        return json();
    }

    try {
        json localVersions;
        versionsFile >> localVersions;
        versionsFile.close();
        return localVersions;
    } catch (const json::parse_error& e) {
        std::cout << "JSON parse error in local resource versions: " << e.what() << "\n";
        versionsFile.close();
        return json();
    }
}

bool writeLocalResourceVersions(const json& versions) {
    std::ofstream versionsFile("YummyLiveResources/localResourceVersions.json");
    if (!versionsFile) {
        std::cout << "Failed to open 'YummyLiveResources/localResourceVersions.json' for writing\n";
        return false;
    }

    try {
        if (versions.is_null()) {
            versionsFile << "{}";
        } else {
            versionsFile << versions.dump(2);
        }
        versionsFile.close();
        return true;
    } catch (const json::exception& e) {
        std::cout << "JSON write error: " << e.what() << "\n";
        versionsFile.close();
        return false;
    }
}

std::vector<std::string> readLocalWhitelist() {
    std::vector<std::string> whitelist;
    std::ifstream whitelistFile("YummyLiveResources/localWhitelist.txt");
    if (!whitelistFile) {
        std::cout << "Failed to open 'YummyLiveResources/localWhitelist.txt' for reading\n";
        return whitelist;
    }

    std::string line;
    while (std::getline(whitelistFile, line)) {
        // Trim whitespace
        line.erase(0, line.find_first_not_of(" \t\r\n"));
        line.erase(line.find_last_not_of(" \t\r\n") + 1);
        // Skip comments and empty lines
        if (line.empty() || line[0] == '#') continue;
        whitelist.push_back(line);
    }
    whitelistFile.close();
    return whitelist;
}

bool verifyBaseResourceFolderExists() {
    // Make sure we are in the right folder by checking a couple files exist
    // We expect "sprites/" and "settings/"
    if (!File(NULL, "sprites").exists() || !File(NULL, "sprites").isDirectory()) {
        std::cout << "Can't verify we are in the OHOL folder for liveResource downloads\n";
        std::cout << "Missing 'sprites' directory\n";
        return false;
    }
    if (!File(NULL, "settings").exists() || !File(NULL, "settings").isDirectory()) {
        std::cout << "Can't verify we are in the OHOL folder for liveResource downloads\n";
        std::cout << "Missing 'settings' directory'\n";
        return false;
    }

    File baseDir(NULL, "YummyLiveResources");
    // Exists but isn't a directory - Error
    if (baseDir.exists() && !baseDir.isDirectory()) {
        std::cout << "'YummyLiveResources' exists but is not a directory\n";
        return false;
    }
    // Attempted to create the directory, but can't - Error
    if (!baseDir.exists() && !baseDir.makeDirectory()) {
        std::cout << "Failed to create 'YummyLiveResources' directory\n";
        return false;
    }

    // Only create supporting files if they do not exist
    File whitelistFileObj(NULL, "YummyLiveResources/localWhitelist.txt");
    if (!whitelistFileObj.exists()) {
        std::ofstream whitelistFile("YummyLiveResources/localWhitelist.txt");
        if (!whitelistFile) {
            std::cout << "Failed to create 'YummyLiveResources/localWhitelist.txt'\n";
            return false;
        }
        whitelistFile << "# List of local resources that are whitelisted against the live versions\n";
        whitelistFile << "# Add one resource name per line (e.g. images/testImg.png)\n";
        whitelistFile << "# Expected '/' for directories\n";
        whitelistFile.close();
        std::cout << "Created 'YummyLiveResources/localWhitelist.txt'\n";
    }

    File versionsFileObj(NULL, "YummyLiveResources/localResourceVersions.json");
    if (!versionsFileObj.exists()) {
        std::ofstream versionsFile("YummyLiveResources/localResourceVersions.json");
        if (!versionsFile) {
            std::cout << "Failed to create 'YummyLiveResources/localResourceVersions.json'\n";
            return false;
        }
        versionsFile << "{}";
        versionsFile.close();
        std::cout << "Created 'YummyLiveResources/localResourceVersions.json'\n";
    }

    return true;
}


int compareVersionTags(const string a, const string b, bool throwOnError = false) {
    if(a.empty() || b.empty()) {
        if(throwOnError) throw std::invalid_argument("One or both version tags are empty");
        return 0; // Consider equal if one is empty
    }

    int aMajor = -1, aMinor = -1;
    int bMajor = -1, bMinor = -1;

    YummyLife::API::parseVersionTag(a.c_str(), &aMajor, &aMinor);
    YummyLife::API::parseVersionTag(b.c_str(), &bMajor, &bMinor);

    if (aMajor == -1 || bMajor == -1) {
        if (throwOnError) throw std::invalid_argument("Failed to parse version tags for comparison : '" + a + "' or '" + b + "'");
        return 0; // Consider equal if parsing fails
    }

    if (aMajor != bMajor)
        return (aMajor < bMajor) ? -1 : 1;
    if (aMinor != bMinor)
        return (aMinor < bMinor) ? -1 : 1;
    return 0; // Equal
}

std::string calcFileHash(const std::string& filepath) {
    std::ifstream file(filepath, std::ios::binary);
    if (!file) {
        std::cout << "File not found: " << filepath << "\n";
        return "";
    }

    SHA256_CTX sha256;
    SHA256_Init(&sha256);

    std::vector<char> buffer(4096);
    while (file.good()) {
        file.read(buffer.data(), buffer.size());
        std::streamsize bytesRead = file.gcount();
        if (bytesRead > 0) {
            SHA256_Update(&sha256, buffer.data(), bytesRead);
        }
    }

    unsigned char hash[SHA256_DIGEST_LENGTH];
    SHA256_Final(hash, &sha256);

    std::ostringstream result;
    for (int i = 0; i < SHA256_DIGEST_LENGTH; ++i) {
        result << std::hex << std::setw(2) << std::setfill('0') << (int)hash[i];
    }
    return result.str();
}

void YummyLife::LiveResources::initLiveResources(const char* clientVersionTag) {
    std::cout << "Initializing live resources...\n";

    bool resourceEnvOk = verifyBaseResourceFolderExists();
    if (!resourceEnvOk) {
        std::cout << "Live resource environment not setup correctly, skipping live resource download\n";
        return;
    }
    json liveResourcesConfig = fetchLiveResourcesConfig();
    if (liveResourcesConfig.is_null()) {
        std::cout << "Failed to fetch or parse live resources config (or empty), skipping live resource download\n";
        return;
    }
    if (!liveResourcesConfig.contains("resources") || !liveResourcesConfig["resources"].is_object()) {
        std::cout << "Live resources config missing 'resources' object, skipping live resource download\n";
        return;
    }

    json liveResources = liveResourcesConfig["resources"];
    json localResourceVersions = readLocalResourceVersions();
    std::vector<std::string> localWhitelist = readLocalWhitelist();

    json newLocalResourceVersions;

    // Iterate through each resource in the live resources config and check against local versions
    // download or update if necessary
    for (auto it = liveResources.items().begin(); it != liveResources.items().end(); ++it) {
        const string& resourceName = it.key();
        json& resourceInfo = it.value();

        string localPath = "YummyLiveResources/" + resourceName;
        bool fileExists = File(NULL, localPath.c_str()).exists();

        int resourceVersion = resourceInfo.value("version", 1); // 1 is default if not specified
        string fSupV = resourceInfo.value("firstSupV", "");
        string lSupV = resourceInfo.value("lastSupV", "");
        bool deprecated = resourceInfo.value("deprecated", false);
        bool shouldRemoved = resourceInfo.value("removed", false);
        bool isTestResource = resourceInfo.value("isTestResource", false);
        string resourceHash = resourceInfo.value("hash", "");

        // Skip test resources if not a dev build
        if (isTestResource) {
        #ifndef DEV_BUILD
            continue;
        #endif
        }

        // Step 0: Check if the resource is whitelisted by the user, skip if so
        bool whitelisted = (std::find(localWhitelist.begin(), localWhitelist.end(), resourceName) != localWhitelist.end());

        // Step 1: Check if we have a version recorded in localResourceVersions
        auto localIt = localResourceVersions.find(resourceName);
        bool hasLocalVersion = (localIt != localResourceVersions.end());
        int localVersion = (hasLocalVersion && fileExists) ? localIt.value().get<int>() : 0;

        bool needsDownload = false;
        bool needsDelete   = false; // Delete if present locally

        // hash check (forces replace)
        // If the hash is provided, we should check it, if hashes are different, we need to replace (even if whitelisted)
        if (!resourceHash.empty()) {
            if (fileExists) {
                std::string localFileHash = calcFileHash(localPath);
                if(localFileHash.empty()) {
                    needsDownload = true; // Failed to calculate hash, try to re-download
                    std::cout << "Failed to calculate hash for " << resourceName << ", will re-download\n";
                } else if (localFileHash != resourceHash) {
                    needsDownload = true;
                    std::cout << "Hash mismatch for " << resourceName << ", will re-download\n";
                }
            }
        }
        // If the resource isn't whitelisted, download/update if we don't have a local version
        // or if the local version is older than the remote version
        if (!whitelisted) {
            if (!hasLocalVersion || resourceVersion > localVersion) {
                needsDownload = true;
            }
        }
        // deprecation - never download if deprecated
        if (deprecated) {
            needsDownload = false;
        }
        // Removal - always delete if marked for removal (and not whitelisted)
        if (shouldRemoved && !whitelisted) {
            needsDelete = true; // Delete the file
        }
        // supported versions check
        int cmpFirst = compareVersionTags(clientVersionTag, fSupV);
        int cmpLast  = compareVersionTags(clientVersionTag, lSupV);

        // If not whitelisted and outside the supported version range, we need to delete it
        if (!whitelisted && ((!fSupV.empty() && cmpFirst < 0) || (!lSupV.empty() && cmpLast > 0))) {
            needsDownload = false;
            needsDelete = true; // Delete if present locally
        }

        if (needsDelete) {
            if (fileExists) {
                if (std::remove(localPath.c_str()) == 0) {
                    std::cout << "Deleted local resource: " << localPath << "\n";
                } else {
                    std::cout << "Failed to delete local resource: " << localPath << "\n";
                }
            }
            continue; // Skip to next resource
        }

        if (needsDownload) {
            bool success = downloadLiveResourceFile(resourceName.c_str(), localPath.c_str());
            if (success) {
                newLocalResourceVersions[resourceName] = resourceVersion;
                std::cout << "Downloaded live resource: " << resourceName << " to " << localPath << "\n";
            } else {
                std::cout << "Failed to download live resource: " << resourceName << "\n";
            }
        } else if(hasLocalVersion && fileExists) {
            newLocalResourceVersions[resourceName] = localVersion;
        }
    }

    writeLocalResourceVersions(newLocalResourceVersions);
    std::cout << "Live resources initialization complete.\n";
}

void YummyLife::AccountManager::loadSavedAccounts() {
    accounts.clear();

    std::ifstream accountsFile(SAVED_ACCOUNTS_FILE);
    if (!accountsFile) {
        std::cout << "No saved accounts file found\n";
        return;
    }

    // local;leaderboardName;notes;ohol_email;ohol_key
    // shared;leaderboardName;notes;accessToken;ownerToken - ownerToken is optional
    std::string line;
    int lineNumber = 0;
    while (std::getline(accountsFile, line)) {
        lineNumber++;
        std::istringstream lineStream(line);
        std::vector<std::string> parts;
        std::string token;
        while (std::getline(lineStream, token, ';')) {
            parts.push_back(token);
        }

        if (parts.size() < 4) {
            std::cout << "Malformed line in saved accounts file at line " << lineNumber << "\n";
            continue;
        }

        std::string type = parts[0];
        std::string leaderboardName = parts[1];
        std::string notes = parts[2];
        std::string field4 = parts[3];
        std::string field5 = (parts.size() > 4) ? parts[4] : std::string();

        if ( field4.empty() || (type == "local" && field5.empty()) ) {
            std::cout << "Missing required field/s in saved accounts file at line " << lineNumber << "\n";
            continue;
        }

        Account account;
        account.leaderboardName = leaderboardName;
        account.notes = notes;
        if (type == "local") {
            account.type = Account::Type::LOCAL;
            account.email = field4;
            account.key = field5;
        } else if (type == "shared") {
            account.type = Account::Type::SHARED;
            account.account_access_token = field4;
            if(!field5.empty()) {
                account.isOwner = true;
                account.owner_access_token = field5;
            }
        } else {
            std::cout << "Unknown account type in saved accounts file: " << type << "\n";
            continue;
        }
        accounts.push_back(account);
    }
    accountsFile.close();
    std::cout << "Loaded " << accounts.size() << " saved accounts\n";
}

void YummyLife::AccountManager::saveAccounts() {
    std::ofstream accountsFile(SAVED_ACCOUNTS_FILE, std::ios::trunc);
    if (!accountsFile) {
        std::cout << "Failed to open saved accounts file for writing\n";
        return;
    }

    for (const Account& account : accounts) {
        if (account.type == Account::Type::LOCAL) {
            accountsFile << "local;" << account.leaderboardName << ";" << account.notes << ";" << account.email << ";" << account.key;
        } else if (account.type == Account::Type::SHARED) {
            accountsFile << "shared;" << account.leaderboardName << ";" << account.notes << ";" << account.account_access_token;
            if(account.isOwner && !account.owner_access_token.empty()) {
                accountsFile << ";" << account.owner_access_token;
            }
        }
        accountsFile << "\n";
    }
    accountsFile.close();
    std::cout << "Saved " << accounts.size() << " accounts to file\n";
}

int YummyLife::AccountManager::addAccountLocal(const char* email, const char* key, const char* notes, const char* leaderboardName) {
    if(!email || !key || !notes) return -1;

    Account account;
    account.type = Account::Type::LOCAL;
    account.email = email;
    account.key = key;
    if (leaderboardName) account.leaderboardName = leaderboardName;
    if (notes) account.notes = notes;

    accounts.push_back(account);
    return static_cast<int>(accounts.size() - 1);
}

int YummyLife::AccountManager::addAccountShared(const char* account_access_token, const char* notes, const char* leaderboardName, const char* owner_access_token) {
    if(!account_access_token || !leaderboardName) return -1;

    Account account;
    account.type = Account::Type::SHARED;
    account.account_access_token = account_access_token;
    account.leaderboardName = leaderboardName;
    if (notes) account.notes = notes;
    if (owner_access_token) {
        account.isOwner = true;
        account.owner_access_token = owner_access_token;
    }
    accounts.push_back(account);
    return static_cast<int>(accounts.size() - 1);
}

int YummyLife::AccountManager::findAccountByIndex(int index, Account* outAccount) {
    if (index < 0 || static_cast<size_t>(index) >= accounts.size()) return -1;
    if (outAccount) *outAccount = accounts[index];
    return index;
}

int YummyLife::AccountManager::findMatchingLocalAccount(const char* email, const char* key, Account* outAccount) {
    for (size_t i = 0; i < accounts.size(); i++) {
        const Account& account = accounts[i];
        if (account.type == Account::Type::LOCAL &&
            account.email == email &&
            account.key == key) {
            if (outAccount) *outAccount = account;
            return static_cast<int>(i);
        }
    }
    return -1;
}

bool YummyLife::AccountManager::deleteAccountAtIndex(int index) {
    if (index < 0 || static_cast<size_t>(index) >= accounts.size()) return false;
    accounts.erase(accounts.begin() + index);
    return true;
}

// Tries to parse an HTTP response body as JSON and return the "error" or "message" field.
// Returns an empty string if the body is empty, not valid JSON, or neither field is present.
static std::string getResponseMessage(const std::string& body) {
    if (body.empty()) return "";
    try {
        json response = json::parse(body);
        if (response.contains("error") && response["error"].is_string())
            return response["error"].get<std::string>();
        if (response.contains("message") && response["message"].is_string())
            return response["message"].get<std::string>();
    } catch (...) {}
    return "";
}

bool YummyLife::AccountManager::createSharedAccount(const char* email, const char* key, const char* lb_name, int& account_index_out) {
    // Must have email, key, and leaderboard name to create a shared account
    if(!email || !key || !lb_name || strlen(email) == 0 || strlen(key) == 0 || strlen(lb_name) == 0) {
        std::cerr << "Email, key, and leaderboard name are required to create a shared account\n";
        std::cerr << "Provided email: '" << (email ? email : "") << "', key: '" << (key ? key : "") << "', leaderboard name: '" << (lb_name ? lb_name : "") << "'\n";
        return false;
    }

    httplib::Client cli("https://beta.oholcurse.com");
    cli.set_connection_timeout(5);
    json body;
    body["email"] = email;
    body["key"] = key;
    body["leaderboard_name"] = lb_name;
    auto res = cli.Post("/api/v1/shared-account/create", body.dump(), "application/json");

    if(!res || res->status < 200 || res->status >= 300) {
        std::string msg = res ? getResponseMessage(res->body) : "";
        std::cerr << "Failed to create shared account (status " << (res ? res->status : -1) << ")"
                  << (msg.empty() ? "" : ": " + msg) << "\n";
        return false;
    }

    try {
        json response = json::parse(res->body);
        bool success = response.value("success", false);
        if (!success) {
            std::cerr << "Shared account creation failed: " << response.value("message", "No message provided") << "\n";
            return false;
        }
        string accountAccessToken = response.value("account_token", "");
        string ownerAccessToken = response.value("owner_token", "");

        if(accountAccessToken.empty()) {
            std::cerr << "Shared account creation response missing account token\n";
            return false;
        }
        if(ownerAccessToken.empty()) {
            std::cerr << "Shared account creation response missing owner token\n";
            return false;
        }

        Account account;
        account.type = Account::Type::SHARED;
        account.account_access_token = accountAccessToken;
        account.isOwner = true;
        account.owner_access_token = ownerAccessToken;
        account.leaderboardName = lb_name;
        account.notes = "Owned shared account";
        accounts.push_back(account);
        account_index_out = static_cast<int>(accounts.size() - 1);
        YummyLife::AccountManager::saveAccounts(); // Instantly save to prevent losing the owner token
        return true;

    }  catch (const json::exception& e) {
        std::cerr << "Failed to parse response from shared account creation: " << e.what() << "\n";
        return false;
    }
}
bool YummyLife::AccountManager::fetchSharedAccountInfo(const char* account_access_token, std::string& out_email, std::string& out_leaderboardName, int& uses_left, double& expiration) {
    if(!account_access_token || strlen(account_access_token) == 0) {
        std::cerr << "Account access token is required to fetch shared account info\n";
        return false;
    }

    httplib::Client cli("https://beta.oholcurse.com");
    cli.set_connection_timeout(5);

    httplib::Request req;
    req.method = "GET";
    req.path = "/api/v1/shared-account/info";
    req.set_header("Content-Type", "application/json");
    httplib::Response resObj;
    httplib::Error err;

    json body;
    body["account_token"] = account_access_token;
    req.body = body.dump();

    bool sent = cli.send(req, resObj, err);
    auto res = sent ? std::make_shared<httplib::Response>(resObj) : nullptr;

    if(!res || res->status < 200 || res->status >= 300) {
        std::string msg = res ? getResponseMessage(res->body) : "";
        std::cerr << "Failed to fetch shared account info (status " << (res ? res->status : -1) << ")"
                  << (msg.empty() ? "" : ": " + msg) << "\n";
        return false;
    }

    try {
        json response = json::parse(res->body);
        bool success = response.value("success", false);
        if (!success) {
            std::cerr << "Failed to fetch shared account info: " << response.value("message", "No message provided") << "\n";
            return false;
        }

        std::string leaderboardName = response.value("leaderboard_name", "");
        std::string email = response.value("email", "");
        // Optional fields
        int usesLeft = (response.contains("uses_left") && !response["uses_left"].is_null()) ? response["uses_left"].get<int>() : -1;
        double expirationTime = (response.contains("expiration") && !response["expiration"].is_null()) ? response["expiration"].get<double>() : -1.0;

        if (leaderboardName.empty()) {
            std::cerr << "Shared account info response missing leaderboard name\n";
            return false;
        }
        if (email.empty()) {
            std::cerr << "Shared account info response missing email\n";
            return false;
        }
        uses_left = usesLeft;
        expiration = expirationTime;
        out_leaderboardName = leaderboardName;
        out_email = email;
        return true;

    } catch (const std::exception& e) {
        std::cerr << "Failed to parse response from shared account info fetch: " << e.what() << "\n";
        return false;
    }
}
bool YummyLife::AccountManager::loginSharedAccount(const char* account_access_token, const char* challenge, std::string& out_hashed_challenge, std::string& out_email) {
    if(!account_access_token || strlen(account_access_token) == 0) {
        std::cerr << "Account access token is required to fetch shared account info\n";
        return false;
    }

    httplib::Client cli("https://beta.oholcurse.com");
    cli.set_connection_timeout(5);
    json body;
    body["account_token"] = account_access_token;
    body["challenge"] = challenge;
    auto res = cli.Post("/api/v1/shared-account/login", body.dump(), "application/json");

    if(!res || res->status < 200 || res->status >= 300) {
        std::string msg = res ? getResponseMessage(res->body) : "";
        std::cerr << "Failed to login shared account (status " << (res ? res->status : -1) << ")"
                  << (msg.empty() ? "" : ": " + msg) << "\n";
        return false;
    }

    try {
        json response = json::parse(res->body);
        bool success = response.value("success", false);
        if (!success) {
            std::cerr << "Failed to login shared account: " << response.value("message", "No message provided") << "\n";
            return false;
        }

        std::string hashed_challenge = response.value("hashed_challenge", "");
        std::string email = response.value("email", "");

        if (hashed_challenge.empty()) {
            std::cerr << "Shared account login response missing hashed challenge\n";
            return false;
        }
        if(email.empty()) {
            std::cerr << "Shared account login response missing email\n";
            return false;
        }
        out_hashed_challenge = hashed_challenge;
        out_email = email;
        return true;

    }  catch (const json::exception& e) {
        std::cerr << "Failed to parse response from shared account login: " << e.what() << "\n";
        return false;
    }
}
bool YummyLife::AccountManager::editSharedAccount(const char* account_owner_token, const char* action, const char* value) {
    if(!account_owner_token || !action || strlen(account_owner_token) == 0) {
        std::cerr << "Account owner token and action are required to edit shared account\n";
        return false;
    }

    std::string sAction = action;

    // Valid actions: delete, set_expired, set_num_uses, set_expiration_date
    if(sAction != "delete" &&
       sAction != "set_expired" &&
       sAction != "set_num_uses" &&
       sAction != "set_expiration_date") {
        std::cerr << "Invalid action for editing shared account: " << sAction << "\n";
        return false;
    }

    // Delete doesn't require a value, but all other actions do
    if(sAction != "delete" && strlen(value) == 0) {
        std::cerr << "Value is required for action '" << sAction << "'\n";
        return false;
    }

    httplib::Client cli("https://beta.oholcurse.com");
    cli.set_connection_timeout(5);
    json body;
    body["owner_token"] = account_owner_token;
    body["action"] = action;

    if(sAction == "delete" || sAction == "set_expired") {
        // No additional value needed
    } else if (sAction == "set_num_uses") {
        int numUses = std::stoi(value);
        body["max_uses"] = numUses;
    } else if (sAction == "set_expiration_date") {
        // Expecting a unix timestamp in seconds
        long expirationTimestamp = std::stol(value);
        body["expiration"] = expirationTimestamp;
    }

    auto res = cli.Post("/api/v1/shared-account/edit", body.dump(), "application/json");

    if(!res || res->status < 200 || res->status >= 300) {
        std::string msg = res ? getResponseMessage(res->body) : "";
        std::cerr << "Failed to edit shared account (status " << (res ? res->status : -1) << ")"
                  << (msg.empty() ? "" : ": " + msg) << "\n";
        return false;
    }

    try {
        std::cout << "Edit shared account response: " << res->body << "\n";
        json response = json::parse(res->body);
        bool success = response.value("success", false);
        if (!success) {
            std::cerr << "Failed to edit shared account: " << response.value("message", "No message provided") << "\n";
            return false;
        }
        return true;

    }  catch (const json::exception& e) {
        std::cerr << "Failed to parse response from shared account edit: " << e.what() << "\n";
        return false;
    }
}

const char* YummyLife::AccountManager::standerdizeToken(const char* token) {
    // Lowercase and trim whitespace
    if (!token) return nullptr;
    std::string sToken(token);
    sToken.erase(0, sToken.find_first_not_of(" \t\r\n"));
    sToken.erase(sToken.find_last_not_of(" \t\r\n") + 1);
    std::transform(sToken.begin(), sToken.end(), sToken.begin(), ::tolower);
    return strdup(sToken.c_str());
}

// ============================================================
// YummyLife Friend share token system
// ============================================================

// Starts with "FR-" and is at least 4 characters long (e.g. "FR-1")
bool YummyLife::FriendCodeSharing::isSharedFriendToken(const char* twinCode) {
    if (!twinCode) return false;
    std::string codeStr(twinCode);
    if(codeStr.length() < 4) return false; // Too short to be valid
    if(codeStr.substr(0, 3) == "FR-") return true;
    return false;
}

const char* YummyLife::FriendCodeSharing::begin(const char* friendToken) {
    if(!friendToken || strlen(friendToken) == 0) {
        std::cerr << "Friend token is required\n";
        return nullptr;
    }

    std::string serverIP = "example.com"; // Just a placeholder
    if( SettingsManager::getIntSetting( "useCustomServer", 0 ) ) {
        serverIP = SettingsManager::getStringSetting( "customServerAddress" );
        if( serverIP.empty() ) serverIP = "127.0.0.1";
    }

    httplib::Client cli("http://yummy.antinoid.com");
    cli.set_connection_timeout(5);
    json body;
    body["token"] = friendToken;
    body["server_ip"] = serverIP;
    auto res = cli.Post("/friendscode/begin", body.dump(), "application/json");

    if(!res || res->status < 200 || res->status >= 300) {
        std::string msg = res ? getResponseMessage(res->body) : "";
        std::cerr << "Failed to begin friend code sharing (status " << (res ? res->status : -1) << ")"
                  << (msg.empty() ? "" : ": " + msg) << "\n";
        return nullptr;
    }

    try {
        json response = json::parse(res->body);
        bool success = response.value("success", false);
        if (!success) {
            std::cerr << "Failed to begin friend code sharing: " << response.value("error", response.value("message", "No message provided")) << "\n";
            return nullptr;
        }

        std::string sessionToken = response.value("session_token", "");
        std::string challenge = response.value("challenge", "");

        if(sessionToken.empty()) {
            std::cerr << "Friend code sharing response missing session token\n";
            return nullptr;
        }
        if(challenge.empty()) {
            std::cerr << "Friend code sharing response missing challenge\n";
            return nullptr;
        }

        lastSessionToken = sessionToken;
        lastChallenge = challenge;
        return lastChallenge.c_str();

    }  catch (const json::exception& e) {
        std::cerr << "Failed to parse response from shared account login: " << e.what() << "\n";
        return nullptr;
    }
}

bool YummyLife::FriendCodeSharing::complete(const char* email, const char* hashedChallenge) {
    if(!hashedChallenge || strlen(hashedChallenge) == 0) {
        std::cerr << "Friend token is required\n";
        return false;
    }
    if(!email || strlen(email) == 0) {
        std::cerr << "Email is required\n";
        return false;
    }
    if(lastSessionToken.length() == 0) {
        std::cerr << "No active friend code sharing session\n";
        return false;
    }
    std::string sessionToken = lastSessionToken;
    lastSessionToken = ""; // Clear session token regardless of outcome to prevent reuse

    httplib::Client cli("http://yummy.antinoid.com");
    cli.set_connection_timeout(5);
    json body;
    body["session_token"] = sessionToken;
    body["email"] = email;
    body["account_key_hash"] = hashedChallenge;
    auto res = cli.Post("/friendscode/complete", body.dump(), "application/json");

    if(!res || res->status < 200 || res->status >= 300) {
        std::string msg = res ? getResponseMessage(res->body) : "";
        std::cerr << "Failed to complete friend code sharing (status " << (res ? res->status : -1) << ")"
                  << (msg.empty() ? "" : ": " + msg) << "\n";
        return false;
    }

    try {
        json response = json::parse(res->body);
        bool success = response.value("success", false);
        if (!success) {
            std::cerr << "Failed to complete friend code sharing: " << response.value("error", response.value("message", "No message provided")) << "\n";
            return false;
        }

        printf("Friend code sharing complete\n");
        return true;

    }  catch (const json::exception& e) {
        std::cerr << "Failed to parse response from shared account login: " << e.what() << "\n";
        return false;
    }
}



// ============================================================
// YummyLife decay timer system
// ============================================================

struct YumDecayTimerEntry {
    int worldX, worldY;
    int objectID;
    double eta;           // game_getCurrentTime() + autoDecaySeconds
    bool survivesReload;  // safe to keep across chunk reloads
};

static SimpleVector<YumDecayTimerEntry> sDecayTimers;


// -- internal helpers --

static int yumFindTimer( int worldX, int worldY ) {
    for( int i=0; i<sDecayTimers.size(); i++ ) {
        YumDecayTimerEntry *e = sDecayTimers.getElement( i );
        if( e->worldX == worldX && e->worldY == worldY ) return i;
        }
    return -1;
    }


// -- public API --

bool yumIsDecayTrackable( int objectID ) {
    TransRecord *decayTr = getTrans( -1, objectID );
    if( decayTr == NULL ||
        decayTr->autoDecaySeconds <= 0 ||
        decayTr->epochAutoDecay != 0 ) {
        return false;
        }

    ObjectRecord *obj = getObject( objectID );
    if( obj == NULL ) return false;

    // Permanent objects can't be picked up — timer is always reliable.
    if( obj->permanent ) return true;

    // Non-permanent: only trackable if picking up and putting down produces
    // a different ground ID (server then restarts decay on drop).
    TransRecord *pickupTr = getTrans( 0, objectID );
    if( pickupTr == NULL || pickupTr->newActor <= 0 ) return false;

    int heldID = pickupTr->newActor;
    TransRecord *dropTr = getTrans( heldID, 0 );
    if( dropTr == NULL ) return false;
    return ( dropTr->newTarget != objectID );
    }


bool yumDecaySurvivesChunkReload( int objectID ) {
    ObjectRecord *obj = getObject( objectID );
    if( obj == NULL ) return false;

    // Non-permanent objects can be picked up and replaced while away.
    if( !obj->permanent ) return false;

    // If any non-decay interaction can CHANGE this object, someone may
    // have changed it and changed it back, resetting the server's decay.
    // Interactions that leave it as the same ID are safe to ignore.
    SimpleVector<TransRecord*> *uses = getAllUses( objectID );
    if( uses != NULL ) {
        for( int i=0; i<uses->size(); i++ ) {
            TransRecord *r = uses->getElementDirect( i );
            if( r->target == objectID && r->actor >= 0 && r->newTarget != objectID ) {
                return false;
                }
            }
        }
    return true;
    }


void yumOnMapChange( int worldX, int worldY, int newID, int oldID ) {
    if( newID <= 0 ) {
        yumClearDecayTimer( worldX, worldY );
        return;
        }

    // Same ID: an interaction kept the object unchanged — preserve the timer.
    if( newID == oldID ) return;

    // Object changed; set a fresh timer if trackable, else clear.
    if( yumIsDecayTrackable( newID ) ) {
        TransRecord *decayTr = getTrans( -1, newID );
        double eta = game_getCurrentTime() + decayTr->autoDecaySeconds;
        bool survives = yumDecaySurvivesChunkReload( newID );

        int idx = yumFindTimer( worldX, worldY );
        if( idx >= 0 ) {
            YumDecayTimerEntry *e = sDecayTimers.getElement( idx );
            e->objectID       = newID;
            e->eta            = eta;
            e->survivesReload = survives;
            }
        else {
            YumDecayTimerEntry entry;
            entry.worldX         = worldX;
            entry.worldY         = worldY;
            entry.objectID       = newID;
            entry.eta            = eta;
            entry.survivesReload = survives;
            sDecayTimers.push_back( entry );
            }
        }
    else {
        yumClearDecayTimer( worldX, worldY );
        }
    }


void yumOnMapChunkCell( int worldX, int worldY, int newID ) {
    // Chunk data has no timestamp — never start timers here, only validate.
    int idx = yumFindTimer( worldX, worldY );
    if( idx < 0 ) return;

    YumDecayTimerEntry *e = sDecayTimers.getElement( idx );

    // Different object arrived — stored timer is stale.
    if( newID != e->objectID ) {
        sDecayTimers.deleteElement( idx );
        return;
        }

    // Same object; keep only if the timer survives chunk reloads.
    if( !e->survivesReload ) {
        sDecayTimers.deleteElement( idx );
        }
    }


double yumGetDecayETA( int worldX, int worldY ) {
    int idx = yumFindTimer( worldX, worldY );
    if( idx < 0 ) return 0.0;
    return sDecayTimers.getElement( idx )->eta;
    }


void yumClearDecayTimer( int worldX, int worldY ) {
    int idx = yumFindTimer( worldX, worldY );
    if( idx >= 0 ) sDecayTimers.deleteElement( idx );
    }


void yumClearAllDecayTimers() {
    sDecayTimers.deleteAll();
    }




// ---------------------------------------------------------------------------
// YummyLife::Updater
//
// Updates the game in place from the latest GitHub release. Only the game
// binary is replaced (the whole .app on macOS), never the game data. The
// download is checked against the SHA-256 GitHub lists for the asset before
// anything is touched, then swapped in next to the running copy:
//
//   Windows  a running exe can be renamed but not overwritten, so the old one
//            is renamed to .old and deleted on the next start
//   Linux    rename() over the running binary is fine
//   macOS    the bundle is renamed to .app.old and the new one moved in
//
// Nothing here writes a script or runs a shell for the swap, and the download
// is never marked as coming from the internet, so neither SmartScreen nor
// Gatekeeper gets involved.
// ---------------------------------------------------------------------------

// game.cpp
extern int softwareVersionNumber;
extern const char *yumSubVersion;

// gameSDL.cpp
extern char relaunchGame();

namespace {

const char *UPDATE_RELEASE_PATH = "/repos/olliez-mods/YummyLife/releases/latest";

// makeReleaseNotes.sh puts this between the hand written notes and the
// download tables
const char *NOTES_END_MARKER = "<!-- end of notes -->";

#if defined(WIN32)
    const char *UPDATE_ASSET = "YummyLife_windows.exe";
#elif defined(__mac__)
    const char *UPDATE_ASSET = "YummyLife_mac.zip";
#elif defined(__ANDROID__)
    const char *UPDATE_ASSET = "YummyLife_android.apk";
#elif defined(MOBILE)
    const char *UPDATE_ASSET = "YummyLife_ios.ipa";
#else
    const char *UPDATE_ASSET = "YummyLife_linux";
#endif

YummyLife::Updater::Release latestRelease;
bool latestReleaseFetched = false;

std::atomic<int> updateState( YummyLife::Updater::IDLE );
std::atomic<long long> updateBytesDone( 0 );
std::atomic<long long> updateBytesTotal( 0 );
std::mutex updateErrorLock;
string updateError;

void updateFailed( const string &inMessage ) {
    std::cerr << "Update failed: " << inMessage << "\n";
    {
        std::lock_guard<std::mutex> lock( updateErrorLock );
        updateError = inMessage;
    }
    updateState = YummyLife::Updater::FAILED;
}


// Per platform:
//   findUpdateTarget  works out what gets replaced, or says why nothing can be
//   openDownload      where the download goes, next to what it replaces
//   installDownload   swaps it in, putting things back if that fails

#if defined(WIN32)

std::wstring exePath;
std::wstring newExePath() { return exePath + L".new"; }
std::wstring oldExePath() { return exePath + L".old"; }

bool findUpdateTarget( string *outReason ) {
    static wchar_t buffer[32768];
    DWORD length = GetModuleFileNameW( NULL, buffer, 32768 );
    if( length == 0 || length >= 32768 ) {
        *outReason = "could not find where the game is running from";
        return false;
    }
    exePath.assign( buffer, length );
    return true;
}

FILE *openDownload() { return _wfopen( newExePath().c_str(), L"wb" ); }
void discardDownload() { DeleteFileW( newExePath().c_str() ); }

// Antivirus usually has a freshly written exe open while it scans it, and
// moving it fails until it lets go, so keep trying for a few seconds
bool patientMove( const std::wstring &inFrom, const std::wstring &inTo, DWORD *outError ) {
    for( int attempt = 0; attempt < 40; attempt++ ) {
        if( MoveFileExW( inFrom.c_str(), inTo.c_str(),
                         MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH ) )
            return true;
        *outError = GetLastError();
        Sleep( 250 );
    }
    return false;
}

bool installDownload( string *outError ) {
    DWORD error = 0;

    // left over from an earlier update that couldn't clean up after itself
    DeleteFileW( oldExePath().c_str() );

    if( !patientMove( exePath, oldExePath(), &error ) ) {
        *outError = "could not move the old version aside (error " + std::to_string( error ) + ")";
        discardDownload();
        return false;
    }
    if( !patientMove( newExePath(), exePath, &error ) ) {
        *outError = "could not put the new version in place (error " + std::to_string( error ) + ")";
        DWORD ignored;
        patientMove( oldExePath(), exePath, &ignored );
        discardDownload();
        return false;
    }
    return true;
}

void removeLeftovers() {
    // fails harmlessly if the copy we replaced is somehow still running
    DeleteFileW( oldExePath().c_str() );
    discardDownload();
}

#elif defined(__mac__)

string bundlePath;     // .../YummyLife.app
string zipPath() { return bundlePath + ".update.zip"; }
string unpackPath() { return bundlePath + ".update"; }
string oldBundlePath() { return bundlePath + ".old"; }

bool runAndWait( const char *const inArgs[] ) {
    pid_t pid;
    if( posix_spawn( &pid, inArgs[0], NULL, NULL, (char *const *)inArgs, environ ) != 0 )
        return false;
    int status = 0;
    if( waitpid( pid, &status, 0 ) < 0 ) return false;
    return WIFEXITED( status ) && WEXITSTATUS( status ) == 0;
}

void removeTree( const string &inPath ) {
    const char *args[] = { "/bin/rm", "-rf", inPath.c_str(), NULL };
    runAndWait( args );
}

bool findUpdateTarget( string *outReason ) {
    uint32_t size = 0;
    _NSGetExecutablePath( NULL, &size );
    string raw( size + 1, '\0' );
    char resolved[PATH_MAX];

    if( _NSGetExecutablePath( &raw[0], &size ) != 0 ||
        realpath( raw.c_str(), resolved ) == NULL ) {
        *outReason = "could not find where the game is running from";
        return false;
    }
    string exe( resolved );

    // Gatekeeper runs a quarantined app from a read-only copy somewhere else
    if( exe.find( "/AppTranslocation/" ) != string::npos ) {
        *outReason = "macOS is running a temporary copy of the game, clear its "
                     "quarantine flag (see the release notes) and try again";
        return false;
    }

    size_t bundleEnd = exe.rfind( ".app/" );
    if( bundleEnd == string::npos ) {
        *outReason = "the game is not running from a .app";
        return false;
    }
    bundlePath = exe.substr( 0, bundleEnd + 4 );
    return true;
}

FILE *openDownload() { return fopen( zipPath().c_str(), "wb" ); }
void discardDownload() { unlink( zipPath().c_str() ); }

// the first .app inside the unpacked zip
string findUnpackedApp() {
    DIR *dir = opendir( unpackPath().c_str() );
    if( dir == NULL ) return "";

    string found;
    while( struct dirent *entry = readdir( dir ) ) {
        string name( entry->d_name );
        if( name.size() > 4 && name.compare( name.size() - 4, 4, ".app" ) == 0 ) {
            found = unpackPath() + "/" + name;
            break;
        }
    }
    closedir( dir );
    return found;
}

bool installDownload( string *outError ) {
    string zip = zipPath(), unpack = unpackPath();

    removeTree( unpack );
    removeTree( oldBundlePath() );

    // ditto rather than unzip, it keeps the symlinks and code signature inside
    // the bundle intact
    const char *unzipArgs[] = { "/usr/bin/ditto", "-x", "-k", zip.c_str(), unpack.c_str(), NULL };
    string newApp;
    if( !runAndWait( unzipArgs ) ) *outError = "could not unzip the download";
    else if( ( newApp = findUnpackedApp() ).empty() ) *outError = "the download has no .app in it";
    else if( rename( bundlePath.c_str(), oldBundlePath().c_str() ) != 0 )
        *outError = string( "could not move the old version aside: " ) + strerror( errno );
    else if( rename( newApp.c_str(), bundlePath.c_str() ) != 0 ) {
        *outError = string( "could not put the new version in place: " ) + strerror( errno );
        rename( oldBundlePath().c_str(), bundlePath.c_str() );
    }

    removeTree( unpack );
    discardDownload();
    return outError->empty();
}

void removeLeftovers() {
    removeTree( oldBundlePath() );
    removeTree( unpackPath() );
    discardDownload();
}

#elif defined(MOBILE)

// an app can't replace itself, a new version comes as a new APK or IPA
string exePath;
bool findUpdateTarget( string *outReason ) {
    *outReason = "on a phone, install the new app from the release page";
    return false;
}
FILE *openDownload() { return NULL; }
void discardDownload() {}
bool installDownload( string *outError ) { return false; }
void removeLeftovers() {}

#else // Linux

string exePath;
string newExePath() { return exePath + ".new"; }

bool findUpdateTarget( string *outReason ) {
    char buffer[PATH_MAX];
    ssize_t length = readlink( "/proc/self/exe", buffer, sizeof(buffer) - 1 );
    if( length <= 0 ) {
        *outReason = "could not find where the game is running from";
        return false;
    }
    buffer[length] = '\0';
    exePath = buffer;

    // what /proc reports once the file we started from has been replaced
    const string deleted = " (deleted)";
    if( exePath.size() > deleted.size() &&
        exePath.compare( exePath.size() - deleted.size(), deleted.size(), deleted ) == 0 )
        exePath.erase( exePath.size() - deleted.size() );
    return true;
}

FILE *openDownload() { return fopen( newExePath().c_str(), "wb" ); }
void discardDownload() { unlink( newExePath().c_str() ); }

bool installDownload( string *outError ) {
    if( chmod( newExePath().c_str(), 0755 ) != 0 ||
        rename( newExePath().c_str(), exePath.c_str() ) != 0 ) {
        *outError = string( "could not put the new version in place: " ) + strerror( errno );
        discardDownload();
        return false;
    }
    return true;
}

void removeLeftovers() { discardDownload(); }

#endif


// runs on its own thread, with its own copy of the release
void downloadAndInstall( YummyLife::Updater::Release inRelease ) {
    // "https://github.com/owner/repo/releases/download/tag/name"
    size_t hostStart = inRelease.assetURL.find( "://" );
    size_t pathStart = hostStart == string::npos ? string::npos
                                                 : inRelease.assetURL.find( '/', hostStart + 3 );
    if( pathStart == string::npos ) {
        updateFailed( "bad download link" );
        return;
    }

    FILE *out = openDownload();
    if( out == NULL ) {
        updateFailed( "could not write to the game folder" );
        return;
    }

    EVP_MD_CTX *hash = EVP_MD_CTX_new();
    EVP_DigestInit_ex( hash, EVP_sha256(), NULL );
    bool writeFailed = false;

    httplib::Client cli( inRelease.assetURL.substr( 0, pathStart ) );
    // GitHub answers with a redirect to where the file is actually stored...
    cli.set_follow_location( true );
    // ...a signed link with a '+' in it, which httplib would otherwise rewrite
    // as %2B, and GitHub then refuses it (403)
    cli.set_url_encode( false );
    cli.set_connection_timeout( 10 );
    cli.set_read_timeout( 30 );

    auto res = cli.Get( inRelease.assetURL.substr( pathStart ),
        [&]( const char *inData, size_t inLength ) {
            if( fwrite( inData, 1, inLength, out ) != inLength ) {
                writeFailed = true;
                return false;
            }
            EVP_DigestUpdate( hash, inData, inLength );
            updateBytesDone += inLength;
            return true;
        } );

    bool closeFailed = fclose( out ) != 0;

    unsigned char digest[EVP_MAX_MD_SIZE];
    unsigned int digestLength = 0;
    EVP_DigestFinal_ex( hash, digest, &digestLength );
    EVP_MD_CTX_free( hash );

    string error;
    if( writeFailed || closeFailed ) error = "could not write the download, is the disk full?";
    else if( !res ) error = "download failed: " + httplib::to_string( res.error() );
    else if( res->status != 200 ) error = "download failed: GitHub said " + std::to_string( res->status );

    if( error.empty() ) {
        char hex[EVP_MAX_MD_SIZE * 2 + 1] = "";
        for( unsigned int i = 0; i < digestLength; i++ )
            snprintf( &hex[i * 2], 3, "%02x", digest[i] );

        if( updateBytesDone != inRelease.assetSize || inRelease.assetSHA256 != hex ) {
            std::cerr << "Update: got " << updateBytesDone << " bytes sha256 " << hex
                      << ", expected " << inRelease.assetSize << " bytes sha256 "
                      << inRelease.assetSHA256 << "\n";
            error = "the download was damaged (checksum did not match)";
        }
    }

    if( !error.empty() ) {
        discardDownload();
        updateFailed( error );
        return;
    }

    updateState = YummyLife::Updater::INSTALLING;
    if( !installDownload( &error ) ) {
        updateFailed( error );
        return;
    }

    std::cout << "Update: " << inRelease.tag << " installed\n";
    updateState = YummyLife::Updater::DONE;
}

} // namespace


const YummyLife::Updater::Release &YummyLife::Updater::getLatestRelease() {
    if( latestReleaseFetched ) return latestRelease;
    latestReleaseFetched = true;

    httplib::Client cli( "https://api.github.com" );
    cli.set_connection_timeout( 3 );
    cli.set_read_timeout( 5 );
    auto res = cli.Get( UPDATE_RELEASE_PATH );

    if( !res || res->status != 200 ) {
        std::cerr << "Update check: could not get the latest release\n";
        return latestRelease;
    }

    try {
        json release = json::parse( res->body );
        Release &r = latestRelease;

        r.tag = release.value( "tag_name", "" );
        r.pageURL = release.value( "html_url", "" );
        API::parseVersionTag( r.tag.c_str(), &r.major, &r.minor );

        if( release["body"].is_string() ) {
            // GitHub hands the body back with Windows line endings
            for( char c : release["body"].get<string>() )
                if( c != '\r' ) r.notes += c;
            size_t end = r.notes.find( NOTES_END_MARKER );
            if( end != string::npos ) r.notes.erase( end );
        }

        for( auto &asset : release["assets"] ) {
            if( asset.value( "name", "" ) != UPDATE_ASSET ) continue;

            r.assetURL = asset.value( "browser_download_url", "" );
            r.assetSize = asset.value( "size", (long long)0 );

            // "sha256:<hex>"
            string digest = asset["digest"].is_string() ? asset["digest"].get<string>() : "";
            if( digest.compare( 0, 7, "sha256:" ) == 0 ) {
                r.assetSHA256 = digest.substr( 7 );
                for( auto &c : r.assetSHA256 ) c = tolower( c );
            }
            break;
        }

        r.valid = r.major >= 0;
    }
    catch( std::exception &e ) {
        std::cerr << "Update check: bad reply from GitHub: " << e.what() << "\n";
        latestRelease = Release();
    }

    return latestRelease;
}


int YummyLife::Updater::getUpdateStatus() {
    const Release &latest = getLatestRelease();
    if( !latest.valid ) return -1;

    int currentMinor = 0;
    sscanf( yumSubVersion, ".%d", &currentMinor );

    if( latest.major != softwareVersionNumber ) return latest.major > softwareVersionNumber ? 2 : 0;
    return latest.minor > currentMinor ? 1 : 0;
}


bool YummyLife::Updater::canSelfUpdate( string *outReason ) {
    const Release &latest = getLatestRelease();

    if( !latest.valid ) *outReason = "could not reach GitHub";
    else if( latest.assetURL.empty() ) *outReason = string( "this release has no " ) + UPDATE_ASSET;
    else if( latest.assetSHA256.size() != 64 ) *outReason = "GitHub gave no checksum to check the download against";
    else return findUpdateTarget( outReason );

    return false;
}


void YummyLife::Updater::startUpdate() {
    int state = updateState;
    if( state != IDLE && state != FAILED ) return;

    string reason;
    if( !canSelfUpdate( &reason ) ) {
        updateFailed( reason );
        return;
    }

    updateBytesDone = 0;
    updateBytesTotal = getLatestRelease().assetSize;
    {
        std::lock_guard<std::mutex> lock( updateErrorLock );
        updateError = "";
    }
    updateState = DOWNLOADING;

    std::thread( downloadAndInstall, getLatestRelease() ).detach();
}


YummyLife::Updater::State YummyLife::Updater::getState() {
    return (State)(int)updateState;
}


void YummyLife::Updater::getProgress( long long *outDone, long long *outTotal ) {
    *outDone = updateBytesDone;
    *outTotal = updateBytesTotal;
}


string YummyLife::Updater::getError() {
    std::lock_guard<std::mutex> lock( updateErrorLock );
    return updateError;
}


void YummyLife::Updater::relaunch() {
#if defined(WIN32) || defined(__mac__)
    // relaunchGame starts whatever is at the path we were started from, which
    // is now the new version
    relaunchGame();
#else
    // relaunchGame on Linux runs ./OneLifeApp, so start ourselves instead
    pid_t pid = fork();
    if( pid < 0 ) return;
    if( pid == 0 ) {
        setsid();
        execl( exePath.c_str(), exePath.c_str(), (char *)NULL );
        _exit( 1 );
    }
    exit( 0 );
#endif
}


void YummyLife::Updater::cleanupLeftovers() {
    string ignored;
    if( findUpdateTarget( &ignored ) ) removeLeftovers();
}
