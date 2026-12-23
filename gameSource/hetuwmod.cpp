#include "hetuwmod.h"
#include "minitech.h"

#include <iostream>
#include <vector>
#include <fstream>
#include <string>
#include <sstream>
#include <unordered_set>

#include "LivingLifePage.h"
#include "objectBank.h"
#include "emotion.h"
#include "minorGems/util/SimpleVector.h"
#include "minorGems/game/drawUtils.h"
#include "minorGems/graphics/openGL/ScreenGL.h"
#include "minorGems/io/file/File.h"
#include "minorGems/graphics/converters/TGAImageConverter.h"
#include "minorGems/util/random/JenkinsRandomSource.h"
#include "groundSprites.h"
#include "photos.h"
#include "phex.h"
#include "hetuwFont.h"
#include "yumBlob.h"
#include "yumConfig.h"
#include "fitnessScore.h"
#include "yumRebirthComponent.h"
#include "voiceAudio.h"
#include "voiceChat.h"
#include "voicePanel.h"
#include "touchControls.h"

#include "yummyLife.h"
#include "yummyGPS.h"
#include "yummyBow.h"
#include "YumSettingsPage.h"
#include "YumUpdatePage.h"

// Funky syntax bug, VSCode marks M_PI as undefined
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

using namespace std;

constexpr int HetuwMod::OBJID_SharpStone;
constexpr int HetuwMod::OBJID_Fire;
constexpr int HetuwMod::OBJID_HotCoals;
constexpr int HetuwMod::OBJID_ClayBowl;
constexpr int HetuwMod::OBJID_ClayPlate;
constexpr int HetuwMod::OBJID_HotAdobeOven;

static JenkinsRandomSource randSource;

int HetuwMod::maxObjects;

int HetuwMod::viewWidth;
int HetuwMod::viewHeight;
int HetuwMod::fittedViewWidth = defaultViewWidth;
int HetuwMod::fittedViewHeight = defaultViewHeight;
double HetuwMod::viewWidthToHeightFactor;
double HetuwMod::viewHeightToWidthFactor;

extern doublePair lastScreenViewCenter;
doublePair HetuwMod::fromViewToMapCoordsVec;

/* YumLife: hetuw zoom produced inconsistent zoom values when zooming in and
 * out partially repeatedly. For familiarity, this table encodes the zoom values
 * produced by hetuw when zooming all the way out once using the mouse wheel
 * (= powf(1.25, zoomLevel)), rounded to the nearest 0.25 for a more consistent
 * appearance in terms of the tile grid. */
static int zoomLevel = 0;
static bool zoomDisabled = false;
static const float zoomScales[] = {
	1.0f, 1.25f, 1.5f, 2.0f, 2.5f, 3.0f, 3.75f, 4.75f, 6.0f, 7.5f, 9.25f, 10.0f
};
static const int maxZoomLevel = sizeof(zoomScales)/sizeof(zoomScales[0]) - 1;

float HetuwMod::zoomScale;
float HetuwMod::guiScaleRaw;
float HetuwMod::guiScale;
float HetuwMod::qolTextScale = 0.7f;
int HetuwMod::panelOffsetX;
int HetuwMod::panelOffsetY;
int HetuwMod::tutMessageOffsetX;
int HetuwMod::tutMessageOffsetX2;

HetuwMod::RainbowColor *HetuwMod::colorRainbow;

LivingLifePage *HetuwMod::livingLifePage;
LiveObject *HetuwMod::ourLiveObject = NULL;

bool HetuwMod::bDrawHelp;

float HetuwMod::lastPosX;
float HetuwMod::lastPosY;
int HetuwMod::magnetMoveDir = -1;
int HetuwMod::magnetWrongMoveDir = -1;
int HetuwMod::magnetMoveCount = 0;

unsigned char HetuwMod::charKey_Up = 'w';
unsigned char HetuwMod::charKey_Down = 's';
unsigned char HetuwMod::charKey_Left = 'a';
unsigned char HetuwMod::charKey_Right = 'd';
unsigned char HetuwMod::charKey_TileStandingOn = ' ';

unsigned char HetuwMod::charKey_Backpack = 'q';
unsigned char HetuwMod::charKey_TakeOffBackpack = 'b';
unsigned char HetuwMod::charKey_Pocket = 't';
unsigned char HetuwMod::charKey_Eat = 'e';
unsigned char HetuwMod::charKey_Baby = 'c';
unsigned char HetuwMod::charKey_ShowHelp = 'h';
unsigned char HetuwMod::charKey_ShowNames = 'n';
unsigned char HetuwMod::charKey_ShowCords = 'z';
unsigned char HetuwMod::charKey_ShowPlayersInRange = 'p';
unsigned char HetuwMod::charKey_ShowDeathMessages = 254;
unsigned char HetuwMod::charKey_ShowHomeCords = 'g';
unsigned char HetuwMod::charKey_ShowHostileTiles = 'u';
unsigned char HetuwMod::charKey_ShowChatLog = 'i';
unsigned char HetuwMod::charKey_xRay = 'x';
unsigned char HetuwMod::charKey_Search = 'j';
unsigned char HetuwMod::charKey_TeachLanguage = 'l';
unsigned char HetuwMod::charKey_FindYum = 'y';
unsigned char HetuwMod::charKey_HidePlayers = 254;
unsigned char HetuwMod::charKey_ShowGrid = 'k';
unsigned char HetuwMod::charKey_MakePhoto = 254;
unsigned char HetuwMod::charKey_ShowGPSStatus = '\\';
unsigned char HetuwMod::charKey_Phex = '#';

unsigned char HetuwMod::charKey_CreateHome = 'r';
unsigned char HetuwMod::charKey_FixCamera = 'f';
unsigned char HetuwMod::charKey_CameraPan = ';';

unsigned char HetuwMod::charKey_ShowMap = 'm';
unsigned char HetuwMod::charKey_MapZoomIn = 'u';
unsigned char HetuwMod::charKey_MapZoomOut = 'o';

unsigned char HetuwMod::charKey_ConfirmExit = '%';
unsigned char HetuwMod::charKey_Minitech = 'v';

unsigned char HetuwMod::charKey_PrintOholCurseProfile = 'o';
unsigned char HetuwMod::charKey_VoiceTalk = '`';

bool HetuwMod::upKeyDown;
bool HetuwMod::downKeyDown;
bool HetuwMod::leftKeyDown;
bool HetuwMod::rightKeyDown;

doublePair HetuwMod::debugRecPos;
doublePair HetuwMod::debugRecPos2;

int HetuwMod::currentEmote = -1;
time_t HetuwMod::lastEmoteTime;
time_t HetuwMod::lastSpecialEmote = 0;


int* HetuwMod::closedDoorIDs;
int HetuwMod::closedDoorIDsLength;

bool HetuwMod::waitForDoorToOpen;
int HetuwMod::lastDoorToOpenX;
int HetuwMod::lastDoorToOpenY;

bool HetuwMod::stopAutoRoadRun;
time_t HetuwMod::stopAutoRoadRunTime;
bool HetuwMod::activateAutoRoadRun;

int HetuwMod::iDrawPhexNames;
bool HetuwMod::bDrawLeaderboardNames;
bool HetuwMod::bStoreEatenYums;
bool HetuwMod::bGalleryEnabled;
int HetuwMod::iDeathScreenOpacity;
bool HetuwMod::bCheckGitHubForUpdates;
bool HetuwMod::filterSprites;
bool bFilterSprites;
vector<string> vFilteredSprites;
vector<int> HetuwMod::filteredSprites;
bool HetuwMod::bShowDangerTilesWhenRiding;
int HetuwMod::iAfkHungerThreshold;
bool HetuwMod::bRequestLifeProfiles;
bool HetuwMod::bAllowPhexMessageSending;
bool HetuwMod::bAllowPhexGameDataSending;
bool HetuwMod::bAllowLiveResources;
bool HetuwMod::bEnableQuickLoad;
bool HetuwMod::bDisplayGhostsAsSeparateFamily;
bool HetuwMod::bGPSEnabled;
bool HetuwMod::bAllowPhexAccessories;
bool HetuwMod::bRequestAllGraves;
bool HetuwMod::bRenderGraveLeaderboards;
bool HetuwMod::bRequestGraveInfoFromPhex;
int HetuwMod::iShowObjectTimers = 2; // 0=none, 1=always, 2=hover
bool HetuwMod::bEnableSharedAccountFeatures;
bool HetuwMod::bBBSpeechMushEnabled;
bool HetuwMod::bShowChatLog;
bool HetuwMod::bPrintChatLogToFile;

int HetuwMod::iDrawNames;
bool HetuwMod::bDrawSelectedPlayerInfo = false;
float HetuwMod::playerNameColor[3];
doublePair HetuwMod::playerNamePos;

bool HetuwMod::bDrawCords;
bool HetuwMod::bDrawHostileTiles = true;

bool HetuwMod::bWriteLogs = true;
int HetuwMod::lastLoggedId = -1;

double HetuwMod::curStepTime;
time_t HetuwMod::curStepSecondsSince1970;
int HetuwMod::stepCount;
double HetuwMod::ourAge;
double HetuwMod::ourLastDirection = 0.0;
double HetuwMod::ourLastSpeed = 0.0;

SimpleVector<LiveObject> *HetuwMod::gameObjects;
SimpleVector<int> *HetuwMod::mMapContainedStacks;
SimpleVector<SimpleVector<int>> *HetuwMod::mMapSubContainedStacks;
int *HetuwMod::mMapD;

bool HetuwMod::invalidVersionDetected = false;
string HetuwMod::strInvalidVersion = "";

int *HetuwMod::mCurMouseOverID;
int HetuwMod::selectedPlayerID;
double HetuwMod::timeLastPlayerHover;

std::vector<HetuwMod::PlayerInMap*> HetuwMod::playersInMap;
bool HetuwMod::bDrawMap;
float HetuwMod::mapScale;
float HetuwMod::mapOffsetX;
float HetuwMod::mapOffsetY;

bool HetuwMod::mapZoomInKeyDown;
bool HetuwMod::mapZoomOutKeyDown;

int HetuwMod::playersInRangeNum = 0;
int HetuwMod::iDrawPlayersInRangePanel;
static bool playersInRangeIncludesSelf = true;
std::vector<HetuwMod::FamilyInRange> HetuwMod::familiesInRange;

bool HetuwMod::bDrawDeathMessages;
std::vector<HetuwMod::DeathMsg*> HetuwMod::deathMessages;

bool HetuwMod::bDrawHomeCords;
float HetuwMod::longestCordsTextWidth = 0;
std::vector<HetuwMod::HomePos*> HetuwMod::homePosStack;

GridPos HetuwMod::cordOffset;

bool HetuwMod::bDrawInputString;
string HetuwMod::tempInputString;

HetuwMod::coordInputMode HetuwMod::coordInput = HetuwMod::cim_none;
HetuwMod::coordInputStep HetuwMod::coordStep = HetuwMod::cis_name;
bool HetuwMod::coordNameTaken = false;
string HetuwMod::tempCordName;
int HetuwMod::tempCordX;
int HetuwMod::tempCordY;
HetuwMod::HomePos *HetuwMod::coordToRename = NULL;

bool HetuwMod::searchIncludeHashText = false;
bool *HetuwMod::objIsBeingSearched;
int HetuwMod::getSearchInput;
std::vector<char*> HetuwMod::searchWordList;
bool HetuwMod::bDrawSearchList;
int HetuwMod::drawSearchListTopY;
std::vector<doublePair*> HetuwMod::searchWordStartPos;
std::vector<doublePair*> HetuwMod::searchWordEndPos;
std::vector<bool> HetuwMod::searchWordListDelete;
// YummyLife
std::vector<std::string> HetuwMod::searchHistory;
int HetuwMod::searchHistoryMaxSize = 10;
int HetuwMod::searchHistorySelection = -1;
std::string HetuwMod::searchTypedString;
std::vector<doublePair> HetuwMod::searchHistoryDrawPos;
float HetuwMod::searchHistoryRecWidthHalf = 0;
float HetuwMod::searchHistoryRecHeightHalf = 0;

bool HetuwMod::takingPhoto;
bool HetuwMod::takingSpecialPhoto = false;
int HetuwMod::recTakePhoto[4];
bool HetuwMod::bDrawPhotoRec = false;

float HetuwMod::drawColorAlpha = 1.0f;
float HetuwMod::xRayOpacity = 0.3f;
bool HetuwMod::bxRay;
bool HetuwMod::bHidePlayers = false;
char HetuwMod::ourGender;

bool HetuwMod::cameraIsFixed;
bool HetuwMod::bCameraPanning = false;
bool HetuwMod::bCameraPanReturning = false;
float HetuwMod::cameraPanSensitivity = 1.0f;
float HetuwMod::cameraPanSpeed = 5.0f;
doublePair HetuwMod::cameraPanFixedBase = { 0, 0 };

bool HetuwMod::bMoveClick = false;
bool HetuwMod::bMoveClickAlpha;
int HetuwMod::bMoveClickX;
int HetuwMod::bMoveClickY;

//constexpr char HetuwMod::languageArray[HetuwMod::languageArraySize1][HetuwMod::languageArraySize2];
bool HetuwMod::bTeachLanguage = false;
int HetuwMod::teachLanguageCount = 0;
double HetuwMod::timeLastLanguage = 0;

vector<char*> HetuwMod::sayBuffer;
double HetuwMod::timeLastSay = 0;
bool HetuwMod::clearSayBuffer;
// Server drops a SAY arriving <= 1.0s after the last (minSayGapInSeconds);
// 1.5s leaves headroom for network jitter and TCP retransmits
const float HetuwMod::sayDelay = 1.5f;

int *HetuwMod::becomesFoodID;
SimpleVector<int> HetuwMod::yummyFoodChain;
bool HetuwMod::bDrawYum = false;
bool HetuwMod::bDrawGPSStatus = false;

double *HetuwMod::objectDrawScale = NULL;
float HetuwMod::colorRainbowFast[3];

float *HetuwMod::objectDefaultColors;

bool HetuwMod::bHoldDownTo_FixCamera = true;
bool HetuwMod::bHoldDownTo_XRay = true;
bool HetuwMod::bHoldDownTo_FindYum = true;
bool HetuwMod::bHoldDownTo_ShowGrid = true;

bool HetuwMod::b_drawYumColor = false;
bool HetuwMod::b_drawYumPulsate = true;
bool HetuwMod::b_drawSearchText = true;
bool HetuwMod::b_drawSearchTileRec = false;
bool HetuwMod::b_drawSearchPulsate = true;

bool HetuwMod::bAutoDataUpdate = true;
bool HetuwMod::bDrawGrid = false;

char HetuwMod::usingCustomServer = false;
char *HetuwMod::serverIP = NULL;
int HetuwMod::serverPort = 0;

bool HetuwMod::addBabyCoordsToList = false;

bool HetuwMod::bRemapStart = true;
bool HetuwMod::bDrawHungerWarning = false;
bool HetuwMod::bCravingAutoSearch = false;
char* HetuwMod::cravingSearchWord = NULL;
bool HetuwMod::bDrawBabyFeedTimers = true;

// per-baby: time of last known feeding (nursed while held, ate, or born)
static std::map<int,double> babyLastFedTime;
bool HetuwMod::bDrawTempReadout = true;
bool HetuwMod::bChatCommandHints = true;
bool HetuwMod::bFrameCatchUp = true;
int HetuwMod::iContainerPeekMode = 1; // 0=never, 1=modifier, 2=hover
bool HetuwMod::bDrawUsesRemaining = true;
int HetuwMod::iStatueSpeechMode = 0; // 0=off, 1=hover, 2=click
vector<HetuwMod::StatueSpeech> HetuwMod::statueSpeech;

int HetuwMod::delayReduction = 0;

int HetuwMod::zoomLimit = 10;

int HetuwMod::currentCravingFoodID = -1;
int HetuwMod::currentCravingBonus = 0;

std::vector<HetuwMod::HttpRequest*> HetuwMod::httpRequests;

bool HetuwMod::connectedToMainServer = false;
time_t HetuwMod::arcRunningSince = -1;

doublePair HetuwMod::mouseRelativeToView = {0, 0};

bool HetuwMod::isMovingInVog = false;
HetuwMod::IntervalTimed HetuwMod::intervalVogMove(0.1);

bool HetuwMod::phexIsEnabled = true;
static const char *tuxPhexIP = "chat.onelifeglobal.chat";
static const char *yummyPhexIP = "phex.antinoid.com";
std::string HetuwMod::phexIp = yummyPhexIP;
int HetuwMod::phexPort = 6567;
bool HetuwMod::debugPhex = false;
bool HetuwMod::phexStartOffline = false;
bool HetuwMod::phexSkipTOS = false;
bool HetuwMod::phexSendEmail = false;

static bool lowPopActive = false;


enum {
	PHEX_AUTO_SIDE,
	PHEX_ON_LEFT,
	PHEX_ON_RIGHT,
};
static int phexSide = PHEX_AUTO_SIDE;

bool HetuwMod::sendKeyEvents = false;

bool HetuwMod::bDrawBiomeInfo = false;

bool HetuwMod::minitechEnabled = true;
bool HetuwMod::minitechAutoOpen = false;
bool HetuwMod::minitechTooltipsEnabled = true;

enum {
	NAME_MODE_NONE,
	NAME_MODE_SHUFFLE,
	NAME_MODE_SEQUENTIAL
};
static int autoNameMode = NAME_MODE_SHUFFLE;
static vector<string> autoMaleNames;
static size_t autoMaleNameIndex = 0;
static vector<string> autoFemaleNames;
static size_t autoFemaleNameIndex = 0;

static const char *defaultFontFilename = "font_32_64_yum.tga";
std::string HetuwMod::fontFilename = defaultFontFilename;

bool HetuwMod::skipRocketCutscene = false;

static vector<string> defaultAutoDieOptions;

HetuwFont *HetuwMod::customFont = NULL;

std::string HetuwMod::helpTextSearch[8];

std::string HetuwMod::hexRaceColor_brown = "a85e3d";
std::string HetuwMod::hexRaceColor_ginger = "f2cac1";
std::string HetuwMod::hexRaceColor_white = "ddaf93";
std::string HetuwMod::hexRaceColor_black = "3f2a2a";
float HetuwMod::raceColor_brown[] = {0.658824, 0.372549, 0.243137};
float HetuwMod::raceColor_ginger[] = {0.952941, 0.796078, 0.756863};
float HetuwMod::raceColor_white[] = {0.866667, 0.690196, 0.576471};
float HetuwMod::raceColor_black[] = {0.250980, 0.168627, 0.164706};

extern doublePair lastScreenViewCenter;

static unordered_set<std::string> namesSeen;

static bool pendingDropAcknowledgement;

extern char isAHAP;
extern char tholCompat;

// YummyLife:  2HOL numbers its data releases from 20000 up (v20327 and so on,
// since mid 2019), where OneLife's are in the hundreds and grow a few a year.
static char detectTholCompat() {
	File versionFile( NULL, "dataVersionNumber.txt" );
	char *contents = versionFile.readFileContents();
	if( contents == NULL ) return false;

	int version = 0;
	sscanf( contents, "%d", &version );
	delete [] contents;
	return version >= 20000;
}

void HetuwMod::detectGameMode() {
	/* this is from vanilla initFrameDrawer(), which is just too late for us */
	File isAHAPFile( NULL, "isAHAP.txt" );
    if( isAHAPFile.exists() ) {
        int val = isAHAPFile.readFileIntContents( 0 );
        if( val == 1 ) isAHAP = true;
    }
	tholCompat = detectTholCompat();
}

const char *HetuwMod::getGameModeName() {
	if( tholCompat ) return "2HOL";
	if( isAHAP ) return "AHAP";
	return "OHOL";
}

void HetuwMod::init() {
	detectGameMode();
	printf( "This game is running in %s mode\n", getGameModeName() );

	blobs::font_32_64_yum.write("graphics/font_32_64_yum.tga");

	mouseRelativeToView = {0, 0};

	viewWidthToHeightFactor = defaultViewWidth/(double)defaultViewHeight;
	viewHeightToWidthFactor = defaultViewHeight/(double)defaultViewWidth;

	// YummyLife: set initial zoom to fully zoomed in
	zoomLevel = 0;
	guiScaleRaw = 0.8f;
	guiScale = guiScaleRaw * zoomScale;
	zoomCalc();
	
	colorRainbow = new RainbowColor();

	bDrawHelp = false;
	iDrawPlayersInRangePanel = 0;
	bDrawDeathMessages = true;
	bDrawHomeCords = false;

	iDrawPhexNames = 1;
	bDrawLeaderboardNames = true;
	bStoreEatenYums = true;
	bGalleryEnabled = true;
	iDeathScreenOpacity = 75;
	bCheckGitHubForUpdates = true;
	bFilterSprites = false;
	vFilteredSprites = {"592", "593", "594", "595", "596", "597", "598", "599", "600"};
	bShowDangerTilesWhenRiding = false;
	iAfkHungerThreshold = 6;
	bRequestLifeProfiles = true;
	bAllowPhexMessageSending = true;
	bAllowPhexGameDataSending = true;
	bAllowLiveResources = true;
	bEnableQuickLoad = true;
	bDisplayGhostsAsSeparateFamily = true;
	bGPSEnabled = true;
	bAllowPhexAccessories = true;
	bRequestAllGraves = true;
	bRenderGraveLeaderboards = true;
	bRequestGraveInfoFromPhex = true;
	bEnableSharedAccountFeatures = true;
	bBBSpeechMushEnabled = true;
	bShowChatLog = false;
	bPrintChatLogToFile = false;

	iDrawNames = 1;
	bDrawCords = true;

	debugRecPos = { 0.0, 0.0 };
	debugRecPos2 = { 0.0, 0.0 };

	bDrawMap = false;
	mapScale = 85;
	mapOffsetX = 0;
	mapOffsetY = 0;

	takingPhoto = false;
	bxRay = false;
	bHidePlayers = false;
	bCameraPanning = false;
	bCameraPanReturning = false;
	objIsBeingSearched = NULL;
	clearSayBuffer = false;
	selectedPlayerID = 0;
	timeLastPlayerHover = 0;

	cordOffset = { 0, 0 };
	addHomeLocation( 0, 0, hpt_birth ); // add birth location
	addHomeLocation( 0, 0, hpt_gps ); // add GPS 0,0 location (placeholder for - -)

	initClosedDoorIDs();

	initSettings();

	lastLoggedId = getLastIdFromLogs();

	Phex::init();

	initHelpText();
}

void HetuwMod::initHelpText() {
	helpTextSearch[0] = "You pressed ";
	helpTextSearch[0] += toupper(charKey_Search);
	helpTextSearch[0] += " and activated SEARCH";

	helpTextSearch[1] = "Abort with ESC";
	helpTextSearch[2] = "Type in the name of the object you want to find";
	helpTextSearch[3] = "Put a . at the end for an exact search";

	helpTextSearch[4] = "Remove the last search term with SHIFT + ";
	helpTextSearch[4] += toupper(charKey_Search);

	helpTextSearch[5] = "Or click on it in the list";
}

void HetuwMod::splitLogLine(string* lineElements, string line) { // lineElements should be a string array with size 16
	int k = 0;
	for (unsigned i=0; i<line.length(); i++) {
		if (line[i] == hetuwLogSeperator[0] && i+1 < line.length()) {
			if (line[i+1] == hetuwLogSeperator[1]) {
				k++;
				if (k >= 16) return;
				i += 2;
				continue;
			}
		}
		lineElements[k] += line[i];
	}
}

int HetuwMod::getLastIdFromLogs() {
	if (!bWriteLogs) return -1;

	ifstream ifs( hetuwLogFileName );
	if (!ifs.good()) return -1; // file does not exist

	string line;
	while (getline(ifs, line)) {
		string lineElements[16];
		splitLogLine(lineElements, line);
		if (lineElements[1].compare("my_id") == 0) {
			try {
				int r = stoi(lineElements[2]);
				return r;
			} catch (...) {
				return -1;
			}
		}
	}
	return -1;
}

int HetuwMod::getRecWidth(int rec[]) {
	return rec[2] - rec[0];
}
double HetuwMod::getRecWidth(double rec[]) {
	return rec[2] - rec[0];
}

int HetuwMod::getRecHeight(int rec[]) {
	return rec[3] - rec[1];
}
double HetuwMod::getRecHeight(double rec[]) {
	return rec[3] - rec[1];
}

void HetuwMod::setRecPosition(int rec[], int startX, int startY) {
	float width = rec[2] - rec[0];
	float height = rec[3] - rec[1];
	rec[0] = startX; rec[1] = startY;
	rec[2] = startX+width; rec[3] = startY+height;
}

void HetuwMod::setRecFromCenterWidthHeight(int rec[], int centerX, int centerY, int width, int height) {
	rec[0] = centerX - (width/2);
	rec[1] = centerY - (height/2);
	rec[2] = rec[0] + width;
	rec[3] = rec[1] + height;
}

void HetuwMod::addToRec(int rec[], int x, int y) {
	rec[0] += x; rec[1] += y; rec[2] += x; rec[3] += y;
}
void HetuwMod::addToRec(double rec[], double x, double y) {
	rec[0] += x; rec[1] += y; rec[2] += x; rec[3] += y;
}

bool HetuwMod::pointIsInsideRec(double rec[], double x, double y) {
	if (rec[0] <= x && rec[2] >= x) {
		if (rec[1] <= y && rec[3] >= y) return true;
	}
	return false;
}

void HetuwMod::set4BorderRecs(double rec[4], double outRecs[4][4], double borderWidth, double borderHeight) {
	double *leftBorder = outRecs[0];
	leftBorder[0] = rec[0];
	leftBorder[1] = rec[1];
	leftBorder[2] = rec[0] + borderWidth;
	leftBorder[3] = rec[3];
	double *topBorder = outRecs[1];
	topBorder[0] = rec[0];
	topBorder[1] = rec[3] - borderHeight;
	topBorder[2] = rec[2];
	topBorder[3] = rec[3];
	double *rightBorder = outRecs[2];
	rightBorder[0] = rec[2] - borderWidth;
	rightBorder[1] = rec[1];
	rightBorder[2] = rec[2];
	rightBorder[3] = rec[3];
	double *bottomBorder = outRecs[3];
	bottomBorder[0] = rec[0];
	bottomBorder[1] = rec[1];
	bottomBorder[2] = rec[2];
	bottomBorder[3] = rec[1] + borderHeight;
}

void HetuwMod::logRec(string desc, double rec[]) {
	printf("%s l: %f b: %f r: %f t: %f\n", desc.c_str(), rec[0], rec[1], rec[2], rec[3]);
}

doublePair HetuwMod::getFromMapToViewCoordsVec() {
	doublePair screenCenter = lastScreenViewCenter;
	screenCenter.x -= viewWidth/2;
	screenCenter.y -= viewHeight/2;
	screenCenter.x = -screenCenter.x;
	screenCenter.y = -screenCenter.y;
	return screenCenter;
}

doublePair HetuwMod::getFromViewToMapCoordsVec() {
	doublePair screenCenter = lastScreenViewCenter;
	screenCenter.x -= viewWidth/2;
	screenCenter.y -= viewHeight/2;
	return screenCenter;
}

void HetuwMod::pointFromPercentToMapCoords(float &x, float &y) {
	x *= viewWidth; y *= viewHeight;
	x += fromViewToMapCoordsVec.x; y += fromViewToMapCoordsVec.y;
}
void HetuwMod::pointFromPercentToMapCoords(double &x, double &y) {
	x *= viewWidth; y *= viewHeight;
	x += fromViewToMapCoordsVec.x; y += fromViewToMapCoordsVec.y;
}
void HetuwMod::pointFromMapToPercentCoords(float &x, float &y) {
	doublePair mapToView = getFromMapToViewCoordsVec();
	x += mapToView.x; y += mapToView.y;
	x /= viewWidth; y /= viewHeight;
}
void HetuwMod::pointFromMapToPercentCoords(double &x, double &y) {
	doublePair mapToView = getFromMapToViewCoordsVec();
	x += mapToView.x; y += mapToView.y;
	x /= viewWidth; y /= viewHeight;
}
void HetuwMod::xFromPercentToMapCoords(double &x) {
	x = (x*viewWidth)+fromViewToMapCoordsVec.x;
}
void HetuwMod::yFromPercentToMapCoords(double &y) {
	y = (y*viewHeight)+fromViewToMapCoordsVec.y;
}

void HetuwMod::recToPixelCoords(int *rec) {
	doublePair screenCoordsVec = getFromMapToViewCoordsVec();
	rec[0] += screenCoordsVec.x; rec[2] += screenCoordsVec.x;
	rec[1] += screenCoordsVec.y; rec[3] += screenCoordsVec.y;
	int screenWidth, screenHeight;
	getScreenDimensions( &screenWidth, &screenHeight );
	double scaleX = ((double)screenWidth/viewWidth);
	double scaleY = ((double)screenHeight/viewHeight);
	rec[0] *= scaleX; rec[2] *= scaleX;
	rec[1] *= scaleY; rec[3] *= scaleY;
}

void HetuwMod::recFromPercentToMapCoords(double rec[]) {
	rec[0] *= viewWidth; rec[1] *= viewHeight;
	rec[2] *= viewWidth; rec[3] *= viewHeight;
	//doublePair viewToMap = getFromViewToMapCoordsVec();
	doublePair viewToMap = fromViewToMapCoordsVec;
	rec[0] += viewToMap.x; rec[1] += viewToMap.y;
	rec[2] += viewToMap.x; rec[3] += viewToMap.y;
}
void HetuwMod::recFromMapToPercentCoords(double rec[]) {
	doublePair mapToView = getFromMapToViewCoordsVec();
	rec[0] += mapToView.x; rec[1] += mapToView.y;
	rec[2] += mapToView.x; rec[3] += mapToView.y;
	rec[0] /= viewWidth; rec[1] /= viewHeight;
	rec[2] /= viewWidth; rec[3] /= viewHeight;
}

void HetuwMod::setTakingPhoto(bool inTakingPhoto) {
	takingPhoto = inTakingPhoto;
}

void HetuwMod::updatePhotoRecPosition(int rec[]) {
	int mouseX, mouseY;
	livingLifePage->hetuwGetMouseXY( mouseX, mouseY );
	int size = hetuwPhotoSize;
	int screenWidth, screenHeight;
	getScreenDimensions( &screenWidth, &screenHeight );
	int width = size*(viewWidth/(double)screenWidth);
	int height = size*(viewHeight/(double)screenHeight);
	setRecFromCenterWidthHeight(rec, mouseX, mouseY, width, height);
}

void HetuwMod::drawPhotoRec(int rec[]) {
	updatePhotoRecPosition(rec);
	setDrawColor(1.0f, 1.0f, 1.0f, 1.0f);
	int width = getRecWidth(rec);
	int height = getRecHeight(rec);
	int centerX = rec[0] + (width/2);
	int centerY = rec[1] + (height/2);
	doublePair center = { (double)centerX, (double)centerY };
	int thickness = 4*zoomScale;
	int centerRecWidth = 28*zoomScale;
	drawRect( center, centerRecWidth, thickness );
	drawRect( center, thickness, centerRecWidth );
	int recWidth = getRecWidth(rec);
	int sideRecWidth = recWidth*0.3;
	thickness *= 2;

	drawRect(rec[0], rec[1], rec[0]+sideRecWidth, rec[1]+thickness);
	drawRect(rec[0], rec[1], rec[0]+thickness, rec[1]+sideRecWidth);

	drawRect(rec[0], rec[3]-sideRecWidth, rec[0]+thickness, rec[3]);
	drawRect(rec[0], rec[3], rec[0]+sideRecWidth, rec[3]-thickness);

	drawRect(rec[2]-sideRecWidth, rec[3], rec[2], rec[3]-thickness);
	drawRect(rec[2]-thickness, rec[3], rec[2], rec[3]-sideRecWidth);

	drawRect(rec[2]-thickness, rec[1], rec[2], rec[1]+sideRecWidth);
	drawRect(rec[2]-sideRecWidth, rec[1], rec[2], rec[1]+thickness);
}

int* HetuwMod::getPhotoRecForImage() {
	int *rec = new int[4];
	for (int i=0; i<4; i++) rec[i] = recTakePhoto[i];
	recToPixelCoords(rec);
	return rec;
}

void HetuwMod::saveImage(Image *image) {
	saveImage(image, to_string(time(NULL)));
}

void HetuwMod::saveImage(Image *image, string name) {
	File shotDir( NULL, "screenShots" );
	if( !shotDir.exists() ) {
		shotDir.makeDirectory();
	}
	File *file = shotDir.getChildFile( (name+".tga").c_str() );
	{
		FileOutputStream fos( file );
		TGAImageConverter imageConverter;
		imageConverter.formatImage( image, &fos );
	}
	delete file;
}

// splits a string count times whenever it finds a splitChar - removes splitChar chars
std::vector<std::string> HetuwMod::splitStrXTimes(const std::string &str, char splitChar, int count) {
	std::vector<std::string> result;
	if (str.length() <= 0) return result;
	size_t strPos = 0;
	for (int i=0; i<count; i++) {
		size_t firstCharPos = str.find(splitChar, strPos);
		if (firstCharPos == std::string::npos) break;
		string sub = str.substr(strPos, firstCharPos-strPos);
		if (sub.length() > 0) result.push_back(sub); // sub.length() might be 0 if str contains several splitChars in a row
		strPos = firstCharPos+1;
	}
	//string sub = str.substr(strPos, str.length());
	//printf("Phex len: %d sub: %s\n", sub.length(), sub.c_str());
	//if (sub.length() > 0) result.push_back(sub);
	if (strPos < str.length()) result.push_back(str.substr(strPos, str.length()));
	return result;
}

// YummyLife: Convert to an automated way of checking for dangrous tiles, thank you @moon ...
bool HetuwMod::isObjectDangerous(int objID) {
	ObjectRecord *obj = getObject(objID);
	if (obj == NULL) return false;
	return obj->permanent && obj->deadlyDistance > 0;
}

// Checks if an object is dangerous, also taking into account our held item
bool HetuwMod::isGroundDangerousWithHeld(int heldID, int groundID, bool ignoreTransition) { // Note: Running this for every tile each frame is not optimal, but it's not a big deal
	if (!isObjectDangerous(groundID)) return false; // If it isn't usually dangerous, it's not ever (I hope)
	if (heldID <= 0 || heldID >= maxObjects) return true; // If our hands are empty, or invalid itemID, or BB (negative number), it stays dangerous

	ObjectRecord *held = getObject(heldID, true);
	if (held == NULL || !held->rideable || ignoreTransition) return true; // Item doesn't exist, or it's not rideable, or we want to ignore the transition; it stays dangerous

	// Now check transition, if the object is dangerous and affects our ridden object, we assume it is dangerous
	// e.g. a bear is still dangerous if we are riding a horse and cart
	TransRecord *trans = getTrans(heldID, groundID);
	if (trans == NULL) return false;
	if (heldID != trans->newActor) return true;
	return false;
}
// ...

void HetuwMod::initClosedDoorIDs() {
	// bypass for now
	if (isAHAP) {
		closedDoorIDsLength = 0;
		return;
	}

	if (closedDoorIDs != NULL) {
		delete[] closedDoorIDs;
		closedDoorIDs = NULL;
	}
	closedDoorIDsLength = 10;
	closedDoorIDs = new int[closedDoorIDsLength];

	closedDoorIDs[0] = 116; // 116.txt:Pine Door# installed vert
	closedDoorIDs[1] = 2759; // 2759.txt:Springy Wooden Door# installed vert
	closedDoorIDs[2] = 876; // 876.txt:Wooden Door# Installed
	closedDoorIDs[3] = 1930; // 1930.txt:Twenty Minute Wooden Door# Installed
	closedDoorIDs[4] = 2757; // 2757.txt:Springy Wooden Door# Installed
	closedDoorIDs[5] = 877; // 877.txt:Wooden Door# installed vert
	closedDoorIDs[6] = 115; // 115.txt:Pine Door# Installed
	closedDoorIDs[7] = 1851; // 1851.txt:Fence Gate
	closedDoorIDs[8] = 2984; // 2984.txt:Shaky Property Gate# +owned
	closedDoorIDs[9] = 2962; // 2962.txt:Property Gate# +owned
}

static void validateNames(std::vector<std::string>& names) {
	for (size_t i = 0; i < names.size(); i++) {
		std::string& name = names[i];

		bool valid = true;
		for (size_t j = 0; valid && j < name.size(); j++) {
			char c = name[j];
			if (c >= 'a' && c <= 'z') {
				name[j] -= 'a' - 'A';
			} else if (c < 'A' || c > 'Z') {
				valid = false;
			}
		}

		if (!valid) {
			names.erase(names.begin() + i);
			i--;
		}
	}
}

// Removes all non-numeric characters from the given vector of strings, then assigns the result to the  vector
static void validateFilteredIDs(std::vector<std::string>& ids) {
    ids.erase(
        std::remove_if(ids.begin(), ids.end(), [](const std::string& id) {
            return !std::all_of(id.begin(), id.end(), ::isdigit);
        }),
        ids.end()
    );
	std::vector<int> filteredIDs;
	for (const auto& id : ids) {
		filteredIDs.push_back(std::stoi(id));
	}
	HetuwMod::filteredSprites = filteredIDs;
}

// YummyLife: a handful of settings are copied into working variables or need
// clamping once they are read.
void HetuwMod::onSettingsChanged() {
	delayReduction = std::max(0, std::min(100, delayReduction));
	zoomLimit = std::max(0, std::min(maxZoomLevel, zoomLimit));

	validateNames(autoMaleNames);
	validateNames(autoFemaleNames);
	yumRebirthComponent::registerDefaults(defaultAutoDieOptions);

	validateFilteredIDs(vFilteredSprites);
	filterSprites = bFilterSprites;
#ifdef MOBILE
	// the app stores' age ratings rely on the body sprites always being hidden
	// on phones, whatever the settings file says
	static const vector<int> ohol2holBody = {592, 593, 594, 595, 596, 597, 598, 599, 600};
	static const vector<int> ahapBody = {42, 43, 44, 45, 46, 71, 72, 73, 74, 1699};
	filterSprites = true;
	for (int id : isAHAP ? ahapBody : ohol2holBody) {
		if (std::find(filteredSprites.begin(), filteredSprites.end(), id) == filteredSprites.end())
			filteredSprites.push_back(id);
	}
#endif
}

void HetuwMod::initSettings() {
	const int cfgVersionLatest = 10;
	static int cfgVersionActive = cfgVersionLatest;

	yumConfig::registerSetting("cfg_version", cfgVersionActive, {preComment: "// this file will be created whenever you start the mod\n// if you want to reset this file, just delete it\n\n", hidden: true});

	yumConfig::registerSetting("key_up", charKey_Up, {preComment: "\n"});
	yumConfig::registerSetting("key_down", charKey_Down);
	yumConfig::registerSetting("key_left", charKey_Left);
	yumConfig::registerSetting("key_right", charKey_Right);
	yumConfig::registerSetting("key_center", charKey_TileStandingOn);

	yumConfig::registerSetting("key_backpack", charKey_Backpack, {preComment: "\n"});
	yumConfig::registerSetting("key_takeOffBackpack", charKey_TakeOffBackpack);
	yumConfig::registerSetting("key_pocket", charKey_Pocket);
	yumConfig::registerSetting("key_eat", charKey_Eat);
	yumConfig::registerSetting("key_baby", charKey_Baby);

	yumConfig::registerSetting("key_show_help", charKey_ShowHelp, {preComment: "\n"});
	yumConfig::registerSetting("key_show_names", charKey_ShowNames);
	yumConfig::registerSetting("key_show_cords", charKey_ShowCords);
	yumConfig::registerSetting("key_show_playersinrange", charKey_ShowPlayersInRange);
	yumConfig::registerSetting("key_show_deathmessages", charKey_ShowDeathMessages);
	yumConfig::registerSetting("key_show_homecords", charKey_ShowHomeCords);
	yumConfig::registerSetting("key_show_hostiletiles", charKey_ShowHostileTiles);
	yumConfig::registerSetting("key_show_chatlog", charKey_ShowChatLog);

	yumConfig::registerSetting("key_remembercords", charKey_CreateHome, {preComment: "\n"});
	yumConfig::registerSetting("key_fixcamera", charKey_FixCamera);
	yumConfig::registerSetting("key_campan", charKey_CameraPan);
	yumConfig::registerSetting("key_xray", charKey_xRay);
	yumConfig::registerSetting("key_search", charKey_Search);
	// yumConfig::registerSetting("key_teachlanguage", charKey_TeachLanguage);
	yumConfig::registerSetting("key_findyum", charKey_FindYum);
	yumConfig::registerSetting("key_hideplayers", charKey_HidePlayers);
	yumConfig::registerSetting("key_showgrid", charKey_ShowGrid);
	yumConfig::registerSetting("key_show_gps_status", charKey_ShowGPSStatus);

	yumConfig::registerSetting("key_confirmexit", charKey_ConfirmExit, {preComment: "\n"});

	yumConfig::registerSetting("key_phex", charKey_Phex, {preComment: "\n"});
	yumConfig::registerSetting("key_minitech", charKey_Minitech);

	// YummyLife
	yumConfig::registerSetting("key_print_oholcurse_profile", charKey_PrintOholCurseProfile, {preComment: "\n"});
	yumConfig::registerSetting("key_voice_talk", charKey_VoiceTalk, {postComment: " // push-to-talk for voice chat"});

	const char *photoInstructions =
	    "\n"
		"// WARNING: Jason doesnt want us to upload bogus photos and you might get banned if you do, read: OneLife/photoServer/protocol.txt\n"
		"// How to use:\n"
		"// 1. Set key_takephoto to a key you want\n"
		"// 2. Press the key in game, a photo frame will appear, move the mouse around and zoom in and out to choose your photo\n"
		"// 3. Press the key again to make the photo, it will be saved in the screenshots folder\n"
		"// 4. If you want to upload it make an image with the camera in game, the last photo you took will be uploaded\n"
		"//    Hold a camera and rightclick on a 'Protected Stack of Photo Paper'\n"
		"//    Place the camera on the ground and rightclick it while it is rewinding\n";
	yumConfig::registerSetting("key_takephoto", charKey_MakePhoto, {preComment: photoInstructions});

	yumConfig::registerSetting("font_filename", fontFilename, {preComment: "\n// filename of the main font (in the graphics directory)\n"});


	// Phex settings, from here...
	const char* phexGroupComment1 = "\n// ======== Phex Config ========\n";
	const char* phexGroupComment2 =   "\n// ^^^^^^^^ Phex Config ^^^^^^^^\n\n";
	yumConfig::registerSetting("phex_start_offline", phexStartOffline, {preComment: phexGroupComment1, postComment: " // Phex will start offline (recommended if you don't want to use Phex)"});
	static bool phexIsEnabledAsConfigured = phexIsEnabled;
	yumConfig::registerSetting("phex_enabled", phexIsEnabledAsConfigured, {postComment: " // Completely disabling ALL Phex functionality may cause issues"});
	yumConfig::registerSetting("phex_ip", phexIp);
	yumConfig::registerSetting("phex_port", phexPort, {postComment: "\n"});

	static std::map<std::string, int> drawPhexNameMap = {
		{"none", 0},
		{"flash", 1},
		{"always", 2}
	};
	yumConfig::registerMappedSetting("init_show_phex_names", iDrawPhexNames, drawPhexNameMap, {postComment: " // none, flash, always"});
	yumConfig::registerSetting("enable_phex_accessories", bAllowPhexAccessories, {postComment: " // Enable Phex to load and show accessories on players and yourself"});
	yumConfig::registerSetting("init_display_leaderboard_names", bDrawLeaderboardNames, {postComment: " // Draw leaderboard names given by PhexPlus server"});
	yumConfig::registerSetting("request_life_profiles", bRequestLifeProfiles, {postComment: " // Request to receive data about other lives when on BS2\n"});

	static std::map<std::string, int> phexSideMap = {
		{"auto", PHEX_AUTO_SIDE},
		{"left", PHEX_ON_LEFT},
		{"right", PHEX_ON_RIGHT}
	};
	yumConfig::registerMappedSetting("phex_side", phexSide, phexSideMap, {postComment: " // auto = avoid minitech, left = always left, right = always right"});
	yumConfig::registerSetting("phex_skip_tos", phexSkipTOS, {postComment: " // skip auto /tos (terms of service) on connect\n"});

	yumConfig::registerSetting("allow_phex_message_sending", bAllowPhexMessageSending, {postComment: " // Let Phex decide how to handle messages (disabling may prevent Phex from working)"});
	yumConfig::registerSetting("allow_phex_gamedata_sending", bAllowPhexGameDataSending, {postComment: " // Let Phex handle game data (such as position), this is required for PhexPlus features\n"});

	// Disabled for now, as it's not working - so locked behind debug testing
	yumConfig::registerSetting("request_grave_info_from_phex", bRequestGraveInfoFromPhex, {postComment: " // DISABLED Request grave life info from Phex (on mouse hover)"});
	yumConfig::registerSetting("request_all_graves", bRequestAllGraves, {postComment: " // DISABLED Auto-request grave info for all visible graves without hover"});
	yumConfig::registerSetting("render_grave_leaderboards", bRenderGraveLeaderboards, {postComment: " // DISABLED Render received profile leaderboard names on graves\n"});

	yumConfig::registerSetting("send_keyevents", sendKeyEvents, {savePredicate: []() { return sendKeyEvents; }});
	yumConfig::registerSetting("drawbiomeinfo", bDrawBiomeInfo, {savePredicate: []() { return bDrawBiomeInfo; }});
	yumConfig::registerSetting("phex_debug", debugPhex, {savePredicate: []() { return debugPhex; }});

	const char *phexSendEmailComment =
		"// Permit sending your email address to the Phex server so that it can\n"
		"// authenticate your account with the OHOL service.\n"
		"// (Fake Steam 12345@steamgames.com addresses are sent regardless.)\n"
		"//\n"
		"// [!] WARNING: DO NOT enable this unless you trust the Phex server\n"
		"//              administrator with your email address!\n";
	yumConfig::registerSetting("phex_send_email", phexSendEmail, {preComment: phexSendEmailComment, postComment: phexGroupComment2});
	// ... to here


	// YummyLife: from here...
	const char *yummyGroupComment1 = "\n// ======== YummyLife Config ========\n";
	yumConfig::registerSetting("init_store_eaten_yums", bStoreEatenYums, {preComment: yummyGroupComment1, postComment: " // Store the eaten foods in 'lastYums.txt' so findYum works accross restarts"});
	yumConfig::registerSetting("init_enable_gallery", bGalleryEnabled, {postComment: " // Should the main menu gallery be enabled"});
	yumConfig::registerSetting("death_screen_opacity", iDeathScreenOpacity, {postComment: " // Opacity of the death screen (0-100), 0 = disabled"});
	yumConfig::registerSetting("init_check_github", bCheckGitHubForUpdates, {postComment: " // Automatically check for updates on GitHub"});
	yumConfig::registerSetting("sprite_ids_to_filter", vFilteredSprites, {preComment: "\n//Sprite IDs that will be skipped when drawing each frame\n"});
	yumConfig::registerSetting("enable_sprite_filter", bFilterSprites, {postComment: " // Filtering enabled - can be toggled in settings menu"});
	yumConfig::registerSetting("render_all_danger_tiles_while_riding", bShowDangerTilesWhenRiding, {postComment: " // Always render red box over danger tiles even when riding a vehicle"});
	yumConfig::registerSetting("AFK_auto_eat_hunger_threshold", iAfkHungerThreshold, {postComment: " // How many pips below max food triggers eating. We always eat if below 2 pips"});
	yumConfig::registerSetting("enable_live_resources", bAllowLiveResources, {postComment: " // Enable live resources - to be downloaded from the repo (such as custom menu backgrounds, fonts, etc)"});
	yumConfig::registerSetting("enable_quick_load", bEnableQuickLoad, {postComment: " // Show the main menu right away and keep loading resources in the background (disable to wait on the loading screen)"});
	yumConfig::registerSetting("display_ghosts_as_separate_family", bDisplayGhostsAsSeparateFamily, {postComment: " // Display ghosts as a separate family in the family list"});
	yumConfig::registerSetting("enable_gps", bGPSEnabled, {postComment: " // Enable GPS functionality if available on your server"});
	yumConfig::registerSetting("enable_quick_bow", QuickBow::enabled, {postComment: " // Shift + take off backpack key (B) loads the bow from an arrow on the floor, in a pocket or backpack, or puts it away"});
	static std::map<std::string, int> showObjectTimersMap = {
		{"none", 0},
		{"always", 1},
		{"hover", 2}
	};
	yumConfig::registerMappedSetting("init_show_object_timers", iShowObjectTimers, showObjectTimersMap, {postComment: " // none, always, hover"});
	yumConfig::registerSetting("enable_bb_speech_mush", bBBSpeechMushEnabled);
	yumConfig::registerSetting("enable_shared_account_features", bEnableSharedAccountFeatures, {postComment: " // Enable features that allow you to share your account with others"});
	yumConfig::registerSetting("craving_auto_search", bCravingAutoSearch, {postComment: " // automatically highlight your craved food using the object search"});
	yumConfig::registerSetting("show_baby_feed_timers", bDrawBabyFeedTimers, {postComment: " // show seconds-since-last-fed over babies so you can time pickups"});
	yumConfig::registerSetting("show_temperature_readout", bDrawTempReadout, {postComment: " // numeric temperature + COLD/PERFECT/HOT label above the temp meter"});
	yumConfig::registerSetting("show_chat_command_hints", bChatCommandHints, {postComment: " // popup above the chat box that suggests commands and items while typing a '/' (Tab completes, Up/Down selects)"});
	yumConfig::registerSetting("frame_catch_up", bFrameCatchUp, {postComment: " // when the framerate drops below the target (e.g. zoomed out), run extra game steps so walking and animations keep real-time speed"});
	static std::map<std::string, int> containerPeekModeMap = {
		{"never", 0},
		{"modifier", 1},
		{"hover", 2}
	};
	yumConfig::registerMappedSetting("show_container_peek", iContainerPeekMode, containerPeekModeMap, {postComment: " // never, modifier (hold ctrl or shift while hovering), hover"});
	yumConfig::registerSetting("show_uses_remaining", bDrawUsesRemaining, {postComment: " // hovering a multi-use object (tool, berry bush) shows uses left"});
	static std::map<std::string, int> statueSpeechModeMap = {
		{"off", 0},
		{"hover", 1},
		{"click", 2}
	};
	yumConfig::registerMappedSetting("restore_statue_speech", iStatueSpeechMode, statueSpeechModeMap, {postComment: " // last words on rocket statues, which the server no longer speaks: off, hover, click"});
	yumConfig::registerSetting("log_chat", HetuwMod::bPrintChatLogToFile, {postComment: " // write speech to " hetuwLogFileName});
	yumConfig::registerScaledSetting("qol_text_scale", qolTextScale, 10, 0.0f, 1.0f, {postComment: " // text size of the chat log overlay, 10 = full size, default 7\n" "// ^^^^^^^^ YummyLife Config ^^^^^^^^\n"});

	yumConfig::registerSetting("touch_controls", TouchControls::enabled, {preComment: "// ======== Touch Controls ========\n", postComment: " // EXPERIMENTAL: play with gestures, the left mouse button is a finger"});
	yumConfig::registerSetting("touch_debug", TouchControls::debug, {postComment: " // with touch_controls on, show fingers and gestures and write touchLog.txt"});
	yumConfig::registerSetting("key_touch_second_finger", TouchControls::secondFingerKey, {postComment: " // with touch_controls on, hold to rest a finger on the side the mouse isn't pressing"});
	yumConfig::registerSetting("touch_tap_slop", TouchControls::tapSlop, {postComment: " // how far a finger can slip and still tap, in pixels of a 1280 wide screen"});
	yumConfig::registerSetting("touch_swipe_distance", TouchControls::swipeDistance, {postComment: " // shortest swipe, in the same pixels"});
	yumConfig::registerSetting("touch_swipe_ms", TouchControls::swipeMs, {postComment: " // slowest swipe on the left side, anything slower steers"});
	yumConfig::registerSetting("touch_hold_ms", TouchControls::holdMs, {postComment: " // longest tap"});
	yumConfig::registerSetting("touch_straight_degrees", TouchControls::straightDegrees, {postComment: " // the joystick walks straight within this angle of up, down, left and right, 0 is off"});
	yumConfig::registerSetting("touch_menu_open_ms", TouchControls::menuMs, {postComment: " // holding still this long opens the menu on the other side"});
	yumConfig::registerSetting("touch_rest_ms", TouchControls::restMs, {postComment: " // holding the right side still this long lets the left side aim"});
	yumConfig::registerSetting("touch_walk_ahead", TouchControls::steerTiles, {postComment: " // how many tiles ahead steering aims"});
	yumConfig::registerSetting("touch_aim_percent", TouchControls::aimPercent, {postComment: " // how far the special target slides, the same way"});
	yumConfig::registerSetting("touch_help_seen", TouchControls::helpSeen, {postComment: " // no shows the touch help again on the next life\n" "// ^^^^^^^^ Touch Controls ^^^^^^^^\n"});
	// ... to here

	static std::map<std::string, int> drawNamesMap = {
		{"none", 0},
		{"first", 1},
		{"full", 2}
	};
	yumConfig::registerMappedSetting("init_show_names", iDrawNames, drawNamesMap, {postComment: " // none, first, or full"});
	yumConfig::registerSetting("init_show_selectedplayerinfo", bDrawSelectedPlayerInfo, {postComment: " // draw names bigger and show age when hovering over a player"});
	yumConfig::registerSetting("init_show_cords", bDrawCords);
	static std::map<std::string, int> drawPlayersInRangePanelMap = {
		{"no", 0},
		{"nearby", 1},
		{"server", 2}
	};
	yumConfig::registerMappedSetting("init_show_playersinrange", iDrawPlayersInRangePanel, drawPlayersInRangePanelMap, {postComment: " // no, nearby, or server"});
	yumConfig::registerSetting("playersinrange_counts_self", playersInRangeIncludesSelf);
	yumConfig::registerSetting("init_show_deathmessages", bDrawDeathMessages);
	yumConfig::registerSetting("init_show_homecords", bDrawHomeCords);
	yumConfig::registerSetting("init_show_hostiletiles", bDrawHostileTiles);

	yumConfig::registerSetting("keep_button_pressed_to_fixcamera", bHoldDownTo_FixCamera, {preComment: "\n"});
	yumConfig::registerSetting("keep_button_pressed_to_findyum", bHoldDownTo_FindYum);
	yumConfig::registerSetting("keep_button_pressed_to_showgrid", bHoldDownTo_ShowGrid);

	yumConfig::registerScaledSetting("campan_speed", cameraPanSpeed, 10, 1.0f, 20.0f, {preComment: "\n// How quickly the view chases the mouse while panning, a multiplier on the\n// camera easing the game already uses.  10 = the stock follow speed, which\n// is tuned for walking and feels slow here.  10 - 200.\n"});
	yumConfig::registerScaledSetting("campan_sensitivity", cameraPanSensitivity, 10, 0.0f, 5.0f, {preComment: "\n// How far the view leans while the pan key is held, 10 = the spot under\n// the mouse comes all the way to the middle of the screen.  0 - 50.\n"});

	yumConfig::registerSetting("keep_button_pressed_to_xray", bHoldDownTo_XRay, {preComment: "\n"});
	yumConfig::registerScaledSetting("xray_opacity", xRayOpacity, 10, 0.0f, 1.0f, {postComment: " // how visible objects should be, can be 0 - 10"});

	yumConfig::registerSetting("draw_yumcolor", b_drawYumColor, {preComment: "\n"});
	yumConfig::registerSetting("draw_yumpulsate", b_drawYumPulsate);

	yumConfig::registerSetting("search_include_hash_text", searchIncludeHashText, {preComment: "\n"});
	yumConfig::registerSetting("search_history_size", searchHistoryMaxSize, {postComment: " // how many past object searches to keep, pick one with UP / DOWN (0 to disable)"});
	yumConfig::registerSetting("draw_searchtext", b_drawSearchText);
	yumConfig::registerSetting("draw_searchrec", b_drawSearchTileRec);
	yumConfig::registerSetting("draw_searchpulsate", b_drawSearchPulsate);

	yumConfig::registerSetting("add_baby_coords_to_list", addBabyCoordsToList, {preComment: "\n"});

	yumConfig::registerSetting("automatic_data_update", bAutoDataUpdate, {preComment: "\n"});
	yumConfig::registerSetting("hetuw_log", bWriteLogs, {postComment: " // will create a log file '" hetuwLogFileName "' that logs different events"});

	yumConfig::registerSetting("draw_mushroom_effect", bRemapStart, {preComment: "\n"});
	yumConfig::registerSetting("draw_hunger_warning", bDrawHungerWarning);
	yumConfig::registerSetting("skip_rocket_cutscene", skipRocketCutscene);

	yumConfig::registerSetting("reduce_delay", delayReduction, {preComment: "\n// Reduce action delay by the given percentage, 0-50.\n// Higher values may cause server disconnects.\n"});
	yumConfig::registerSetting("zoom_limit", zoomLimit, {preComment: "// Set max zoom out. This one goes to 11.\n"});

	yumConfig::registerSetting("minitech_enabled", minitechEnabled, {preComment: "\n"});
	// replaces the old minitech_stay_minimized, renamed so the new default reaches existing configs
	yumConfig::registerSetting("minitech_auto_open", minitechAutoOpen, {postComment: " // open the crafting guide the first time you touch something"});
	yumConfig::registerSetting("minitech_tooltips_enabled", minitechTooltipsEnabled);

	yumConfig::registerSetting("auto_male_names", autoMaleNames, {preComment: "\n// names to automatically give when holding your bb; separate with commas\n// for example: auto_male_names = MATTHEW, MARK, LUKE, JOHN\n"});
	yumConfig::registerSetting("auto_female_names", autoFemaleNames);
	static std::map<std::string, int> autoNameModeMap = {
		{"sequential", NAME_MODE_SEQUENTIAL},
		{"shuffle", NAME_MODE_SHUFFLE},
		{"off", NAME_MODE_NONE}
	};
	yumConfig::registerMappedSetting("auto_name_mode", autoNameMode, autoNameModeMap, {postComment: " // sequential, shuffle, or off"});

	yumConfig::registerSetting("auto_die_unless", defaultAutoDieOptions, {preComment: "\n// comma-separated auto /DIE options to pre-select on startup\n// (example: ARCTIC,JUNGLE,DESERT,MALE)\n"});

	yumConfig::registerSetting("voice_loopback_test", VoiceAudio::loopbackTest, {preComment: "\n// plays your microphone back to you after a second, to test voice audio (use headphones)\n", hidden: true});

	// Compatibility options

	// replaced by phex_side
	static bool compatPhexForceLeft = false;
	yumConfig::registerSetting("phex_forceleft", compatPhexForceLeft, {savePredicate: []() { return false; }});
	// replaced by draw_mushroom_effect
	yumConfig::registerSetting("remap_start_enabled", bRemapStart, {savePredicate: []() { return false; }});

	bool hasYummySettings = yumConfig::checkSettingsFileExists(yummylifeSettingsFileName);
	bool hasDefaultSettings = yumConfig::checkSettingsFileExists(defaultSettingsFileName);

	// This is to migrate old settings to the new yummy settings file
	if(hasYummySettings) yumConfig::loadSettings(yummylifeSettingsFileName);
	else if (hasDefaultSettings) yumConfig::loadSettings(defaultSettingsFileName);
	else {
		// load old hetuw settings if yummy or default settings dont exist
		yumConfig::loadSettings(hetuwSettingsFileName);
	}

	// version migrations
	if (cfgVersionActive < 2) {
		Phex::allowServerCoords = true;
	}
	if (cfgVersionActive < 3) {
		charKey_ShowDeathMessages = 254;
	}
	if (cfgVersionActive < 4) {
		bWriteLogs = true;
	}
	if (cfgVersionActive < 5) {
		// version 5 migrated from phexonelife.duckdns.org
		phexIp = tuxPhexIP;
	}
	if (cfgVersionActive < 7) {
		// Version 7 migrate from chat.onelifeglobal.chat
		phexIp = yummyPhexIP;
	}
	if(cfgVersionActive < 8) {
		phexSkipTOS = true;
	}
	if(cfgVersionActive < 9) {
		// If Phex was disabled, re-enable it and set it to start offline
		if(!phexIsEnabledAsConfigured) {
			phexIsEnabledAsConfigured = true;
			phexStartOffline = true;
		}
	}
	if(cfgVersionActive < 10) {
		// craving auto search is now off by default
		bCravingAutoSearch = false;
	}
	if (compatPhexForceLeft) {
		phexSide = PHEX_ON_LEFT;
	}


	// To Force disable / enable options when in/out of DEBUG mode

	// When in DEBUG mode
	#ifdef DEV_BUILD
	#endif

	// When in RELEASE mode
	#ifndef DEV_BUILD
		bRequestGraveInfoFromPhex = false;
		bRequestAllGraves = false;
		bRenderGraveLeaderboards = false;
	#endif


	// value clamping/validation
	delayReduction = std::max(0, std::min(100, delayReduction));
	cameraPanSensitivity = std::max(0.0f, std::min(5.0f, cameraPanSensitivity));
	cameraPanSpeed = std::max(1.0f, std::min(20.0f, cameraPanSpeed));
	zoomLimit = std::max(0, std::min(maxZoomLevel, zoomLimit));

	if (fontFilename != defaultFontFilename) {
		std::ifstream ifs(std::string("graphics/") + fontFilename);
		if (!ifs.good()) {
			fontFilename = defaultFontFilename;
		}
		ifs.close();
	}

	phexIsEnabled = phexIsEnabledAsConfigured;

	onSettingsChanged();

	cfgVersionActive = cfgVersionLatest;
	yumConfig::saveSettings(yummylifeSettingsFileName);
}

void HetuwMod::onGotServerAddress(char inUsingCustomServer, char *inServerIP, int inServerPort) {
	usingCustomServer = inUsingCustomServer;
	serverIP = inServerIP;
	serverPort = inServerPort;
	connectedToMainServer = strstr(hetuwLinkMainServer, inServerIP) ? true : false;
	if (connectedToMainServer) {
		if (arcRunningSince < 0) makeHttpRequest(hetuwLinkArcReport, &processArcReport);
	}
}

template<typename T>
static void shuffle(vector<T> &vec) {
	if (vec.size() == 0) {
		return;
	}

	for (size_t i = vec.size()-1; i >= 1; i--) {
		size_t j = randSource.getRandomBoundedInt(0, i);
		swap(vec[i], vec[j]);
	}
}

void HetuwMod::initOnBirth() { // will be called from LivingLifePage.cpp
	ourLiveObject = livingLifePage->getOurLiveObject();

	YummyLife::ChatLog::newLife();
	babyLastFedTime.clear();
	statueSpeech.clear();

	// craving does not carry across lives
	currentCravingFoodID = -1;
	currentCravingBonus = 0;
	updateCravingSearch(-1);

	GPS::onBirth(livingLifePage);
	if(livingLifePage->getTutorialNumber() > 0 || !connectedToMainServer) {
		GPS::enabled = false; // disable gps if not on main server or in tutorial
	}

	if(GPS::enabled) bDrawGPSStatus = true; // Enable gps status display on birth if gps is enabled

	if (ourLiveObject->id == lastLoggedId) return;

	currentEmote = -1;
	lastSpecialEmote = 0;

	playersInMap.clear();
	playersInMap.shrink_to_fit();

	playersInRangeNum = 0;

	deathMessages.clear();
	deathMessages.shrink_to_fit();

	// searchWordList.clear();
	// searchWordList.shrink_to_fit();

	homePosStack.clear();
	homePosStack.shrink_to_fit();

	cordOffset = { 0, 0 };
	addHomeLocation( 0, 0, hpt_birth ); // add birth location

	bTeachLanguage = false;
	teachLanguageCount = 0;
	timeLastLanguage = 0;

	timeLastSay = 0;
	sayBuffer.clear();
	sayBuffer.shrink_to_fit();

  yummyFoodChain.deleteAll();

	// YummyLife: Read in lastYums.txt data
	std::vector<int> lastYums = YummyLife::getLastYums(ourLiveObject->id);
	for (unsigned int i = 0; i < lastYums.size(); i++) {
		yummyFoodChain.push_back(lastYums[i]);
	}

	createNewLogFile();
	writeLineToLogs("my_birth", getTimeStamp());
	writeLineToLogs("my_id", to_string(ourLiveObject->id));
	writeLineToLogs("my_age", to_string((int)livingLifePage->hetuwGetAge(ourLiveObject)));

	Phex::onBirth();
	VoiceChat::onBirth();
	VoicePanel::close();
	TouchControls::reset();

	namesSeen.clear();
	if (autoNameMode == NAME_MODE_SHUFFLE) {
		shuffle(autoFemaleNames);
		shuffle(autoMaleNames);
	}
	autoFemaleNameIndex = 0;
	autoMaleNameIndex = 0;
}

void HetuwMod::onDonkeyTown() {
	GPS::enabled = false;
	bDrawGPSStatus = false;
}

void HetuwMod::initOnServerJoin() { // will be called from LivingLifePage.cpp and hetuwmod.cpp
	lastPosX = 9999;
	lastPosY = 9999;

	upKeyDown = false;
	downKeyDown = false;
	leftKeyDown = false;
	rightKeyDown = false;

	mapZoomInKeyDown = false;
	mapZoomInKeyDown = false;

	stopAutoRoadRun = false;
	activateAutoRoadRun = false;
	stopAutoRoadRunTime = 0;
	magnetMoveDir = -1;
	magnetWrongMoveDir = -1;

	waitForDoorToOpen = false;
	lastDoorToOpenX = 9999;
	lastDoorToOpenY = 9999;
	
	bDrawInputString = false;
	closeCoordInput();

	getSearchInput = 0;

	takingPhoto = false;
	bxRay = false;
	bHidePlayers = false;
	bCameraPanning = false;
	bCameraPanReturning = false;

 	ourLiveObject = livingLifePage->getOurLiveObject();
	if (ourLiveObject) {
		ourGender = getObject(ourLiveObject->displayID)->male ? 'M' : 'F';
	}

	isMovingInVog = false;

	Phex::onServerJoin();
}

void HetuwMod::setLivingLifePage(LivingLifePage *inLivingLifePage, SimpleVector<LiveObject> *inGameObjects,
							SimpleVector<int> *inmMapContainedStacks, SimpleVector<SimpleVector<int>> *inmMapSubContainedStacks,
							int &inmMapD, int &inmCurMouseOverID) {
	livingLifePage = inLivingLifePage;
	gameObjects = inGameObjects;
	mMapContainedStacks = inmMapContainedStacks;
	mMapSubContainedStacks = inmMapSubContainedStacks;
	mMapD = &inmMapD;
	mCurMouseOverID = &inmCurMouseOverID;

	mouseRelativeToView.x = viewWidth/2;
	mouseRelativeToView.y = viewHeight/2;

	maxObjects = getMaxObjectID() + 1;


	if (objIsBeingSearched != NULL) delete[] objIsBeingSearched;
	objIsBeingSearched = new bool[maxObjects];
	setSearchArray();

	initBecomesFood();

	objectDrawScale = new double[maxObjects];
	for (int i=0; i<maxObjects; i++) objectDrawScale[i] = 1.0;

	objectDefaultColors = new float[maxObjects*3];
	for (int i=0, k=0; i<maxObjects; i++) {
		ObjectRecord *o = getObject(i);
		if (!o) continue;
		k = i*3;
		objectDefaultColors[k] = o->spriteColor->r;
		objectDefaultColors[k+1] = o->spriteColor->g;
		objectDefaultColors[k+2] = o->spriteColor->b;
	}

	initCustomFont();
}

void HetuwMod::initCustomFont() {
	int fontCharSpacing = 3; // vanilla main font is 6
	int fontSpaceWidth = 8; // vanilla main font is 16
	char fontFixedWidth = false;
	double fontScaleFactor = 16.0;
	customFont = new HetuwFont(getFontTGAFileName(), fontCharSpacing, fontSpaceWidth, fontFixedWidth, fontScaleFactor);
	customFont->setMinimumPositionPrecision( 1 );
}

bool HetuwMod::charArrEqualsCharArr(const char *a, const char *b) {
	if (!a || !b) return false;
	for (int i=0; i<512; i++) {
		if (a[i] == 0 && b[i] == 0) return true;
		if (a[i] == 0 || b[i] == 0) return false;
		if (toupper(a[i]) != toupper(b[i])) return false;
	}
	return false;
}

void HetuwMod::setSearchArray() {
	char exactSearchArr[64];
	for (int i=0; i<maxObjects; i++) {
		objIsBeingSearched[i] = false;
		ObjectRecord *o = getObject( i );
		if (!o) continue;
		bool exactSearch = false;
		for (unsigned k=0; k<searchWordList.size(); k++) {
			exactSearch = false;
			for (int m=0; m < 64; m++) {
				if (searchWordList[k][m] == 0) {
					if (m > 0 && searchWordList[k][m-1] == '.') {
						exactSearch = true;
						snprintf(exactSearchArr, sizeof(exactSearchArr), "%s", searchWordList[k]);
						exactSearchArr[m-1] = 0;
					}
					break;
				}
			}

			char descr[64];
			getObjSearchDescr(o->description, descr, sizeof(descr));

			if (exactSearch) {
				if (charArrEqualsCharArr(descr, exactSearchArr)) {
					objIsBeingSearched[i] = true;
					break;
				}
			} else if (charArrContainsCharArr(descr, searchWordList[k])) {
				//printf("hetuw search for id: %i, desc: %s\n", i, o->description);
				objIsBeingSearched[i] = true;
				break;
			}
		}
	}
}

string HetuwMod::getTimeStamp() {
	time_t t = time(NULL);
	struct tm *timeinfo = localtime(&t);
	char *str = asctime(timeinfo);
	str[strlen(str)-1] = 0; // remove end of line char
	return string(str);
}

string HetuwMod::getTimeStamp(time_t t) {
	struct tm *timeinfo = localtime(&t);
	char *str = asctime(timeinfo);
	str[strlen(str)-1] = 0; // remove end of line char
	return string(str);
}

void HetuwMod::createNewLogFile() {
	if (!bWriteLogs) return;
	ofstream ofs( hetuwLogFileName, ofstream::app );
	ofs.close();
}

void HetuwMod::writeLineToLogs(string name, string data) {
	if (!bWriteLogs) return;
	ofstream ofs( hetuwLogFileName, ofstream::out | ofstream::app );
	ofs << time(NULL) << hetuwLogSeperator << name << hetuwLogSeperator << data << endl;
	ofs.close();
}

HetuwMod::RainbowColor::RainbowColor() {
	color[0] = 1.0f;
	color[1] = 0.0f;
	color[2] = 0.0f;
	increase = true;
	cycle = 1;
}

void HetuwMod::RainbowColor::step() {
	bool nextCycle = false;
	if (increase) {
		color[cycle] += stepSize;
		if (color[cycle] >= 1.0f) {
			color[cycle] = 1.0f;
			nextCycle = true;
		}
	} else {
		color[cycle] -= stepSize;
		if (color[cycle] <= 0.0f) {
			color[cycle] = 0.0f;
			nextCycle = true;
		}
	}
	if (nextCycle) {
		increase = !increase;
		cycle--;
		if (cycle < 0) cycle = 2;
	}
}

bool HetuwMod::phexOnLeft()
{
	switch (phexSide) {
		case PHEX_ON_LEFT:  return true; break;
		case PHEX_ON_RIGHT: return false; break;
		default:            return minitechEnabled; break;
	}
}

// a phone shows more of the world instead of black bars, at least 1280x720 of it
void HetuwMod::fitScreen( double heightFraction ) {
#ifdef MOBILE
	fittedViewWidth = defaultViewWidth;
	fittedViewHeight = defaultViewHeight;
	if (heightFraction < 9.0/16.0) fittedViewWidth = lrint(defaultViewHeight/heightFraction);
	else fittedViewHeight = lrint(defaultViewWidth*heightFraction);
	viewWidthToHeightFactor = fittedViewWidth/(double)fittedViewHeight;
	viewHeightToWidthFactor = fittedViewHeight/(double)fittedViewWidth;
	zoomCalc();
#endif
}

void HetuwMod::zoomCalc()
{
    zoomScale = zoomScales[zoomLevel];
	if (zoomDisabled) {
		zoomScale = 1.0f;
	}

	int newViewWidth = fittedViewWidth*zoomScale;
	int newViewHeight = fittedViewHeight*zoomScale;
	if (viewWidth != 0 && viewHeight != 0) {
		float scaleX = newViewWidth/(float)viewWidth;
		float scaleY = newViewHeight/(float)viewHeight;
		mouseRelativeToView.x *= scaleX;
		mouseRelativeToView.y *= scaleY;
	}
	viewWidth = newViewWidth;
	viewHeight = newViewHeight;
	panelOffsetX = (int)(viewWidth - defaultViewWidth)/2;
	panelOffsetY = (int)(viewHeight - defaultViewHeight)/2;
	tutMessageOffsetX = viewHeight * 0.14f;
	tutMessageOffsetX2 = viewHeight * 0.31f;
	guiScale = guiScaleRaw * zoomScale;
	hetuwSetViewSize();
	Phex::onZoom();
}

void HetuwMod::zoomIncrease() {
	++zoomLevel;
	if (zoomLevel > zoomLimit)
		zoomLevel = zoomLimit;
	zoomCalc();
}

void HetuwMod::zoomDecrease() {
	--zoomLevel;
	if (zoomLevel < 0)
		zoomLevel = 0;
	zoomCalc();
}

void HetuwMod::disableZoom() {
	zoomDisabled = true;
	zoomCalc();
}

void HetuwMod::enableZoom() {
	zoomDisabled = false;
	zoomCalc();
}

void HetuwMod::guiScaleIncrease() {
	guiScaleRaw *= 0.9f;
	if (guiScaleRaw < 0.1) guiScaleRaw = 0.1;
	guiScale = guiScaleRaw * zoomScale;
	Phex::onGuiScaleChange();
}

void HetuwMod::guiScaleDecrease() {
	guiScaleRaw *= 1.1f;
	if (guiScaleRaw > 1.5) guiScaleRaw = 1.5;
	guiScale = guiScaleRaw * zoomScale;
	Phex::onGuiScaleChange();
}

void HetuwMod::onMouseEvent(float mX, float mY) {
	doublePair toViewCoords = getFromMapToViewCoordsVec();
	mouseRelativeToView.x = mX + toViewCoords.x;
	mouseRelativeToView.y = mY + toViewCoords.y;
	Phex::onMouseEvent(mX, mY);
}

void HetuwMod::getMouseXY(int &x, int &y) {
	doublePair toMapCoords = getFromViewToMapCoordsVec();
	x = mouseRelativeToView.x + toMapCoords.x;
	y = mouseRelativeToView.y + toMapCoords.y;
}

void HetuwMod::hSetDrawColor(float rgba[]) {
	setDrawColor(rgba[0], rgba[1], rgba[2], rgba[3]);
}

void HetuwMod::drawWaitingText(doublePair pos) {
	if (livingLifePage == NULL) return;
	pos.y -= 60;
	char hStr[256];
	snprintf( hStr, sizeof(hStr), hetuwWaitingText, toupper(HetuwMod::charKey_ShowHelp) );
	livingLifePage->hetuwDrawMainFont(hStr, pos, alignCenter);
	if (!invalidVersionDetected) return;
	pos.y -= 60;
	setDrawColor(1.0, 0.5, 0.0, 1.0);
	livingLifePage->hetuwDrawMainFont(strInvalidVersion.c_str(), pos, alignCenter);
	pos.y -= 45;
	livingLifePage->hetuwDrawMainFont(hetuwGetNewestVersionFromGithub, pos, alignCenter);
	setDrawColor(1.0, 1.0, 1.0, 1.0);
}

void HetuwMod::onInvalidVersionDetected(int version, int requiredVersion) {
	invalidVersionDetected = true;
	strInvalidVersion = "Warning: Invalid Version detected "+to_string(version)+" < "+to_string(requiredVersion);
}

void HetuwMod::onPlayerHoverOver(int id) {
	selectedPlayerID = id;
	timeLastPlayerHover = game_getCurrentTime();
}

void HetuwMod::stepLoopTroughObjectsInRange() {
	int radius = 32;
	int startX = ourLiveObject->xd - radius;
	int endX = ourLiveObject->xd + radius;
	int startY = ourLiveObject->yd - radius;
	int endY = ourLiveObject->yd + radius;
	for (int x = startX; x < endX; x++) {
		for (int y = startY; y < endY; y++) {
			int objId = livingLifePage->hetuwGetObjId( x, y );
			if (objId == OBJID_TarrMonument) {
				addHomeLocation(x, y, hpt_tarr);
			}
		}
	}
}

// void callBackFunc(const char* website, string error)
// type is optional - default is GET
// intervalSeconds is optional - default is 60 - if request fails wait for X seconds and resend it, if its below 0 than report error and stop
void HetuwMod::makeHttpRequest(string link, void (*callBackFunc)(const char*, string), string type, int intervalSeconds) {
	httpRequests.push_back(new HttpRequest(link, callBackFunc, type, intervalSeconds));
}

void HetuwMod::stepHttpRequests() {
	if (httpRequests.size() <= 0) return;
	for(int i=0; (unsigned)i<httpRequests.size(); i++) {
		if (!httpRequests[i]->step()) httpRequests.erase(httpRequests.begin()+i);
	}
}

void HetuwMod::onScroll(int dir) {
	// YummyLife: the wheel never reaches a GamePage on its own, and the mod
	// settings list is the one page that needs it
	if (YumSettingsPage::handleScroll(dir)) return;
	if (YumUpdatePage::handleScroll(dir)) return;
	if (VoicePanel::scroll(dir)) return;
	if (Phex::onScroll(dir)) return;

	// ChatLog is open, and not holding shift
	if (HetuwMod::bShowChatLog && !isShiftKeyDown()) {
		YummyLife::ChatLog::scroll(dir);
		return;
	}

	if (dir == -1)
		zoomIncrease();
	else
		zoomDecrease();

	return;
}

void HetuwMod::gameStep() {
	curStepTime = game_getCurrentTime();
	curStepSecondsSince1970 = time(NULL);
	HetuwMouseActionBuffer* mouseBuffer = hetuwGetMouseActionBuffer();
	for (int i = 0; i < mouseBuffer->bufferPos; i++) {
		int dir = 0;

		switch (mouseBuffer->buffer[i]) {
			case MouseButton::WHEELUP:
				dir = 1;
				break;
			case MouseButton::WHEELDOWN:
				dir = -1;
				break;
		}

		if (dir != 0) {
			onScroll(dir);
		}
	}
	mouseBuffer->Reset();

	stepHttpRequests();
	Phex::onGameStep();

	static std::string leaderboardLogged;
	const char *leaderboardName = getLeaderboardName();
	if (leaderboardName != NULL && leaderboardLogged != leaderboardName) {
		writeLineToLogs("leaderboard_name", leaderboardName);
		leaderboardLogged = leaderboardName;
	}
}

void HetuwMod::livingLifeStep() {

	stepCount++;
	if (stepCount > 10000) stepCount = 0;

 	ourLiveObject = livingLifePage->getOurLiveObject();
	if (!ourLiveObject) return;

	VoiceChat::step();

	if (stepCount % 10 == 0)
		ourAge = livingLifePage->hetuwGetAge( ourLiveObject );

	if (bDrawBabyFeedTimers) stepBabyFeedTimers();

	move();

	if (ourLiveObject->inMotion && ourLiveObject->lastSpeed > 1e-6) {
		double dx = double(ourLiveObject->xd) - ourLiveObject->currentPos.x;
		double dy = double(ourLiveObject->yd) - ourLiveObject->currentPos.y;
		if (fabs(dx) >= 0.1 || fabs(dy) >= 0.1) {
			ourLastSpeed = ourLiveObject->currentGridSpeed;
			ourLastDirection = atan2(dy, dx);
		}
	}

	SayStep();

	colorRainbow->step();

	QuickBow::step();

	TouchControls::step();

	GPS::step();

	if (stepCount % 50 == 0) {
		updateMap();
	}
	if (bDrawMap && mapZoomInKeyDown) {
		mapScale *= 0.96;
		if (mapScale < 8.7333) mapScale = 8.73333;
	}
	else if (bDrawMap && mapZoomOutKeyDown) {
		mapScale *= 1.04;
		if (mapScale > 80177784) mapScale = 80177784;
	}

	if (stepCount % 46 == 0 || familiesInRange.empty()) {
		updatePlayersInRangePanel();
	}

	if (activateAutoRoadRun) {
		if (time(NULL) > stopAutoRoadRunTime+2) {
			stopAutoRoadRun = false;
			stopAutoRoadRunTime = 0;
			activateAutoRoadRun = false;
		}
	}

	if (currentEmote >= 0 && lastEmoteTime+8 < time(NULL)) {
		lastEmoteTime = time(NULL);
		char message[64];
		snprintf( message, sizeof(message), "EMOT 0 0 %i#", currentEmote);
        livingLifePage->sendToServerSocket( message );
	}

	if (bTeachLanguage) teachLanguage();

	if (bDrawYum || searchWordList.size() > 0) objectDrawScaleStep();
	
	if (b_drawYumColor && bDrawYum) {
		stepColorRainbowFast();
		setYumObjectsColor();
	}

	if (stepCount % 78 == 0) stepLoopTroughObjectsInRange();

	if (bMoveClick && !ourLiveObject->inMotion) {
		bMoveClick = false;
		int tileRX = bMoveClickX - ourLiveObject->xd;
		int tileRY = bMoveClickY - ourLiveObject->yd;
		if (bMoveClickAlpha) actionAlphaRelativeToMe(tileRX, tileRY);
		else actionBetaRelativeToMe(tileRX, tileRY);
	}
	
	if (livingLifePage->hetuwIsVogMode()) {
		if (intervalVogMove.step()) moveInVogMode();
	}

	for(int i=0; i<gameObjects->size(); i++) {
		LiveObject *o = gameObjects->getElement( i );
		if (o->name != NULL) {
			namesSeen.insert(string(o->name));
		}
	}

	autoNameBB();
}

void HetuwMod::moveInVogMode() {
	isMovingInVog = false;

	int mouseX, mouseY;
	mouseX = mouseRelativeToView.x;
	mouseY = mouseRelativeToView.y;

	int x=0; int y=0;
	int distX = viewWidth - mouseX;
	int distY = viewHeight - mouseY;
	x = mouseX < distX ? mouseX : distX;
	y = mouseY < distY ? mouseY : distY;

	int maxScreenEdgeDistance = viewWidth * 0.03;
	if (x > maxScreenEdgeDistance && y > maxScreenEdgeDistance) return;
	bool xToZero = x > maxScreenEdgeDistance ? true : false;
	bool yToZero = y > maxScreenEdgeDistance ? true : false;
	x = maxScreenEdgeDistance - x;
	y = maxScreenEdgeDistance - y;
	if (xToZero) x = 0;
	if (yToZero) y = 0;

	if (mouseX < distX) x = -x;
	if (mouseY < distY) y = -y;

	int maxTileJump = 1*zoomScale;
	if (maxTileJump > 6) maxTileJump = 6;
	x = round(x/(float)maxScreenEdgeDistance) * maxTileJump;
	y = round(y/(float)maxScreenEdgeDistance) * maxTileJump;
	if (x == 0 && y == 0) return;

	int max = 100; // just to be sure - very high numbers are bad for the server
	if (x > max || x < -max || y > max || y < -max) return;

	doublePair vogPos = livingLifePage->hetuwGetVogPos();
	GridPos newPos;
	newPos.x = vogPos.x;
	newPos.y = vogPos.y;
	newPos.x += x;
	newPos.y += y;

	isMovingInVog = true;
	char *message = autoSprintf( "VOGM %d %d#", newPos.x, newPos.y );
	livingLifePage->sendToServerSocket( message );
}

void HetuwMod::setYumObjectsColor() {
	for (int i=0, k=0; i<maxObjects; i++) {
		ObjectRecord *o = getObject(i);
		if (!o) continue;
		if (isYummy(i)) {
			o->spriteColor->r = colorRainbowFast[0];
			o->spriteColor->g = colorRainbowFast[1]+0.5;
			o->spriteColor->b = colorRainbowFast[2];
		} else {
			k = i*3;
			o->spriteColor->r = objectDefaultColors[k];
			o->spriteColor->g = objectDefaultColors[k+1];
			o->spriteColor->b = objectDefaultColors[k+2];
		}
	}
}

void HetuwMod::resetObjectsColor() {
	if (!b_drawYumColor) return;
	for (int i=0, k=0; i<maxObjects; i++) {
		ObjectRecord *o = getObject(i);
		if (!o) continue;
		k = i*3;
		o->spriteColor->r = objectDefaultColors[k];
		o->spriteColor->g = objectDefaultColors[k+1];
		o->spriteColor->b = objectDefaultColors[k+2];
	}
}

void HetuwMod::stepColorRainbowFast() {
	int speed = 30;
	int speedDiv3 = speed/3;

	float interv = stepCount % speed / (float)speed;
	if (interv > 0.5) interv = 1 - interv;
	colorRainbowFast[0] = interv;
	interv = (stepCount+speedDiv3) % speed / (float)speed;
	if (interv > 0.5) interv = 1 - interv;
	colorRainbowFast[1] = interv;
	interv = (stepCount+(speedDiv3*2)) % speed / (float)speed;
	if (interv > 0.5) interv = 1 - interv;
	colorRainbowFast[2] = interv;
}

void HetuwMod::resetObjectDrawScale() {
	for (int i=0; i<maxObjects; i++) objectDrawScale[i] = 1.0;
}

void HetuwMod::objectDrawScaleStep() {
	if (!b_drawSearchPulsate && !b_drawYumPulsate) return;

	double scaleSearch = 1.0;
	double scaleYum = 1.0;

	float interv = stepCount % 60 / (float)60;
	if (interv > 0.5) interv = 1 - interv;
	scaleSearch += interv*1.0*zoomScale;

	interv = (stepCount+20) % 60 / (float)60;
	if (interv > 0.5) interv = 1 - interv;
	scaleYum += interv*1.0*zoomScale;

	for (int i=0; i<maxObjects; i++) {
		if (b_drawSearchPulsate && objIsBeingSearched[i]) objectDrawScale[i] = scaleSearch;
		else if (b_drawYumPulsate && bDrawYum && isYummy(i)) objectDrawScale[i] = scaleYum;
		else objectDrawScale[i] = 1.0;
	}
}

void HetuwMod::SayStep() {
	if (clearSayBuffer) {
		sayBuffer.clear();
		sayBuffer.shrink_to_fit();
		clearSayBuffer = false;
		return;
	}

	if (sayBuffer.size() < 1) return;

	double curTime = game_getCurrentTime();
	if (curTime-timeLastSay < sayDelay) return;
	timeLastSay = curTime;

	livingLifePage->hetuwSay(sayBuffer.front());
	
	char *p = sayBuffer.front();
	sayBuffer.erase(sayBuffer.begin(), sayBuffer.begin()+1);
	delete[] p;
}

void HetuwMod::Say(const char *text) {
	if (bTeachLanguage) bTeachLanguage = false;

	char *msg = new char[strlen(text)*2+1];
	encodeDigits(text, msg);
	sayBuffer.push_back(msg);
}

// Encode digits using 0 = ?A, 1 = ?B, 2 = ?C, etc. due to server restrictions
void HetuwMod::encodeDigits(const char *plain, char *encoded) {
	bool questionMark = false;
	int j = 0;
	size_t len = strlen(plain);
	for (size_t i=0; i<len; i++) {
		if ('0' <= plain[i] && plain[i] <= '9') {
			if (!questionMark) {
				questionMark = true;
				encoded[j++] = '?';
			}
			encoded[j++] = 'A' + plain[i] - '0';
		} else {
			questionMark = false;
			encoded[j++] = plain[i];
		}
	}
	encoded[j] = '\0';
}

void HetuwMod::decodeDigits(char *msg) {
	bool questionMark = false;
	bool overwritten = false;
	int j = 0;
	size_t len = strlen(msg);
	for (size_t i=0; i<len; i++) {
		char c = msg[i];
		if (questionMark) {
			int n = c - 'A';
			if (n >= 0 && n < 10) {
				if (!overwritten) {
					overwritten = true;
					j--;
				}
				msg[j++] = n + '0';
				continue;
			} else {
				questionMark = false;
				overwritten = false;
			}
		}
		msg[j++] = c;
		if (c == '?') {
			questionMark = true;
		}
	}
	msg[j] = '\0';
}

void HetuwMod::teachLanguage() {
	double curTime = game_getCurrentTime();
	if (curTime-timeLastLanguage < 2.1) return;
	timeLastLanguage = curTime;
	
	int maxTextLength = livingLifePage->hetuwGetTextLengthLimit();
	char text[maxTextLength+1];
	int size1 = languageArraySize1;
	//int size2 = languageArraySize2;

	for (int i=0; i<maxTextLength; i++) {
		for (int k=0; ; k++, i++) {
			//if (k >= size2 || languageArray[teachLanguageCount][k] == 0) {
				teachLanguageCount++;
				if (teachLanguageCount >= size1) {
					teachLanguageCount = 0;
				}
				break;
			//}
			if (i >= maxTextLength) break;
			//text[i] = languageArray[teachLanguageCount][k];
		}
		if (i < maxTextLength) text[i] = ' ';
	}
	text[maxTextLength] = 0;

	sayBuffer.push_back(stringDuplicate(text));
}

void HetuwMod::logHomeLocation(HomePos* hp) {
	if (!bWriteLogs) return;

	string typeName = "";
	switch (hp->type) {
		case hpt_custom:
			typeName = "custom";
			break;
		case hpt_birth:
			typeName = "birth";
			break;
		case hpt_home:
			typeName = "homemarker";
			break;
		case hpt_bell:
			typeName = "bell";
			break;
		case hpt_apoc:
			typeName = "apoc";
			break;
		case hpt_tarr:
			typeName = "tarr";
			break;
		case hpt_map:
			typeName = "map";
			if (hp->text.length() > 0) typeName += " "+hp->text;
			break;
		case hpt_baby:
			typeName = "baby";
			break;
		case hpt_babyboy:
			typeName = "babyboy";
			break;
		case hpt_babygirl:
			typeName = "babygirl";
			break;
		case hpt_expert:
			typeName = "expert";
			break;
		case hpt_phex:
			typeName = "phex";
			if (hp->text.length() > 0) typeName += " "+hp->text;
			break;
		case hpt_rocket:
			typeName = "rocket";
			break;
		case hpt_plane:
			typeName = "plane";
			break;
		case hpt_gps:
			typeName = "gps";
			break;
		default:
			typeName = "unknowntype";
	}

	string data = "";
	data = data + typeName + hetuwLogSeperator;
	data = data + "X: " + to_string(hp->x) + hetuwLogSeperator;
	data = data + "Y: " + to_string(hp->y);
	if (hp->text.length() > 0) data = data + hetuwLogSeperator + hp->text;

	writeLineToLogs("coord", data);
}

void HetuwMod::addHomeLocation(HomePos *p) {
	if (p->text.length() > 0) {
		for (unsigned i=0; i<homePosStack.size(); i++) {
			if (homePosStack[i]->type != p->type) continue;
			if (!Phex::strEquals(homePosStack[i]->text, p->text)) continue;
			homePosStack[i]->x = p->x;
			homePosStack[i]->y = p->y;
			delete p;
			return;
		}
	}

	homePosStack.push_back(p);
	logHomeLocation(p);
}

void HetuwMod::addHomeLocation( int x, int y, homePosType type, int personID ) {
	if (personID >= 0 && type != hpt_expert) {
		for (unsigned i=0; i<homePosStack.size(); i++) {
			if (homePosStack[i]->personID == personID && homePosStack[i]->type == type) {
				homePosStack[i]->x = x;
				homePosStack[i]->y = y;
				GPS::onHomeLocationChange(type);
				return;
			}
		}
	}

	int id = -1;
	for (unsigned i=0; i<homePosStack.size(); i++) {
		if (homePosStack[i]->x == x && homePosStack[i]->y == y) {
			id = i;
			break;
		}
	}
	if (id >= 0) return; // home already exists

	HomePos *p = new HomePos();
	p->x = x;
	p->y = y;
	p->type = type;
	p->personID = personID;
	homePosStack.push_back(p);
	logHomeLocation(p);
	GPS::onHomeLocationChange(type);

	if (type == hpt_bell) Phex::onRingBell(x, y);
	if (type == hpt_apoc) Phex::onRingApoc(x, y);
}

HetuwMod::HomePos* HetuwMod::findCustomCoord(const string &name) {
	for (unsigned i=0; i<homePosStack.size(); i++) {
		if (homePosStack[i]->type == hpt_custom && homePosStack[i]->text == name) return homePosStack[i];
	}
	return NULL;
}

// Moves the coord with this name, or renames the custom coord on this tile, or adds a new one
void HetuwMod::setCustomCoord(const string &name, int x, int y) {
	HomePos *p = findCustomCoord(name);
	for (unsigned i=0; !p && i<homePosStack.size(); i++) {
		HomePos *h = homePosStack[i];
		if (h->type == hpt_custom && h->x == x && h->y == y) p = h;
	}
	if (!p) {
		p = new HomePos();
		p->type = hpt_custom;
		homePosStack.push_back(p);
	}
	p->text = name;
	p->x = x;
	p->y = y;
	logHomeLocation(p);
	GPS::onHomeLocationChange(hpt_custom);
}

void HetuwMod::setHomeLocationText(int x, int y, homePosType type, char *text) {
	for (unsigned i=0; i<homePosStack.size(); i++) {
		HomePos *home = homePosStack[i];
		if (home->type != type) continue;
		if (home->x != x) continue;
		if (home->y != y) continue;
		home->text = string(text);
		if (home->text[0] == ':' && home->text.length() > 1) {
			home->text = home->text.substr(1, home->text.length()-1);
		}
		logHomeLocation(home);
		return;
	}
	printf("hetuw Warning: Could not find coord in list with x: %d, y: %d, text: %s\n", x, y, text);
}

void HetuwMod::setMapText(char *message, int mapX, int mapY) {
	if (!message) return;
	setHomeLocationText(mapX, mapY, hpt_map, message);
}

void HetuwMod::addPersonHomeLocation(int x, int y, int personID ) {
	//printf("hetuw addPersonHomeLocation x:%i, y:%i, id:%i\n", x, y, personID);
	if (!addBabyCoordsToList) return;
	LiveObject* person = livingLifePage->getLiveObject(personID);
	if (!person) addHomeLocation(x, y, hpt_baby); // if person does not exist it is a new baby, otherwise it might come from an order

	// person is not jet defined, person will be null, would need to do this later in order to get the gender
	if (true) return;
	if (!person) return;
	//printf("hetuw person not null, age: %f\n", livingLifePage->hetuwGetAge(person));
	if (livingLifePage->hetuwGetAge(person) < 1) {
		homePosType type = getObject(person->displayID)->male ? hpt_babyboy : hpt_babygirl;
		addHomeLocation(x, y, type);
	}
}

int HetuwMod::getObjYumID(ObjectRecord *obj) {
	if (obj->yumParentID > -1) {
		//printf("hetuw obj->id: %d yumParentID: %d\n", obj->id, obj->yumParentID);
		return obj->yumParentID;
	} else {
		//printf("hetuw obj->id: %d\n", obj->id);
		return obj->id;
	}
}


// YummyLife:  ported from 2HOL's regenerateBecomeFoodMap() (transitionBank.cpp).
// Works back from each food through the recipes that produce it, instead of
// forward from every object, so tools and shared ingredients that lead to
// several foods are left out.  Used for OHOL and 2HOL alike.
// becomesFoodID[i] is the yum ID of the food object i leads to, or -1.

// YummyLife:  true when inID comes out of t unchanged, like a bow drill used on
// a coconut or a fire used to cook.  Such tools aren't on the way to becoming
// food, and neither is whatever they were made from.  Objects with several
// uses (a bowl of berries) come out as the same ID with one use fewer, so
// they still count as ingredients.
static bool isToolInTrans(TransRecord *t, int inID) {
	if (inID <= 0) return false;

	char unchanged = false;
	char noUse = false;
	if (getObjectParent(t->actor) == inID && t->newActor == t->actor) {
		unchanged = true;
		noUse = t->noUseActor;
	} else if (getObjectParent(t->target) == inID && t->newTarget == t->target) {
		unchanged = true;
		noUse = t->noUseTarget;
	}
	if (!unchanged) return false;

	ObjectRecord *o = getObject(inID, true);
	return o != NULL && (o->numUses <= 1 || noUse);
}

void HetuwMod::initBecomesFood() {
	becomesFoodID = new int[maxObjects];
	for (int i=0; i<maxObjects; i++) becomesFoodID[i] = 0;

	SimpleVector<int> *allFoods = getAllPossibleFoodIDs();

	// the foods themselves
	for (int j=0; j<allFoods->size(); j++) {
		int foodID = allFoods->getElementDirect(j);
		if (foodID < maxObjects) becomesFoodID[foodID] = foodID;
	}

	// objects a bare hand can pick food from
	SimpleVector<int> bareHandSources;
	for (int j=0; j<allFoods->size(); j++) {
		int foodID = allFoods->getElementDirect(j);
		SimpleVector<TransRecord*> *prodTrans = getAllProduces(foodID);
		if (prodTrans == NULL) continue;

		for (int i=0; i<prodTrans->size(); i++) {
			TransRecord *t = prodTrans->getElementDirect(i);
			if (t->actor != 0 || t->newActor != foodID) continue;

			int target = getObjectParent(t->target);
			if (target <= 0 || target >= maxObjects) continue;
			if (bareHandSources.getElementIndex(target) != -1) continue;
			bareHandSources.push_back(target);
			becomesFoodID[target] = foodID;
		}
	}

	// objects one step from food; ones leading to several foods are
	// common ancestors and don't count as any of them
	SimpleVector<int> commonAncestors;
	for (int j=0; j<allFoods->size(); j++) {
		int foodID = allFoods->getElementDirect(j);
		SimpleVector<TransRecord*> *prodTrans = getAllProduces(foodID);
		if (prodTrans == NULL) continue;
		int foodDepth = getObjectDepth(foodID);

		for (int i=0; i<prodTrans->size(); i++) {
			TransRecord *t = prodTrans->getElementDirect(i);

			int ingredients[2] = { getObjectParent(t->actor), getObjectParent(t->target) };

			// look through from-scratch transitions only
			char fromScratch = true;
			for (int k=0; k<2; k++) {
				if (ingredients[k] > 0 && getObjectDepth(ingredients[k]) >= foodDepth) fromScratch = false;
			}
			if (!fromScratch) continue;

			for (int k=0; k<2; k++) {
				int id = ingredients[k];
				if (id <= 0 || id >= maxObjects) continue; // not an object
				if (becomesFoodID[id] == id) continue; // object is food
				if (isToolInTrans(t, id)) continue;
				if (commonAncestors.getElementIndex(id) != -1) continue;

				if (becomesFoodID[id] == 0) {
					becomesFoodID[id] = foodID;
				} else if (becomesFoodID[id] != foodID &&
						   bareHandSources.getElementIndex(id) == -1) {
					commonAncestors.push_back(id);
					becomesFoodID[id] = 0;
				}
			}
		}
	}

	// walk back through the tech tree, up to 2 steps before each food
	SimpleVector<int> horizon;
	SimpleVector<int> depths;
	for (int i=0; i<allFoods->size(); i++) {
		horizon.push_back(allFoods->getElementDirect(i));
		depths.push_back(2);
	}

	for (int index=0; index<horizon.size(); index++) {
		int nextID = horizon.getElementDirect(index);
		int nextDepth = depths.getElementDirect(index) - 1;
		if (nextDepth < 0) continue;

		nextID = getObjectParent(nextID);
		SimpleVector<TransRecord*> *prodTrans = getAllProduces(nextID);
		if (prodTrans == NULL) continue;

		for (int i=0; i<prodTrans->size(); i++) {
			TransRecord *t = prodTrans->getElementDirect(i);

			// ignore containment transitions
			if (t->contTransFlag != 0) continue;

			// ignore raw last use transitions, the auto-generated ones cover them
			if (t->lastUseActor || t->lastUseTarget) continue;

			int actor = t->actor;
			int target = t->target;
			if (actor > 0) actor = getObjectParent(actor);
			if (target > 0) target = getObjectParent(target);

			char actorIsCommon = commonAncestors.getElementIndex(actor) != -1;
			char targetIsCommon = commonAncestors.getElementIndex(target) != -1;

			int nextToCheck = -1;

			if (actor == -1 || actor == 0) {
				// decay or bare hand transition, look at target
				nextToCheck = target;
			} else if (target == -1) {
				// set down transition (no decay/move for actor), look at actor
				if (getTrans(-1, actor) == NULL) nextToCheck = actor;
			} else if (t->newActor == nextID && t->target == t->newTarget && !actorIsCommon) {
				// target is not used in crafting, look at actor
				nextToCheck = actor;
			} else if (t->newTarget == nextID && t->actor == t->newActor && !targetIsCommon) {
				// actor is not used in crafting, look at target
				nextToCheck = target;
			} else if (actorIsCommon && !targetIsCommon) {
				nextToCheck = target;
			} else if (!actorIsCommon && targetIsCommon) {
				nextToCheck = actor;
			}

			if (nextToCheck <= 0 || nextToCheck >= maxObjects) continue;
			if (isToolInTrans(t, nextToCheck)) continue;

			if (becomesFoodID[nextToCheck] == 0) {
				becomesFoodID[nextToCheck] = becomesFoodID[nextID];
			}
			if (horizon.getElementIndex(nextToCheck) == -1) {
				horizon.push_back(nextToCheck);
				depths.push_back(nextDepth);
			}
		}
	}

	int numLeadToFood = 0;
	for (int i=0; i<maxObjects; i++) {
		int food = becomesFoodID[i];
		ObjectRecord *o = getObject(i, true);
		ObjectRecord *foodObj = food > 0 ? getObject(food, true) : NULL;

		// objects with probabilistic uses are most likely tools, e.g. a knife
		if (o == NULL || foodObj == NULL ||
			( o->useChance != 1.0 && o->useChance != 0.0 )) {
			becomesFoodID[i] = -1;
			continue;
		}

		becomesFoodID[i] = getObjYumID(foodObj);
	}

	// use and variable dummies (e.g. a half-eaten pie) follow their parent
	for (int i=0; i<maxObjects; i++) {
		int parent = getObjectParent(i);
		if (parent != i && parent > 0 && parent < maxObjects) becomesFoodID[i] = becomesFoodID[parent];
		if (becomesFoodID[i] > 0) numLeadToFood++;
	}
	printf("YummyLife: %d of %d objects lead to food\n", numLeadToFood, maxObjects);
}

bool HetuwMod::isYummy(int objID) {
	if( objID < 0 ) return false;
	int objectID = becomesFoodID[objID];
	if( objectID < 0 ) return false;

	if(currentCravingFoodID > 0 && objectID == currentCravingFoodID) return true;

	for( int i=0; i<yummyFoodChain.size(); i++ ) {
		if( objectID == yummyFoodChain.getElementDirect(i) ) return false;
	}
	return true;
}

void HetuwMod::foodIsMeh(ObjectRecord *obj) {
	if (!obj) return;
	int objID = getObjYumID(obj);
	if (!isYummy(objID)) return;
	yummyFoodChain.push_back(objID);
	YummyLife::yumEaten( objID, ourLiveObject->id );
}

// YummyLife: We want to know what our craving is (and its bonus, for the food assistant)
void HetuwMod::onCravingReport(int foodID, int bonus) {
	currentCravingFoodID = foodID;
	currentCravingBonus = bonus;
	updateCravingSearch(foodID);
}

// YummyLife: keep an auto-managed object-search entry matching the current
// craving, so craved food gets highlighted like a manual search would
void HetuwMod::updateCravingSearch(int foodID) {
	// drop the previous auto-added entry (marking it is enough; the
	// search-list draw pass frees and removes it)
	if (cravingSearchWord != NULL) {
		for (unsigned i=0; i<searchWordList.size(); i++) {
			if (searchWordList[i] == cravingSearchWord) {
				searchWordListDelete[i] = true;
				break;
			}
		}
		cravingSearchWord = NULL;
	}
	if (!bCravingAutoSearch || foodID <= 0) return;
	ObjectRecord *obj = getObject(foodID);
	if (obj == NULL || obj->description == NULL) return;

	char descr[64];
	objGetDescrWithoutHashtag(obj->description, descr, sizeof(descr));
	char upper[64];
	strToUpper(descr, upper, sizeof(upper));
	if (upper[0] == 0) return;

	cravingSearchWord = stringDuplicate(upper);
	searchWordList.push_back(cravingSearchWord);
	searchWordStartPos.push_back(new doublePair());
	searchWordEndPos.push_back(new doublePair());
	searchWordListDelete.push_back(false);
	setSearchArray();
}

// YummyLife: Edited to fit in YummyLife::yumEaten();
void HetuwMod::onJustAteFood(ObjectRecord *food) {
	if (!food) return;
	int id;
	if(food->isUseDummy) {
		id = getObjYumID(getObject(food->useDummyParent));
	} else {
		id = HetuwMod::getObjYumID(food);
	}
	yummyFoodChain.push_back( id );
	YummyLife::yumEaten( id, ourLiveObject->id );
}

void HetuwMod::livingLifeDraw() {
	fromViewToMapCoordsVec = getFromViewToMapCoordsVec();

	if (takingPhoto) return; // dont draw special mod stuff while taking a photo

 	ourLiveObject = livingLifePage->getOurLiveObject();
	if (!ourLiveObject) return;

	if (bDrawGrid) drawGrid();
	drawAge();
	if (bDrawCords) drawCords();
	if (iDrawPlayersInRangePanel > 0) drawPlayersInRangePanel();
	if (searchWordList.size() > 0) drawSearchList();
	if (bDrawDeathMessages) drawDeathMessages();
	if (bDrawHomeCords) drawHomeCords();
	if (bDrawHostileTiles) drawHostileTiles();
	if (true) drawHighlightedChatEntries(); // YummyLife: ChatLog: the function handles early exits itself
	if (searchWordList.size() > 0) drawSearchTiles();
	if (bDrawSelectedPlayerInfo && iDrawNames > 0 && !bHidePlayers) drawHighlightedPlayer();
	if (iDrawNames > 0 && bRenderGraveLeaderboards) livingLifePage->hetuwDrawGraveProfiles();
	if (bRequestGraveInfoFromPhex) Phex::flushGraveIdRequests();
	if (bDrawPhotoRec) drawPhotoRec(recTakePhoto);
	VoiceChat::draw();
	if (bDrawMap) drawMap();
	Phex::draw();
	if (bDrawInputString) {
		if (getSearchInput > 0) {
			drawSearchHelpText();
			drawSearchHistory();
		}
		if (coordInput != cim_none) drawCoordInputHelp();
		drawInputString();
	}
	if (bDrawHelp) drawHelp();

	//setDrawColor( 1.0, 0, 0, 1.0 );
	//drawRect( debugRecPos, 10, 10 );
	//setDrawColor( 0.0, 1.0, 0, 1.0 );
	//drawRect( debugRecPos2, 10, 10 );
	
	if (minitechEnabled) {
		minitech::viewWidth = HetuwMod::viewWidth;
		minitech::viewHeight = HetuwMod::viewHeight;
		minitech::guiScale = 1.25 * HetuwMod::guiScale;
		
		minitech::handwritingFont->hetuwSetScaleFactor( 16*minitech::guiScale );
		minitech::mainFont->hetuwSetScaleFactor( 16*minitech::guiScale );
		minitech::tinyHandwritingFont->hetuwSetScaleFactor( 16/2*minitech::guiScale );
		minitech::tinyMainFont->hetuwSetScaleFactor( 16/2*minitech::guiScale );
	}

	if (bDrawBiomeInfo) drawBiomeIDs();
	drawFoodAssistant();
	if (bDrawBabyFeedTimers) drawBabyFeedTimers();
	if (bDrawTempReadout) drawTempReadout();
	if (iContainerPeekMode != 0) drawContainerPeek();
	if (bDrawUsesRemaining) drawUsesRemaining();
	if (iStatueSpeechMode == 1) drawStatueSpeech();
	if (bDrawHungerWarning) drawHungerWarning();
	VoicePanel::draw();
}

void HetuwMod::drawSearchHelpText() {
	double scale = customFont->hetuwGetScaleFactor();
	customFont->hetuwSetScaleFactor(scale * guiScale);

	float lineHeight = customFont->getFontHeight();
	doublePair drawPos = lastScreenViewCenter;
	drawPos.y += viewHeight*0.37;
	drawPos = drawCustomTextWithBckgr(drawPos, helpTextSearch[0].c_str());
	drawPos = drawCustomTextWithBckgr(drawPos, helpTextSearch[1].c_str());
	drawPos.y -= lineHeight;
	drawPos = drawCustomTextWithBckgr(drawPos, helpTextSearch[2].c_str());
	drawPos = drawCustomTextWithBckgr(drawPos, helpTextSearch[3].c_str());
	drawPos.y -= lineHeight;
	drawPos = drawCustomTextWithBckgr(drawPos, helpTextSearch[4].c_str());
	drawPos = drawCustomTextWithBckgr(drawPos, helpTextSearch[5].c_str());

	customFont->hetuwSetScaleFactor(scale);
}

void HetuwMod::drawCoordInputHelp() {
	double scale = customFont->hetuwGetScaleFactor();
	customFont->hetuwSetScaleFactor(scale * guiScale);

	float lineHeight = customFont->getFontHeight();
	doublePair drawPos = lastScreenViewCenter;
	drawPos.y += viewHeight*0.2;

	if (coordStep == cis_name) {
		if (coordNameTaken) drawPos = drawCustomTextWithBckgr(drawPos, "Another coord already has that name");
		else if (coordInput == cim_rename) drawPos = drawCustomTextWithBckgr(drawPos, "Type a new name for this coord");
		else if (coordInput == cim_global) drawPos = drawCustomTextWithBckgr(drawPos, "Type a name for the new global coord");
		else drawPos = drawCustomTextWithBckgr(drawPos, "Type a name for the new coord");
	} else {
		string text = "Type the ";
		if (coordInput == cim_global) text += "global ";
		text += coordStep == cis_x ? "X" : "Y";
		text += " value of the coord";
		drawPos = drawCustomTextWithBckgr(drawPos, text.c_str());
	}
	drawPos = drawCustomTextWithBckgr(drawPos, "Confirm with ENTER, abort with ESC");

	if (coordInput == cim_here) {
		drawPos.y -= lineHeight;
		drawPos = drawCustomTextWithBckgr(drawPos, "Click a coord in the list to make it your 0,0 position");
		drawPos = drawCustomTextWithBckgr(drawPos, "SHIFT + click renames it, CTRL + click removes it");
	}

	customFont->hetuwSetScaleFactor(scale);
}

void HetuwMod::drawBiomeIDs() {
	int radius = 32;
	int startX = ourLiveObject->xd - radius;
	int endX = ourLiveObject->xd + radius;
	int startY = ourLiveObject->yd - radius;
	int endY = ourLiveObject->yd + radius;
	for (int x = startX; x < endX; x++) {
		for (int y = startY; y < endY; y++) {
			int mapI = livingLifePage->hetuwGetMapI(x, y);
			if (mapI < 0) continue; // out of range
			doublePair startPos = { (double)x, (double)y };
			startPos.x *= CELL_D;
			startPos.y *= CELL_D;
			string str = to_string(livingLifePage->mMapBiomes[mapI]);
			setDrawColor(0.0f,0.0f,0.0f,1.0f);
			livingLifePage->hetuwDrawScaledHandwritingFont( str.c_str(), startPos, guiScale );
		}
	}
}

doublePair HetuwMod::drawCustomTextWithBckgr(doublePair pos, const char* text) {
	float textWidth = customFont->measureString(text);
	float lineHeight = customFont->getFontHeight() * 1.1;
	float spaceWidth = customFont->hetuwGetSpaceWidth();
	setDrawColor( 0, 0, 0, 0.8 );
	drawRect( pos, (textWidth/2) + spaceWidth*2, lineHeight/2 );
	setDrawColor( 1, 1, 1, 1 );
	customFont->drawString( text, pos, alignCenter );
	pos.y -= lineHeight;
	return pos;
}

// YummyLife: show how many pips the held food would restore and how many
// would be wasted, right above the hunger bar (YumLife issue #45)
void HetuwMod::drawFoodAssistant() {
	if (ourLiveObject->holdingID <= 0) return;
	if (ourLiveObject->foodCapacity <= 0) return; // no FX received yet
	ObjectRecord *held = getObject( ourLiveObject->holdingID );
	if (held == NULL || held->foodValue <= 0) return;

	int space = ourLiveObject->foodCapacity - ourLiveObject->foodStore;
	if (space < 0) space = 0;
	int fill = held->foodValue < space ? held->foodValue : space;
	int wasted = held->foodValue - fill;

	bool yummy = isYummy( ourLiveObject->holdingID );
	bool craved = currentCravingFoodID > 0 &&
		becomesFoodID[ourLiveObject->holdingID] == currentCravingFoodID;

	float ts = getQolTextScale();
	char seg1[16], seg2[32], seg3[24];
	snprintf(seg1, sizeof(seg1), "+%d", fill);
	seg2[0] = '\0';
	if (wasted > 0) snprintf(seg2, sizeof(seg2), " (%d WASTED)", wasted);
	if (craved) snprintf(seg3, sizeof(seg3), " CRAVED +%d", currentCravingBonus);
	else if (yummy) snprintf(seg3, sizeof(seg3), " YUM");
	else snprintf(seg3, sizeof(seg3), " MEH");

	float w1 = livingLifePage->hetuwMeasureScaledHandwritingFont(seg1, ts);
	float w2 = seg2[0] ? livingLifePage->hetuwMeasureScaledHandwritingFont(seg2, ts) : 0;

	// anchor just past the end of the vanilla hunger-box row (up to 20 boxes
	// at center.x - 590 + i*30, see LivingLifePage.cpp)
	doublePair drawPos = lastScreenViewCenter;
	drawPos.x = lastScreenViewCenter.x - 590 + 20*30 + 15;
	// 6 lower than the box row anchor so the text sits on the same
	// horizontal line as the food pips
	drawPos.y = lastScreenViewCenter.y - 330 - panelOffsetY;

	// dark green: bright green is illegible on the panel's paper art
	if (fill > 0) setDrawColor( 0.1, 0.4, 0.1, 1 );
	else setDrawColor( 1, 0.4, 0.2, 1 );
	livingLifePage->hetuwDrawScaledHandwritingFont(seg1, drawPos, ts);
	drawPos.x += w1;
	if (seg2[0]) {
		setDrawColor( 1, 0.4, 0.2, 1 );
		livingLifePage->hetuwDrawScaledHandwritingFont(seg2, drawPos, ts);
		drawPos.x += w2;
	}
	if (craved) setDrawColor( 1, 0.3, 1, 1 );
	else if (yummy) setDrawColor( 0.1, 0.4, 0.1, 1 );
	else setDrawColor( 0.6, 0.6, 0.6, 1 );
	livingLifePage->hetuwDrawScaledHandwritingFont(seg3, drawPos, ts);
}

// YummyLife: the vanilla HUD panel art is 60 tall, measured up from the bottom
// of the view. The temp arrow is drawn at (centre.y - 319 - panelOffsetY), and
// panelOffsetY is viewHeight/2 - 360, so the arrow sits 41 units above that
// bottom edge -- inside the panel.
static const float hudPanelHeight = 60;

// YummyLife: everything we dock to the bottom strip lives INSIDE the
// vanilla 60-unit panel art, so the strip minitech anchors to starts right
// above the panel. If a future feature docks ABOVE the panel, its height
// must be added here (this function is the bottom-strip clearance registry).
float HetuwMod::getBottomHudClearance() {
	return hudPanelHeight;
}

void HetuwMod::drawTextWithBckgr( doublePair pos, const char* text ) {
	float textWidth = livingLifePage->hetuwMeasureScaledHandwritingFont( text, guiScale );
	setDrawColor( 0, 0, 0, 0.8 );
	drawRect( pos, (textWidth/2) + 6*guiScale, 14*guiScale );
	setDrawColor( 1, 1, 1, 1 );
	livingLifePage->hetuwDrawScaledHandwritingFont( text, pos, guiScale, alignCenter );
}

void HetuwMod::drawTextWithBckgr( doublePair pos, const char* text, float rgba[] ) {
	float textWidth = livingLifePage->hetuwMeasureScaledHandwritingFont( text, guiScale );
	setDrawColor( 0, 0, 0, 0.8 );
	drawRect( pos, (textWidth/2) + 6*guiScale, 14*guiScale );
	hSetDrawColor(rgba);
	livingLifePage->hetuwDrawScaledHandwritingFont( text, pos, guiScale, alignCenter );
}

void HetuwMod::drawPointFromPercent(float x, float y) {
	pointFromPercentToMapCoords(x, y);
	drawRect({x, y}, 5., 5.);
}

void HetuwMod::hDrawRecFromPercent(double rec[]) {
	double tRec[4];
	for (int i=0; i<4; i++) tRec[i] = rec[i];
	HetuwMod::recFromPercentToMapCoords(tRec);
	hDrawRect(tRec);
}

void HetuwMod::hDrawRecsFromPercent(double rec[][4], int recCount) {
	double tRec[4];
	for (int r=0; r<recCount; r++) {
		for (int i=0; i<4; i++) tRec[i] = rec[r][i];
		HetuwMod::recFromPercentToMapCoords(tRec);
		hDrawRect(tRec);
	}
}

void HetuwMod::hDrawRect( doublePair startPos, doublePair endPos ) {
	double width = endPos.x - startPos.x;
	double height = endPos.y - startPos.y;
	width /= 2;
	height /= 2;
	startPos.x += width;
	startPos.y += height;
	drawRect( startPos, width, height );
}

void HetuwMod::hDrawRect(double rec[]) {
	doublePair startPos = { rec[0], rec[1] };
	doublePair endPos = { rec[2], rec[3] };
	hDrawRect(startPos, endPos);
}

void HetuwMod::hDrawRectWidthHeight(int left, int bottom, int width, int height) {
	int widthHalf = (int)(width/2.0);
	int heightHalf = (int)(height/2.0);
	doublePair center = { (double)(left+widthHalf), (double)(bottom+heightHalf) };
	drawRect(center, widthHalf, heightHalf);
}

void HetuwMod::hDrawRect(int startX, int startY, int endX, int endY) {
	hDrawRect({(double)startX, (double)startY}, {(double)endX, (double)endY});
}

void HetuwMod::hDrawRect(int rec[]) {
	hDrawRect({(double)rec[0], (double)rec[1]}, {(double)rec[2], (double)rec[3]});
}

void HetuwMod::drawTileRect( int x, int y ) {
	doublePair startPos = { (double)x, (double)y };
	startPos.x *= CELL_D;
	startPos.y *= CELL_D;
	drawRect( startPos, CELL_D/2, CELL_D/2 );
}

void HetuwMod::drawHostileTiles() {
	float alpha = 0.2;
	float interv = stepCount % 40 / (float)40;
	if (interv > 0.5) interv = 1 - interv;
	alpha += interv;
	setDrawColor( 1, 0, 0, alpha );
	//drawTileRect( ourLiveObject->xd, ourLiveObject->yd );

	int heldObjectID = ourLiveObject->holdingID;

	int radius = 32;
	int startX = ourLiveObject->xd - radius;
	int endX = ourLiveObject->xd + radius;
	int startY = ourLiveObject->yd - radius;
	int endY = ourLiveObject->yd + radius;
	for (int x = startX; x < endX; x++) {
		for (int y = startY; y < endY; y++) {
			int objId = livingLifePage->hetuwGetObjId( x, y );
			if (objId >= 0 && objId < maxObjects) {
				if(isGroundDangerousWithHeld(heldObjectID, objId, bShowDangerTilesWhenRiding)) drawTileRect( x, y );
			}
		}
	}
}

// YummyLife: ChatLog: Draw location of highlighted chat entries on the map
void HetuwMod::drawHighlightedChatEntries() {
	YummyLife::ChatLog::Entry* hoveredEntry = YummyLife::ChatLog::getHoveredEntry();
	if (!hoveredEntry) return;
	doublePair entryPos = hoveredEntry->pos; // Position of the hovered chat entry
	setDrawColor( 1, 1, 0, 0.65 ); // Yellow color for highlighted chat entry
	drawTileRect( (int)entryPos.x, (int)entryPos.y );
}

bool HetuwMod::charArrContainsCharArr(const char* arr1, const char* arr2) {
	int i = 0, k = 0, r = 0;
	while (true) {
		while (true) {
			if (arr1[i] == 0) return false;
			if (toupper(arr1[i]) == toupper(arr2[0])) break;
			i++;
		}
		k = 0;
		r = i;
		while (true) {
			if (arr2[k] == 0) return true;
			if (arr1[i] == 0) return false;
			if (toupper(arr1[i]) != toupper(arr2[k])) break;
			i++; k++;
		}
		i = r+1;
	}
}

void HetuwMod::strToUpper(const char* src, char* dest, int maxSize) {
	int i = 0;
	for ( ; src[i] != 0; i++) {
		if (i >= maxSize-1) {
			dest[i] = 0;
			break;
		}
		dest[i] = src[i];
		dest[i] = toupper(dest[i]);
	}
	dest[i] = 0;
}

void HetuwMod::getObjSearchDescr(const char* arr, char* output, int maxSize) {
	if (searchIncludeHashText) {
		strncpy(output, arr, maxSize);
		output[maxSize-1] = '\0';
	} else objGetDescrWithoutHashtag(arr, output, maxSize);
}

void HetuwMod::objGetDescrWithoutHashtag(const char* arr, char* output, int maxSize) {
	int i=0;
	for (; arr[i] != 0; i++) {
		if (i >= maxSize-1) {
			output[i] = 0;
			break;
		}
		if (arr[i] == '#') break;
		output[i] = arr[i];
	}
	output[i] = 0;
}

void HetuwMod::drawSearchTilesLoop(bool drawText) {
	int radius = 32;
	int startX = ourLiveObject->xd - radius;
	int endX = ourLiveObject->xd + radius;
	int startY = ourLiveObject->yd - radius;
	int endY = ourLiveObject->yd + radius;

	doublePair textPos;
	bool drawRec = true;

	int descrSize = 32;
	char descr[descrSize];

	for (int x = startX; x < endX; x++) {
		for (int y = startY; y < endY; y++) {
			if (drawText) {
				textPos.x = x * CELL_D;
				textPos.y = y * CELL_D - (CELL_D/2);
			}
			drawRec = true;

			int objId = livingLifePage->hetuwGetObjId( x, y );
			if (!objId || objId <= 0 || objId >= maxObjects) continue;
			if (objIsBeingSearched[objId]) {
				if (!drawText) { drawTileRect( x, y ); continue; }
				else {
					ObjectRecord *obj = getObject(objId);
					if (obj && obj->description) {
						getObjSearchDescr(obj->description, descr, descrSize);
						livingLifePage->hetuwDrawScaledMainFont( descr, textPos, 1.2, alignCenter );
						//customFont->drawString( descr, textPos, alignCenter );
						textPos.y += 24;
					}
				}
			}

			int mapI = livingLifePage->hetuwGetMapI( x, y );
			if (mapI < 0) continue;
			if (mMapContainedStacks[mapI].size() > 0) {
				//int *stackArray = mMapContainedStacks[mapI].getElementArray();
				int size = mMapContainedStacks[mapI].size();
				for (int i=0; i < size; i++) {
					//int objId = stackArray[i];
					int objId = mMapContainedStacks[mapI].getElementDirect(i);
					if (objId <= 0 || objId >= maxObjects) continue;
					if (objIsBeingSearched[objId]) {
						if (!drawText) { 
							if (drawRec) drawTileRect( x, y );
							drawRec = false;
							break;
						} else {
							ObjectRecord *obj = getObject(objId);
							if (obj && obj->description) {
								getObjSearchDescr(obj->description, descr, descrSize);
								livingLifePage->hetuwDrawMainFont( descr, textPos, alignCenter );
								//customFont->drawString( descr, textPos, alignCenter );
								textPos.y += 24;
							}
						}
					}
				}
				//delete[] stackArray;
			}
			if (!drawText && !drawRec) continue;
			if (mMapSubContainedStacks[mapI].size() > 0) {
				//SimpleVector<int> *subStackArray = mMapSubContainedStacks[mapI].getElementArray();
				int size = mMapSubContainedStacks[mapI].size();
				for (int i=0; i < size; i++) {
					if (!drawText && !drawRec) break;
					//int *vec = subStackArray[i].getElementArray();
					//int size2 = subStackArray[i].size();
					SimpleVector<int> vec = mMapSubContainedStacks[mapI].getElementDirect(i);
					int size2 = vec.size();
					//if (!vec) continue;
					for (int k=0; k < size2; k++) {
						//int objId = vec[i];
						int objId = vec.getElementDirect(k);
						if (objId <= 0 || objId >= maxObjects) continue;
						if (objIsBeingSearched[objId]) {
							if (!drawText) {
								if (drawRec) drawTileRect( x, y );
								drawRec = false;
								break;
							} else {
								ObjectRecord *obj = getObject(objId);
								if (obj && obj->description) {
									getObjSearchDescr(obj->description, descr, descrSize);
									livingLifePage->hetuwDrawMainFont( descr, textPos, alignCenter );
									//customFont->drawString( descr, textPos, alignCenter );
									textPos.y += 24;
								}
							}
						}
					}
					//delete[] vec;
				}
				//delete[] subStackArray;
			}
		}
	}
/*
	if (!gameObjects) return;
	for(int i=0; i<gameObjects->size(); i++) {
		LiveObject *o = gameObjects->getElement( i );
		if (!o) continue;
		for(int c=0; c < o->numContained; c++ ) {
			if (objIsBeingSearched[o->containedIDs[c]]) {
				if (!drawText) drawTileRect( o->xd, o->yd );
				else {
					ObjectRecord *obj = getObject(o->containedIDs[c]);
					if (obj && obj->description) {
						livingLifePage->hetuwDrawMainFont( obj->description, textPos,  alignCenter );
						textPos.y += 24;
					}
				}
			}
			for(int s=0; s < o->subContainedIDs[c].size(); s++) {
				//o->subContainedIDs[c].getElementDirect(s);
			}
		}
	}
*/
}

void HetuwMod::drawSearchTiles() {
	float alpha = 0.0;
	float interv = (20+stepCount) % 60 / (float)60;
	if (interv > 0.5) interv = 1 - interv;
	alpha += interv;

	if (b_drawSearchTileRec) {
		setDrawColor( 0.2, colorRainbow->color[1], colorRainbow->color[2], alpha );
		drawSearchTilesLoop(false);
	}
	if (b_drawSearchText) {
		setDrawColor( colorRainbow->color[1]-0.5, colorRainbow->color[2]-0.5, 0.7, 1.3-alpha );
		drawSearchTilesLoop(true);
	}

	// YummyLife: grave name search — pulsing rect per matching tile
	setDrawColor( 0.2, colorRainbow->color[1], colorRainbow->color[2], alpha );
	int radius = 32;
	int startX = ourLiveObject->xd - radius;
	int endX   = ourLiveObject->xd + radius;
	int startY = ourLiveObject->yd - radius;
	int endY   = ourLiveObject->yd + radius;
	for( int x = startX; x < endX; x++ ) {
		for( int y = startY; y < endY; y++ ) {
			GraveInfo *grave = livingLifePage->yumGetGraveAt( x, y );
			if( !grave || !grave->relationName ) continue;
			for( unsigned k = 0; k < searchWordList.size(); k++ ) {
				if( charArrContainsCharArr( grave->relationName, searchWordList[k] ) ) {
					drawTileRect( x, y );
					break;
					}
				}
			}
		}
}

void HetuwMod::drawInputString() {
	doublePair drawPosA = lastScreenViewCenter;
	const char *sBufA = tempInputString.c_str();
	float textWidth = livingLifePage->hetuwMeasureScaledHandwritingFont( sBufA, guiScale );
	setDrawColor( 0, 0, 0, 0.8 );
	drawRect( drawPosA, (textWidth/2) + 6*guiScale, 14*guiScale );
	setDrawColor( 1, 1, 1, 1 );
	livingLifePage->hetuwDrawScaledHandwritingFont( sBufA, drawPosA, guiScale, alignCenter );
}

void HetuwMod::createCordsDrawStr() {
	float biggestTextWidth = 0;
	char sBufA[64];
	int homeCount = 0;
	int bellCount = 0;
	int apocCount = 0;
	int tarrCount = 0;
	int mapCount = 0;
	int babyCount = 0;
	int expertCount = 0;
	int phexCount = 0;
	int rocketCount = 0;
	int flightCount = 0;

	// TODO: Factor out all the generic coord types

	for (unsigned i=0; i<homePosStack.size(); i++) {
		double dx = double(homePosStack[i]->x) - ourLiveObject->currentPos.x;
		double dy = double(homePosStack[i]->y) - ourLiveObject->currentPos.y;
		std::stringstream ss;
		if ((fabs(dx) >= 0.1 || fabs(dy) >= 0.1) && ourLastSpeed > 1e-3) {
			double dir = atan2(dy, dx);
			double diff = dir - ourLastDirection;
			diff = fabs(fmod(diff + 3*M_PI, 2*M_PI) - M_PI);
			if (diff < M_PI/2) {
				double dist = sqrt(dx*dx + dy*dy);
				double time = round(dist / ourLastSpeed);
				if (time >= 1 && time <= 24*60*60) {
					int count = int(time);
					char unit = 'S';
					if (count >= 60*60) {
						unit = 'H';
						count = round(double(count)/60.0/60.0);
					} else if (count >= 60) {
						unit = 'M';
						count = round(double(count)/60.0);
					}

					char lbracket = ' ';
					char rbracket = ' ';
					if (diff < M_PI/8) {
						lbracket = '[';
						rbracket = ']';
					} else if (diff < M_PI/4) {
						lbracket = '(';
						rbracket = ')';
					}
					ss << "  " << lbracket << count << unit << rbracket;
				}
			}
		}
		std::string eta = ss.str();


		switch (homePosStack[i]->type) {
			case hpt_custom:
				snprintf( sBufA, sizeof(sBufA), "%.*s %d %d%s", (int)maxCoordNameLength, homePosStack[i]->text.c_str(), homePosStack[i]->x+cordOffset.x, homePosStack[i]->y+cordOffset.y, eta.c_str() );
				break;
			case hpt_birth:
				snprintf( sBufA, sizeof(sBufA), "BIRTH %d %d%s", homePosStack[i]->x+cordOffset.x, homePosStack[i]->y+cordOffset.y, eta.c_str() );
				break;
			case hpt_home:
				snprintf( sBufA, sizeof(sBufA), "HOME %c %d %d%s", (char)(homeCount+65), homePosStack[i]->x+cordOffset.x, homePosStack[i]->y+cordOffset.y, eta.c_str() );
				homeCount++;
				break;
			case hpt_bell:
				snprintf( sBufA, sizeof(sBufA), "BELL %c %d %d%s", (char)(bellCount+65), homePosStack[i]->x+cordOffset.x, homePosStack[i]->y+cordOffset.y, eta.c_str() );
				bellCount++;
				break;
			case hpt_apoc:
				snprintf( sBufA, sizeof(sBufA), "APOC %c %d %d%s", (char)(apocCount+65), homePosStack[i]->x+cordOffset.x, homePosStack[i]->y+cordOffset.y, eta.c_str() );
				apocCount++;
				break;
			case hpt_tarr:
				// if (tarrCount > 0) break; // make sure it doesnt add more than 1 tarr monument to the list - saftey feature because of bug - idk what causes the bug
				snprintf( sBufA, sizeof(sBufA), "TARR %c %d %d%s", (char)(tarrCount+65), homePosStack[i]->x+cordOffset.x, homePosStack[i]->y+cordOffset.y, eta.c_str() );
				tarrCount++;
				break;
			case hpt_map: {
				string mapName = string("MAP ")+(char)(mapCount+65);
				if (homePosStack[i]->text.length() > 0) {
					if (homePosStack[i]->text.length() > 12) {
						mapName = homePosStack[i]->text.substr(0, 12);
					} else mapName = homePosStack[i]->text;
				}
				snprintf( sBufA, sizeof(sBufA), "%s %d %d%s", mapName.c_str(), homePosStack[i]->x+cordOffset.x, homePosStack[i]->y+cordOffset.y, eta.c_str() );
				mapCount++;
				break; }
			case hpt_baby:
				snprintf( sBufA, sizeof(sBufA), "BABY %c %d %d%s", (char)(babyCount+65), homePosStack[i]->x+cordOffset.x, homePosStack[i]->y+cordOffset.y, eta.c_str() );
				babyCount++;
				break;
			case hpt_babyboy:
				snprintf( sBufA, sizeof(sBufA), "BABY BOY %c %d %d%s", (char)(babyCount+65), homePosStack[i]->x+cordOffset.x, homePosStack[i]->y+cordOffset.y, eta.c_str() );
				babyCount++;
				break;
			case hpt_babygirl:
				snprintf( sBufA, sizeof(sBufA), "BABY GIRL %c %d %d%s", (char)(babyCount+65), homePosStack[i]->x+cordOffset.x, homePosStack[i]->y+cordOffset.y, eta.c_str() );
				babyCount++;
				break;
			case hpt_expert:
				snprintf( sBufA, sizeof(sBufA), "EXPERT %c %d %d%s", (char)(expertCount+65), homePosStack[i]->x+cordOffset.x, homePosStack[i]->y+cordOffset.y, eta.c_str() );
				expertCount++;
				break;
			case hpt_phex: {
				string str = string("PHEX ")+(char)(phexCount+65);
				if (homePosStack[i]->text.length() > 0) {
					if (homePosStack[i]->text.length() > 12) {
						str = homePosStack[i]->text.substr(0, 12);
					} else str = homePosStack[i]->text;
				}
				snprintf( sBufA, sizeof(sBufA), "%s %d %d%s", str.c_str(), homePosStack[i]->x+cordOffset.x, homePosStack[i]->y+cordOffset.y, eta.c_str() );
				phexCount++;
				break; }
			case hpt_rocket:
				snprintf( sBufA, sizeof(sBufA), "ROCKET %c %d %d%s", (char)(rocketCount+65), homePosStack[i]->x+cordOffset.x, homePosStack[i]->y+cordOffset.y, eta.c_str() );
				rocketCount++;
				break;
			case hpt_plane:
				snprintf( sBufA, sizeof(sBufA), "PLANE %c %d %d%s", (char)(flightCount+65), homePosStack[i]->x+cordOffset.x, homePosStack[i]->y+cordOffset.y, eta.c_str() );
				flightCount++;
				break;
			case hpt_gps: {
				int absX, absY;
				bool hasGPS = GPS::getGlobalBirth(absX, absY);
				if(!hasGPS) {
					snprintf( sBufA, sizeof(sBufA), "GPS - -");
					break;
				}
				snprintf( sBufA, sizeof(sBufA), "GPS %d %d%s", absX, absY, eta.c_str() );
				break;
			}
		}
		homePosStack[i]->drawStr = string(sBufA);

		float textWidth = livingLifePage->hetuwMeasureScaledHandwritingFont( sBufA, guiScale );
		if (textWidth > biggestTextWidth) biggestTextWidth = textWidth;
	}
	longestCordsTextWidth = biggestTextWidth;
}

void HetuwMod::setDrawColorToCoordType(homePosType type) {
	switch (type) {
		case hpt_custom:
			setDrawColor( 1.0, 1.0, 1.0, 1.0 );
			break;
		case hpt_birth:
			setDrawColor( 0.63, 1.0, 0.8, 1.0 );
			break;
		case hpt_home:
			setDrawColor( 0.2, 0.8, 1.0, 1.0 );
			break;
		case hpt_bell:
			setDrawColor( 1.0, 1.0, 0.2, 1.0 );
			break;
		case hpt_apoc:
			setDrawColor( 1.0, 0.5, 0.2, 1.0 );
			break;
		case hpt_tarr:
			setDrawColor( 0.4, 1.0, 0.4, 1.0 );
			break;
		case hpt_map:
			setDrawColor( 0.7, 0.3, 1.0, 1.0 );
			break;
		case hpt_baby:
		case hpt_babyboy:
		case hpt_babygirl:
			setDrawColor( 1.0, 0.45, 0.8, 1.0 );
			break;
		case hpt_expert:
			setDrawColor( 0.6, 0.6, 0.7, 1.0 );
			break;
		case hpt_phex:
			setDrawColor( 0.5, 0.5, 0.5, 1.0 );
			break;
		case hpt_rocket:
		case hpt_plane:
			setDrawColor( 1.0, 0.8, 0.2, 1.0 );
		case hpt_gps:
			setDrawColor( 1.0, 0.5, 0.0, 1.0 );
			break;
	}
}

void HetuwMod::drawHomeCords() {
	if (homePosStack.size() <= 0) return;

	int mouseX, mouseY;
	livingLifePage->hetuwGetMouseXY( mouseX, mouseY );

	createCordsDrawStr();

	doublePair drawPosA = lastScreenViewCenter;
	drawPosA.x -= HetuwMod::viewWidth/2 - (20*guiScale);
	drawPosA.y += HetuwMod::viewHeight/2 - (40*guiScale);
	drawPosA.y -= (40*guiScale);

	float recWidth = longestCordsTextWidth/2;
	float recHeight = homePosStack.size()*24*guiScale/2-12*guiScale;
	doublePair drawPosB = drawPosA;
	drawPosB.x += recWidth;
	drawPosB.y -= recHeight;
	setDrawColor( 0, 0, 0, 0.8 );
	drawRect( drawPosB, recWidth + 6*guiScale, recHeight + 14*guiScale );

	for (unsigned i=0; i<homePosStack.size(); i++) {
		if (homePosStack[i]->hasCustomColor) hSetDrawColor(homePosStack[i]->rgba);
		else setDrawColorToCoordType(homePosStack[i]->type);

		livingLifePage->hetuwDrawScaledHandwritingFont( homePosStack[i]->drawStr.c_str(), drawPosA, guiScale );

		homePosStack[i]->drawStartPos.x = drawPosB.x-recWidth-6*guiScale;
		homePosStack[i]->drawEndPos.x = drawPosB.x+recWidth+6*guiScale;
		homePosStack[i]->drawEndPos.y = drawPosA.y+14*guiScale;
		homePosStack[i]->drawStartPos.y = drawPosA.y-14*guiScale;
		drawPosA.y -= 24*guiScale;
		if (mouseX >= homePosStack[i]->drawStartPos.x && mouseX <= homePosStack[i]->drawEndPos.x) {
			if (mouseY >= homePosStack[i]->drawStartPos.y && mouseY <= homePosStack[i]->drawEndPos.y) {
				setDrawColor( 1, 1, 1, 0.4 );
				hDrawRect( homePosStack[i]->drawStartPos, homePosStack[i]->drawEndPos );
			}
		}
	}

	if(bDrawGPSStatus) {
		std::string status = GPS::getStatusString();
		drawPosA.y -= 12*guiScale;
		setDrawColor( 0.1, 0.1, 0.7, 1 );
		livingLifePage->hetuwDrawScaledHandwritingFont( status.c_str(), drawPosA, guiScale );
	}

}

bool HetuwMod::isRelated( LiveObject* player ) {
	if (!player->relationName) return false;
	return true;
}

void HetuwMod::getRelationNameColor( const char* name, float* color ) {
	if ( !name ) {
		color[0] = 1.0f; color[1] = 1.0f; color[2] = 1.0f; 
	} else if (strstr(name, "IDENTICAL TWIN")) {
		color[0] = 1.0f; color[1] = 0.4f; color[2] = 0.4f;
	} else if ( strstr( name, "MOTHER" )) {
		if ( strstr( name, "GRANDMOTHER" )) {
			color[0] = 0.0f; color[1] = 0.7f; color[2] = 0.0f; 
		} else { // MOTHER
			color[0] = 0.0f; color[1] = 1.0f; color[2] = 0.0f; 
		}
	} else if ( strstr( name, "BROTHER" ) || strstr( name, "SISTER" )) {
		color[0] = 0.3f; color[1] = 1.0f; color[2] = 1.0f; 
	} else if ( strstr( name, "SON" ) || strstr( name, "DAUGHTER" )) {
		if( strstr( name, "GRAND" )) {
			color[0] = 0.4f; color[1] = 1.0f; color[2] = 0.0f; 
		} else { // DIRECT SON / DAUGTHER
			color[0] = 0.6f; color[1] = 1.0f; color[2] = 0.2f; 
		}
	} else if ( strstr( name, "UNCLE" ) || strstr( name, "AUNT" )) {
		if ( strstr( name, "GREAT" )) {
			color[0] = 0.2f; color[1] = 0.7f; color[2] = 0.5f; 
		} else { // DIRECT UNCLE / AUNT
			color[0] = 0.2f; color[1] = 0.7f; color[2] = 0.5f; 
		}
	} else if ( strstr( name, "NIECE" ) || strstr( name, "NEPHEW" )) {
		if ( strstr( name, "GREAT" )) {
			color[0] = 0.1f; color[1] = 0.7f; color[2] = 0.8f; 
		} else { // DIRECT NIECE / NEPHEW
			color[0] = 0.1f; color[1] = 0.7f; color[2] = 1.0f; 
		}
	} else if ( strstr( name, "COUSIN" )) {
		if ( strstr( name, "FIRST" )) {
			color[0] = 0.3f; color[1] = 0.6f; color[2] = 1.0f; 
		} else if ( strstr( name, "SECOND" )) {
			color[0] = 0.4f; color[1] = 0.5f; color[2] = 1.0f; 
		} else {
			color[0] = 0.6f; color[1] = 0.4f; color[2] = 1.0f; 
		}
	} else {
		color[0] = 0.6f; color[1] = 0.4f; color[2] = 1.0f; 
	}
}

bool HetuwMod::itsTimeToDrawPhexName() {
	return stepCount%200 < 130;
}

// YummyLife: Draw a Phex Leaderboard name of an id at a position
// Returns True if it drew something
bool HetuwMod::drawPhexLeaderboardName(doublePair pos, int lifeId, float scale, std::string missingText){
	setDrawColor( 0.0, 0.0, 0.0, 0.8 );
	auto it = Phex::lifeIdToProfiles.find(lifeId);
	if (it != Phex::lifeIdToProfiles.end()) {
		const Phex::LifeProfile& profile = it->second;
		// Profile exists
		std::string displayName = profile.getDisplayName();
		std::replace(displayName.begin(), displayName.end(), '_', ' '); // Replace underscores with spaces
		// This needs to be on when drawing with handwritten font
		std::transform(displayName.begin(), displayName.end(), displayName.begin(), ::toupper);

		char profile_name[48];
		strncpy(profile_name, displayName.c_str(), sizeof(profile_name) - 1);
		profile_name[sizeof(profile_name) - 1] = '\0'; // Ensure null-termination

		float textWidth = livingLifePage->hetuwMeasureScaledHandwritingFont( profile_name, scale );
		const float* color = profile.getTagColor();

		drawRect(pos, textWidth / 2 + 6*scale, 16*scale);
		setDrawColor(color[0], color[1], color[2], color[3]);
		livingLifePage->hetuwDrawScaledHandwritingFont( profile_name, pos, scale, alignCenter );

		return true;
	}

	if(!missingText.empty()) {
		float textWidth = livingLifePage->hetuwMeasureScaledHandwritingFont( missingText.c_str(), scale );
		drawRect(pos, textWidth / 2 + 6*scale, 16*scale);
		setDrawColor(0.5, 0.5, 0.5, 1);
		livingLifePage->hetuwDrawScaledHandwritingFont( missingText.c_str(), pos, scale, alignCenter );
	}

	return false;
}

void HetuwMod::drawPlayerNames( LiveObject* player ) {
	if ( bHidePlayers ) return;
	if ( !player->name ) return;
	if ( player->hide || player->outOfRange ) return;
	if ( !player->allSpritesLoaded ) return;

	bool playerIsSelected = selectedPlayerID == player->id;
	if (bDrawSelectedPlayerInfo && playerIsSelected) {
		playerIsSelected = (game_getCurrentTime() - timeLastPlayerHover < 4);
		if (playerIsSelected) return;
	}

	playerNamePos.x = player->currentPos.x * CELL_D;
	playerNamePos.y = player->currentPos.y * CELL_D;
	playerNamePos.y += 34;

	getRelationNameColor( player->relationName, playerNameColor );

	setDrawColor( 0.0, 0.0, 0.0, 0.8 );
	// Draw Phex name
	// draw if we want to always draw it, or it's time to draw it and we want it to flash (always skip if no phex name is avaliable)
	if (( iDrawPhexNames == 2 || (iDrawPhexNames == 1 && itsTimeToDrawPhexName())) &&
		Phex::playerIdToHash.find(player->id) != Phex::playerIdToHash.end()) {
		std::string* name = Phex::getUserDisplayName(Phex::playerIdToHash[player->id]);
		float textWidth = customFont->measureString( name->c_str() );
		drawRect( playerNamePos, textWidth/2 + 6, 16 );
		setDrawColor( playerNameColor[0], playerNameColor[1], playerNameColor[2], 1 );
		customFont->drawString( name->c_str(), playerNamePos, alignCenter );
	// Draw full name
	} else if ( iDrawNames == 2 ) {
		float textWidth = livingLifePage->hetuwMeasureStringHandwritingFont( player->name );
		drawRect( playerNamePos, textWidth/2 + 6, 16 );
		setDrawColor( playerNameColor[0], playerNameColor[1], playerNameColor[2], 1 );
		livingLifePage->hetuwDrawWithHandwritingFont( player->name, playerNamePos, alignCenter );
	// Draw first name only
	} else if ( iDrawNames == 1 ) {
		char playerName[48];
		removeLastName( playerName, player->name );
		float textWidth = livingLifePage->hetuwMeasureStringHandwritingFont( playerName );
		drawRect( playerNamePos, textWidth/2 + 6, 16 );
		setDrawColor( playerNameColor[0], playerNameColor[1], playerNameColor[2], 1 );
		livingLifePage->hetuwDrawWithHandwritingFont( playerName, playerNamePos, alignCenter );
	}

	// YummyLife: Draw Phex Profile data on players it's available for
	playerNamePos.y -= 24;
	if (bRequestLifeProfiles && bDrawLeaderboardNames) {
		drawPhexLeaderboardName(playerNamePos, player->id, 0.6);
	}
}

void HetuwMod::drawHighlightedPlayer() {
	if (game_getCurrentTime() - timeLastPlayerHover >= 4) return;

	LiveObject *player = livingLifePage->getLiveObject(selectedPlayerID);
	if (!player) return;
	if ( player == ourLiveObject ) return;

	playerNamePos.x = player->currentPos.x * CELL_D;
	playerNamePos.y = player->currentPos.y * CELL_D;
	playerNamePos.y += 34;

	getRelationNameColor( player->relationName, playerNameColor );

	float textWidth;
	if (player->curseName && strlen(player->curseName) > 1) {
		playerNamePos.y += 32*guiScale;
		textWidth = livingLifePage->hetuwMeasureScaledHandwritingFont( player->curseName, guiScale );
		setDrawColor( 0.0, 0.0, 0.0, 0.8 );
		drawRect( playerNamePos, textWidth/2 + 6*guiScale, 16*guiScale );
		setDrawColor( playerNameColor[0], playerNameColor[1], playerNameColor[2], 1 );
		livingLifePage->hetuwDrawScaledHandwritingFont( player->curseName, playerNamePos, guiScale, alignCenter );
		playerNamePos.y -= 32*guiScale;
	}
	if (itsTimeToDrawPhexName() &&
		Phex::playerIdToHash.find(player->id) != Phex::playerIdToHash.end()) {

		double scale = customFont->hetuwGetScaleFactor();
		customFont->hetuwSetScaleFactor(scale * guiScale);
		std::string* name = Phex::getUserDisplayName(Phex::playerIdToHash[player->id]);
		textWidth = customFont->measureString( name->c_str() );
		setDrawColor( 0.0, 0.0, 0.0, 0.8 );
		drawRect( playerNamePos, textWidth/2 + 6*guiScale, 16*guiScale );
		setDrawColor( playerNameColor[0], playerNameColor[1], playerNameColor[2], 1 );
		customFont->drawString( name->c_str(), playerNamePos, alignCenter );
		customFont->hetuwSetScaleFactor(scale);
		playerNamePos.y -= 32*guiScale;
	} else if (player->name && strlen(player->name) > 1) {
		textWidth = livingLifePage->hetuwMeasureScaledHandwritingFont( player->name, guiScale );
		setDrawColor( 0.0, 0.0, 0.0, 0.8 );
		drawRect( playerNamePos, textWidth/2 + 6*guiScale, 16*guiScale );
		setDrawColor( playerNameColor[0], playerNameColor[1], playerNameColor[2], 1 );
		livingLifePage->hetuwDrawScaledHandwritingFont( player->name, playerNamePos, guiScale, alignCenter );
		playerNamePos.y -= 32*guiScale;
	}

	if(bRequestLifeProfiles){
		bool drewProfileName = drawPhexLeaderboardName(playerNamePos, player->id, guiScale);
		if(drewProfileName) playerNamePos.y -= 32*guiScale; // Only move down if we drew the name
	}

	char str[16]; char age[8];
	livingLifePage->hetuwGetStringAge( age, player );
	char gender = getObject(player->displayID)->male ? 'M' : 'F';
	snprintf(str, sizeof(str), "%c %s", gender, age);
	setDrawColor( 0.0, 0.0, 0.0, 0.8 );
	textWidth = livingLifePage->hetuwMeasureScaledHandwritingFont( str, guiScale );
	drawRect( playerNamePos, textWidth/2 + 6*guiScale, 16*guiScale );
	setDrawColor( playerNameColor[0], playerNameColor[1], playerNameColor[2], 1 );
	livingLifePage->hetuwDrawScaledHandwritingFont( str, playerNamePos, guiScale, alignCenter );
}

void HetuwMod::useTileRelativeToMe( int x, int y ) {
	x += ourLiveObject->xd;
	y += ourLiveObject->yd;
	x = livingLifePage->sendX(x);
	y = livingLifePage->sendY(y);
	char msg[32];
	snprintf( msg, sizeof(msg), "USE %d %d#", x, y);
	livingLifePage->hetuwSetNextActionMessage( msg, x, y );
}

void HetuwMod::dropTileRelativeToMe( int x, int y ) {
	x += ourLiveObject->xd;
	y += ourLiveObject->yd;
	x = livingLifePage->sendX(x);
	y = livingLifePage->sendY(y);
	char msg[32];
	snprintf( msg, sizeof(msg), "DROP %d %d -1#", x, y);
	livingLifePage->hetuwSetNextActionMessage( msg, x, y );
}

void HetuwMod::remvTileRelativeToMe( int x, int y ) {
	x += ourLiveObject->xd;
	y += ourLiveObject->yd;
	x = livingLifePage->sendX(x);
	y = livingLifePage->sendY(y);
	char msg[32];
	snprintf( msg, sizeof(msg), "REMV %d %d -1#", x, y);
	livingLifePage->hetuwSetNextActionMessage( msg, x, y );
}

bool HetuwMod::objIdReverseAction( int objId ) {
	if (objId <= 0) return false;

	bool r = false;
	if ( ourLiveObject->holdingID <= 0 ) {
		switch (objId) {
			case 253: // full berry clay bowl
			case 225: // wheat bundle
				return true;
				break;
		}
		if ( getObject(objId) ) {
			char* descr	= getObject(objId)->description;
			if ( strstr(descr, "Bowl of") != NULL ) {
				return true;
			}
		}
	}
	return r;
}

void HetuwMod::actionAlphaRelativeToMe( int x, int y ) {
	x += ourLiveObject->xd;
	y += ourLiveObject->yd;

	int objId = livingLifePage->hetuwGetObjId( x, y);
	bool use = false;

	if (objId > 0) use = true;
	else use = false;

	if( ourLiveObject->holdingID > 0 ) {
		ObjectRecord *held = getObject( ourLiveObject->holdingID );

		if( held->foodValue == 0 ) {
			TransRecord *r = getTrans( ourLiveObject->holdingID, -1 );
			if( r != NULL && r->newTarget != 0 ) { // a use-on-ground transition exists!
                use = true;	// override the drop action
			}
		}
	}

	bool remove = false;
	if (objIdReverseAction(objId)) remove = true;
	
	if ( ourLiveObject->holdingID < 0 ) { // holding babay
		remove = false;
		use = false;
	}
	//printf("hetuw alphaActionObjId: %d\n", objId);

	x = livingLifePage->sendX(x);
	y = livingLifePage->sendY(y);
	char msg[32];
	if (remove) snprintf( msg, sizeof(msg), "REMV %d %d -1#", x, y);
	else if (use) snprintf( msg, sizeof(msg), "USE %d %d#", x, y);
	else snprintf( msg, sizeof(msg), "DROP %d %d -1#", x, y);
	livingLifePage->hetuwSetNextActionMessage( msg, x, y );
}

void HetuwMod::actionBetaRelativeToMe( int x, int y ) {
	x += ourLiveObject->xd;
	y += ourLiveObject->yd;

	bool remove = false;
	if (ourLiveObject->holdingID <= 0) {
		remove = true;
	}
	bool use = false;
	int objId = livingLifePage->hetuwGetObjId( x, y );
	if (objId > 0) {
		ObjectRecord* obj = getObject(objId);
		if (obj->numSlots == 0 && obj->blocksWalking) {
			TransRecord *r = getTrans( ourLiveObject->holdingID, objId );
			if ( r != NULL && r->newTarget != 0 ) {
				use = true;
			}
		}
	}

	if ( objIdReverseAction( objId ) ) use = true;

	if ( ourLiveObject->holdingID < 0 ) { // holding babay
		remove = false;
		use = false;
	}

	x = livingLifePage->sendX(x);
	y = livingLifePage->sendY(y);
	char msg[32];
	if (use) snprintf( msg, sizeof(msg), "USE %d %d#", x, y);
	else if (remove) snprintf( msg, sizeof(msg), "REMV %d %d -1#", x, y);
	else snprintf( msg, sizeof(msg), "DROP %d %d -1#", x, y);
	livingLifePage->hetuwSetNextActionMessage( msg, x, y );
}

void HetuwMod::actionGammaRelativeToMe( int x, int y ) {
	x += ourLiveObject->xd;
	y += ourLiveObject->yd;

	x = livingLifePage->sendX(x);
	y = livingLifePage->sendY(y);
	char msg[32];
	// YummyLife:  THOL doesn't know SWAP, DROP does the same there
	if( tholCompat ) snprintf( msg, sizeof(msg), "DROP %d %d -1#", x, y);
	else snprintf( msg, sizeof(msg), "SWAP %d %d#", x, y);
	livingLifePage->hetuwSetNextActionMessage( msg, x, y );
}

void HetuwMod::setOurSendPosXY(int &x, int &y) {
	x = round( ourLiveObject->xd );
	y = round( ourLiveObject->yd );
	x = livingLifePage->sendX(x);
	y = livingLifePage->sendY(y);
}

// YummyLife: Update function to allow specific index

void HetuwMod::useBackpack(bool replace, int index) {
	int clothingSlot = 5; // backpack clothing slot

	int x, y;
	setOurSendPosXY(x, y);

	char msg[32] = "";

	if ( ourLiveObject->holdingID > 0 ) {
		if (replace) {
			snprintf( msg, sizeof(msg), "DROP %d %d %d#", x, y, clothingSlot );
		} else {
			/* If this SELF message is sent without an item in hand (from the
			 * server's perspective!) the bp is taken into hand. */
			if (!pendingDropAcknowledgement) {
				snprintf( msg, sizeof(msg), "SELF %d %d %d#", x, y, clothingSlot );
			}
		}
	} else {
		snprintf( msg, sizeof(msg), "SREMV %d %d %d %d#", x, y, clothingSlot, index );
	}

	if (msg[0] != 0) {
		livingLifePage->hetuwSetNextActionMessage( msg, x, y );
	}
}

void HetuwMod::useApronPocket() {
	usePocket(1);
}

void HetuwMod::usePantsPocket() {
	usePocket(4);
}

void HetuwMod::usePocket(int clothingID) {
	int x, y;
	setOurSendPosXY(x, y);

	char msg[32];
	if( ourLiveObject->holdingID > 0 ) {
		snprintf( msg, sizeof(msg), "DROP %d %d %d#", x, y, clothingID );
		livingLifePage->hetuwSetNextActionMessage( msg, x, y );
	} else {
		snprintf( msg, sizeof(msg), "SREMV %d %d %d %d#", x, y, clothingID, -1 );
		livingLifePage->hetuwSetNextActionMessage( msg, x, y );
	}
}

void HetuwMod::useOnSelf() {
	int x, y;
	setOurSendPosXY(x, y);

	if( ourLiveObject->holdingID <= 0 ) return;

	char msg[32];
	snprintf( msg, sizeof(msg), "SELF %d %d %d#", x, y, -1 );
	livingLifePage->hetuwSetNextActionMessage( msg, x, y );

	if( getObject( ourLiveObject->holdingID )->foodValue > 0)
		livingLifePage->hetuwSetNextActionEating(true);
}

void HetuwMod::pickUpBaby( int x, int y ) {
	char msg[32];
	snprintf( msg, sizeof(msg), "BABY %d %d#", x, y );
	livingLifePage->hetuwSetNextActionMessage( msg, x, y );
}

bool HetuwMod::playerIsInCloseRange( LiveObject* o ) {
	if ( o->outOfRange ) return false;

	if ( o->xd != ourLiveObject->xd && o->yd != ourLiveObject->yd ) return false; 
	int posDiff = 0;
	if ( o->xd == ourLiveObject->xd) posDiff = o->yd - ourLiveObject->yd;
	else if ( o->yd == ourLiveObject->yd) posDiff = o->xd - ourLiveObject->xd;
	if (posDiff > 1 || posDiff < -1) return false;
	return true;
}

void HetuwMod::pickUpBabyInRange() {
	if ( livingLifePage->hetuwGetAge( ourLiveObject ) < 13 ) return;

	if ( ourLiveObject->holdingID != 0 ) {
		dropTileRelativeToMe( 0, 0 );
		return;
	}

	// find new baby to pick up - prefer babies further away
	int babyFound = false;
	int babyX = 0;
	int babyY = 0;
	for(int i=0; i<gameObjects->size(); i++) {
		LiveObject *o = gameObjects->getElement( i );
			
		if ( livingLifePage->hetuwGetAge( o ) > 5 ) continue;

		if ( o->xd != ourLiveObject->xd && o->yd != ourLiveObject->yd ) continue; 
		if ( !babyFound ) {
			if ( o->xd == ourLiveObject->xd && o->yd == ourLiveObject->yd ) {
				babyFound = true;
				babyX = o->xd;
				babyY = o->yd;
				continue;
			}
		}
		int posDiff = 0;
		if ( o->xd == ourLiveObject->xd) posDiff = o->yd - ourLiveObject->yd;
		else if ( o->yd == ourLiveObject->yd) posDiff = o->xd - ourLiveObject->xd;
		if (posDiff > 1 || posDiff < -1) continue;

		pickUpBaby( o->xd, o->yd );
		return;
	}
	if ( !babyFound ) return;
	pickUpBaby( babyX, babyY );
}

void HetuwMod::takeOffBackpack() {
	char message[32];
	snprintf(message, sizeof(message), "SELF %i %i 5#", ourLiveObject->xd, ourLiveObject->yd);
	livingLifePage->sendToServerSocket( message );
}

void HetuwMod::setEmote(int id) {
	lastEmoteTime = time(NULL);
	currentEmote = id;
}

void HetuwMod::sendEmote(string emoteName) {
	sendEmote(getEmotionIndex(emoteName.c_str()));
}

void HetuwMod::sendEmote(int emoteId) {
	if (emoteId == -1) return;
	string message = "EMOT 0 0 "+to_string(emoteId)+"#";
	char* cstr = stringDuplicate(message.c_str());
	livingLifePage->sendToServerSocket(cstr);
	delete[] cstr;
}

void HetuwMod::causeDisconnect() {
	char message[64];
	snprintf( message, sizeof(message), "EMOT 0 0 \\][###");
	livingLifePage->sendToServerSocket( message );
}

bool HetuwMod::isCharKey(unsigned char c, unsigned char key) {
	char tKey = key;
	return (c == key || c == toupper(tKey));
}

bool HetuwMod::addToTempInputString( unsigned char c, bool onlyNumbers, int minStrLen ) {
	if (c == 8) { // EREASE
		if (tempInputString.length() <= (unsigned)minStrLen) return true;
		tempInputString = tempInputString.substr(0, tempInputString.length()-1);
		return true;
	}
	if (onlyNumbers) {
		if ((c < '0' || c > '9') && c != '-')
			return false;
	}
	tempInputString += c;
	return true;
}

void HetuwMod::openCoordInput(coordInputMode mode, HomePos *toRename) {
	closeSearchInput();
	coordInput = mode;
	coordStep = cis_name;
	coordNameTaken = false;
	coordToRename = toRename;
	tempCordX = lround(ourLiveObject->currentPos.x);
	tempCordY = lround(ourLiveObject->currentPos.y);
	tempInputString = "NAME: ";
	if (toRename) tempInputString += toRename->text;
	bDrawInputString = true;
}

void HetuwMod::closeCoordInput() {
	if (coordInput == cim_none) return;
	coordInput = cim_none;
	coordToRename = NULL;
	bDrawInputString = false;
}

void HetuwMod::coordInputKeyDown(unsigned char c) {
	if (c == 13) { // ENTER
		coordInputEnter();
		return;
	}
	if (coordStep != cis_name) {
		addToTempInputString( c, true, 3 );
		return;
	}
	const unsigned prefixLength = 6; // "NAME: "
	if (c != 8) {
		c = toupper(c);
		bool allowed = (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ' || c == '-' || c == '\'';
		if (!allowed) return;
		if (tempInputString.length() >= prefixLength + maxCoordNameLength) return;
		if (c == ' ' && tempInputString.back() == ' ') return;
	}
	coordNameTaken = false;
	addToTempInputString( c, false, prefixLength );
}

void HetuwMod::coordInputEnter() {
	if (coordStep == cis_name) {
		tempCordName = tempInputString.substr(6);
		if (!tempCordName.empty() && tempCordName.back() == ' ') tempCordName.pop_back();
		if (tempCordName.empty()) {
			closeCoordInput();
		} else if (coordInput == cim_rename) {
			HomePos *other = findCustomCoord(tempCordName);
			coordNameTaken = other && other != coordToRename;
			if (!coordNameTaken) finishCoordInput();
		} else if (coordInput == cim_here) {
			finishCoordInput();
		} else {
			coordStep = cis_x;
			tempInputString = "X: ";
		}
		return;
	}

	int value;
	try {
		value = stoi( tempInputString.substr(3) );
	} catch(std::exception const & e) {
		closeCoordInput();
		return;
	}
	if (coordStep == cis_x) {
		tempCordX = value;
		coordStep = cis_y;
		tempInputString = "Y: ";
	} else {
		tempCordY = value;
		finishCoordInput();
	}
}

void HetuwMod::finishCoordInput() {
	coordInputMode mode = coordInput;
	HomePos *toRename = coordToRename;
	closeCoordInput();

	if (mode == cim_rename) {
		// it can be removed while we type
		if (std::find(homePosStack.begin(), homePosStack.end(), toRename) == homePosStack.end()) return;
		toRename->text = tempCordName;
		logHomeLocation(toRename);
		GPS::onHomeLocationChange(hpt_custom);
		return;
	}

	int x = tempCordX;
	int y = tempCordY;
	if (mode == cim_relative) {
		x -= cordOffset.x;
		y -= cordOffset.y;
	} else if (mode == cim_global) {
		int birthX, birthY;
		if (!GPS::getGlobalBirth(birthX, birthY)) {
			bool saved = GPS::saveCoordToFile(tempCordName, x, y);
			livingLifePage->publicDisplayGlobalMessage(saved ?
				"COORD SAVED.**IT SHOWS UP ONCE YOUR GPS IS KNOWN." : "COULD NOT SAVE THE COORD.");
			return;
		}
		x -= birthX;
		y -= birthY;
	}
	setCustomCoord(tempCordName, x, y);
	bDrawHomeCords = true;
}

// when return true -> end/return in keyDown function in LivingLife
bool HetuwMod::livingLifeKeyDown(unsigned char inASCII) {
	if (ourLiveObject == NULL) {
		return false;
	}

	if (sendKeyEvents) {
		char message[32];
		snprintf(message, sizeof(message), "KEY_EVENT %c#", inASCII);
		livingLifePage->sendToServerSocket( message );
	}

	// The default ` never types anything, so it keeps working with a text box open
	bool typing = livingLifePage->hetuwSayFieldIsFocused() || Phex::hasFocus || bDrawInputString;
	if (VoiceChat::isOn() && !isCommandKeyDown() && isCharKey(inASCII, charKey_VoiceTalk)
		&& (!typing || charKey_VoiceTalk == '`')) {
		VoiceChat::setTalkKey(true);
		return true;
	}

	if ((coordInput == cim_none || Phex::hasFocus) && Phex::onKeyDown(inASCII)) return true;

	if (livingLifePage->hetuwSayFieldIsFocused()) {
		return false;
	}
	// player is not trying to say something

	bool commandKey = isCommandKeyDown();
	bool controlKey = isControlKeyDown();
	bool altKey = isAltKeyDown();
	bool shiftKey = isShiftKeyDown();

	//printf("hetuw key pressed %c, value: %i, shiftKey %i, commandKey %i\n", inASCII, (int)inASCII, (int)shiftKey, (int)commandKey);

	if (!commandKey && !shiftKey && inASCII == 27) { // ESCAPE KEY
		upKeyDown = false;
		leftKeyDown = false;
		downKeyDown = false;
		rightKeyDown = false;
		bDrawHelp = false;
		bDrawMap = false;
		lastPosX = 9999;
		lastPosY = 9999;
		stopAutoRoadRunTime = time(NULL);
		activateAutoRoadRun = true;
		closeCoordInput();
		closeSearchInput();
		bxRay = false;
		bHidePlayers = false;
		bTeachLanguage = false;
		clearSayBuffer = true;
		bDrawPhotoRec = false;
	}

	if (coordInput != cim_none) {
		coordInputKeyDown( inASCII );
		return true;
	}

	if (getSearchInput > 0) {
		if (inASCII == 13) { // ENTER
			string strSearch = tempInputString.substr(8, tempInputString.length());
			closeSearchInput();
			if (strSearch.size() < 1) return true;
			addSearchWord(strSearch.c_str());
			//printf("hetuw strSearch: %s\n", strSearch.c_str());
		} else { // not enter
			addToTempInputString( toupper(inASCII), false, 8);
			// typing changes the text, so we are no longer showing a history entry
			searchHistorySelection = -1;
			searchTypedString = tempInputString.substr(8, tempInputString.length());
		}
		return true;
	}

	// for debugging
	if (false && inASCII == 'i') {
		//causeDisconnect(); if (true) return true;
		int mouseX, mouseY;
		livingLifePage->hetuwGetMouseXY( mouseX, mouseY );
		int x = round( mouseX / (float)CELL_D );
		int y = round( mouseY / (float)CELL_D );
		int objId = livingLifePage->hetuwGetObjId( x, y );
		printf("hetuw cell: %i, %i objID: %i\n", x, y, objId);
		if (objId > 0) {
			ObjectRecord *o = getObject( objId );
			if (o && o->description) {
				printf("hetuw description: %s\n", o->description);
			}
			printf("hetuw yum: %c, beingSearched: %c\n", isYummy(objId) ? '1' : '0', objIsBeingSearched[objId] ? '1' : '0');
		}
		int mapI = livingLifePage->hetuwGetMapI( x, y );
		if (mapI < 0) return true;
		if (mMapContainedStacks[mapI].size() > 0) {
			for (int i=0; i < mMapContainedStacks[mapI].size(); i++) {
				int objId = *mMapContainedStacks[mapI].getElement(i);
				if (objId <= 0) continue;
				ObjectRecord *o = getObject( objId );
				if (o && o->description) {
					printf("hetuw contains %i. %s\n", i, o->description);
				}
			}
		}
		if (mMapSubContainedStacks[mapI].size() > 0) {
			for (int i=0; i < mMapSubContainedStacks[mapI].size(); i++) {
				SimpleVector<int> *vec = mMapSubContainedStacks[mapI].getElement(i);
				for (int k=0; k < vec->size(); k++) {
					int objId = *vec->getElement(k);
					if (objId <= 0) continue;
					ObjectRecord *o = getObject( objId );
					if (o && o->description) {
						printf("hetuw sub contains %i.%i. %s\n", i, k, o->description);
					}
				}
			}
		}
		return true;
	}

	if (!commandKey && TouchControls::keyDown(inASCII)) return true;

	// emotes
	if (!commandKey && !shiftKey) {
		int jic = (int)inASCII - 48;
		if (jic >= 0 && jic <= 9) {
			if (jic > 6) jic += 2;
			currentEmote = -1;
			char message[64];
			snprintf( message, sizeof(message), "EMOT 0 0 %i#", jic);
	        livingLifePage->sendToServerSocket( message );
			return true;
		}
	}

//	if (inASCII == 'u') {
//		useTileRelativeToMe(1, 0);
//		return true;
//	}
//	if (inASCII == 't') {
//		dropTileRelativeToMe(1, 0);
//		return true;
//	}
//	if (inASCII == 'r') {
//		remvTileRelativeToMe(1, 0);
//		return true;
//	}

	// YummyLife
	if (!commandKey && isCharKey(inASCII, charKey_PrintOholCurseProfile)) {
		// These two keys 'o' overlap in v430.6, so we let drawMap take priority
		if(not (charKey_PrintOholCurseProfile == charKey_MapZoomOut && bDrawMap))
		if(bRequestLifeProfiles && phexIsEnabled) {
			if(!shiftKey) Phex::printLastOholCurseProfile();
			else Phex::printLastOholCurseProfile(true);
			return true;
		}
	}
	if (!commandKey && isCharKey(inASCII, charKey_ShowHelp)) {
		bDrawHelp = !bDrawHelp;
		return true;
	}
	if (!commandKey && isCharKey(inASCII, charKey_ShowNames)) {
		iDrawNames++;
		if (iDrawNames >= 3) iDrawNames = 0;
		return true;
	}
	if (!commandKey && isCharKey(inASCII, charKey_ShowChatLog)) {
		// Message levels go; off -> all -> 5 -> 10 -> 15
		if(!HetuwMod::bShowChatLog) HetuwMod::bShowChatLog = true;
		else {
			// Increase the filter level by 5 each time the chat log is already shown, turn off when it exceeds 15

			YummyLife::ChatLog::filterLevel += shiftKey? -5 : 5;

			if (YummyLife::ChatLog::filterLevel < 0 || YummyLife::ChatLog::filterLevel > 15) {
				YummyLife::ChatLog::filterLevel = 0;
				HetuwMod::bShowChatLog = false;
			}
		}
		if (HetuwMod::bShowChatLog) YummyLife::ChatLog::resetScroll();
		return true;
	}
	if (!commandKey && !shiftKey && isCharKey(inASCII, charKey_ShowCords)) {
		bDrawCords = !bDrawCords;
		return true;
	}
	if (!commandKey && shiftKey && isCharKey(inASCII, charKey_ShowCords)) {
		cordOffset.x = -ourLiveObject->xd;
		cordOffset.y = -ourLiveObject->yd;
		return true;
	}
	if (!commandKey && isCharKey(inASCII, charKey_ShowDeathMessages)) {
		bDrawDeathMessages = !bDrawDeathMessages;
		return true;
	}
	if (!commandKey && isCharKey(inASCII, charKey_ShowHomeCords)) {
		bDrawHomeCords = !bDrawHomeCords;
		return true;
	}
	if (!commandKey && isCharKey(inASCII, charKey_ShowPlayersInRange)) {
		iDrawPlayersInRangePanel++;
		iDrawPlayersInRangePanel %= 3;
		familiesInRange.clear();
		return true;
	}
	if (!commandKey && !shiftKey && isCharKey(inASCII, charKey_CreateHome)) {
		openCoordInput( cim_here );
		return true;
	}
	if (!commandKey && shiftKey && isCharKey(inASCII, charKey_CreateHome)) {
		openCoordInput( cim_relative );
		return true;
	}
	if (controlKey && shiftKey && inASCII+64 == toupper(charKey_CreateHome)) {
		openCoordInput( cim_global );
		return true;
	}
	if (!commandKey && !shiftKey && isCharKey(inASCII, charKey_Search)) {
		tempInputString = "SEARCH: ";
		getSearchInput = 1;
		bDrawInputString = true;
		searchHistorySelection = -1;
		searchTypedString = "";
		searchHistoryDrawPos.clear(); // filled in by the next draw
		return true;
	}
	if (!commandKey && shiftKey && isCharKey(inASCII, charKey_Search)) {
		if (searchWordList.size() > 0) searchWordListDelete[searchWordList.size()-1] = true;
		return true;
	}
	if (!commandKey && isCharKey(inASCII, charKey_FixCamera)) {
		if (!bHoldDownTo_FixCamera) livingLifePage->hetuwToggleFixCamera();
		else if (!cameraIsFixed) livingLifePage->hetuwToggleFixCamera();
		return true;
	}
	if (!commandKey && isCharKey(inASCII, charKey_CameraPan)) {
		startCameraPan();
		return true;
	}
	if (!bDrawMap && !commandKey && isCharKey(inASCII, charKey_ShowHostileTiles)) {
		bDrawHostileTiles = !bDrawHostileTiles;
		return true;
	}
	if (!commandKey && isCharKey(inASCII, charKey_xRay)) {
		if (bHoldDownTo_XRay) bxRay = true;
		else bxRay = !bxRay;
		return true; 
	}
	if (!commandKey && isCharKey(inASCII, charKey_TeachLanguage)) {
		iShowObjectTimers++;
		if (iShowObjectTimers >= 3) iShowObjectTimers = 0;
		return true;
	}
	if (!commandKey && isCharKey(inASCII, charKey_FindYum)) {
		if (bHoldDownTo_FindYum) bDrawYum = true;
		else bDrawYum = !bDrawYum;
		if (!bDrawYum) {
			resetObjectDrawScale();
			resetObjectsColor();
		}
		return true;
	}
	if (!commandKey && !shiftKey && isCharKey(inASCII, charKey_ShowGrid)) {
		if (bHoldDownTo_ShowGrid) bDrawGrid = true;
		else bDrawGrid = !bDrawGrid;
		return true;
	}
	if(!commandKey && isCharKey(inASCII, charKey_ShowGPSStatus)) {
		bDrawGPSStatus = !bDrawGPSStatus;
		return true;
	}
	if (!commandKey && isCharKey(inASCII, charKey_MakePhoto)) {
		if (bDrawPhotoRec) {
			bDrawPhotoRec = false;
			HetuwMod::takingSpecialPhoto = true;
			livingLifePage->hetuwSetTakingPhoto(true);
			HetuwMod::setTakingPhoto(true);
		} else {
			bDrawPhotoRec = true;
		}
		return true;
	}

	if (controlKey) {
		if (isCharKey(inASCII, charKey_TileStandingOn)) {
			actionBetaRelativeToMe( 0, 0 );
			return true;
		}
	} else if (altKey) {
		if (isCharKey(inASCII, charKey_TileStandingOn)) {
			actionGammaRelativeToMe( 0, 0);
			return true;
		}
	} else {
		if (isCharKey(inASCII, charKey_TileStandingOn)) {
			actionAlphaRelativeToMe( 0, 0 );
			return true;
		}
	}

	if (!shiftKey && !commandKey) {
		if (inASCII == charKey_Up || inASCII == toupper(charKey_Up)) {
			upKeyDown = true;
			stopAutoRoadRun = true;
			return true;
		}
		if (inASCII == charKey_Left || inASCII == toupper(charKey_Left)) {
			leftKeyDown = true;
			stopAutoRoadRun = true;
			return true;
		}
		if (inASCII == charKey_Down || inASCII == toupper(charKey_Down)) {
			downKeyDown = true;
			stopAutoRoadRun = true;
			return true;
		}
		if (inASCII == charKey_Right || inASCII == toupper(charKey_Right)) {
			rightKeyDown = true;
			stopAutoRoadRun = true;
			return true;
		}
	} else if (controlKey) {
		if (inASCII+64 == toupper(charKey_Up)) {
			actionBetaRelativeToMe( 0, 1 );
			return true;
		}
		if (inASCII+64 == toupper(charKey_Left)) {
			actionBetaRelativeToMe( -1, 0 );
			return true;
		}
		if (inASCII+64 == toupper(charKey_Down)) {
			actionBetaRelativeToMe( 0, -1 );
			return true;
		}
		if (inASCII+64 == toupper(charKey_Right)) {
			actionBetaRelativeToMe( 1, 0 );
			return true;
		}
    } else if (altKey) {
		if (inASCII == charKey_Up || inASCII == toupper(charKey_Up)) {
			actionGammaRelativeToMe( 0, 1 );
			return true;
		}
		if (inASCII == charKey_Left || inASCII == toupper(charKey_Left)) {
			actionGammaRelativeToMe( -1, 0 );
			return true;
		}
		if (inASCII == charKey_Down || inASCII == toupper(charKey_Down)) {
			actionGammaRelativeToMe( 0, -1 );
			return true;
		}
		if (inASCII == charKey_Right || inASCII == toupper(charKey_Right)) {
			actionGammaRelativeToMe( 1, 0 );
			return true;
		}
	} else if (shiftKey) {
		if (inASCII == charKey_Up || inASCII == toupper(charKey_Up)) {
			actionAlphaRelativeToMe( 0, 1 );
			return true;
		}
		if (inASCII == charKey_Left || inASCII == toupper(charKey_Left)) {
			actionAlphaRelativeToMe( -1, 0 );
			return true;
		}
		if (inASCII == charKey_Down || inASCII == toupper(charKey_Down)) {
			actionAlphaRelativeToMe( 0, -1 );
			return true;
		}
		if (inASCII == charKey_Right || inASCII == toupper(charKey_Right)) {
			actionAlphaRelativeToMe( 1, 0 );
			return true;
		}
	}

	if (!shiftKey && isCharKey(inASCII, charKey_Backpack)) {
		if (weAreWearingABackpack()) useBackpack();
		else if (weAreWearingPantsWithPocket()) usePantsPocket();
		else if (weAreWearingShirtWithPocket()) useApronPocket();
		else useBackpack();
		return true;
	}
	if ((shiftKey || commandKey) && isCharKey(inASCII, charKey_Backpack)) {
		if (weAreWearingABackpack()) useBackpack(true);
		else if (weAreWearingPantsWithPocket()) usePantsPocket();
		else if (weAreWearingShirtWithPocket()) useApronPocket();
		else useBackpack(true);
		return true;
	}
	if (isCharKey(inASCII, charKey_Eat)) {
		useOnSelf();
		return true;
	}
	if (isCharKey(inASCII, charKey_Baby)) {
		pickUpBabyInRange();
		return true;
	}
	if (!commandKey && shiftKey && isCharKey(inASCII, charKey_TakeOffBackpack)) {
		QuickBow::press();
		return true;
	}
	if (!commandKey && !shiftKey && isCharKey(inASCII, charKey_TakeOffBackpack)) {
		takeOffBackpack();
		return true;
	}
	if (shiftKey && isCharKey(inASCII, charKey_Pocket)) {
		useApronPocket();
		return true;
	}
	if (!shiftKey && isCharKey(inASCII, charKey_Pocket)) {
		usePantsPocket();
		return true;
	}

	if (!commandKey && shiftKey && isCharKey(inASCII, charKey_ShowMap)) {
		bDrawMap = !bDrawMap;
		return true;
	}
	if (!commandKey && isCharKey(inASCII, charKey_MapZoomIn)) {
		mapZoomInKeyDown = true;
		return true;
	}
	if (!commandKey && isCharKey(inASCII, charKey_MapZoomOut)) {
		mapZoomOutKeyDown = true;
		return true;
	}

	if (!commandKey && isCharKey(inASCII, charKey_HidePlayers)) {
		bHidePlayers = !bHidePlayers;
		return true;
	}
	//printf("hetuw unknown key %c, value: %i\n", inASCII, (int)inASCII);

	return false;
}

bool HetuwMod::livingLifeKeyUp(unsigned char inASCII) {
	if (TouchControls::keyUp(inASCII)) return true;

	bool r = false;

	// with shift held the release of ` arrives as ~
	if (isCharKey(inASCII, charKey_VoiceTalk) || (charKey_VoiceTalk == '`' && inASCII == '~')) {
		VoiceChat::setTalkKey(false);
	}

	if (Phex::onKeyUp(inASCII)) r = true;

	bool commandKey = isCommandKeyDown();
	bool shiftKey = isShiftKeyDown();

	if (inASCII == charKey_Up || inASCII == toupper(charKey_Up)) {
		upKeyDown = false;
		r = true;
	}
	if (inASCII == charKey_Left || inASCII == toupper(charKey_Left)) {
		leftKeyDown = false;
		r = true;
	}
	if (inASCII == charKey_Down || inASCII == toupper(charKey_Down)) {
		downKeyDown = false;
		r = true;
	}
	if (inASCII == charKey_Right || inASCII == toupper(charKey_Right)) {
		rightKeyDown = false;
		r = true;
	}
	if (commandKey) {
		if (inASCII+64 == toupper(charKey_Up)) {
			upKeyDown = false;
			r = true;
		}
		if (inASCII+64 == toupper(charKey_Left)) {
			leftKeyDown = false;
			r = true;
		}
		if (inASCII+64 == toupper(charKey_Down)) {
			downKeyDown = false;
			r = true;
		}
		if (inASCII+64 == toupper(charKey_Right)) {
			rightKeyDown = false;
			r = true;
		}
	}

	if (!commandKey && isCharKey(inASCII, charKey_FixCamera)) {
		if (bHoldDownTo_FixCamera && cameraIsFixed) {
			livingLifePage->hetuwToggleFixCamera();
			r = true;
		}
	}
	if (!commandKey && isCharKey(inASCII, charKey_CameraPan)) {
		if (bCameraPanning) {
			stopCameraPan();
			r = true;
		}
	}
	if (!commandKey && isCharKey(inASCII, charKey_xRay)) {
		if (bHoldDownTo_XRay) {
			bxRay = false;
			r = true;
		}
	}
	if (!commandKey && isCharKey(inASCII, charKey_FindYum)) {
		if (bHoldDownTo_FindYum) {
			bDrawYum = false;
			resetObjectDrawScale();
			resetObjectsColor();
			r = true;
		}
	}
	if (!commandKey && !shiftKey && isCharKey(inASCII, charKey_ShowGrid)) {
		if (bHoldDownTo_ShowGrid) {
			bDrawGrid = false;
		}
		r = true;
	}

	if (inASCII == charKey_MapZoomIn || inASCII == toupper(charKey_MapZoomIn)) {
		mapZoomInKeyDown = false;
		r = true;
	}
	if (inASCII == charKey_MapZoomOut || inASCII == toupper(charKey_MapZoomOut)) {
		mapZoomOutKeyDown = false;
		r = true;
	}

	if (!upKeyDown && !leftKeyDown && !downKeyDown && !rightKeyDown) {
		lastPosX = 9999;
		lastPosY = 9999;
		stopAutoRoadRunTime = time(NULL);
		activateAutoRoadRun = true;
		magnetMoveDir = -1;
		magnetWrongMoveDir = -1;
		magnetMoveCount = 0;
	}

	return r;
}

static const std::map<unsigned char, std::string> keyEmoteMap = {
	{ MG_KEY_F1, "/HMPH" },
	{ MG_KEY_F2, "/LOVE" },
	{ MG_KEY_F3, "/OREALLY" },
	{ MG_KEY_F4, "/SHOCK" },
	{ MG_KEY_F5, "/POINT" },
	{ MG_KEY_F6, "/WAIT" },
	{ MG_KEY_F7, "/WAVE" },
	{ MG_KEY_F8, "/HERE" },
	{ MG_KEY_F9, "/UPYOURS" }
};

bool HetuwMod::livingLifeSpecialKeyDown(unsigned char inKeyCode) {
	bool commandKey = isCommandKeyDown();
	bool shiftKey = isShiftKeyDown();
	bool r = false;

	if (getSearchInput > 0) {
		if( inKeyCode == MG_KEY_DOWN ) {
			searchHistoryStep( 1 );
			return true;
		} else if( inKeyCode == MG_KEY_UP ) {
			searchHistoryStep( -1 );
			return true;
		}
	}

	if (!isCommandKeyDown() && !isShiftKeyDown()) {
		if( inKeyCode == MG_KEY_LEFT ) { 
			zoomDecrease();
		} else if( inKeyCode == MG_KEY_RIGHT ) { 
			zoomIncrease();
		}
	}
	if (isCommandKeyDown()) {
		if( inKeyCode == MG_KEY_LEFT ) {
			guiScaleDecrease();
		} else if( inKeyCode == MG_KEY_RIGHT ) {
			guiScaleIncrease();
		}
	}

	if (!commandKey && !shiftKey) {
		auto it = keyEmoteMap.find(inKeyCode);
		if (it != keyEmoteMap.end()) {
			sendEmote(it->second);
			currentEmote = -1;
			r = true;
		}
	}

	return r;
}

bool HetuwMod::livingLifePageMouseDown( float mX, float mY ) {
	//printf("hetuw mouse down %f, %f\n", mX, mY);
	if (searchHistoryMouseDown( mX, mY )) return true;
	if (bDrawHomeCords) {
		for (unsigned i=0; i<homePosStack.size(); i++) {
			if (mX >= homePosStack[i]->drawStartPos.x && mX <= homePosStack[i]->drawEndPos.x) {
				if (mY >= homePosStack[i]->drawStartPos.y && mY <= homePosStack[i]->drawEndPos.y) {
					if (isCommandKeyDown()) {
						int removedType = homePosStack[i]->type;
						homePosStack.erase(homePosStack.begin()+i);
						GPS::onHomeLocationChange(removedType);
					} else if (isShiftKeyDown() && homePosStack[i]->type == hpt_custom) {
						openCoordInput( cim_rename, homePosStack[i] );
					} else {
						cordOffset.x = -homePosStack[i]->x;
						cordOffset.y = -homePosStack[i]->y;
					}
					return true;
				}
			}
		}
	}
	// fingers are bigger than the entries, so near one counts too
	float searchMargin = TouchControls::enabled ? 25*guiScale : 0;
	int clickedSearch = -1;
	float clickedSearchDist = 0;
	for (int k=0; (unsigned)k < searchWordList.size(); k++) {
		if (mX < searchWordStartPos[k]->x - searchMargin || mX > searchWordEndPos[k]->x + searchMargin) continue;
		if (mY < searchWordStartPos[k]->y - searchMargin || mY > searchWordEndPos[k]->y + searchMargin) continue;
		float dist = fabs(mY - (searchWordStartPos[k]->y + searchWordEndPos[k]->y)/2);
		if (clickedSearch >= 0 && dist >= clickedSearchDist) continue;
		clickedSearch = k;
		clickedSearchDist = dist;
	}
	if (clickedSearch >= 0) {
		searchWordListDelete[clickedSearch] = true;
		return true;
	}
	if (isCommandKeyDown()) {
		int tileX = round(mX/CELL_D);
		int tileY = round(mY/CELL_D);
		moveToAndClickTile(tileX, tileY, !isLastMouseButtonRight());
		return true;
	}
	if (iStatueSpeechMode == 2) {
		int objId = livingLifePage->hetuwGetHoveredObjectID();
		if (objId > 0) {
			ObjectRecord *o = getObject(objId);
			if (o != NULL && o->isStatue) {
				int tileX, tileY;
				livingLifePage->hetuwGetHoveredObjectTile(tileX, tileY);
				// doesn't consume the click, the normal action still runs
				onStatueClick(tileX, tileY);
			}
		}
	}
	bMoveClick = false;
	return false;
}

void HetuwMod::moveToAndClickTile(int tileX, int tileY, bool alpha) {
	if (!ourLiveObject) return;
	int tileRX = tileX - ourLiveObject->xd;
	int tileRY = tileY - ourLiveObject->yd;
	if (tileRX <= 1 && tileRX >= -1) {
		if (tileRY <= 1 && tileRY >= -1) {
			if (tileRY == 0 || tileRX == 0) {
				if (alpha) {
					actionAlphaRelativeToMe(tileRX, tileRY);
				} else {
					actionBetaRelativeToMe(tileRX, tileRY);
				}
			return;
			}
		}
	}
	bMoveClickX = tileX;
	bMoveClickY = tileY;
	bMoveClickAlpha = alpha;
	bMoveClick = true;
	float clickX = tileX*CELL_D;
	float clickY = tileY*CELL_D;
	livingLifePage->hetuwClickMove(clickX, clickY);
}

//	move direction
//	---------------
//	1	2	3
//  8	0	4
//	7	6	5
//	---------------

void HetuwMod::setMoveDirection(int &x, int &y, int direction) {
	switch (direction) {
		case 1: x--; y++; break;
		case 2: y++; break;
		case 3: x++; y++; break;
		case 4: x++; break;
		case 5: x++; y--; break;
		case 6: y--; break;
		case 7: x--; y--; break;
		case 8: x--; break;
	}
}

int HetuwMod::getMoveDirection() {
	if (!upKeyDown && !leftKeyDown && !downKeyDown && !rightKeyDown) return 0;
	if (upKeyDown && leftKeyDown && !downKeyDown && !rightKeyDown) return 1;
	if (upKeyDown && !leftKeyDown && !downKeyDown && !rightKeyDown) return 2;
	if (upKeyDown && !leftKeyDown && !downKeyDown && rightKeyDown) return 3;
	if (!upKeyDown && !leftKeyDown && !downKeyDown && rightKeyDown) return 4;
	if (!upKeyDown && !leftKeyDown && downKeyDown && rightKeyDown) return 5;
	if (!upKeyDown && !leftKeyDown && downKeyDown && !rightKeyDown) return 6;
	if (!upKeyDown && leftKeyDown && downKeyDown && !rightKeyDown) return 7;
	if (!upKeyDown && leftKeyDown && !downKeyDown && !rightKeyDown) return 8;
	return 0;
}

int HetuwMod::getNextMoveDir(int direction, int add) {
	direction += add;
	while (direction < 1) direction += 8;
	while (direction > 8) direction -= 8;
	return direction;
}

bool HetuwMod::tileHasNoDangerousAnimals(int x, int y) {
	int objId = livingLifePage->hetuwGetObjId(x, y);
	int heldID = ourLiveObject->holdingID;

	return !isGroundDangerousWithHeld(heldID, objId);
}

bool HetuwMod::tileHasClosedDoor(int x, int y) {
	int objId = livingLifePage->hetuwGetObjId( x, y);
	if (objId > 0) {
		for (int i = 0; i < closedDoorIDsLength; i++) {
			if (objId == closedDoorIDs[i]) return true;
		}
	}
	return false;
}

bool HetuwMod::tileIsSafeToWalk(int x, int y) {
	int objId = livingLifePage->hetuwGetObjId( x, y);
	if (objId > 0) {
		if (!tileHasNoDangerousAnimals(x, y)) return false;

		ObjectRecord* obj = getObject(objId);
		if (obj && obj->blocksWalking) {
			if (ourLiveObject->xd == x || ourLiveObject->yd == y)
				if (tileHasClosedDoor( x, y )) return true;
			return false;
		}
	}
	return true;
}

bool HetuwMod::dirIsSafeToWalk(int x, int y, int dir) {
	int tX, tY;

	tX = x; tY = y; setMoveDirection(tX, tY, dir);
	if (!tileIsSafeToWalk(tX, tY)) return false;

	if (dir % 2 == 0) return true; // is not a corner dir

	int nextDir = getNextMoveDir(dir, 1);
	tX = x; tY = y; setMoveDirection(tX, tY, nextDir);
	if (!tileHasNoDangerousAnimals(tX, tY)) return false;

	nextDir = getNextMoveDir(dir, -1);
	tX = x; tY = y; setMoveDirection(tX, tY, nextDir);
	if (!tileHasNoDangerousAnimals(tX, tY)) return false;

	return true;
}

bool HetuwMod::setMoveDirIfSafe(int &x, int &y, int dir) {
	if (!dirIsSafeToWalk(x, y, dir)) return false;
	setMoveDirection(x, y, dir);
	return true;
}

bool HetuwMod::findNextMove(int &x, int &y, int dir) {
	if (dir <= 0) return false;
	
	if (magnetMoveDir > 0) {
		if (magnetWrongMoveDir != dir || magnetMoveCount > 2) {
			magnetWrongMoveDir = -1;
			magnetMoveDir = -1;
		} else {
			if (setMoveDirIfSafe(x, y, magnetMoveDir)) {
				magnetWrongMoveDir = -1;
				magnetMoveDir = -1;
				return true;
			}
		}
	}

	if (setMoveDirIfSafe(x, y, dir)) return true;

	int nextMoveDir = getNextMoveDir(dir, 1);
	if (dirIsSafeToWalk(x, y, nextMoveDir)) {
		setMoveDirection(x, y, nextMoveDir);
		if (dir % 2 == 0) {
			magnetWrongMoveDir = dir;
			magnetMoveDir = getNextMoveDir(dir, -1);
			magnetMoveCount = 0;
		}
		return true;
	}
	nextMoveDir = getNextMoveDir(dir, -1);
	if (dirIsSafeToWalk(x, y, nextMoveDir)) {
		setMoveDirection(x, y, nextMoveDir);
		if (dir % 2 == 0) {
			magnetWrongMoveDir = dir;
			magnetMoveDir = getNextMoveDir(dir, 1);
			magnetMoveCount = 0;
		}
		return true;
	}

	return false;
}

// one tile like the WASD keys, around what is in the way, but without their memory of lining up again:
// 0 no way, 1 step to x y, 2 opening the door at x y
int HetuwMod::stepFrom(int &x, int &y, int dir) {
	int keptDir = magnetMoveDir, keptWrongDir = magnetWrongMoveDir, keptCount = magnetMoveCount;
	magnetMoveDir = -1;
	bool found = findNextMove(x, y, dir);
	magnetMoveDir = keptDir;
	magnetWrongMoveDir = keptWrongDir;
	magnetMoveCount = keptCount;
	if (!found) return 0;
	if (!tileHasClosedDoor(x, y)) return 1;
	char msg[32];
	snprintf(msg, sizeof(msg), "USE %d %d#", livingLifePage->sendX(x), livingLifePage->sendY(y));
	livingLifePage->hetuwSetNextActionMessage(msg, x, y);
	return 2;
}

void HetuwMod::move() {
	if (!upKeyDown && !leftKeyDown && !downKeyDown && !rightKeyDown) return;

	int x = round(ourLiveObject->currentPos.x);
	int y = round(ourLiveObject->currentPos.y);

	if (x == lastPosX && y == lastPosY && ourLiveObject->inMotion) return;

	int objId = livingLifePage->hetuwGetObjId(x, y);
	if (objId > 0 && getObject(objId)->blocksWalking && ourLiveObject->inMotion) return;

	int sX = x;
	int sY = y;

	int dir = getMoveDirection();
	if (dir <= 0) return;

	//debugRecPos2.x = x*CELL_D;
	//debugRecPos2.y = y*CELL_D;

	if (!findNextMove(x, y, dir)) return; // sets x and y

	lastPosX = sX;
	lastPosY = sY;

	if (waitForDoorToOpen && (lastDoorToOpenX != x || lastDoorToOpenY != y)) {
		waitForDoorToOpen = false;
	} else if (waitForDoorToOpen) {
		if (tileHasClosedDoor( lastDoorToOpenX, lastDoorToOpenY ))
			return;
		waitForDoorToOpen = false;
	} else if (tileHasClosedDoor( x, y )) {
		char msg[32];
		snprintf( msg, sizeof(msg), "USE %d %d#", livingLifePage->sendX(x), livingLifePage->sendY(y));
		livingLifePage->hetuwSetNextActionMessage( msg, x, y );
		waitForDoorToOpen = true;
		lastDoorToOpenX = (int)x;
		lastDoorToOpenY = (int)y;
		return;
	}

	x *= CELL_D;
	y *= CELL_D;

	bMoveClick = false;
	livingLifePage->hetuwClickMove(x, y);
	magnetMoveCount++;

	//debugRecPos.x = x;
	//debugRecPos.y = y;
}

void HetuwMod::removeLastName(char *newName, const char* name) {
	int k = 0;
	bool skip = false;
	for (int i=0; name[i] != 0; i++) {
		if (name[i] == ' ') {
			skip = !skip;
		}
		if (!skip) {
			newName[k] = name[i];
			k++;
		}
	}
	if (k < 0) newName[0] = 0;
	else newName[k] = 0;
}

string HetuwMod::getLastName(const char* name) {
	if (name == NULL) {
		return "";
	}

	stringstream ss(name);
	string lastName;
	int nameCount = 0;
	while (ss >> lastName) {
		nameCount++;
	}

	if (nameCount < 2) {
		return "";
	}

	return lastName;
}

void HetuwMod::getLastNameColor(const char* lastName, float rgba[]) {
	if (!lastName) {
		rgba[0] = 1.0f; rgba[1] = 1.0f;
		rgba[2] = 1.0f; rgba[3] = 1.0f;
		return;
	}
	int num = 0;
	for (int i=0; lastName[i] != 0; i++) {
		num += (int)lastName[i];
	}
	rgba[0] = 0.15 + (num%100)/70.0f;
	rgba[1] = 0.15 + (num%182)/140.0f;
	rgba[2] = 0.15 + (num%77)/50.0f;
	rgba[3] = 1.0;
}

void HetuwMod::setLastNameColor( const char* lastName, float alpha ) {
	float rgba[4];
	getLastNameColor(lastName, rgba);
	setDrawColor(rgba[0], rgba[1], rgba[2], alpha);
}

bool HetuwMod::isWearingABackpack(LiveObject *obj) {
	if (!obj) return false;
	if (obj->clothing.backpack)
		if (obj->clothing.backpack->numSlots > 0) return true;
	return false;
}

bool HetuwMod::isWearingPantsWithPocket(LiveObject *obj) {
	if (!obj) return false;
	if (obj->clothing.bottom)
		if (obj->clothing.bottom->numSlots > 0) return true;
	return false;
}

bool HetuwMod::isWearingShirtWithPocket(LiveObject *obj) {
	if (!obj) return false;
	if (obj->clothing.tunic)
		if (obj->clothing.tunic->numSlots > 0) return true;
	return false;
}

bool HetuwMod::weAreWearingABackpack() {
	return isWearingABackpack(ourLiveObject);
}

bool HetuwMod::weAreWearingPantsWithPocket() {
	return isWearingPantsWithPocket(ourLiveObject);
}

bool HetuwMod::weAreWearingShirtWithPocket() {
	return isWearingShirtWithPocket(ourLiveObject);
}

// Convert server race ID back to the race letter for easier reference to
// raceSpecialBiomes.ini, the editor, and the life logs.
static char getRaceLetter(ObjectRecord *obj) {
	/* a person object should always have a race, but just in case... */
	if (obj->race == 0) return 0;

	return obj->race - 1 + 'A';
}

struct raceInfo { char race; const char *name; float rgb[3]; };

static raceInfo oholRaces[] = {
	{ 'A', "DESERT", { 0.8f, 0.8f, 0.0f } },
	{ 'C', "JUNGLE", { 0.0f, 0.8f, 0.0f } },
	{ 'D', "LANGUAGE", { 0.0f, 0.4f, 0.8f } },
	{ 'F', "ARCTIC", { 0.8f, 0.8f, 0.8f } },
	{ 'G', "GHOST", { 0.7f, 0.5f, 0.9f } }
};

static void getRaceColor(char raceLetter, float rgba[4]) {
	// alpha is included here for compatibility with existing color functions
	rgba[3] = 1.0f;

	for (size_t i = 0; i < sizeof(oholRaces) / sizeof(oholRaces[0]); i++) {
		const raceInfo &ri = oholRaces[i];

		if (ri.race == raceLetter) {
			rgba[0] = ri.rgb[0];
			rgba[1] = ri.rgb[1];
			rgba[2] = ri.rgb[2];
			return;
		}
	}

	// default to red for unknown
	rgba[0] = 0.8f;
	rgba[1] = 0.0f;
	rgba[2] = 0.0f;
}

static void setRaceColor(char raceLetter, float alpha) {
	float rgba[4];
	getRaceColor(raceLetter, rgba);
	setDrawColor(rgba[0], rgba[1], rgba[2], alpha);
}

static const char * getRaceName(char raceLetter) {
	// We could almost look up names in raceSpecialBiomes... but that only gives
	// the names of the biomes, not the names of the races. Those are hard-coded
	// into the names of the relevant way stones, and it's not worth digging
	// that hard and making even weirder assumptions.

	// No isAHAP yet: AHAP sprites still use the OHOL race letters, though
	// raceSpecialBiomes is empty.

	for (size_t i = 0; i < sizeof(oholRaces) / sizeof(oholRaces[0]); i++) {
		const raceInfo &ri = oholRaces[i];
		if (ri.race == raceLetter) {
			return ri.name;
		}
	}

	return "UNKNOWN";
}

void HetuwMod::updatePlayerToMap(LiveObject *o, bool deathMsg) {
	if (!o) return;
	int p = -1;
	for(unsigned k=0; k<playersInMap.size(); k++) {
		if (playersInMap[k]->id == o->id) {
			p = (int)k;
			break;
		}
	}
	time_t timeNow = time(NULL);
	if (p < 0 && deathMsg) return;
	if (p < 0) {
		p = playersInMap.size();
		PlayerInMap *pInMap = new PlayerInMap();
		pInMap->id = o->id;
		pInMap->lastTime = timeNow;
		pInMap->gender = getObject(o->displayID)->male ? 'M' : 'F';
		playersInMap.push_back(pInMap);	
	}
	if (playersInMap[p]->name.empty() && o->name != NULL) {
		playersInMap[p]->name = o->name;
		playersInMap[p]->lastName = getLastName(playersInMap[p]->name.c_str());
		playersInMap[p]->lastTime = timeNow;
	}
	if (o->xd != hetuwFakeCoord || o->yd != hetuwFakeCoord) {
		playersInMap[p]->x = o->xd;
		playersInMap[p]->y = o->yd;
		playersInMap[p]->lastTime = timeNow;
	}
	playersInMap[p]->age = (int)livingLifePage->hetuwGetAge(o);
	playersInMap[p]->finalAgeSet = deathMsg ? true : o->finalAgeSet;
}

void HetuwMod::updateMap() {
	for(int i=0; i<gameObjects->size(); i++) {
		LiveObject *o = gameObjects->getElement( i );
		updatePlayerToMap(o);
	}
}

bool HetuwMod::compareFamilies(const FamilyInRange &a, const FamilyInRange &b) {
	if (a.eveID == ourLiveObject->lineageEveID && b.eveID != a.eveID) {
		// always sort our family first
		return true;
	} else if (b.eveID == ourLiveObject->lineageEveID && a.eveID != b.eveID) {
		return false;
	} else if (a.count > b.count) {
		return true;
	} else if (b.count > a.count) {
		return false;
	} else if (a.eveID < b.eveID) {
		return true;
	} else {
		return false;
	}
}

#define hetuwPlayersInRangeDistance 50
void HetuwMod::updatePlayersInRangePanel() {
	playersInRangeNum = 0;

	familiesInRange.clear();

	// Ghosts Always go in their own family
	FamilyInRange ghostFam;
	ghostFam.name = "GHOSTS";
	ghostFam.count = 0;
	ghostFam.youngWomenCount = 0;
	ghostFam.cursedCount = 0;
	ghostFam.generation = 0;
	ghostFam.eveID = 0;
	ghostFam.race = 'G';

	for(int i=0; i<gameObjects->size(); i++) {
		LiveObject *o = gameObjects->getElement( i );
		
		if (iDrawPlayersInRangePanel == 1 && o != ourLiveObject) {
			if ( o->outOfRange ) continue;

			// TODO: should we remove this and just consider in range exactly what the server does?
			int distX = o->xd - ourLiveObject->xd;
			if ( distX > hetuwPlayersInRangeDistance || distX < -hetuwPlayersInRangeDistance)
				continue;
			int distY = o->yd - ourLiveObject->yd;
			if ( distY > hetuwPlayersInRangeDistance || distY < -hetuwPlayersInRangeDistance)
				continue;
		}

		if (!playersInRangeIncludesSelf && o == ourLiveObject) {
			continue;
		}

		playersInRangeNum++;

		ObjectRecord *obj = getObject(o->displayID);
		bool youngWoman = (!obj->male && livingLifePage->hetuwGetAge( o ) < 40);

		string lastName = getLastName(o->name);

		if (o->isGhost && bDisplayGhostsAsSeparateFamily) {
			ghostFam.count++;
			if (youngWoman) ghostFam.youngWomenCount++;
			if (o->curseLevel > 0) ghostFam.cursedCount++;
			continue;
		}

		bool found = false;
		for (size_t j = 0; j < familiesInRange.size(); j++) {
			FamilyInRange &fam = familiesInRange[j];
			if (o->lineageEveID == fam.eveID) {
				fam.addLastName(lastName);
				fam.generation = max(fam.generation, o->lineage.size() + 1);
				fam.count++;
				if (youngWoman) fam.youngWomenCount++;
				if (o->curseLevel > 0) fam.cursedCount++;
				found = true;
				break;
			}
		}

		if (!found) {
			FamilyInRange fam;
			fam.addLastName(lastName);
			// fam.name is intentionally blank until we give it one later based
			// on the most common last name in the family
			fam.count = 1;
			fam.youngWomenCount = (youngWoman ? 1 : 0);
			fam.cursedCount = (o->curseLevel > 0 ? 1 : 0);
			fam.generation = o->lineage.size()+1;
			fam.eveID = o->lineageEveID;
			fam.race = getRaceLetter(obj);
			familiesInRange.push_back(fam);
		}
	}

	// name each family based on the most common last name
	for (size_t i = 0; i < familiesInRange.size(); i++) {
		FamilyInRange &fam = familiesInRange[i];

		int maxCount = 0;
		std::string maxName = "";
		for (auto &pair : fam.lastNameCounts) {
			if (pair.second > maxCount) {
				maxCount = pair.second;
				maxName = pair.first;
			}
		}

		if (maxName == "") {
			if (fam.eveID == ourLiveObject->lineageEveID) {
				fam.name = "OUR FAMILY";
			} else {
				fam.name = "UNNAMED";
			}
		} else {
			fam.name = maxName;
		}
	}

	FamilyInRange soloEveFam;
	soloEveFam.name = "SOLO EVES";
	soloEveFam.count = 0;
	soloEveFam.youngWomenCount = 0;
	soloEveFam.cursedCount = 0;
	soloEveFam.generation = 1;
	soloEveFam.eveID = 0;
	soloEveFam.race = 0;

	FamilyInRange donkeyFam;
	donkeyFam.name = "DONKEY TOWN";
	donkeyFam.count = 0;
	donkeyFam.youngWomenCount = 0;
	donkeyFam.cursedCount = 0;
	donkeyFam.generation = 0;
	donkeyFam.eveID = 0;
	donkeyFam.race = 0;

	for (ssize_t i = 0; i < (ssize_t)familiesInRange.size(); i++) {
		FamilyInRange &fam = familiesInRange[i];

		if (fam.eveID == ourLiveObject->lineageEveID) {
			// Never consolidate the player's own family.
			continue;
		}

		bool erase = true;

		if (fam.generation == 1 && fam.count == 1) {
			soloEveFam.count += fam.count;
			soloEveFam.youngWomenCount += fam.youngWomenCount;
			soloEveFam.cursedCount += fam.cursedCount;
		} else if (fam.cursedCount == fam.count) {
			// A family where everyone is cursed is assumed to be a DT family:
			// the server broadcasts CU messages about everyone in DT regardless
			// of individual curse status.
			//
			// This isn't perfect: a pair of individually cursed players could
			// be Eve and Eve's daughter in the main area, for instance, but
			// that would only affect the unfortunate player who cursed both
			// of them and only as long as they had no further uncursed kids.
			donkeyFam.count += fam.count;
			donkeyFam.youngWomenCount += fam.youngWomenCount;
			donkeyFam.cursedCount += fam.cursedCount;
			if (fam.generation > donkeyFam.generation) {
				donkeyFam.generation = fam.generation;
				donkeyFam.eveID = fam.eveID;
				donkeyFam.race = fam.race;
			}
		} else {
			erase = false;
		}

		if (erase) {
			familiesInRange.erase(familiesInRange.begin() + i);
			i--;
		}
	}

	sort(familiesInRange.begin(), familiesInRange.end(), compareFamilies);

	if (soloEveFam.count != 0) {
		familiesInRange.push_back(soloEveFam);
	}

	if (donkeyFam.count != 0) {
		familiesInRange.push_back(donkeyFam);
	}

	if (ghostFam.count != 0) {
		familiesInRange.push_back(ghostFam);
	}
}

void HetuwMod::onOurDeath() {
	
	VoiceChat::onDeath();
	VoicePanel::close();
	TouchControls::reset();
	if (!bWriteLogs) return;

	for(unsigned k=0; k<playersInMap.size(); k++) {
		if (playersInMap[k]->x == 999999) continue;

		string name = playersInMap[k]->name;
		if (name.empty()) {
			name = "unknownName";
		}
		string data = to_string(playersInMap[k]->id) + hetuwLogSeperator + name + hetuwLogSeperator;
		LiveObject *p = livingLifePage->getLiveObject(playersInMap[k]->id);
		string age = "age:";
		if (p) age = age + to_string((int)livingLifePage->hetuwGetAge(p));
		else age = age + to_string(playersInMap[k]->age);
		data = data + playersInMap[k]->gender + hetuwLogSeperator + age + hetuwLogSeperator;
		data = data + "X:"+to_string(playersInMap[k]->x) + hetuwLogSeperator + "Y:"+to_string(playersInMap[k]->y) + hetuwLogSeperator;
		if (p) data = data + (p->finalAgeSet ? "DEAD" : "ALIVE");
		else data = data + (playersInMap[k]->finalAgeSet ? "DEAD" : "ALIVE");
		writeLineToLogs("player_map", data);
	}

	writeLineToLogs("my_death", HetuwMod::getTimeStamp());
}

#define hetuwDeathMessageRange 200
// 1341060 2464 0 0 0 0 798 0 0 0 -1 0.24 0 0 X X 50.67 60.00 2.81 2885;202;0;0;200;198,560,3101 0 0 -1 0 reason_killed_152
void HetuwMod::onPlayerUpdate( LiveObject* inO, const char* line ) {
	if ( inO == NULL ) return;
	if ( ourLiveObject == NULL ) return;

	if (ourLiveObject->id == inO->id) {

	}

	bool isDeathMsg = ( strstr( line, "X X" ) != NULL );
	if ( !isDeathMsg ) return;

	//printf("hetuw %s\n", line);

	LiveObject *o = NULL;
	for(int i=0; i<gameObjects->size(); i++) {
		LiveObject *kO = gameObjects->getElement(i);
		if (inO->id == kO->id) {
			o = kO;
		}
	}
	if ( o == NULL ) return;
	
	updatePlayerToMap(o, true);

	if (o == ourLiveObject) onOurDeath();

	DeathMsg* deathMsg = new DeathMsg();

	string strLine(line);
	string reasonKilled = "reason_killed_"; // reason_killed_
	size_t reasonKilledIndex = strLine.find(reasonKilled);
	char description[256] = "";
	if (reasonKilledIndex != string::npos) {
		deathMsg->deathReason = 2; // killer
		string sstr = strLine.substr(reasonKilledIndex + reasonKilled.length());
		string strKillerId;
		for (unsigned i = 0; i < sstr.length(); i++) {
			if (sstr[i] < '0' || sstr[i] > '9') break;
			strKillerId += sstr[i]; 
		}
		int killerObjId = stoi(strKillerId); // object id - like knife or grizzly bear
		if (killerObjId >= 0 && killerObjId < maxObjects && isObjectDangerous(killerObjId)) {
			deathMsg->deathReason = 1; // animal
		}
		ObjectRecord *ko = getObject( killerObjId );
		if ( ko && ko->description ) {
			char capitalDesc[128];
			int k = 0;
			for ( ; ko->description[k] != 0 && k < 128; k++) {
				if (ko->description[k] == '#') break;
				capitalDesc[k] = toupper(ko->description[k]);
			}
			capitalDesc[k] = 0;
			snprintf( description, sizeof(description), "KILLED BY %s", capitalDesc );
		} else {
			snprintf( description, sizeof(description), "KILLED BY ID %i", killerObjId );
		}
	} else if ( strLine.find("reason_hunger") != string::npos ) {
		snprintf( description, sizeof(description), "KILLED BY STARVATION" );
	} else if ( strLine.find("reason_SID") != string::npos ) {
		snprintf( description, sizeof(description), "SUDDEN INFANT DEATH" );
	} else if ( strLine.find("reason_age") != string::npos ) {
		snprintf( description, sizeof(description), "KILLED BY OLD AGE" );
	} else {
		snprintf( description, sizeof(description), "KILLED BY UNKNOWN" );
	}
	deathMsg->description = description;

	deathMsg->age = (int)livingLifePage->hetuwGetAge( o );
	if ( getObject( o->displayID ) )
		deathMsg->male = getObject( o->displayID )->male;

	string victimName = to_string(o->id);
	if (o->name) victimName = victimName + " " + o->name;
	string victimGender = deathMsg->male ? "M" : "F";
	writeLineToLogs("death", victimName + hetuwLogSeperator +  victimGender + hetuwLogSeperator + "age:"+to_string(deathMsg->age) + hetuwLogSeperator + deathMsg->description);

	if ( !o->name ) {
		delete deathMsg;
		return;
	}
	
	int diffX = o->xd - ourLiveObject->xd;
	int diffY = o->yd - ourLiveObject->yd;
	if ( diffX > hetuwDeathMessageRange || diffX < -hetuwDeathMessageRange) { delete deathMsg; return; }
	if ( diffY > hetuwDeathMessageRange || diffY < -hetuwDeathMessageRange) { delete deathMsg; return; }

	deathMsg->name = o->name;

	deathMsg->timeReci = time(NULL);

	getRelationNameColor( o->relationName, deathMsg->nameColor );

	deathMessages.push_back(deathMsg);
}

void HetuwMod::onNameUpdate(LiveObject* o) {
	if (!o || !o->name) return;
	HetuwMod::writeLineToLogs("name", to_string(o->id) + hetuwLogSeperator + string(o->name));

	if (ourLiveObject && ourLiveObject->id == o->id) {
		if (strstr(o->name, "EVE SLINKER") != NULL) sendEmote("/BLUSH");
		else if (strstr(o->name, "EVE SLINKMAN") != NULL) sendEmote("/BLUSH");
		else if (strstr(o->name, "EVE SLINKEY") != NULL) sendEmote("/BLUSH");
		else if (strstr(o->name, "EVE SLINKY") != NULL) sendEmote("/BLUSH");
		else if (strstr(o->name, "EVE GAYLORD") != NULL) sendEmote("/HMPH");
		else if (strstr(o->name, "EVE YIKE") != NULL) sendEmote("/HMPH");
		else if (strstr(o->name, "EVE ZIV") != NULL) sendEmote("/DEVIOUS");
		else if (strstr(o->name, "EVE KILL") != NULL) sendEmote("/DEVIOUS");
		else if (strstr(o->name, "EVE TARR") != NULL) sendEmote("/JOY");
		else if (strstr(o->name, "EVE BOOB") != NULL) sendEmote("/SHOCK");
		else if (strstr(o->name, "EVE GAY") != NULL) sendEmote("/HAPPY");
		else if (strstr(o->name, "EVE GRIM") != NULL) sendEmote("/HUBBA");
		else if (strstr(o->name, "EVE ROHRER") != NULL) sendEmote("/HUBBA");
		else if (strstr(o->name, "EVE DEATH") != NULL) sendEmote("/LOVE");
		else if (strstr(o->name, "EVE METH") != NULL) sendEmote("/LOVE");
		else if (strstr(o->name, "EVE UNO") != NULL) sendEmote("/LOVE");
	}
}

void HetuwMod::onCurseUpdate(LiveObject* o) {
	string type = "forgive";
	if ( o->curseLevel ) {
		type = "curse";
	}
	string data = to_string(o->id);
	if ( o->name ) {
        data += " " + string(o->name);
	}
	if ( o->curseName ) {
    	data += hetuwLogSeperator + string(o->curseName);
	}
	HetuwMod::writeLineToLogs(type, data);
}

void HetuwMod::onStatueResponse(int worldX, int worldY, int displayID, const char* name, const char* clothing, const char* finalWords, double statueAge) {
	// GPS::onStatueReceived(worldX, worldY, displayID, name, clothing, finalWords); STATUE SCANNING REMOVED

	StatueSpeech s;
	s.tileX = worldX;
	s.tileY = worldY;
	s.name = name ? name : "-";
	s.lastWords = finalWords ? finalWords : "-";
	s.statueAge = statueAge;
	s.responseTime = game_getCurrentTime();

	// the server sends these with spaces collapsed to underscores
	std::replace(s.name.begin(), s.name.end(), '_', ' ');
	std::replace(s.lastWords.begin(), s.lastWords.end(), '_', ' ');

	StatueSpeech *existing = getStatueSpeechAt(worldX, worldY);
	if (existing) *existing = s;
	else statueSpeech.push_back(s);
}

HetuwMod::StatueSpeech* HetuwMod::getStatueSpeechAt(int tileX, int tileY) {
	for (unsigned i=0; i<statueSpeech.size(); i++) {
		if (statueSpeech[i].tileX == tileX && statueSpeech[i].tileY == tileY)
			return &statueSpeech[i];
	}
	return NULL;
}

// A trimmed-down version of the ladder that used to live in the server's
// playerReadsStatue().  Statues don't survive long enough for the millennia+
// tiers to matter, so we stop there instead of hauling in numberToWords.
static string hetuwStatueAgeString(double age) {
	char buf[64];
	if (age < 1) return "JUST NOW";
	if (age < 2) return "ONE YEAR AGO";
	if (age < 20) snprintf(buf, sizeof(buf), "%d YEARS AGO", (int)floor(age));
	else if (age < 200) snprintf(buf, sizeof(buf), "%d DECADES AGO", (int)floor(age/10));
	else if (age < 2000) snprintf(buf, sizeof(buf), "%d CENTURIES AGO", (int)floor(age/100));
	else snprintf(buf, sizeof(buf), "%d MILLENNIA AGO", (int)floor(age/1000));
	return buf;
}

// wording lifted from the server's playerReadsStatue(), typo and all
string HetuwMod::buildStatueSpeech(const StatueSpeech &s) {
	string who = (s.name == "-") ? "A NAMLESS PERSON" : s.name;

	// the ST response is a one-shot, so keep the statue aging after it
	double ageRate = ourLiveObject ? ourLiveObject->ageRate : 0;
	double age = s.statueAge +
		(game_getCurrentTime() - s.responseTime) * ageRate;

	string when = hetuwStatueAgeString(age);

	if (s.lastWords == "-" || s.lastWords.empty()) {
		return who + " LEFT THE PLANET " + when + " AND SAID NOTHING. "
			"JUST GAVE US A GLANCE... "
			"JUST GAVE US A VERY SAD, SAD BACKWARD GLANCE...";
	}
	return who + " LEFT THE PLANET " + when + " AND SAID: " + s.lastWords;
}

// hover mode: chalk tooltip at the cursor, like the other hover readouts
void HetuwMod::drawStatueSpeech() {
	int objId = livingLifePage->hetuwGetHoveredObjectID();
	if (objId <= 0) return;

	ObjectRecord *o = getObject(objId);
	if (o == NULL || !o->isStatue) return;

	int tileX, tileY;
	livingLifePage->hetuwGetHoveredObjectTile(tileX, tileY);

	StatueSpeech *s = getStatueSpeechAt(tileX, tileY);
	if (s == NULL) return; // ST response hasn't come back yet

	string text = buildStatueSpeech(*s);

	int mouseX, mouseY;
	livingLifePage->hetuwGetMouseXY(mouseX, mouseY);

	FloatColor bgColor = { 0.05, 0.05, 0.05, 1.0 };
	FloatColor txtColor = { 1, 1, 1, 1 };

	doublePair pos = { mouseX + 22*guiScale, mouseY - 48*guiScale };
	livingLifePage->drawChalkBackgroundString( pos, text.c_str(), 1.0, 350.0, NULL, -1, &bgColor, &txtColor, true );
}

// click mode: a real speech bubble over the statue, the way the server used to
// do it
void HetuwMod::onStatueClick(int tileX, int tileY) {
	StatueSpeech *s = getStatueSpeechAt(tileX, tileY);
	if (s == NULL) return; // ST response hasn't come back yet

	string text = buildStatueSpeech(*s);
	livingLifePage->hetuwAddLocationSpeech(tileX, tileY, text.c_str());
}

void HetuwMod::drawDeathMessages() {
	if ( deathMessages.size() <= 0 ) return;

	DeathMsg* dm = deathMessages[0];

	doublePair drawPos = lastScreenViewCenter;
	drawPos.y += viewHeight/2;
	drawPos.y -= 20*guiScale;
	
	char gender[8];
	sprintf( gender, "%c ", dm->male ? 'M' : 'F');
	char age[8];
	sprintf( age, "%d ", dm->age);

	double nameWidth = livingLifePage->hetuwMeasureScaledHandwritingFont( dm->name.c_str(), guiScale );
	double ripWidth = livingLifePage->hetuwMeasureScaledHandwritingFont( "RIP ", guiScale );
	double genderWidth = livingLifePage->hetuwMeasureScaledHandwritingFont( gender, guiScale );
	double ageWidth = livingLifePage->hetuwMeasureScaledHandwritingFont( age, guiScale );
	double textWidth = nameWidth + ripWidth + genderWidth + ageWidth;

	doublePair recDrawPos = drawPos;

	setDrawColor( 0, 0, 0, 0.8 );
	drawRect( recDrawPos, (textWidth)/2 + 10*guiScale, 20*guiScale );

	drawPos.x -= textWidth/2;

	if ( dm->deathReason == 1 ) setDrawColor( 1, 0.8, 0, 1 ); // animal
	else if ( dm->deathReason == 2 ) setDrawColor( 1, 0.2, 0, 1 ); // killer
	else setDrawColor( 1, 1, 1, 1 );
	livingLifePage->hetuwDrawScaledHandwritingFont( "RIP " , drawPos, guiScale );
	drawPos.x += ripWidth;

	if ( dm->male ) setDrawColor( 0.2, 0.6, 1.0, 1 );
	else setDrawColor( 1, 0.4, 0.8, 1 );
	livingLifePage->hetuwDrawScaledHandwritingFont( gender , drawPos, guiScale );
	drawPos.x += genderWidth;

	setDrawColor( 1, 1, 1, 1 );
	livingLifePage->hetuwDrawScaledHandwritingFont( age , drawPos, guiScale );
	drawPos.x += ageWidth;

	setDrawColor( dm->nameColor[0], dm->nameColor[1], dm->nameColor[2], 1 );
	livingLifePage->hetuwDrawScaledHandwritingFont( dm->name.c_str() , drawPos, guiScale );

	int mouseX, mouseY;
	livingLifePage->hetuwGetMouseXY( mouseX, mouseY );

	float recStartX = recDrawPos.x - textWidth/2 - 10*guiScale;
	float recEndX = recDrawPos.x + textWidth/2 + 10*guiScale;
	float recStartY = recDrawPos.y - 20*guiScale;
	float recEndY = recDrawPos.y + 20*guiScale;

	if (mouseX >= recStartX && mouseX <= recEndX) {
		if (mouseY >= recStartY && mouseY <= recEndY) {
			doublePair descDrawPos = { (double)mouseX, (double)mouseY };
			if ( !dm->description.empty() )
				drawTextWithBckgr( descDrawPos, dm->description.c_str() );
			else
				drawTextWithBckgr( descDrawPos, "UNKNOWN DEATH" );
		}
	}

	if ( dm->timeReci+15 < time(NULL) ) {
		delete deathMessages[0];
		deathMessages.erase( deathMessages.begin() );
		if ( deathMessages.size() > 0 )
			deathMessages[0]->timeReci = time(NULL);
	}
}

void HetuwMod::drawMap() {
	doublePair drawPos;
	doublePair screenCenter = lastScreenViewCenter;
	int mouseX, mouseY;
	livingLifePage->hetuwGetMouseXY( mouseX, mouseY );

	setDrawColor( 0, 0, 0, 0.2 );
	drawRect( screenCenter, viewWidth/2, viewHeight/2 );
	setDrawColor( 1, 1, 1, 1 );

	unordered_set<string> names;
	double minX = screenCenter.x - viewWidth/2;
	double minY = screenCenter.y - viewHeight/2;
	double maxX = screenCenter.x + viewWidth/2;
	double maxY = screenCenter.y + viewHeight/2;
	char drawMouseOver[128];
	bool bDrawMouseOver = false;
	int recWidthHalf = 10*zoomScale;
	int recHeightHalf = 10*zoomScale;
	for(unsigned k=0; k<playersInMap.size(); k++) {
		if (playersInMap[k]->x == 999999) continue;
		if (playersInMap[k]->name.empty()) continue;
		drawPos.x = (playersInMap[k]->x - ourLiveObject->xd) / mapScale;
		drawPos.y = (playersInMap[k]->y - ourLiveObject->yd) / mapScale;
		drawPos.x += mapOffsetX;
		drawPos.y += mapOffsetY;
		drawPos.x *= viewHeight;
		drawPos.y *= viewHeight;
		drawPos.x += screenCenter.x;
		drawPos.y += screenCenter.y;
		if (drawPos.x < minX || drawPos.x > maxX || drawPos.y < minY || drawPos.y > maxY)
			continue;
		if (drawPos.x > mouseX-recWidthHalf && drawPos.x < mouseX+recWidthHalf &&
			drawPos.y > mouseY-recHeightHalf && drawPos.y < mouseY+recHeightHalf) {
			bDrawMouseOver = true;
			if (!playersInMap[k]->name.empty()) {
				snprintf(drawMouseOver, sizeof(drawMouseOver), "%s X:%d Y:%d", playersInMap[k]->name.c_str(), playersInMap[k]->x, playersInMap[k]->y);
			} else {
				snprintf(drawMouseOver, sizeof(drawMouseOver), "X:%d Y:%d", playersInMap[k]->x, playersInMap[k]->y);
			}
		}

		if (!playersInMap[k]->lastName.empty()) {
			names.insert(playersInMap[k]->lastName);
		}
		
		float alpha = 1.0f;
		if (playersInMap[k]->finalAgeSet) alpha = 0.4f;

		if (ourLiveObject->id == playersInMap[k]->id) 
			setDrawColor( colorRainbow->color[0], 1.0f, colorRainbow->color[2], 1 );
		else setLastNameColor( playersInMap[k]->lastName.c_str(), alpha );

		drawRect( drawPos, recWidthHalf, recHeightHalf );
	}

	setDrawColorToCoordType(hpt_bell);
	double bellCrossWidth = recWidthHalf*0.3;
	for (unsigned i=0; i<homePosStack.size(); i++) {
		if (homePosStack[i]->type != hpt_bell) continue;
		drawPos.x = (homePosStack[i]->x - ourLiveObject->xd) / mapScale;
		drawPos.y = (homePosStack[i]->y - ourLiveObject->yd) / mapScale;
		drawPos.x += mapOffsetX;
		drawPos.y += mapOffsetY;
		drawPos.x *= viewHeight;
		drawPos.y *= viewHeight;
		drawPos.x += screenCenter.x;
		drawPos.y += screenCenter.y;
		if (drawPos.x < minX || drawPos.x > maxX || drawPos.y < minY || drawPos.y > maxY)
			continue;
		drawRect( drawPos, bellCrossWidth, recHeightHalf );
		drawRect( drawPos, recHeightHalf, bellCrossWidth );
	}

	setDrawColor( 0, 0, 0, 0.8 );

	char strZoomKeys[64];
	sprintf( strZoomKeys, "USE %c/%c TO ZOOM IN/OUT - CLOSE IT WITH SHIFT+%c", toupper(charKey_MapZoomIn), toupper(charKey_MapZoomOut), toupper(charKey_ShowMap)); 
	float strZoomKeysWidth = livingLifePage->hetuwMeasureScaledHandwritingFont( strZoomKeys, guiScale ); 
	doublePair drawKeysRecPos;
	drawKeysRecPos.x = screenCenter.x - viewWidth/2;
	drawKeysRecPos.y = screenCenter.y - viewHeight/2;
	drawKeysRecPos.x += strZoomKeysWidth/2 + 10*guiScale;
	drawKeysRecPos.y += 80;
	drawRect( drawKeysRecPos, strZoomKeysWidth/2+10*guiScale, 15*guiScale);  

	doublePair drawNameRecPos;
	drawNameRecPos.x = screenCenter.x - viewWidth/2 + 50*guiScale;
	drawNameRecPos.y = drawKeysRecPos.y + 15*guiScale;
	float drawNameRecWidth = 100*guiScale;
	float drawNameRecHeight = names.size()*15*guiScale + 10*guiScale;
	drawNameRecPos.y += drawNameRecHeight;
	drawRect( drawNameRecPos, drawNameRecWidth, drawNameRecHeight );

	doublePair drawNamesPos;
	drawNamesPos.x = screenCenter.x - viewWidth/2;
	drawNamesPos.y = drawKeysRecPos.y + 40*guiScale;
	drawNamesPos.x += 20*guiScale;
	for (auto it = names.begin(); it != names.end(); it++) {
		setLastNameColor( (*it).c_str() , 1.0f );
		livingLifePage->hetuwDrawScaledHandwritingFont( (*it).c_str(), drawNamesPos, guiScale );
		drawNamesPos.y += 30*guiScale;
	}

	setDrawColor( 1, 1, 1, 1 );
	livingLifePage->hetuwDrawScaledHandwritingFont( strZoomKeys, drawKeysRecPos, guiScale, alignCenter );

	if (bDrawMouseOver) {
		doublePair drawMouseOverPos;
		float textWidth = livingLifePage->hetuwMeasureScaledHandwritingFont( drawMouseOver, guiScale ); 
		drawMouseOverPos.x = mouseX - textWidth/2;
		drawMouseOverPos.y = mouseY + 20*guiScale;
		setDrawColor( 0, 0, 0, 0.5 );
		doublePair bckgrRecPos;
		bckgrRecPos.x = mouseX;
		bckgrRecPos.y = mouseY + 20*guiScale;
		drawRect( bckgrRecPos, textWidth/2 + 10*guiScale, 15*guiScale );
		setDrawColor( 1, 1, 1, 1 );
		livingLifePage->hetuwDrawScaledHandwritingFont( drawMouseOver, drawMouseOverPos, guiScale );
	}
}

// Pulled from YumLife
static void tooltip(double recStartX, double recStartY, double recEndX, double recEndY, const char *text, float *rgba) {
	int mouseX, mouseY;
	HetuwMod::livingLifePage->hetuwGetMouseXY( mouseX, mouseY );
	if (   mouseX >= recStartX && mouseX <= recEndX
		&& mouseY >= recStartY && mouseY <= recEndY) {
		doublePair descDrawPos = { (double)mouseX, (double)mouseY };
		HetuwMod::drawTextWithBckgr( descDrawPos, text, rgba );
	}
}

void HetuwMod::drawPlayersInRangePanel() {
	int listSize = 0;
	for (size_t k=0; k < familiesInRange.size(); k++) {
		if (k != 0 && familiesInRange[k].count <= 0) continue;
		listSize++;
	}

	setDrawColor( 0, 0, 0, 0.8 );
	doublePair bckgrRecPos = lastScreenViewCenter;
	int bckgrRecWidthHalf = 140*guiScale;
	int bckgrRecHeightHalf = (int)(10 + listSize*12.5f + 12.5f)*guiScale;
	bckgrRecPos.x += viewWidth/2;
	bckgrRecPos.y += viewHeight/2;
	doublePair textPos = bckgrRecPos;
	bckgrRecPos.x -= bckgrRecWidthHalf;
	bckgrRecPos.y -= bckgrRecHeightHalf;
	drawRect( bckgrRecPos, bckgrRecWidthHalf, bckgrRecHeightHalf );

	drawSearchListTopY = bckgrRecPos.y - bckgrRecHeightHalf - (int)(10*guiScale);

	setDrawColor( 1, 1, 1, 1 );
	char text[64];
	textPos.y -= 20*guiScale;
	textPos.x -= 20*guiScale;
	
	if(lowPopActive) {
		setDrawColor( 1, 0.5f, 0.0f, 1 );
	}
	if (iDrawPlayersInRangePanel == 1) {
		if (playersInRangeNum < 10) snprintf(text, sizeof(text), "PLAYERS IN RANGE:   %d", playersInRangeNum);
		else if (playersInRangeNum < 100) snprintf(text, sizeof(text), "PLAYERS IN RANGE:  %d", playersInRangeNum);
		else snprintf(text, sizeof(text), "PLAYERS IN RANGE: %d", playersInRangeNum);
	} else {
		if (playersInRangeNum < 10) snprintf(text, sizeof(text), "PLAYERS ON SERVER:   %d", playersInRangeNum);
		else if (playersInRangeNum < 100) snprintf(text, sizeof(text), "PLAYERS ON SERVER:  %d", playersInRangeNum);
		else snprintf(text, sizeof(text), "PLAYERS ON SERVER: %d", playersInRangeNum);
	}
	livingLifePage->hetuwDrawScaledHandwritingFont( text, textPos, guiScale, alignRight );

	int mouseX, mouseY;
	livingLifePage->hetuwGetMouseXY( mouseX, mouseY );
	float recStartX = bckgrRecPos.x - bckgrRecWidthHalf;
	float recEndX = bckgrRecPos.x + bckgrRecWidthHalf;
	float recStartY, recEndY;

	float lineHeight = 25*guiScale;

	doublePair drawPos = { textPos.x, textPos.y };
	for (size_t k=0; k < familiesInRange.size(); k++) {
		const FamilyInRange &fam = familiesInRange[k];
		if (k != 0 && fam.count <= 0) continue;
		textPos.y -= lineHeight;
		setRaceColor(fam.race, 1.0f);
		snprintf( text, sizeof(text), "%s  F:%i  %i", fam.name.c_str(), fam.youngWomenCount, fam.count);
		livingLifePage->hetuwDrawScaledHandwritingFont( text, textPos, guiScale, alignRight );
	}

	recStartY = drawPos.y - lineHeight/2;
	recEndY = drawPos.y + lineHeight/2;
	float white[4] = {1, 1, 1, 1};
	tooltip(recStartX, recStartY, recEndX, recEndY, lowPopActive ? "LOW POP" : "HIGH POP", white);

	for (size_t k=0; k < familiesInRange.size(); k++) {
		const FamilyInRange &fam = familiesInRange[k];
		if (k != 0 && fam.count <= 0) continue;
		drawPos.y -= lineHeight;

		recStartY = drawPos.y - lineHeight/2;
		recEndY = drawPos.y + lineHeight/2;

		float rgba[4];
		getRaceColor(fam.race, rgba);
		snprintf( text, sizeof(text), "%s GEN:%i", getRaceName(fam.race), fam.generation);
		tooltip(recStartX, recStartY, recEndX, recEndY, text, rgba);
	}

}

// YummyLife: start searching for word and put it at the top of the history
void HetuwMod::addSearchWord( const char *word ) {
	addToSearchHistory(word);
	searchWordList.push_back(stringDuplicate(word));
	searchWordStartPos.push_back(new doublePair());
	searchWordEndPos.push_back(new doublePair());
	searchWordListDelete.push_back(false);
	setSearchArray();
}

// YummyLife: escape closes our search prompt, so the game should not also
// open the pause screen on that same press
bool HetuwMod::escapeConsumed() {
	return getSearchInput > 0 || coordInput != cim_none;
}

void HetuwMod::closeSearchInput() {
	getSearchInput = 0;
	bDrawInputString = false;
	searchHistorySelection = -1;
}

// YummyLife: remember the searches the player typed, newest first
void HetuwMod::addToSearchHistory( const char *word ) {
	if (searchHistoryMaxSize <= 0) return;

	for (unsigned i=0; i<searchHistory.size(); i++) {
		if (searchHistory[i] == word) {
			searchHistory.erase(searchHistory.begin()+i);
			break;
		}
	}

	searchHistory.insert(searchHistory.begin(), word);
	if ((int)searchHistory.size() > searchHistoryMaxSize) {
		searchHistory.resize(searchHistoryMaxSize);
	}
}

// dir 1 goes to older entries, dir -1 back to newer ones
// selection -1 means the text the player typed themselves
void HetuwMod::searchHistoryStep( int dir ) {
	if (searchHistory.size() == 0) return;

	int newSelection = searchHistorySelection + dir;
	if (newSelection < -1) newSelection = -1;
	if (newSelection > (int)searchHistory.size()-1) newSelection = searchHistory.size()-1;
	if (newSelection == searchHistorySelection) return;

	searchHistorySelection = newSelection;
	if (searchHistorySelection < 0) {
		tempInputString = "SEARCH: " + searchTypedString;
	} else {
		tempInputString = "SEARCH: " + searchHistory[searchHistorySelection];
	}
}

void HetuwMod::drawSearchHistory() {
	searchHistoryDrawPos.clear();
	if (searchHistory.size() == 0) return;

	int mouseX, mouseY;
	livingLifePage->hetuwGetMouseXY( mouseX, mouseY );

	double scale = customFont->hetuwGetScaleFactor();
	customFont->hetuwSetScaleFactor(scale * guiScale);

	float lineHeight = customFont->getFontHeight() * 1.1;
	float spaceWidth = customFont->hetuwGetSpaceWidth();

	float biggestTextWidth = 0;
	for (unsigned i=0; i<searchHistory.size(); i++) {
		float textWidth = customFont->measureString(searchHistory[i].c_str());
		if (textWidth > biggestTextWidth) biggestTextWidth = textWidth;
	}
	searchHistoryRecWidthHalf = (biggestTextWidth/2) + spaceWidth*2;
	searchHistoryRecHeightHalf = lineHeight/2;

	doublePair drawPos = lastScreenViewCenter;
	drawPos.y -= 14*guiScale + lineHeight; // just below the input string

	for (unsigned i=0; i<searchHistory.size(); i++) {
		bool selected = ((int)i == searchHistorySelection);

		if (selected) setDrawColor( 0.2, 0.5, 0.1, 0.9 );
		else setDrawColor( 0, 0, 0, 0.8 );
		drawRect( drawPos, searchHistoryRecWidthHalf, searchHistoryRecHeightHalf );

		if (selected) setDrawColor( 0.3, 1.0, 0, 1.0 );
		else setDrawColor( 0.7, 0.7, 0.7, 1.0 );
		customFont->drawString( searchHistory[i].c_str(), drawPos, alignCenter );

		// the mouse can pick an entry too, so highlight what it is over
		if (!selected
			&& mouseX >= drawPos.x-searchHistoryRecWidthHalf && mouseX <= drawPos.x+searchHistoryRecWidthHalf
			&& mouseY >= drawPos.y-searchHistoryRecHeightHalf && mouseY <= drawPos.y+searchHistoryRecHeightHalf) {
			setDrawColor( 1, 1, 1, 0.4 );
			drawRect( drawPos, searchHistoryRecWidthHalf, searchHistoryRecHeightHalf );
		}

		searchHistoryDrawPos.push_back( drawPos );
		drawPos.y -= lineHeight;
	}

	customFont->hetuwSetScaleFactor(scale);
}

// YummyLife: clicking a history entry while the search prompt is open
// left click searches an entry right away, right click only puts it in the
// input string so it can be edited first
// clicking anywhere else is left alone, the prompt is closed with ESC
bool HetuwMod::searchHistoryMouseDown( float mX, float mY ) {
	if (getSearchInput <= 0) return false;

	for (unsigned i=0; i<searchHistoryDrawPos.size(); i++) {
		doublePair pos = searchHistoryDrawPos[i];
		if (mX < pos.x-searchHistoryRecWidthHalf || mX > pos.x+searchHistoryRecWidthHalf) continue;
		if (mY < pos.y-searchHistoryRecHeightHalf || mY > pos.y+searchHistoryRecHeightHalf) continue;

		if (isLastMouseButtonRight()) {
			searchHistorySelection = i;
			tempInputString = "SEARCH: " + searchHistory[i];
		} else {
			string strSearch = searchHistory[i];
			closeSearchInput();
			addSearchWord(strSearch.c_str());
		}
		return true;
	}

	return false;
}

void HetuwMod::removeSearches( bool onlyLast ) {
	for (unsigned i=0; i<searchWordListDelete.size(); i++) {
		if (!onlyLast || i == searchWordListDelete.size()-1) searchWordListDelete[i] = true;
	}
}

// YummyLife:  how many searched objects are around, contained ones included
int HetuwMod::countSearchMatches() {
	int radius = 32;
	int count = 0;
	for (int x = ourLiveObject->xd - radius; x < ourLiveObject->xd + radius; x++) {
		for (int y = ourLiveObject->yd - radius; y < ourLiveObject->yd + radius; y++) {
			// off the loaded map, it would wrap onto another row
			int mapI = livingLifePage->hetuwGetMapI( x, y );
			if (mapI < 0) continue;

			int objId = livingLifePage->hetuwGetObjId( x, y );
			if (objId > 0 && objId < maxObjects && objIsBeingSearched[objId]) count++;

			for (int i=0; i < mMapContainedStacks[mapI].size(); i++) {
				int id = mMapContainedStacks[mapI].getElementDirect(i);
				if (id > 0 && id < maxObjects && objIsBeingSearched[id]) count++;
			}
			for (int i=0; i < mMapSubContainedStacks[mapI].size(); i++) {
				SimpleVector<int> *vec = mMapSubContainedStacks[mapI].getElement(i);
				for (int k=0; k < vec->size(); k++) {
					int id = vec->getElementDirect(k);
					if (id > 0 && id < maxObjects && objIsBeingSearched[id]) count++;
				}
			}
		}
	}
	return count;
}

void HetuwMod::drawSearchList() {
	int mouseX, mouseY;
	livingLifePage->hetuwGetMouseXY( mouseX, mouseY );

	for (unsigned i=0; i<searchWordList.size(); i++) {
		if (searchWordListDelete[i]) {
			//printf("hetuw searchWord delete %i. %s\n", i, searchWordList[i]);
			delete[] searchWordList[i];
			searchWordList.erase(searchWordList.begin()+i);
			delete searchWordStartPos[i];
			searchWordStartPos.erase(searchWordStartPos.begin()+i);
			delete searchWordEndPos[i];
			searchWordEndPos.erase(searchWordEndPos.begin()+i);
			searchWordListDelete.erase(searchWordListDelete.begin()+i);
			i--;
			setSearchArray();
		}
	}
	if (searchWordList.size() == 0) {
		resetObjectDrawScale();
		return;
	}

	char countText[32];
	snprintf(countText, sizeof(countText), "%d FOUND", countSearchMatches());

	float biggestTextWidth = livingLifePage->hetuwMeasureScaledHandwritingFont( countText, guiScale );
	for (unsigned i=0; i<searchWordList.size(); i++) {
		float textWidth = livingLifePage->hetuwMeasureScaledHandwritingFont( searchWordList[i], guiScale );
		if (textWidth > biggestTextWidth) biggestTextWidth = textWidth;
	}

	int bckgrRecWidthHalf = (int)(10)*guiScale+(biggestTextWidth/2);
	int bckgrRecHeightHalf = (int)(10 + (searchWordList.size()+1)*12.5f)*guiScale;

	doublePair bckgrRecPos = lastScreenViewCenter;
	if (iDrawPlayersInRangePanel > 0) {
		bckgrRecPos.y = drawSearchListTopY;
	} else {
		bckgrRecPos.y += viewHeight/2;
	}
	bckgrRecPos.x += viewWidth/2;
	doublePair textPos = bckgrRecPos;
	bckgrRecPos.x -= bckgrRecWidthHalf;
	bckgrRecPos.y -= bckgrRecHeightHalf;

	setDrawColor( 0, 0, 0, 0.8 );
	drawRect( bckgrRecPos, bckgrRecWidthHalf, bckgrRecHeightHalf );

	textPos.x -= 10*guiScale;
	textPos.y += 2*guiScale;
	setDrawColor( 1.0, 1.0, 1.0, 1.0 );
	textPos.y -= 25*guiScale;
	livingLifePage->hetuwDrawScaledHandwritingFont( countText, textPos, guiScale, alignRight );
	setDrawColor( 0.3, 1.0, 0, 1.0 );
	for (int k=0; (unsigned)k < searchWordList.size(); k++) {
		textPos.y -= 25*guiScale;
		livingLifePage->hetuwDrawScaledHandwritingFont( searchWordList[k], textPos, guiScale, alignRight );

		searchWordStartPos[k]->x = bckgrRecPos.x-bckgrRecWidthHalf-0*guiScale;
		searchWordEndPos[k]->x = bckgrRecPos.x+bckgrRecWidthHalf+0*guiScale;
		searchWordEndPos[k]->y = textPos.y+12.5*guiScale;
		searchWordStartPos[k]->y = textPos.y-12.5*guiScale;
	}
	for (int k=0; (unsigned)k < searchWordList.size(); k++) {
		if (mouseX >= searchWordStartPos[k]->x && mouseX <= searchWordEndPos[k]->x) {
			if (mouseY >= searchWordStartPos[k]->y && mouseY <= searchWordEndPos[k]->y) {
				setDrawColor( 1, 1, 1, 0.4 );
				hDrawRect( *searchWordStartPos[k], *searchWordEndPos[k] );
			}
		}
	}
}

void HetuwMod::drawAge() {
	setDrawColor( 0, 0, 0, 1 );
	doublePair drawPos;
	char sBuf[32];
	int age = (int)(ourAge*10);
	int ageDecimal = age - int(age*0.1)*10;
	age = (int)((age-ageDecimal)*0.1);
	snprintf(sBuf, sizeof(sBuf), "%c  %i.%i", ourGender, age, ageDecimal);
	drawPos = lastScreenViewCenter;
	drawPos.x += 220;
	drawPos.y -= viewHeight/2 - 25;
	livingLifePage->hetuwDrawWithHandwritingFont( sBuf, drawPos );
}

void HetuwMod::drawCords() {
	int x = round(ourLiveObject->currentPos.x+cordOffset.x);
	int y = round(ourLiveObject->currentPos.y+cordOffset.y);

	char sBufA[16];
	snprintf(sBufA, sizeof(sBufA), "%d", x );
	float textWidthA = livingLifePage->hetuwMeasureScaledHandwritingFont( sBufA, guiScale );
	char sBufB[16];
	snprintf(sBufB, sizeof(sBufB), "%d", y );
	float textWidthB = livingLifePage->hetuwMeasureScaledHandwritingFont( sBufB, guiScale );

	doublePair drawPosA = lastScreenViewCenter;
	doublePair drawPosB;
	drawPosA.x -= HetuwMod::viewWidth/2 - (20*guiScale);
	drawPosA.y += HetuwMod::viewHeight/2 - (40*guiScale);
	drawPosB.x = drawPosA.x + (20*guiScale) + textWidthA;
	drawPosB.y = drawPosA.y;

	doublePair drawPosC = drawPosA;
	drawPosC.x += textWidthA/2;
	doublePair drawPosD = drawPosB;
	drawPosD.x += textWidthB/2;
	setDrawColor( 0, 0, 0, 1 );
	drawRect( drawPosC, textWidthA/2 + 6*guiScale, 16*guiScale );
	drawRect( drawPosD, textWidthB/2 + 6*guiScale, 16*guiScale );

	if (x < 0) setDrawColor( 1, 0.8, 0, 1 );
	else setDrawColor( 0.2, 1, 0.2, 1 );
	livingLifePage->hetuwDrawScaledHandwritingFont( sBufA, drawPosA, guiScale );
	if (y < 0) setDrawColor( 1, 0.8, 0, 1 );
	else setDrawColor( 0.2, 1, 0.2, 1 );
	livingLifePage->hetuwDrawScaledHandwritingFont( sBufB, drawPosB, guiScale );
}

void HetuwMod::drawGrid() {
	setDrawColor( 0.0, 0.0, 0.0, 1.0 );
	doublePair drawPos = lastScreenViewCenter;
	float recWidth = 1*guiScale;
	float startX = drawPos.x - HetuwMod::viewWidth/2.0;
	float endX = drawPos.x + HetuwMod::viewWidth/2.0;
	float startY = drawPos.y - HetuwMod::viewHeight/2.0;
	float endY = drawPos.y + HetuwMod::viewHeight/2.0;
	int offsetX = fmod(startX, CELL_D)+(CELL_D/2.0);
	int offsetY = fmod(startY, CELL_D)+(CELL_D/2.0);
	drawPos.x = startX;
	drawPos.y = startY;
	for (float x = startX-offsetX; x < endX; x += CELL_D) {
		drawPos.x = x;
		drawRect( drawPos, recWidth, HetuwMod::viewHeight );
	}
	drawPos.x = startX;
	for (float y = startY-offsetY; y < endY; y += CELL_D) {
		drawPos.y = y;
		drawRect( drawPos, HetuwMod::viewWidth, recWidth );
	}
}

// YummyLife: the camera easing derives its speed from how fast the player is
// walking, so standing still - which is when you actually pan - leaves it at
// its slowest.  Scale it up for the duration of the pan and the trip back.
double HetuwMod::getCameraPanSpeedFactor() {
	if (!bCameraPanning && !bCameraPanReturning) return 1.0;
	return cameraPanSpeed;
}

// YummyLife: hold-to-pan.
void HetuwMod::startCameraPan() {
	if (bCameraPanning) return;
	bCameraPanning = true;
	bCameraPanReturning = false;
	cameraPanFixedBase = lastScreenViewCenter;
}

void HetuwMod::stopCameraPan() {
	bCameraPanning = false;
	bCameraPanReturning = cameraIsFixed;
}

doublePair HetuwMod::applyCameraPan( doublePair inTarget,
                                     bool inCameraFollowsPlayer ) {
	if (!bCameraPanning) {
		if (bCameraPanReturning) {
			// the camera was unfixed mid-return, so it can steer itself now
			if (inCameraFollowsPlayer) bCameraPanReturning = false;
			// close enough - the easing stops moving below a pixel or two anyway
			else if (fabs(lastScreenViewCenter.x - cameraPanFixedBase.x) < 2 &&
			         fabs(lastScreenViewCenter.y - cameraPanFixedBase.y) < 2) {
				bCameraPanReturning = false;
			}
			else return cameraPanFixedBase;
		}
		return inTarget;
	}

	// with a fixed camera there is no moving target to hang the offset off, so
	// we pan out from wherever the view was sitting when the key went down
	doublePair base = inCameraFollowsPlayer ? inTarget : cameraPanFixedBase;

	int mouseX, mouseY;
	livingLifePage->hetuwGetMouseXY( mouseX, mouseY );

	const float sensativityMultiplyer = 3;
	base.x += (mouseX - lastScreenViewCenter.x) * cameraPanSensitivity * sensativityMultiplyer;
	base.y += (mouseY - lastScreenViewCenter.y) * cameraPanSensitivity * sensativityMultiplyer;

	return base;
}

void HetuwMod::SetFixCamera(bool b) {
	cameraIsFixed = !b;
}

void HetuwMod::processArcReport(const char* data, string error) {
	if (error.length() > 0) {
		printf("hetuw processArcReport error: %s\n", error.c_str());
		return;
	}
	int arcTime;
	int scanCount = sscanf(data, "Current player arc has been going %d year", &arcTime);
	if (scanCount != 1) {
		printf("hetuw Warning: Could not get arc time from string\n");
		printf("hetuw string: %s\n", data);
		return;
	}
	arcRunningSince = time(NULL) - (arcTime*60);
}

string HetuwMod::getArcTimeStr() {
	if (arcRunningSince < 0) return "";
	int timeDiff = (int)(time(NULL) - arcRunningSince);
	int days = timeDiff/60/60/24;
	int hours = (timeDiff/60/60) - (days*24);
	int minutes = timeDiff % 60;
	if (days > 0) {
		return to_string(days)+" DAYS "+to_string(hours)+" HOURS ";
	} else {
		if (hours > 0) {
			return to_string(hours)+" HOURS "+to_string(minutes)+" MINUTES";
		} else return to_string(minutes)+" MINUTEs";
	}
}

doublePair HetuwMod::drawLeftTextWithBckgr(doublePair pos, const char* text, float r, float g, float b) {
	float textWidth = customFont->measureString(text);
	float lineHeight = customFont->getFontHeight() * 1.1;
	float spaceWidth = customFont->hetuwGetSpaceWidth();
	doublePair recPos = pos;
	recPos.x += textWidth/2;
	setDrawColor( 0, 0, 0, 0.75 );
	drawRect( recPos, (textWidth/2) + spaceWidth*2, lineHeight/2 );
	setDrawColor( r, g, b, 1 );
	customFont->drawString( text, pos, alignLeft );
	pos.y -= lineHeight;
	return pos;
}

void HetuwMod::setHelpColorNormal() {
	setDrawColor( 1.0f, 1.0f, 1.0f, 1 );
}

void HetuwMod::setHelpColorSpecial() {
	setDrawColor( colorRainbow->color[0], 0.5f, colorRainbow->color[2], 1 );
}

void HetuwMod::drawHelp() {
	float guiScale = (guiScaleRaw+0.1) * zoomScale;
	char str[256] = "";
	setDrawColor( 0, 0, 0, 0.8 );
	drawRect( lastScreenViewCenter, viewWidth/2, viewHeight/2 );

	setHelpColorNormal();

	double lineHeight = 30*guiScale;

	doublePair drawPos = lastScreenViewCenter;
	drawPos.x -= viewWidth/2 - 20*guiScale;
	drawPos.y += viewHeight/2 - 30*guiScale;
	char serverIPupperCase[128];
	strToUpper(serverIP, serverIPupperCase, 128);
	snprintf(str, sizeof(str), "%s:%d", serverIPupperCase, serverPort);
	livingLifePage->hetuwDrawScaledHandwritingFont( str, drawPos, guiScale );

	// emotion words
	drawPos = lastScreenViewCenter;
	drawPos.x -= viewWidth/2 - 20*guiScale;
	drawPos.y += viewHeight/2 - 80*guiScale;
	SimpleVector<Emotion> emotions = hetuwGetEmotions();
	int j = 0;
	for (int i = 0; i < emotions.size(); i++) {
		char *emote = emotions.getElement(i)->triggerWord;
		if (strstr(emote, "/")) {
			if (j < 10) {
				snprintf(str, sizeof(str), " %i: %s", j++, emote);
			} else {
				snprintf(str, sizeof(str), "F%i: %s", j++ - 9, emote);
			}
			livingLifePage->hetuwDrawScaledHandwritingFont( str, drawPos, guiScale );
			drawPos.y -= lineHeight;
		}
	}
	drawPos.y -= lineHeight;
	livingLifePage->hetuwDrawScaledHandwritingFont( "PRESS NUMBER KEY FOR SHORT EMOTE", drawPos, guiScale );
	drawPos.y -= lineHeight;
	livingLifePage->hetuwDrawScaledHandwritingFont( "WRITE EMOTE FOR PERMANENT EMOTE", drawPos, guiScale );
	drawPos.y -= lineHeight;

	drawPos.y -= lineHeight;
	snprintf(str, sizeof(str), "YOU CAN CHANGE KEYS AND SETTINGS BY MODIFYING THE YUMMYLIFE.CFG FILE");
	livingLifePage->hetuwDrawScaledHandwritingFont( str, drawPos, guiScale );
	drawPos.y -= lineHeight;

	drawPos = lastScreenViewCenter;
	drawPos.x -= viewWidth/2 - 250*guiScale;
	drawPos.y += viewHeight/2 - 80*guiScale;

	livingLifePage->hetuwDrawScaledHandwritingFont( "= MAKE SCREENSHOT", drawPos, guiScale );
	drawPos.y -= lineHeight;

	setHelpColorSpecial();
	snprintf(str, sizeof(str), "%c TOGGLE SHOW HELP", toupper(charKey_ShowHelp));
	livingLifePage->hetuwDrawScaledHandwritingFont( str, drawPos, guiScale );
	drawPos.y -= lineHeight;

	if (cameraIsFixed) setHelpColorSpecial();
	else setHelpColorNormal();
	snprintf(str, sizeof(str), "%c TOGGLE FIX CAMERA", toupper(charKey_FixCamera));
	livingLifePage->hetuwDrawScaledHandwritingFont( str, drawPos, guiScale );
	drawPos.y -= lineHeight;

	if (bCameraPanning) setHelpColorSpecial();
	else setHelpColorNormal();
	snprintf(str, sizeof(str), "%c HOLD TO PAN CAMERA WITH MOUSE", toupper(charKey_CameraPan));
	livingLifePage->hetuwDrawScaledHandwritingFont( str, drawPos, guiScale );
	drawPos.y -= lineHeight;

	if (iDrawNames > 0) setHelpColorSpecial();
	else setHelpColorNormal();
	snprintf(str, sizeof(str), "%c TOGGLE SHOW NAMES", toupper(charKey_ShowNames));
	livingLifePage->hetuwDrawScaledHandwritingFont( str, drawPos, guiScale );
	drawPos.y -= lineHeight;

	if (HetuwMod::bShowChatLog) setHelpColorSpecial();
	else setHelpColorNormal();
	snprintf(str, sizeof(str), "%c TOGGLE CHAT LOG", toupper(charKey_ShowChatLog));
	livingLifePage->hetuwDrawScaledHandwritingFont( str, drawPos, guiScale );
	drawPos.y -= lineHeight;

	if (iShowObjectTimers > 0) setHelpColorSpecial();
	else setHelpColorNormal();
	const char *timerModeStr = iShowObjectTimers == 2 ? "HOVER" : (iShowObjectTimers == 1 ? "ALWAYS" : "NONE");
	snprintf(str, sizeof(str), "%c OBJECT TIMERS: %s", toupper(charKey_TeachLanguage), timerModeStr);
	livingLifePage->hetuwDrawScaledHandwritingFont( str, drawPos, guiScale );
	drawPos.y -= lineHeight;

	if (bDrawCords) setHelpColorSpecial();
	else setHelpColorNormal();
	snprintf(str, sizeof(str), "%c TOGGLE SHOW CORDS", toupper(charKey_ShowCords));
	livingLifePage->hetuwDrawScaledHandwritingFont( str, drawPos, guiScale );
	drawPos.y -= lineHeight;

	if (iDrawPlayersInRangePanel > 0) setHelpColorSpecial();
	else setHelpColorNormal();
	snprintf(str, sizeof(str), "%c TOGGLE SHOW PLAYERS IN RANGE", toupper(charKey_ShowPlayersInRange));
	livingLifePage->hetuwDrawScaledHandwritingFont( str, drawPos, guiScale );
	drawPos.y -= lineHeight;

	if (bDrawHomeCords) setHelpColorSpecial();
	else setHelpColorNormal();
	snprintf(str, sizeof(str), "%c TOGGLE SHOW HOME CORDS", toupper(charKey_ShowHomeCords));
	livingLifePage->hetuwDrawScaledHandwritingFont( str, drawPos, guiScale );
	drawPos.y -= lineHeight;

	if (bDrawHostileTiles) setHelpColorSpecial();
	else setHelpColorNormal();
	snprintf(str, sizeof(str), "%c TOGGLE SHOW HOSTILE TILES", toupper(charKey_ShowHostileTiles));
	livingLifePage->hetuwDrawScaledHandwritingFont( str, drawPos, guiScale );
	drawPos.y -= lineHeight;

	if (bxRay) setHelpColorSpecial();
	else setHelpColorNormal();
	snprintf(str, sizeof(str), "%c X-RAY VISION", toupper(charKey_xRay));
	livingLifePage->hetuwDrawScaledHandwritingFont( str, drawPos, guiScale );
	drawPos.y -= lineHeight;

	if (bDrawYum) setHelpColorSpecial();
	else setHelpColorNormal();
	snprintf(str, sizeof(str), "%c FIND YUM", toupper(charKey_FindYum));
	livingLifePage->hetuwDrawScaledHandwritingFont( str, drawPos, guiScale );
	drawPos.y -= lineHeight;

	if (bDrawGrid) setHelpColorSpecial();
	else setHelpColorNormal();
	snprintf(str, sizeof(str), "%c SHOW GRID", toupper(charKey_ShowGrid));
	livingLifePage->hetuwDrawScaledHandwritingFont( str, drawPos, guiScale );
	drawPos.y -= lineHeight;

	setHelpColorNormal();

	snprintf(str, sizeof(str), "%c - USE SHORTS POCKET", toupper(charKey_Pocket));
	livingLifePage->hetuwDrawScaledHandwritingFont( str, drawPos, guiScale );
	drawPos.y -= lineHeight;

	snprintf(str, sizeof(str), "SHIFT+%c - USE APRON POCKET", toupper(charKey_Pocket));
	livingLifePage->hetuwDrawScaledHandwritingFont( str, drawPos, guiScale );
	drawPos.y -= lineHeight;

	if (minitechEnabled) {
		drawPos.y -= lineHeight;

		snprintf(str, sizeof(str), "%c TOGGLE CRAFTING GUIDE", toupper(charKey_Minitech));
		livingLifePage->hetuwDrawScaledHandwritingFont( str, drawPos, guiScale );
		drawPos.y -= lineHeight;
		snprintf(str, sizeof(str), "CTRL+%c TOGGLE MAKE/USE", toupper(charKey_Minitech));
		livingLifePage->hetuwDrawScaledHandwritingFont( str, drawPos, guiScale );
		drawPos.y -= lineHeight;
	}

	// YummyLife ...
	drawPos.y -= lineHeight;

	snprintf(str, sizeof(str), "/AFK - START AFK AUTO EAT");
	livingLifePage->hetuwDrawScaledHandwritingFont( str, drawPos, guiScale );
	drawPos.y -= lineHeight;
	// ...

	drawPos = lastScreenViewCenter;
	drawPos.x -= viewWidth/2 - 640*guiScale;
	drawPos.y += viewHeight/2 - 80*guiScale;

	snprintf(str, sizeof(str), "%c - USE BACKPACK", toupper(charKey_Backpack));
	livingLifePage->hetuwDrawScaledHandwritingFont( str, drawPos, guiScale );
	drawPos.y -= lineHeight;
	snprintf(str, sizeof(str), "SHIFT+%c - USE BACKPACK", toupper(charKey_Backpack));
	livingLifePage->hetuwDrawScaledHandwritingFont( str, drawPos, guiScale );
	drawPos.y -= lineHeight;
	snprintf(str, sizeof(str), "%c - TAKE OFF BACKPACK", toupper(charKey_TakeOffBackpack));
	livingLifePage->hetuwDrawScaledHandwritingFont( str, drawPos, guiScale );
	drawPos.y -= lineHeight;
	snprintf(str, sizeof(str), "%c - EAT / PUT CLOTHES ON", toupper(charKey_Eat));
	livingLifePage->hetuwDrawScaledHandwritingFont( str, drawPos, guiScale );
	drawPos.y -= lineHeight;
	snprintf(str, sizeof(str), "%c - PICK UP / DROP BABY", toupper(charKey_Baby));
	livingLifePage->hetuwDrawScaledHandwritingFont( str, drawPos, guiScale );
	drawPos.y -= lineHeight;
	snprintf(str, sizeof(str), "%c%c%c%c - MOVE", toupper(charKey_Up), toupper(charKey_Left), toupper(charKey_Down), toupper(charKey_Right));
	livingLifePage->hetuwDrawScaledHandwritingFont( str, drawPos, guiScale );
	drawPos.y -= lineHeight;
	snprintf(str, sizeof(str), "SHIFT+%c%c%c%c - USE/PICK UP ITEM", toupper(charKey_Up), toupper(charKey_Left), toupper(charKey_Down), toupper(charKey_Right));
	livingLifePage->hetuwDrawScaledHandwritingFont( str, drawPos, guiScale );
	drawPos.y -= lineHeight;
	snprintf(str, sizeof(str), "CTRL+%c%c%c%c - DROP / PICK ITEM FROM CONTAINER", toupper(charKey_Up), toupper(charKey_Left), toupper(charKey_Down), toupper(charKey_Right));
	livingLifePage->hetuwDrawScaledHandwritingFont( str, drawPos, guiScale );
	drawPos.y -= lineHeight;
	snprintf(str, sizeof(str), "ALT+%c%c%c%c - SWAP ITEM (WITH CONTAINER)", toupper(charKey_Up), toupper(charKey_Left), toupper(charKey_Down), toupper(charKey_Right));
	livingLifePage->hetuwDrawScaledHandwritingFont( str, drawPos, guiScale );
	drawPos.y -= lineHeight;
	if (charKey_TileStandingOn == ' ') snprintf(str, sizeof(str), "SPACE - USE/PICK UP ITEM ON THE TILE YOU ARE STANDING ON");
	else snprintf(str, sizeof(str), "%c - USE/PICK UP ITEM ON THE TILE YOU ARE STANDING ON", toupper(charKey_TileStandingOn));
	livingLifePage->hetuwDrawScaledHandwritingFont( str, drawPos, guiScale );
	drawPos.y -= lineHeight;
	if (charKey_TileStandingOn == ' ') snprintf(str, sizeof(str), "CTRL+SPACE - DROP / PICK ITEM FROM CONTAINER");
	else snprintf(str, sizeof(str), "CTRL+%c - DROP / PICK ITEM FROM CONTAINER", toupper(charKey_TileStandingOn));
	livingLifePage->hetuwDrawScaledHandwritingFont( str, drawPos, guiScale );
	drawPos.y -= lineHeight;
	if (charKey_TileStandingOn == ' ') snprintf(str, sizeof(str), "ALT+SPACE - SWAP ITEM (WITH CONTAINER)");
	else snprintf(str, sizeof(str), "ALT+%c - SWAP ITEM (WITH CONTAINER)", toupper(charKey_TileStandingOn));
	livingLifePage->hetuwDrawScaledHandwritingFont( str, drawPos, guiScale );
	drawPos.y -= lineHeight;
	livingLifePage->hetuwDrawScaledHandwritingFont( "LEFTARROWKEY ZOOM IN", drawPos, guiScale );
	drawPos.y -= lineHeight;
	livingLifePage->hetuwDrawScaledHandwritingFont( "RIGHTARROWKEY ZOOM OUT", drawPos, guiScale );
	drawPos.y -= lineHeight;
	livingLifePage->hetuwDrawScaledHandwritingFont( "CTRL+ARROWKEYS SCALE GUI", drawPos, guiScale );
	drawPos.y -= lineHeight;
	snprintf(str, sizeof(str), "%c - REMEMBER CORDS WITH A NAME", toupper(charKey_CreateHome));
	livingLifePage->hetuwDrawScaledHandwritingFont( str, drawPos, guiScale );
	drawPos.y -= lineHeight;
	snprintf(str, sizeof(str), "SHIFT+%c - REMEMBER CUSTOM CORDS", toupper(charKey_CreateHome));
	livingLifePage->hetuwDrawScaledHandwritingFont( str, drawPos, guiScale );
	drawPos.y -= lineHeight;
	snprintf(str, sizeof(str), "CTRL+SHIFT+%c - REMEMBER GLOBAL CORDS", toupper(charKey_CreateHome));
	livingLifePage->hetuwDrawScaledHandwritingFont( str, drawPos, guiScale );
	drawPos.y -= lineHeight;
	snprintf(str, sizeof(str), "SHIFT+%c - RESET CORDS TO WHERE YOU ARE STANDING", toupper(charKey_ShowCords));
	livingLifePage->hetuwDrawScaledHandwritingFont( str, drawPos, guiScale );
	drawPos.y -= lineHeight;

	if (searchWordList.size() > 0) setHelpColorSpecial();
	else setHelpColorNormal();
	snprintf(str, sizeof(str), "%c - SEARCH FOR AN OBJECT", toupper(charKey_Search));
	livingLifePage->hetuwDrawScaledHandwritingFont( str, drawPos, guiScale );
	drawPos.y -= lineHeight;
	setHelpColorNormal();
	snprintf(str, sizeof(str), "SHIFT+%c - DELETE LAST SEARCH WORD", toupper(charKey_Search));
	livingLifePage->hetuwDrawScaledHandwritingFont( str, drawPos, guiScale );
	drawPos.y -= lineHeight;

	snprintf(str, sizeof(str), "CTRL+MOUSECLICK - TILE BASED CLICK");
	livingLifePage->hetuwDrawScaledHandwritingFont( str, drawPos, guiScale );
	drawPos.y -= lineHeight;

	snprintf(str, sizeof(str), "SHIFT+M - OPEN PLAYER MAP");
	livingLifePage->hetuwDrawScaledHandwritingFont( str, drawPos, guiScale );
	drawPos.y -= lineHeight;

	if (connectedToMainServer && arcRunningSince > 0) {
		drawPos = lastScreenViewCenter;
		drawPos.x += viewWidth/2 - 440*guiScale;
		drawPos.y += viewHeight/2 - 30*guiScale;
		snprintf(str, sizeof(str), "MAP RUNNING SINCE: %s", getArcTimeStr().c_str());
		livingLifePage->hetuwDrawScaledHandwritingFont( str, drawPos, guiScale );
	}
}

// YummyLife baby feed timers: the server never shares other players' hunger,
// but feeding events ARE visible: justAte in PUs, nursing while held by a
// fertile woman, and babies are born full. Track "seconds since last fed".

// called from the PU handler whenever any player is seen eating
void HetuwMod::onPlayerJustAte(int playerID) {
	if (babyLastFedTime.find(playerID) != babyLastFedTime.end()) {
		babyLastFedTime[playerID] = game_getCurrentTime();
	}
}

void HetuwMod::stepBabyFeedTimers() {
	if (!gameObjects) return;
	if (stepCount % 15 != 0) return;
	double now = game_getCurrentTime();
	for (int i=0; i<gameObjects->size(); i++) {
		LiveObject *o = gameObjects->getElement(i);
		double age = livingLifePage->hetuwGetAge(o);
		if (age >= 3 || o->finalAgeSet) {
			babyLastFedTime.erase(o->id);
			continue;
		}
		if (o->heldByAdultID > 0) {
			LiveObject *holder = livingLifePage->getLiveObject(o->heldByAdultID);
			if (holder != NULL) {
				ObjectRecord *d = getObject(holder->displayID);
				double hAge = livingLifePage->hetuwGetAge(holder);
				if (d != NULL && !d->male && hAge >= 14 && hAge < 40) {
					babyLastFedTime[o->id] = now; // being nursed
					continue;
				}
			}
		}
		// first sighting: babies are born full
		if (babyLastFedTime.find(o->id) == babyLastFedTime.end())
			babyLastFedTime[o->id] = now;
	}
}

void HetuwMod::drawBabyFeedTimers() {
	if (babyLastFedTime.empty()) return;
	double now = game_getCurrentTime();
	float ts = getQolTextScale();
	for (auto &p : babyLastFedTime) {
		LiveObject *o = livingLifePage->getLiveObject(p.first);
		if (o == NULL) continue;
		if (o->heldByAdultID > 0) continue; // being carried right now
		if (o->hide || o->outOfRange || !o->allSpritesLoaded) continue;

		int secs = (int)(now - p.second);
		if (secs < 0) secs = 0;
		char sBuf[16];
		if (secs > 99) snprintf(sBuf, sizeof(sBuf), "99+S");
		else snprintf(sBuf, sizeof(sBuf), "%dS", secs);

		doublePair pos;
		pos.x = o->currentPos.x * CELL_D;
		pos.y = o->currentPos.y * CELL_D - 10;
		float w = livingLifePage->hetuwMeasureScaledHandwritingFont( sBuf, ts );
		setDrawColor( 0, 0, 0, 0.7 );
		drawRect( pos, w/2 + 4*ts, 13*ts );
		if (secs < 20) setDrawColor( 0.3, 1, 0.3, 1 );
		else if (secs < 40) setDrawColor( 1, 0.9, 0.3, 1 );
		else setDrawColor( 1, 0.3, 0.3, 1 );
		livingLifePage->hetuwDrawScaledHandwritingFont( sBuf, pos, ts, alignCenter );
	}
}

// YummyLife: numeric temperature + label, inked onto the vanilla gui panel
// the same way the age readout is
void HetuwMod::drawTempReadout() {
	float heat = ourLiveObject->heat;
	if (heat < 0) return;
	int pct = (int)(heat * 100 + 0.5f);
	const char *label;
	if (heat < 0.15) label = "FREEZING";
	else if (heat < 0.45) label = "COLD";
	else if (heat <= 0.55) label = "PERFECT";
	else if (heat <= 0.85) label = "HOT";
	else label = "BURNING";

	char sBuf[32];
	snprintf(sBuf, sizeof(sBuf), "%d%% %s", pct, label);
	doublePair drawPos = lastScreenViewCenter;
	// centred above the panel art's handwritten TEMP. METER label
	// (screen x +373..+471); x +480..+607 is the bar, where the
	// sliding arrow would collide with the number
	drawPos.x += 422;
	drawPos.y -= viewHeight/2 - 44;
	setDrawColor( 0, 0, 0, 1 );
	livingLifePage->hetuwDrawScaledHandwritingFont( sBuf, drawPos, 0.72, alignCenter );
}

// YummyLife: hovering a container lists its contents next to the cursor
void HetuwMod::drawContainerPeek() {
	if (iContainerPeekMode == 1 && !isShiftKeyDown() && !isControlKeyDown()) {
		return;
	}

	if (livingLifePage->hetuwGetHoveredObjectID() <= 0) return;

	int mouseX, mouseY;
	livingLifePage->hetuwGetMouseXY( mouseX, mouseY );

	int tileX, tileY;
	livingLifePage->hetuwGetHoveredObjectTile( tileX, tileY );

	SimpleVector<int> contained;
	livingLifePage->hetuwGetContained( tileX, tileY, &contained );
	if (contained.size() == 0) return;

	// aggregate counts, preserving first-seen order
	std::vector<std::pair<int,int>> counts;
	for (int i=0; i<contained.size(); i++) {
		int id = contained.getElementDirect(i);
		if (id < 0) id = -id; // sub-container ids can arrive negated
		bool found = false;
		for (unsigned k=0; k<counts.size(); k++) {
			if (counts[k].first == id) { counts[k].second++; found = true; break; }
		}
		if (!found) counts.push_back(std::make_pair(id, 1));
	}

	// collect the content lines first (same strings as before)
	std::vector<std::string> lines;
	std::vector<bool> lineIsMore;
	char line[96];
	const unsigned maxLines = 10;
	for (unsigned k=0; k<counts.size() && k<maxLines; k++) {
		ObjectRecord *o = getObject(counts[k].first);
		if (o == NULL || o->description == NULL) continue;
		char descr[64];
		objGetDescrWithoutHashtag(o->description, descr, sizeof(descr));
		char upper[64];
		strToUpper(descr, upper, sizeof(upper));
		snprintf(line, sizeof(line), "%d X %s", counts[k].second, upper);
		lines.push_back(line);
		lineIsMore.push_back(false);
	}
	if (counts.size() > maxLines) {
		snprintf(line, sizeof(line), "+%d MORE", (int)(counts.size() - maxLines));
		lines.push_back(line);
		lineIsMore.push_back(true);
	}
	if (lines.empty()) return;

	// chalk-tooltip style, one call per line, stacked downward
	// below the hover-name tooltip
	FloatColor bgColor = { 0.05, 0.05, 0.05, 1.0 };
	FloatColor whiteColor = { 1, 1, 1, 1 };
	FloatColor grayColor = { 0.7, 0.7, 0.7, 1 };

	doublePair pos = { mouseX + 22*guiScale, mouseY - 48*guiScale };
	for (unsigned k=0; k<lines.size(); k++) {
		FloatColor *txtColor = lineIsMore[k] ? &grayColor : &whiteColor;
		livingLifePage->drawChalkBackgroundString( pos, lines[k].c_str(), 1.0, 100000.0, NULL, -1, &bgColor, txtColor, true );
		pos.y -= 30*guiScale;
	}
}

// YummyLife: hovering a multi-use object shows how many uses are left
// (use-dummy index is client-side data that vanilla never displays)
void HetuwMod::drawUsesRemaining() {
	int objId = livingLifePage->hetuwGetHoveredObjectID();
	if (objId <= 0) return;

	int mouseX, mouseY;
	livingLifePage->hetuwGetMouseXY( mouseX, mouseY );

	ObjectRecord *o = getObject(objId);
	if (o == NULL) return;

	int remaining = -1;
	int total = -1;
	if (o->isUseDummy) {
		ObjectRecord *parent = getObject(o->useDummyParent);
		if (parent == NULL) return;
		total = parent->numUses;
		remaining = o->thisUseDummyIndex + 1; // dummy_1 (index 0) = 1 use left
	} else if (o->numUses > 1) {
		total = o->numUses;
		remaining = total;
	}
	if (total <= 1 || remaining < 0) return;

	char sBuf[32];
	snprintf(sBuf, sizeof(sBuf), "%d/%d USES", remaining, total);

	float ratio = remaining / (float)total;
	FloatColor bgColor = { 0.05, 0.05, 0.05, 1.0 };
	FloatColor txtColor;
	if (ratio > 0.5) txtColor = { 0.3, 1, 0.3, 1 };
	else if (remaining > 1) txtColor = { 1, 0.9, 0.3, 1 };
	else txtColor = { 1, 0.4, 0.3, 1 };

	doublePair pos = { mouseX + 22*guiScale, mouseY - 48*guiScale };
	livingLifePage->drawChalkBackgroundString( pos, sBuf, 1.0, 100000.0, NULL, -1, &bgColor, &txtColor, true );
}

void HetuwMod::drawHungerWarning() {
	if ( ourLiveObject->foodStore + livingLifePage->hetuwGetYumBonus() <= 2 && ourLiveObject->maxFoodCapacity > 8) {
		float alpha = ( 1 - (ourLiveObject->foodStore / 8.0) ) * 0.3;
		doublePair startPos = livingLifePage->hetuwGetLastScreenViewCenter();
		setDrawColor( 1, 0, 0, alpha );
		drawRect( startPos, viewWidth * guiScale, viewHeight * guiScale );
	}
}

// Note that this is triggered any time we find out a life failed to start or
// ended; it can be called repeatedly without us seeing any successful
// connections or births between.
void HetuwMod::onNotLiving() {
	// not used yet :)
}

void HetuwMod::onDropSent() {
	pendingDropAcknowledgement = true;
}

void HetuwMod::onHoldingChange(int previous, int current) {
	/* We can't just check for current == 0 because dropping into a bp/pocket
	 * swaps. This isn't perfect, since it's possible we're seeing a PU from
	 * a past action if there's enough lag; if the server doesn't coalesce
	 * updates, this could potentially be improved by making this a counter. */
	pendingDropAcknowledgement = false;
}

void HetuwMod::onLowPopChange(bool lowPop) {
	lowPopActive = lowPop;
}

void HetuwMod::autoNameBB() {
	static bool autoNaming = false;
	static string yourSon;
	static string yourDaughter;

	if (autoNameMode == NAME_MODE_NONE) {
		return;
	}

	if (yourSon.empty()) {
		yourSon = translate("your");
		yourSon += " ";
		yourSon += translate("son");
	}
	if (yourDaughter.empty()) {
		yourDaughter = translate("your");
		yourDaughter += " ";
		yourDaughter += translate("daughter");
	}

	if (ourLiveObject->holdingID >= 0) {
		autoNaming = false;
		return;
	}

	if (autoNaming) return;

	int bbID = -ourLiveObject->holdingID;
	LiveObject *bb = livingLifePage->getLiveObject(bbID);
	if (bb == NULL) return;

	/* no need to name this bb */
	if (bb->name != NULL && 0 != bb->name[0]) return;

	/* we're not related */
	if (bb->relationName == NULL) return;

	bool male;
	if (yourSon == bb->relationName) {
		male = true;
	} else if (yourDaughter == bb->relationName) {
		male = false;
	} else {
		// not our child
		return;
	}

	vector<string> &names = male ? autoMaleNames : autoFemaleNames;
	size_t &nextIndex = male ? autoMaleNameIndex : autoFemaleNameIndex;

	if (names.empty()) return;

	stringstream ss(ourLiveObject->name == NULL ? "" : ourLiveObject->name);
	string ourFirstName, ourLastName;
	ss >> ourFirstName >> ourLastName;

	std::string foundName;
	for (size_t off = 0; off < names.size(); off++) {
		size_t i = (nextIndex + off) % names.size();
		std::string firstName = names[i];
		ss.str("");
		ss.clear();
		ss << firstName;
		if (!ourLastName.empty()) {
			ss << ' ' << ourLastName;
		}
		std::string name = ss.str();
		if (!namesSeen.count(name)) {
			foundName = firstName;
			nextIndex = i + 1;
			break;
		}
	}

	if (foundName.empty()) {
		return;
	}

	autoNaming = true;
	ss.str("");
	ss.clear();
	ss << "YOU ARE " << foundName;
	Say(ss.str().c_str());
}
