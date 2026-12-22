#ifdef MOBILE
#include "android/compat/androidApp.h"
#endif
#include "phex.h"

#include <string>
#include <sstream>
#include <vector>
#include <unordered_map>

#include "minorGems/crypto/hashes/sha1.h"

#include "hetuwmod.h"
#include "LivingLifePage.h"
#include "accountHmac.h"
#include "hetuwFont.h"
#include "yummyGPS.h"
#include "yummyLife.h"
#include "fitnessScore.h"
#include "voiceChat.h"
#include "voicePanel.h"

#define ALWAYS_RECONNECT_PHEX_ON_BIRTH true

TCPConnection Phex::tcp;
bool Phex::bSendFirstMsg = true;
bool Phex::lifeStarted = false;

std::unordered_map<std::string, Phex::ServerCommand> Phex::serverCommands;
std::unordered_map<std::string, Phex::ChatCommand> Phex::chatCommands;

int Phex::phexServerVersion = 7; // YummyLife: assume version 7 until we receive a version command

char Phex::chatServerCmdChar = '/';

char Phex::chatCmdChar = '.';
std::string Phex::strCmdChar;

std::string Phex::publicHash = "";
std::unordered_map<std::string, Phex::User> Phex::users;
std::unordered_map<int, std::string> Phex::playerIdToHash;
std::unordered_map<int, Phex::LifeProfile> Phex::lifeIdToProfiles;
std::unordered_set<std::string> Phex::blockedUsers;

bool Phex::hasFocus = false;
bool Phex::isMinimized = false;
bool Phex::bDrawRecInput = false;

double Phex::textScale = 0.6;

double Phex::textInRecPaddingX;
double Phex::textInRecPaddingY;

double Phex::recBckgr[4];
double Phex::recBckgrBig[4];
float Phex::colorRecBckgr[4];
float Phex::colorRecBckgrHighlight[4];

double Phex::recInput[4];
float Phex::colorRecInput[4];
Phex::Text Phex::inputText;

float Phex::colorWhite[4];
float Phex::colorNamesInChat[4];
float Phex::colorCmdMessage[4];
float Phex::colorCmdInGameNames[4];
float Phex::colorCmdMessageError[4];
float Phex::colorChatBorder[4];
std::string Phex::colorCodeWhite;
std::string Phex::colorCodeNamesInChat;
std::string Phex::colorCodeCmdMessage;
std::string Phex::colorCodeCmdInGameNames;
std::string Phex::colorCodeCmdMessageError;

float Phex::colorButPhexOffline[4];
float Phex::colorButPhexConnecting[4];
float Phex::colorButPhexOnline[4];

constexpr int Phex::CMD_MSG_ERROR;
bool Phex::userNameWasChanged = false;

std::string Phex::channelName = "";

double Phex::butHeight = 0.04;
double Phex::butBorderSize = 0.004;
std::vector<Phex::Button*> Phex::buttons;
Phex::Button Phex::butPhex;
Phex::Button Phex::butVoice;
Phex::Button Phex::butPhexBar;
Phex::Button Phex::butVoiceBar;
// while chat shows, PH and VC become a thin bar under it
static const double BAR_HEIGHT = 0.016;
static bool panelIdle = true;    // minimized with nothing to show
Phex::Button Phex::butTurnOff;
Phex::Button Phex::butMinimize;
Phex::Button Phex::butMaximize;

Phex::PhexTitleText Phex::titleText;
double Phex::recLineBelowTitle[4];
Phex::Text Phex::textHotKeyInfo;
double Phex::recLineBelowHotKey[4];

HetuwFont *Phex::mainFont = NULL;
double Phex::mainFontScaleFactor = 16;

Phex::ChatWindow Phex::mainChatWindow;

HetuwMod::KeyHandler Phex::keyHandler(&onKey);

bool Phex::allowServerCoords = true;

std::string Phex::forceChannel = "";

bool Phex::bSendFakeLife = false;

bool Phex::beenPoked;
std::string Phex::lastPokeHash;

bool Phex::sendBiomeDataActive;
char Phex::biomeChunksSent[biomeChunksSentSize][biomeChunksSentSize];
HetuwMod::IntervalTimed Phex::intervalSendBiomeData = HetuwMod::IntervalTimed(1.0);
std::vector<float*> Phex::biomeChunksDrawRecs;

bool Phex::sendPositionActive;
HetuwMod::IntervalTimed Phex::intervalSendPosition = HetuwMod::IntervalTimed(3.0);
int Phex::lastPositionSentX;
int Phex::lastPositionSentY;

bool Phex::sendCurseNamesActive;
HetuwMod::IntervalTimed Phex::intervalSendCurseNames = HetuwMod::IntervalTimed(10.0);
std::unordered_set<int> Phex::curseNamesSentPlayerIDs;

bool Phex::sendAllPlayerPosActive;
HetuwMod::IntervalTimed Phex::intervalSendAllPlayerPos = HetuwMod::IntervalTimed(5.0);
std::unordered_map<int, doublePair> Phex::lastSentPlayerPositions;

bool Phex::doSendPS = false;

std::string Phex::lastSayString = "";

static bool mouseOverBckgr = false;

constexpr char Phex::hexDigits[];

extern doublePair lastScreenViewCenter;
extern char *userEmail;
extern int softwareVersionNumber;
extern const char* yumSubVersion;

// Used to detect if we need to request leaderboard name again (e.g. after email or key change)
std::string Phex::lastLBNemail = "";
std::string Phex::lastLBNkey = "";
std::string Phex::lastLBN = "";
bool Phex::LBNRequestInProgress;
double Phex::LBNRequestStartTime = 0.0f;

// YummyLife: batched grave-id requests to Phex
std::vector<Phex::GrvIdEntry> Phex::pendingGraveIds;
double Phex::graveIdDebounceStartTime = 0;

#define LBN_REQUEST_TIMEOUT 8.0f

static bool temporaryJasonAuthOptIn = false;

// Last url the Phex server asked us to open that was not pre-built,
// waiting for the player to confirm it with .open
static std::string lastURLOpenRequest = "";
static double lastURLOpenRequestTime = 0;

// YummyLife: inline formatting tokens for chat messages.  A token is a flag in
// the message text, the same way a color code is: it does not draw anything by
// itself, it changes how the text around it is laid out.  Tokens are honoured
// in every message, player chat included.
//
//   {*b}  divider line across the chat window, on a row of its own
//   {*n}  empty row, for spacing
//   {*c}  center the text that follows
//   {*r}  right align the text that follows
//   {*l}  left align the text that follows (the default)
//
// Because a row can only have one alignment, every token ends the current row
// and the text carries on below it.
enum ChatToken { CHAT_TOKEN_BORDER, CHAT_TOKEN_BLANK, CHAT_TOKEN_CENTER, CHAT_TOKEN_RIGHT, CHAT_TOKEN_LEFT };

static const struct { const char *str; ChatToken token; } chatTokens[] = {
	{ "{*b}", CHAT_TOKEN_BORDER },
	{ "{*n}", CHAT_TOKEN_BLANK },
	{ "{*c}", CHAT_TOKEN_CENTER },
	{ "{*r}", CHAT_TOKEN_RIGHT },
	{ "{*l}", CHAT_TOKEN_LEFT },
};

// divider geometry, both as a fraction: the row of a normal text line, and the drawn rule of that row
static constexpr double borderLineHeightFactor = 0.7;
static constexpr double borderThicknessFactor = 0.15;

// Returns the token starting at inText[i], or -1 if there is none
static int chatTokenAt(const std::string &inText, size_t i) {
	for (size_t t = 0; t < sizeof(chatTokens)/sizeof(chatTokens[0]); t++) {
		std::string str = chatTokens[t].str;
		if (inText.compare(i, str.length(), str) == 0) return (int)t;
	}
	return -1;
}

// Precompute and seperate the message into individual rows it'll be drawn as
std::vector<Phex::ChatSegment> Phex::buildChatSegments(const std::string &text, const std::string &baseColorCode) {
	std::vector<ChatSegment> segments;
	ChatSegment::Align align = ChatSegment::AlignLeft;

	std::string run = "";
	// color survives a token: a color code stays in effect until the next one
	std::string activeColorCode = baseColorCode; // color reached so far
	std::string runColorCode = baseColorCode; // color the current run opens in
	bool runHasText = false; // color codes alone are not worth a row

	// Closes off the text collected so far.  Anything not left aligned is
	// measured and drawn a line at a time, since each line needs its own
	// starting x
	auto flushRun = [&]() {
		std::string wrapped = runHasText ? wrapText(run) : "";
		run = "";
		runHasText = false;

		if (wrapped.length() > 0) {
			if (align == ChatSegment::AlignLeft) {
				ChatSegment segment;
				segment.textToDraw = runColorCode + wrapped;
				segments.push_back(segment);
			} else {
				size_t lineStart = 0;
				while (lineStart <= wrapped.length()) {
					size_t lineEnd = wrapped.find('\n', lineStart);
					if (lineEnd == std::string::npos) lineEnd = wrapped.length();

					ChatSegment segment;
					segment.align = align;
					// each line is its own drawString call, so it needs the color again
					segment.textToDraw = runColorCode + wrapped.substr(lineStart, lineEnd - lineStart);
					segments.push_back(segment);

					lineStart = lineEnd + 1;
				}
			}
		}

		runColorCode = activeColorCode;
	};

	size_t i = 0;
	while (i < text.length()) {
		// a color code is a flag as well, and its bytes are not text, so step
		// over the whole code rather than reading into it
		if (text[i] == (char)hetuwFontColorCode && i + 4 < text.length()) {
			activeColorCode = text.substr(i, 5);
			run += activeColorCode;
			i += 5;
			continue;
		}

		int t = chatTokenAt(text, i);
		if (t < 0) {
			run += text[i];
			runHasText = true;
			i++;
			continue;
		}

		flushRun();
		i += strlen(chatTokens[t].str);

		switch (chatTokens[t].token) {
			case CHAT_TOKEN_BORDER: {
				ChatSegment segment;
				segment.kind = ChatSegment::Border;
				segments.push_back(segment);
				break;
			}
			case CHAT_TOKEN_BLANK: {
				// an empty text segment measures as a line and draws nothing
				ChatSegment segment;
				segments.push_back(segment);
				break;
			}
			case CHAT_TOKEN_CENTER: align = ChatSegment::AlignCenter; break;
			case CHAT_TOKEN_RIGHT: align = ChatSegment::AlignRight; break;
			case CHAT_TOKEN_LEFT: align = ChatSegment::AlignLeft; break;
		}
	}
	flushRun();

	// a message of nothing but alignment tokens still needs a row to live on
	if (segments.empty()) segments.push_back(ChatSegment());

	return segments;
}

// Initialize starting values for variables that should be reset on Phex reconnect
// This will be called when onConnectionStatusChanged switches to CONNECTING
// Don't put variables that must persist across reconnects in here or ones that affect connection/status
void Phex::initVariables() {
	beenPoked = false;
	lastPokeHash = "";

	sendBiomeDataActive = false;
	memset(biomeChunksSent, 0, sizeof(biomeChunksSent));

	for (float* rect : biomeChunksDrawRecs) delete[] rect;
	biomeChunksDrawRecs.clear();

	sendPositionActive = false;
	lastPositionSentX = -9999;
	lastPositionSentY = -9999;

	sendCurseNamesActive = false;
	curseNamesSentPlayerIDs.clear();

	sendAllPlayerPosActive = false;
	lastSentPlayerPositions.clear();

	doSendPS = false;

	lifeStarted = false;

	LBNRequestInProgress = false;

	lastURLOpenRequest = "";
}

void Phex::init() {
	if (!HetuwMod::phexIsEnabled) return;

	strCmdChar = ""; strCmdChar += chatCmdChar;

	initServerCommands();
	initChatCommands();

	tcp.init(HetuwMod::phexIp, HetuwMod::phexPort, &onReceivedMessage, &onConnectionStatusChanged);
	tcp.logTag = "Phex";
	tcp.charEnd = PHEX_CHAR_END;
	tcp.verbose = HetuwMod::debugPhex;
	if (!HetuwMod::phexStartOffline)
		tcp.connect();

	textInRecPaddingX = 0.01;
	textInRecPaddingY = textInRecPaddingX * HetuwMod::viewWidthToHeightFactor;

	if (HetuwMod::phexOnLeft()) {
		setArray(recBckgrBig, (const double[]){ 0.0f, 0.0f, 0.3f, 1.0f }, 4);
	} else {
		setArray(recBckgrBig, (const double[]){ 0.7f, 0.0f, 1.0f, 1.0f }, 4);
    }
	recBckgrBig[1] = BAR_HEIGHT;
	setArray(recBckgr, recBckgrBig, 4);

	setArray(colorRecBckgr, (const float[]){ 0.0f, 0.0f, 0.0f, 0.7f }, 4);

	setArray(colorWhite, (const float[]){ 1.0f, 1.0f, 1.0f, 1.0f }, 4);
	setArray(colorRecInput, (const float[]){ 0.0f, 0.0f, 0.0f, 0.6 }, 4);
	setArray(colorNamesInChat, (const float[]){ 0.2f, 0.7f, 1.0f, 1.0f }, 4);
	setArray(colorCmdMessage, (const float[]){ 0.2f, 1.0f, 0.5f, 1.0f }, 4);
	setArray(colorCmdInGameNames, (const float[]){ 0.6f, 1.0f, 0.2f, 1.0f }, 4);
	setArray(colorCmdMessageError, (const float[]){ 1.0f, 0.7f, 0.4f, 1.0f }, 4);
	setArray(colorChatBorder, (const float[]){ 1.0f, 1.0f, 1.0f, 0.35f }, 4);

	mainChatWindow.init(recBckgr);
	setArray(colorButPhexOffline, (const float[]){0.6, 0.0, 0.0, 0.6}, 4);
	setArray(colorButPhexConnecting, (const float[]){0.3, 0.3, 0.0, 0.6}, 4);
	setArray(colorButPhexOnline, (const float[]){0.0, 0.6, 0.0, 0.6}, 4);

	mainChatWindow.rec[0] += textInRecPaddingX;
	mainChatWindow.rec[1] += textInRecPaddingY;
	mainChatWindow.rec[2] -= textInRecPaddingX;
	mainChatWindow.rec[3] -= textInRecPaddingY;
	mainChatWindow.onZoom();

	inputText.bDrawCursor = false;

	initFont();

	colorCodeWhite = mainFont->hetuwGetColorCode(colorWhite);
	colorCodeNamesInChat = mainFont->hetuwGetColorCode(colorNamesInChat);
	colorCodeCmdMessage = mainFont->hetuwGetColorCode(colorCmdMessage);
	colorCodeCmdInGameNames = mainFont->hetuwGetColorCode(colorCmdInGameNames);
	colorCodeCmdMessageError = mainFont->hetuwGetColorCode(colorCmdMessageError);

	// Disable hetuwMaxXActive during UI initialization. The screen state when
	// these texts are being measured is not sane and can lead to weird wrapping
	// during the initial measurement that does not repeat itself in the actual
	// fully initialized game screen.
	mainFont->hetuwMaxXActive = false;

	initButtons();

	double titleTextRec[4];
	titleTextRec[0] = recBckgr[0]; titleTextRec[1] = recBckgr[3]-butHeight-0.13;
	titleTextRec[2] = recBckgr[2]; titleTextRec[3] = recBckgr[3]-butHeight;
	titleText.init(titleTextRec);
	setArray(titleText.recBckgr, titleTextRec, 4);
	titleText.recBckgr[1] += 0.04;

	recLineBelowTitle[0] = recBckgr[0];
	recLineBelowTitle[1] = titleText.recBckgr[1]-butBorderSize;
	recLineBelowTitle[2] = recBckgr[2];
	recLineBelowTitle[3] = recLineBelowTitle[1]+butBorderSize;

	double recHotKeyInfo[4];
	recHotKeyInfo[0] = recBckgr[0];
	recHotKeyInfo[1] = recLineBelowTitle[1]-0.03;
	recHotKeyInfo[2] = recBckgr[2];
	recHotKeyInfo[3] = recLineBelowTitle[1];
	textHotKeyInfo.str = "press ";
	textHotKeyInfo.str += (char)HetuwMod::charKey_Phex;
	textHotKeyInfo.str += " or CTRL+";
	textHotKeyInfo.str += (char)HetuwMod::charKey_Phex;
	textHotKeyInfo.str += " to toggle";
	textHotKeyInfo.getWidthHeight();
	textHotKeyInfo.setTextPosToCenter(recHotKeyInfo);
	
	recLineBelowHotKey[0] = recHotKeyInfo[0];
	recLineBelowHotKey[1] = recHotKeyInfo[1]-butBorderSize;
	recLineBelowHotKey[2] = recHotKeyInfo[2];
	recLineBelowHotKey[3] = recHotKeyInfo[1];

	mainChatWindow.rec[3] = recLineBelowHotKey[3] - textInRecPaddingY;

	mainFont->hetuwMaxXActive = true;

	minimize();
}

void Phex::initFont() {
	int fontCharSpacing = 3; // vanilla main font is 6
	int fontSpaceWidth = 8; // vanilla main font is 16
	char fontFixedWidth = false;
	mainFont = new HetuwFont(getFontTGAFileName(), fontCharSpacing, fontSpaceWidth, fontFixedWidth, mainFontScaleFactor);
	mainFont->setMinimumPositionPrecision( 1 );
	mainFont->hetuwMaxXActive = true;
	setMainFontScale();
	fontSetMaxX();
}

void Phex::fontSetMaxX() {
	if (HetuwMod::phexOnLeft()) {
		mainFont->hetuwMaxX = - HetuwMod::viewWidth/2.0 * 0.4;
	} else {
		mainFont->hetuwMaxX = HetuwMod::viewWidth/2.0;
	}
	mainFont->hetuwMaxX += lastScreenViewCenter.x;
	mainFont->hetuwMaxX -= textInRecPaddingX*HetuwMod::viewWidth;
	mainFont->hetuwMaxX = round(mainFont->hetuwMaxX); 
}

Phex::LifeProfile* Phex::getLifeProfile(int lifeID) {
	auto it = lifeIdToProfiles.find(lifeID);
	if (it != lifeIdToProfiles.end()) return &it->second;
	return nullptr;
}

void Phex::setMainFontScale() {
	if (!mainFont) return;
	//mainFont->hetuwSetScaleFactor(mainFontScaleFactor * HetuwMod::guiScale * textScale);
	mainFont->hetuwSetScaleFactor(mainFontScaleFactor * textScale * HetuwMod::zoomScale);
}

void Phex::onGuiScaleChange() {
	//setMainFontScale();
}

void Phex::setButtonStyle(Button *but) {
	but->bDrawBorder = true;
	setArray(but->colorBckgr, (const float[]){ 0.0f, 0.0f, 0.0f, 0.0f }, 4);
	but->setBorderSize(butBorderSize);
}

// the two on the main screen, square on any shape of screen
void Phex::placeButtons() {
	double pixelX = 1.0 / HetuwMod::fittedViewWidth;
	double pixelY = 1.0 / HetuwMod::fittedViewHeight;
	Button *but[2] = { &butPhex, &butVoice };
	bool wraps = mainFont->hetuwMaxXActive;
	mainFont->hetuwMaxXActive = false; // it would measure the label as two lines
	for (int i = 0; i < 2; i++) {
		double fromEdge = 12.8 + i * 51.2;
		double x = HetuwMod::phexOnLeft() ? fromEdge * pixelX : 1.0 - (fromEdge + 38.4) * pixelX;
		but[i]->setPosition(x, 12.8 * pixelY);
		but[i]->setWidth(38.4 * pixelX);
		but[i]->setHeight(38.4 * pixelY);
		but[i]->setDrawData();
	}
	mainFont->hetuwMaxXActive = wraps;
}

void Phex::initButtons() {
	double recBckgrWidth = HetuwMod::getRecWidth(recBckgr);
	double butWidth = recBckgrWidth/2.0 + butBorderSize/2.0;

	butPhex.init("PH", &onClickPhex);
	setButtonStyle(&butPhex);
	setArray(butPhex.colorBckgr, colorButPhexOffline, 4);
	butPhex.text.scale = 1.2;
	butPhex.visible = false;
	buttons.push_back(&butPhex);

	butVoice.init("VC", &onClickVoice);
	setButtonStyle(&butVoice);
	butVoice.text.scale = 1.2;
	placeButtons();
	butVoice.visible = false;
	buttons.push_back(&butVoice);

	butPhexBar.init("PH", &onClickPhex);
	butVoiceBar.init("VC", &onClickVoice);
	Button *bar[2] = { &butPhexBar, &butVoiceBar };
	for (int i = 0; i < 2; i++) {
		Button *but = bar[i];
		setButtonStyle(but);
		but->setBorderSize(butBorderSize * 0.4);
		// PH stays on the outer side
		bool leftHalf = HetuwMod::phexOnLeft() == (i == 0);
		but->setPosition(recBckgr[0] + (leftHalf ? 0 : recBckgrWidth/2.0), 0);
		but->setWidth(recBckgrWidth/2.0);
		but->setHeight(BAR_HEIGHT);
		but->text.scale = 1;
		but->setDrawData();
		// shrink the label to the bar
		if (but->text.height > 0) but->text.scale = BAR_HEIGHT * 1.1 / but->text.height;
		but->setDrawData();
		but->visible = false;
		buttons.push_back(but);
	}

	butTurnOff.init(HetuwMod::phexStartOffline ? "Turn On" : "Turn Off", &onClickTurnOff);
	setButtonStyle(&butTurnOff);
	butTurnOff.setPosition(recBckgr[0], recBckgr[3]-butHeight);
	butTurnOff.setWidth(butWidth);
	butTurnOff.setHeight(butHeight);
	butTurnOff.setDrawData();
	buttons.push_back(&butTurnOff);

	butMinimize.init("Minimize", &minimize);
	setButtonStyle(&butMinimize);
	butMinimize.setPosition(recBckgr[0]+butWidth-butBorderSize/2.0, recBckgr[3]-butHeight);
	butMinimize.setWidth(butWidth-butBorderSize/2.0);
	butMinimize.setHeight(butHeight);
	butMinimize.setDrawData();
	buttons.push_back(&butMinimize);

	butMaximize.init("Maximize", &maximize);
	setButtonStyle(&butMaximize);
	if (HetuwMod::phexOnLeft()) {
		butMaximize.setPosition(0, 0);
	} else {
		butMaximize.setPosition(1.0-recBckgrWidth, 0);
	}
	butMaximize.setWidth(recBckgrWidth);
	butMaximize.setHeight(butHeight);
	setArray(butMaximize.colorBckgr, colorRecBckgr, 4);
	butMaximize.setDrawData();
	butMaximize.visible = false;
	buttons.push_back(&butMaximize);
}

void Phex::initServerCommands() {
	serverCommands["VERSION"].func = &serverCmdVERSION;
	serverCommands["VERSION"].minWords = 2;
	serverCommands["HASH"].func = serverCmdHASH;
	serverCommands["HASH"].minWords = 2;
	serverCommands["USERNAME"].func = serverCmdUSERNAME;
	serverCommands["USERNAME"].minWords = 2;
	serverCommands["USERNAME_ERR"].func = serverCmdUSERNAME_ERR;
	serverCommands["USERNAME_ERR"].minWords = 2;
	serverCommands["SAY"].func = &serverCmdSAY;
	serverCommands["SAY"].minWords = 5;
	serverCommands["SAY_RAW"].func = &serverCmdSAY_RAW;
	serverCommands["SAY_RAW"].minWords = 2;
	serverCommands["HASH_USERNAME"].func = serverCmdHASH_USERNAME;
	serverCommands["HASH_USERNAME"].minWords = 2;
	serverCommands["ONLINE"].func = serverCmdONLINE;
	serverCommands["ONLINE"].minWords = 2;
	serverCommands["OFFLINE"].func = serverCmdOFFLINE;
	serverCommands["OFFLINE"].minWords = 2;
	serverCommands["JOINED_CHANNEL"].func = serverCmdJOINED_CHANNEL;
	serverCommands["JOINED_CHANNEL"].minWords = 3;
	serverCommands["LEFT_CHANNEL"].func = serverCmdLEFT_CHANNEL;
	serverCommands["LEFT_CHANNEL"].minWords = 3;
	serverCommands["DISCONNECT"].func = serverCmdDISCONNECT;
	serverCommands["DISCONNECT"].minWords = 1;
	serverCommands["CLOSE"].func = serverCmdDISCONNECT;
	serverCommands["CLOSE"].minWords = 1;
	serverCommands["COORD"].func = serverCmdCOORD;
	serverCommands["COORD"].minWords = 5;
	serverCommands["SEND_BIOMES"].func = serverCmdSEND_BIOMES; // Updated in Phex v10
	serverCommands["SEND_BIOMES"].minWords = 2;
	serverCommands["SEND_POSITION"].func = serverCmdSEND_POSITION;
	serverCommands["SEND_POSITION"].minWords = 2;
	serverCommands["HASH_SERVER_LIFE"].func = serverCmdHASH_SERVER_LIFE;
	serverCommands["HASH_SERVER_LIFE"].minWords = 4;
	serverCommands["GET_ALL_PLAYERS"].func = serverCmdGET_ALL_PLAYERS; // Updated in Phex v10
	serverCommands["GET_ALL_PLAYERS"].minWords = 1;
	serverCommands["JASON_AUTH"].func = serverCmdJASON_AUTH;
	serverCommands["JASON_AUTH"].minWords = 2;
	serverCommands["IDK"].func = serverCmdIDK;
	serverCommands["IDK"].minWords = 1;

	// YummyLife: New PhexPlus (version 8) commands
	serverCommands["LIFE_PROFILE"].func = serverCmdLIFE_PROFILE;
	serverCommands["LIFE_PROFILE"].minWords = 4;
	serverCommands["SEND_MESSAGES"].func = serverCmdSEND_MESSAGES;
	serverCommands["SEND_MESSAGES"].minWords = 2;
	serverCommands["POKE"].func = serverCmdPOKE;
	serverCommands["POKE"].minWords = 3;
	serverCommands["STOP_POKE"].func = serverCmdSTOP_POKE;
	serverCommands["STOP_POKE"].minWords = 1;

	// YummyLife: v10
	serverCommands["GET_LEADERBOARD_NAME"].func = serverCmdGET_LEADERBOARD_NAME;
	serverCommands["GET_LEADERBOARD_NAME"].minWords = 1;
	serverCommands["SEND_ALL_PLAYER_POS"].func = serverCmdSEND_ALL_PLAYER_POS;
	serverCommands["SEND_ALL_PLAYER_POS"].minWords = 2;
	serverCommands["SEND_CURSENAMES"].func = serverCmdSEND_CURSENAMES;
	serverCommands["SEND_CURSENAMES"].minWords = 2;

	// YummyLife: v11
	serverCommands["URL_OPEN"].func = serverCmdURL_OPEN;
	serverCommands["URL_OPEN"].minWords = 2;
	serverCommands["SAY_INGME"].func = serverCmdSAY_INGME;
	serverCommands["SAY_INGME"].minWords = 3;

	// YummyLife: v12
	serverCommands["TEXT_COPY"].func = serverCmdTEXT_COPY;
	serverCommands["TEXT_COPY"].minWords = 2;
	serverCommands["APPLY_EMOTE"].func = serverCmdAPPLY_EMOTE;
	serverCommands["APPLY_EMOTE"].minWords = 2;
	serverCommands["SEND_WORLD_BLOB"].func = serverCmdSEND_WORLD_BLOB;
	serverCommands["SEND_WORLD_BLOB"].minWords = 2;

	// YummyLife: v14
	serverCommands["VOICE_TOKEN"].func = serverCmdVOICE_TOKEN;
	serverCommands["VOICE_TOKEN"].minWords = 4;
	serverCommands["VOICE_DENIED"].func = serverCmdVOICE_DENIED;
	serverCommands["VOICE_DENIED"].minWords = 2;

	// YummyLife: v13
	serverCommands["URL_OPEN_PRE"].func = serverCmdURL_OPEN_PRE;
	serverCommands["URL_OPEN_PRE"].minWords = 2;
	serverCommands["SET_GPS"].func = serverCmdSET_GPS;
	serverCommands["SET_GPS"].minWords = 3;
}

#define CATCH_SERVER_COMMAND(cmdName) \
	catch(std::exception const & ex) { \
		printf("Phex EXCEPTION when receiving " #cmdName " command\n"); \
		printf("Phex command: %s\n", joinStr(input, " ", 0).c_str()); \
		printf("Phex EXCEPTION: %s\n", ex.what()); \
		return; \
	}


void Phex::serverCmdVERSION(std::vector<std::string> input) {
	try {
		phexServerVersion = stoi(input[1]);
	} CATCH_SERVER_COMMAND(VERSION)
}

void Phex::serverCmdHASH(std::vector<std::string> input) {
	createUser(input[1], false);
	publicHash = input[1];
	users[input[1]].online = true;
}

void Phex::serverCmdUSERNAME(std::vector<std::string> input) {
	if (publicHash.length() < 1) {
		printf("Phex Error received our username but we dont have our hash");
		printf("Phex Error message: %s\n", joinStr(input).c_str());
		return;
	}
	createUser(input[1], false);
	users[publicHash].name = input[1];
	users[publicHash].displayName = users[publicHash].name;
	if (userNameWasChanged) {
		addCmdMessageToChatWindow("name set to: "+input[1]);
		userNameWasChanged = false;
	}
}

void Phex::serverCmdUSERNAME_ERR(std::vector<std::string> input) {
	std::string msg = joinStr(input, " ", 1);
	addCmdMessageToChatWindow(msg, CMD_MSG_ERROR);
}

void Phex::serverCmdSAY(std::vector<std::string> input) {
	std::string hash = input[2];
	createUser(hash, true);

	if (blockedUsers.count(hash)) {
		return;
	}

	ChatElement chatElement;
	chatElement.hash = hash;

	chatElement.unixTimeStamp = strToTimeT(input[3]);
	chatElement.text = joinStr(input, " ", 4);

	chatElement.name = string(*getUserDisplayName(chatElement.hash));

	std::string unWrappedText = colorCodeNamesInChat+chatElement.name+": "+colorCodeWhite+chatElement.text;
	chatElement.segments = buildChatSegments(unWrappedText, colorCodeWhite);

	mainChatWindow.addElement(chatElement);
}

void Phex::serverCmdSAY_RAW(std::vector<std::string> input) {
	addCmdMessageToChatWindow(joinStr(input, " ", 1));

	// Poke logic: Print the PokeResp message to output
	if (input.size() > 1 && input[1].rfind("PokeResp", 0) == 0) {
		printf("Phex PokeResp: %s\n", joinStr(input, " ", 1).c_str());
	}
}

void Phex::serverCmdHASH_USERNAME(std::vector<std::string> input) {
	createUser(input[1], false);
	users[input[1]].name = input[2];
	users[input[1]].displayName = input[2];
}

void Phex::serverCmdONLINE(std::vector<std::string> input) {
	// ONLINE is not considered activity since every idle player gets an ONLINE
	// message on first connect
	createUser(input[1], false);
	users[input[1]].online = true;
}

void Phex::serverCmdOFFLINE(std::vector<std::string> input) {
	createUser(input[1], false);
	users[input[1]].online = false;
}

void Phex::serverCmdJOINED_CHANNEL(std::vector<std::string> input) {
	createUser(input[1], true);
	users[input[1]].channel = input[2];
}

void Phex::serverCmdLEFT_CHANNEL(std::vector<std::string> input) {
	createUser(input[1], false);
	users[input[1]].channel = "";
}

void Phex::serverCmdDISCONNECT(std::vector<std::string> input) {
	tcp.reconnect();
}

void Phex::serverCmdCOORD(std::vector<std::string> input) {
	if (!allowServerCoords) return;
	//COORD x y color name
	HetuwMod::HomePos *coord = new HetuwMod::HomePos();
	try {
		coord->x = stoi(input[1]);
		coord->y = stoi(input[2]);
		hexToColors(input[3], coord->rgba, 3);
		coord->rgba[3] = 1.0f;
		coord->hasCustomColor = true;
		coord->text = joinStr(input, " ", 4);
		strToUpper(coord->text);
		coord->type = HetuwMod::hpt_phex;
		HetuwMod::addHomeLocation(coord);
		HetuwMod::bDrawHomeCords = true; // YummyLife: always enable drawing when receiving new coord
	} CATCH_SERVER_COMMAND(COORD)
}

#define HANDLE_SEND_COMMAND(cmdName, flag, onEnableCode) \
void Phex::serverCmd##cmdName(std::vector<std::string> input) { \
    if(!HetuwMod::bAllowPhexGameDataSending) { \
        flag = false; \
        tcp.send("GDT_DSBLD " #cmdName); \
        return; \
    } \
    if (strEquals(input[1], "0")) { \
        flag = false; \
        printf("Phex turned %s OFF\n", #cmdName); \
    } else if (strEquals(input[1], "1")) { \
        flag = true; \
        onEnableCode; \
        printf("Phex turned %s ON\n", #cmdName); \
    } else { \
        printf("Phex unknown argument '%s' for command %s\n", input[1].c_str(), input[0].c_str()); \
        printf("Phex argument can be 0 or 1\n"); \
    } \
}

// Use HANDLE_SEND_COMMAND macro to implement SEND_BIOMES, SEND_POSITION, SEND_CURSENAMES, SEND_ALL_PLAYER_POS
HANDLE_SEND_COMMAND(SEND_BIOMES, sendBiomeDataActive, {
		memset(biomeChunksSent, 0, sizeof(biomeChunksSent)); 
		biomeChunksDrawRecs.clear(); 
})
HANDLE_SEND_COMMAND(SEND_POSITION, sendPositionActive, { lastPositionSentX = -9999; lastPositionSentY = -9999; })
HANDLE_SEND_COMMAND(SEND_CURSENAMES, sendCurseNamesActive, { curseNamesSentPlayerIDs.clear(); })
HANDLE_SEND_COMMAND(SEND_ALL_PLAYER_POS, sendAllPlayerPosActive, { lastSentPlayerPositions.clear(); })

#undef HANDLE_SEND_COMMAND

// HASH_SERVER_LIFE c32b6353fb5b4d705593 bigserver2.onehouronelife.com 3031046
void Phex::serverCmdHASH_SERVER_LIFE(std::vector<std::string> input) {
	try {
		if (!strEquals(input[2], string(HetuwMod::serverIP))) return;
		int playerID = stoi(input[3]);
		createUser(input[1], false);
		playerIdToHash[playerID] = input[1];
		users[input[1]].inGameServerPlayerID = playerID;
	} catch(std::invalid_argument const &) {
		printf("Phex HASH_SERVER_LIFE playerID invalid\n");
	} catch(std::out_of_range const &) {
		printf("Phex HASH_SERVER_LIFE playerID out of range\n");
	}
}

// ALL_PLAYERS id outOfRange(0/1) alive(D/A) race(A-Z) gender(M/F) age holding lastHolding xd yd name,...
void Phex::serverCmdGET_ALL_PLAYERS(std::vector<std::string> input) {
	if (!HetuwMod::gameObjects) return;
	if(!HetuwMod::bAllowPhexGameDataSending) {
		tcp.send("GDT_DSBLD GET_ALL_PLAYERS");
		return;
	}

	std::string str = "";
	str += "ALL_PLAYERS ";
	str += string(HetuwMod::serverIP)+" ";

	bool first = true;
	for(int i=0; i<HetuwMod::gameObjects->size(); i++) {
		LiveObject *o = HetuwMod::gameObjects->getElement( i );
		if (!o) continue;
		ObjectRecord* obj = getObject(o->displayID);
		if (!obj) continue;

		if (!first) str += ",";
		first = false;

		str += to_string(o->id);
		string inRange = o->outOfRange ? "0" : "1";
		str += " "+inRange;
		string alive = o->finalAgeSet ? "D" : "A";
		str += " "+alive;
		str += " "+to_string(obj->race - 1 + 'A');
		string gender = obj->male ? "M" : "F";
		str += " "+gender;
		str += " "+to_string((int)HetuwMod::livingLifePage->hetuwGetAge(o));
		str += " "+to_string(o->holdingID);
		str += " "+to_string(o->lastHoldingID);
		str += " "+to_string(o->xd)+" "+to_string(o->yd);

		if (o->name) str += " "+string(o->name);
	}
	//printf("Phex %s\n", str.c_str());
	tcp.send(str);
}

// Refusing to send leaderboard name will prevent PhexPlus features from working
// Sending fake or empty name will cause account bans (must respond with 'GDT_DSBLD' or UNABLE_LEADERBOARD_NAME)
void Phex::serverCmdGET_LEADERBOARD_NAME(std::vector<std::string> input) {
	if (!HetuwMod::bAllowPhexGameDataSending) {
		tcp.send("GDT_DSBLD GET_LEADERBOARD_NAME");
		return;
	}

	// If credentials haven't changed since last request, no need to request again
	if(lastLBN.size() > 0 && lastLBNemail == string(userEmail) && lastLBNkey == string(getPureAccountKey())) {
		printf("Phex Sending cached leaderboard name to server: %s\n", lastLBN.c_str());
		std::string str = "LEADERBOARD_NAME ";
		str += lastLBN;
		tcp.send(str);
		return;
	}

	// Start leaderboardname request
	printf("Phex requesting leaderboard name from server\n");
	LBNRequestStartTime = HetuwMod::curStepTime;
	LBNRequestInProgress = true;
	freeFitnessScore(); // Reset LBN
	initFitnessScore();
	triggerFitnessScoreUpdate();
}

static constexpr double urlOpenRequestTimeout = 300; // seconds
static constexpr size_t maxURLDisplayLength = 20;
static constexpr size_t maxURLArgLength = 256;

static std::string truncateForDisplay(const std::string &url) {
	if (url.length() <= maxURLDisplayLength) return url;
	return url.substr(0, maxURLDisplayLength) + "...";
}

// Percent encodes everything outside the RFC 3986 unreserved set, so an
// argument can never introduce url structure (/, ?, #, :, &) or shell charecters
static std::string percentEncode(const std::string &str) {
	static const char *hexDigits = "0123456789ABCDEF";

	std::string out = "";
	for (size_t i = 0; i < str.length(); i++) {
		unsigned char c = (unsigned char)str[i];
		if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
			(c >= '0' && c <= '9') ||
			c == '-' || c == '.' || c == '_' || c == '~') {
			out += (char)c;
		} else {
			out += '%';
			out += hexDigits[(c >> 4) & 0xF];
			out += hexDigits[c & 0xF];
		}
	}
	return out;
}

struct PreURL {
	const char *url; // {0} {1} {2} are replaced with the escaped arguments
	int numArgs;
};

// Urls the Phex server may open without asking.  The server only picks an
// entry by index and fills in the arguments, so the host and path are always known
static const PreURL preURLs[] = {
	/* 0 */ { "http://phex.antinoid.com/phex/store?store_key={0}", 1 }, // store key
	/* 1 */ { "https://oholcurse.com/player/interactions/{0}", 1 }, // player hash
	/* 2 */ { "https://onetech.info/{0}", 1 }, // object id
};

static const int numPreURLs = sizeof(preURLs) / sizeof(preURLs[0]);

// URL_OPEN <url> [promptText]
void Phex::serverCmdURL_OPEN(std::vector<std::string> input) {
	std::string url = input[1];

	printf("Phex server requested to open url: %s\n", url.c_str());

	lastURLOpenRequest = url;
	lastURLOpenRequestTime = HetuwMod::curStepTime;

	addCmdMessageToChatWindow("Phex is attempting to open a url:{*n}{*c}" + truncateForDisplay(url)+ "{*n}");
	if (input.size() >= 3) {
		addCmdMessageToChatWindow("{*l}Phex says: " + joinStr(input, " ", 2) + "{*b}");
	}
	addCmdMessageToChatWindow("{*l}type '" + strCmdChar + "open' to open it (Only do this if you trust Phex!){*b}");
}

// URL_OPEN_PRE <index> [arg] [arg] [arg]
void Phex::serverCmdURL_OPEN_PRE(std::vector<std::string> input) {
	int index = -1;
	try {
		index = stoi(input[1]);
	} CATCH_SERVER_COMMAND(URL_OPEN_PRE)

	if (index < 0 || index >= numPreURLs) {
		printf("Phex Error: URL_OPEN_PRE got unknown url index %d\n", index);
		return;
	}

	const PreURL *preURL = &preURLs[index];

	int numArgs = (int)input.size() - 2;
	if (numArgs != preURL->numArgs) {
		printf("Phex Error: URL_OPEN_PRE url %d takes %d arguments, but got %d\n",
			index, preURL->numArgs, numArgs);
		return;
	}

	std::string url = preURL->url;
	for (int i = 0; i < numArgs; i++) {
		std::string arg = input[i+2];
		if (arg.length() > maxURLArgLength) {
			printf("Phex Error: URL_OPEN_PRE argument %d is too long\n", i);
			return;
		}

		std::string placeholder = "{" + to_string(i) + "}";
		size_t pos = url.find(placeholder);
		if (pos == std::string::npos) {
			printf("Phex Error: URL_OPEN_PRE url %d has no %s placeholder\n",
				index, placeholder.c_str());
			return;
		}

		// the replacement is percent encoded, so it can never contain a
		// placeholder of its own for a later pass to pick up
		url = url.substr(0, pos) + percentEncode(arg) + url.substr(pos + placeholder.length());
	}

	printf("Phex opening pre-packed url %d: %s\n", index, url.c_str());

	std::string url_copy = url;
	launchURL(&url_copy[0]);
}

// Spaces are handled correctly
// TEXT_COPY <text>
void Phex::serverCmdTEXT_COPY(std::vector<std::string> input) {
	try {
		setClipboardText(""); // Clear clipboard first to prevent old text from being pasted if copying fails for some reason
		std::string textToCopy = joinStr(input, " ", 1);
		setClipboardText(textToCopy.c_str());
	} CATCH_SERVER_COMMAND(TEXT_COPY)
}

// Sends an emote command to the server
// APPLY_EMOTE <emote_id>
void Phex::serverCmdAPPLY_EMOTE(std::vector<std::string> input) {
	int index = -1;
	try {
		index = stoi(input[1]);
		HetuwMod::sendEmote(stoi(input[1]));
	} CATCH_SERVER_COMMAND(APPLY_EMOTE)
}


std::string get_world_blob(int range, bool sendBiomes, bool sendFloors, bool sendObjects, bool sendSubObjects, bool sendPlayers) {
	if(range < 0) throw std::invalid_argument("Range must be non-negative");
	if(range > 64) range = 64;

	std::string blob = "";

	LiveObject *ourLiveObject = HetuwMod::ourLiveObject;
	if(!ourLiveObject) {
		printf("Phex Error: received SEND_WORLD_BLOB command but ourLiveObject is null\n");
		throw std::runtime_error("ourLiveObject is null");
	}

	int ourX = ourLiveObject->xd;
	int ourY = ourLiveObject->yd;

	int startTileX = (ourX - range);
	int startTileY = (ourY - range);

	int width_height = range * 2 + 1;

	blob += "ID "+to_string(ourLiveObject->id);
	blob += " COORDS "+to_string(ourX)+" "+to_string(ourY)+" "+to_string(startTileX)+" "+to_string(startTileY) + " "+to_string(width_height);

	// BIOMES 124e312e1432e13421234e1e324123e4123e412e1432e1241e234e12
	if(sendBiomes) {
		blob += " BIOMES";
		std::string biomesBlob = "";

		bool someSuccess = false;
		for (int y=startTileY; y < startTileY+width_height; y++) {
			for (int x=startTileX; x < startTileX+width_height; x++) {
				int mapI = HetuwMod::livingLifePage->hetuwGetMapI(x, y);
				int biomeType = -1;
				if(mapI >= 0) biomeType = HetuwMod::livingLifePage->mMapBiomes[mapI];
				if(biomeType >= 0 && biomeType < 10) { // Only made to handle 0-9
					biomesBlob += to_string(biomeType);
					someSuccess = true;
				} else {
					biomesBlob += "e";
				}
			}
		}
		if(someSuccess) blob += " "+biomesBlob;
		else blob += " none";
	}

	// FLOORS 5463 34565 3456 0 3456 e e e e e 4536 0 345
	if(sendFloors) {
		blob += " FLOORS";
		std::string floorsBlob = "";

		bool someSuccess = false;
		for (int y=startTileY; y < startTileY+width_height; y++) {
			for (int x=startTileX; x < startTileX+width_height; x++) {
				int mapI = HetuwMod::livingLifePage->hetuwGetMapI(x, y);
				int floorObj = -1;
				if(mapI >= 0) floorObj = HetuwMod::livingLifePage->mMapFloors[mapI];
				if(floorObj >= 0) { // -1 means unknown, 0 means known empty
					floorsBlob += " "+to_string(floorObj);
					someSuccess = true;
				} else {
					floorsBlob += " e";
				}
			}
		}
		if(someSuccess) blob += floorsBlob;
		else blob += " none";
	}

	// OBJECTS 5463 34565 3456 0 3456 e e e e e 4536 0 345
	if(sendObjects) {
		blob += " OBJECTS";
		std::string objectsBlob = "";

		bool someSuccess = false;
		for (int y=startTileY; y < startTileY+width_height; y++) {
			for (int x=startTileX; x < startTileX+width_height; x++) {
				int mapI = HetuwMod::livingLifePage->hetuwGetMapI(x, y);
				int obj = -1;
				if(mapI >= 0) obj = HetuwMod::livingLifePage->mMap[mapI];
				if(obj >= 0) { // -1 means unknown, 0 means known empty
					objectsBlob += " "+to_string(obj);
					someSuccess = true;
				} else {
					objectsBlob += " e";
				}
			}
		}
		if(someSuccess) blob += objectsBlob;
		else blob += " none";
	}

	if(sendSubObjects) {
		blob += " SUB_OBJECTS none"; // Not implemented
	}

	// PLAYERS x55y10i1234 x12y34i0
	if(sendPlayers) {
		blob += " PLAYERS";
		std::string playersBlob = "";

		bool someSuccess = false;
		for(int i = 0; i < HetuwMod::gameObjects->size(); i++) {
			LiveObject *o = HetuwMod::gameObjects->getElement( i );
			if (!o) continue;
			int x = o->xd;
			int y = o->yd;
			if (x >= startTileX && x < startTileX+width_height && y >= startTileY && y < startTileY+width_height) {
				playersBlob += " x"+to_string(x)+"y"+to_string(y)+"i"+to_string(o->id);
				someSuccess = true;
			}
		}
		if(someSuccess) blob += playersBlob;
		else blob += " none";
	}
	return blob;
}

// SEND_WORLD_BLOB <range> [blobType1] [blobType2] ...
// blob types: biomes, floors, objects, sub_objects, players, 
void Phex::serverCmdSEND_WORLD_BLOB(std::vector<std::string> input) {
	if (!HetuwMod::bAllowPhexGameDataSending) {
		tcp.send("GDT_DSBLD SEND_WORLD_BLOB"); // :(
		return;
	}

	try {
		int range = stoi(input[1]);

		bool sendBiomes = false;
		bool sendFloors = false;
		bool sendObjects = false;
		bool sendSubObjects = false;
		bool sendPlayers = false;
		for (size_t i = 2; i < input.size(); ++i) {
			std::string blobType = input[i];
			if (blobType == "biomes") sendBiomes = true;
			else if (blobType == "floors") sendFloors = true;
			else if (blobType == "objects") sendObjects = true;
			else if (blobType == "sub_objects") sendSubObjects = true;
			else if (blobType == "players") sendPlayers = true;
			else printf("Phex unknown blob type '%s' in SEND_WORLD_BLOB command\n", blobType.c_str());
		}

		tcp.send(get_world_blob(range, sendBiomes, sendFloors, sendObjects, sendSubObjects, sendPlayers));
	} CATCH_SERVER_COMMAND(SEND_WORLD_BLOB)
}

// SAY_INGME <text> <display self>
void Phex::serverCmdSAY_INGME(std::vector<std::string> input) {
	std::string text = input[1];
	if(text == "") {
		lastSayString = "";
		return;
	}
	bool displaySelf = strEquals(input[2], "1");
	for (char &ch : text) {
		if (ch == '_') ch = ' ';
		else ch = toupper(ch);
	}
	lastSayString = "";
	if (!displaySelf) lastSayString = text;
	HetuwMod::Say(text.c_str());
}

void Phex::serverCmdJASON_AUTH(std::vector<std::string> input) {
	std::string const &challenge = input[1];

	// A challenge starting with "phex_" is normal Phex auth. That prefix
	// prevents a trivial credential-forwarding attack: a Phex server can't
	// forward the real game server's login challenge to us and replay our
	// response to impersonate us, because the game server never issues a
	// "phex_" challenge. (Forwarding between Phex servers is still possible,
	// but that's effectively a proxy feature that has been wanted before.)
	//
	// A challenge WITHOUT the "phex_" is gated against a player controlled flag
	bool elevated = challenge.find("phex_") != 0;
	if (elevated && !HetuwMod::bAllowPhexGameDataSending) {
		if (HetuwMod::debugPhex)
			printf("Phex: refusing elevated JASON_AUTH challenge "
			       "(allow_phex_gamedata_sending is off)\n");
		tcp.send("JASON_AUTH REFUSE");
		return;
	}

	// If the authentication email isn't a bogus Steam one, require the user to
	// opt in to sending this personal detail to the Phex server.
	if (strstr(userEmail, "@steamgames.com") == NULL) {
		if (temporaryJasonAuthOptIn) {
			addCmdMessageToChatWindow("To permanently opt in to sending your email to the Phex server, set phex_send_email in " yummylifeSettingsFileName ".", CMD_MSG_ERROR);
		} else if (!HetuwMod::phexSendEmail) {
			if (elevated) {
				if (HetuwMod::debugPhex)
					printf("Phex: refusing JASON_AUTH challenge "
					       "(phex_send_email is off)\n");
				tcp.send("JASON_AUTH REFUSE");
				return;
			}
			addCmdMessageToChatWindow("This Phex server requires your email address for account verification.", CMD_MSG_ERROR);
			addCmdMessageToChatWindow("To opt in, say: .OPTIN", CMD_MSG_ERROR);
			tcp.disconnect();
			return;
		}
	}

	char *pureKey = getPureAccountKey();
	char *keyHash = hmac_sha1(pureKey, challenge.c_str());

	std::stringstream ss;
	ss << "JASON_AUTH " << userEmail << " " << keyHash;
	tcp.send(ss.str());

	delete [] pureKey;
	delete [] keyHash;
}

// LIFE_PROFILE <life_id> <delete> <channel> 
// [ti=title]
// [op=opinion]
// [tc=r,g,b,a]
// [si=speacialId]
// [cn=cursename]
// [ln=leaderboardName]
// [li=leaderboardId]
// [sc=speechColor]
// [bc=speechBubbleColor]
// [cs=clothingSet]
// [ho=heldItemOverrides]
void Phex::serverCmdLIFE_PROFILE(std::vector<std::string> input) {
	printf("Packet: %s\n", joinStr(input).c_str());
	int life_id = stoi(input[1]);
	int deleteProfile = stoi(input[2]);
	std::string channel = input[3];
	createLifeProfile(life_id, channel);

	// Delete the profile if requested
	if (deleteProfile) {
		lifeIdToProfiles.erase(life_id);
		return;
	}

	LifeProfile &profile = lifeIdToProfiles[life_id];

	// Go over the rest of the parameters and set the profile fields
	for (size_t i = 4; i < input.size(); ++i) {
		std::string param = input[i];

		// Make sure the parameter is in the form "key=value"
		size_t pos = param.find('=');
		if (pos == std::string::npos) {
				continue; // Invalid parameter format
		}

		std::string key = param.substr(0, pos);
		std::string value = param.substr(pos + 1);

		if (key == "ti") profile.title = value;
		else if (key == "op") profile.opinion = std::stoi(value);
		else if (key == "tc") sscanf(value.c_str(), "%f,%f,%f,%f", &profile.tagColor[0], &profile.tagColor[1], &profile.tagColor[2], &profile.tagColor[3]);
		else if (key == "si") profile.specialID = std::stoi(value);
		else if (key == "cn") profile.cursename = value;
		else if (key == "ln") profile.leaderboardname = value;
		else if (key == "li") profile.leaderboardID = value;
		else if (key == "sc") sscanf(value.c_str(), "%f,%f,%f,%f", &profile.speechColor[0], &profile.speechColor[1], &profile.speechColor[2], &profile.speechColor[3]);
		else if (key == "bc") sscanf(value.c_str(), "%f,%f,%f,%f", &profile.speechBubbleColor[0], &profile.speechBubbleColor[1], &profile.speechBubbleColor[2], &profile.speechBubbleColor[3]);
		else if (key == "cs")
		sscanf(value.c_str(), "%d,%d,%d,%d,%d,%d", &profile.clothingSetOverride.hat, &profile.clothingSetOverride.tunic, &profile.clothingSetOverride.front_shoe, &profile.clothingSetOverride.back_shoe,
					 &profile.clothingSetOverride.bottom, &profile.clothingSetOverride.backpack);
		else if (key == "ho") {
			int itemID, overrideID;
			profile.heldItemOverrides.clear();
			std::stringstream ss( value );
			std::string overrideStr;
			while ( std::getline( ss, overrideStr, ',' ) ) {
				if ( overrideStr.empty() ) continue;
				size_t start = overrideStr.find_first_not_of( " \t" );
				size_t end = overrideStr.find_last_not_of( " \t" );
				if ( start == std::string::npos ) continue;
				overrideStr = overrideStr.substr( start, end - start + 1 );
				int numParsed = sscanf( overrideStr.c_str(), "%d:%d", &itemID, &overrideID );
				if ( numParsed != 2 ) {
					printf( "Phex LIFE_PROFILE invalid held item override: %s\n", overrideStr.c_str() );
					continue;
				}
				profile.heldItemOverrides[itemID] = overrideID;
			}
		}
	}
}

// SEND_MESSAGES <send?>
void Phex::serverCmdSEND_MESSAGES(std::vector<std::string> input) {
	doSendPS = !(strEquals(input[1], "0")); // False if 0, true otherwise
	// Let server know
	if(!HetuwMod::bAllowPhexMessageSending)
		tcp.send("MSH_DSBLD");
}

// Used for testing purposes - No defined inputs or results
void Phex::serverCmdPOKE(std::vector<std::string> input) {
	lastPokeHash = input[1];
	beenPoked = true;
	std::string pokeCmd = input[2];
	strToLower(pokeCmd);

	// Note to Oliver, making debug tests;
	// Check what pokeCmd is, implementent any tests you want done
	// respond using pokeResp("test"), or pokeResp("test2") or whatever

	if(pokeCmd == "hello") {
		// Do things...
		printf("Phex received hello poke\n");
		pokeResp("Hello back!");
	}
}

void Phex::serverCmdSTOP_POKE(std::vector<std::string> input) {
	beenPoked = false;
}

// SET_GPS <globalBirthX> <globalBirthY>
void Phex::serverCmdSET_GPS(std::vector<std::string> input) {
	try {
		GPS::setGlobalBirth(stoi(input[1]), stoi(input[2]));
	} CATCH_SERVER_COMMAND(SET_GPS)
}

void Phex::serverCmdIDK(std::vector<std::string> input) {
	printf("Phex IDK: %s\n", joinStr(input).c_str());
}

void Phex::initChatCommands() {
	chatCommands["HELP"].func = chatCmdHELP;
	chatCommands["HELP"].minWords = 1;
	chatCommands["HELP"].helpStr = "Lists all commands";
	chatCommands["HELP"].allowOffline = true;

	chatCommands["NAME"].func = chatCmdNAME;
	chatCommands["NAME"].minWords = 2;
	chatCommands["NAME"].helpStr = "You can change your name by typing:\n"+strCmdChar+"name [newName]";

	chatCommands["LIST"].func = chatCmdLIST;
	chatCommands["LIST"].minWords = 1;
	chatCommands["LIST"].helpStr = "Lists all online players";

	chatCommands["BLOCK"].func = chatCmdBLOCK;
	chatCommands["BLOCK"].minWords = 2;
	chatCommands["BLOCK"].helpStr = "Block a user's messages (until exit)";

	chatCommands["LIFE"].func = chatCmdLIFE;
	chatCommands["LIFE"].minWords = 1;
	chatCommands["LIFE"].helpStr = "Sends your real life ID to server";

	chatCommands["OPTIN"].func = chatCmdOPTIN;
	chatCommands["OPTIN"].minWords = 1;
	chatCommands["OPTIN"].helpStr = "Opt in to sending your email to the Phex server";
	chatCommands["OPTIN"].allowOffline = true;

	chatCommands["OPEN"].func = chatCmdOPEN;
	chatCommands["OPEN"].minWords = 1;
	chatCommands["OPEN"].helpStr = "Opens the last url Phex asked to open";
	chatCommands["OPEN"].allowOffline = true;

	chatCommands["TEST"].func = chatCmdTEST;
	chatCommands["TEST"].minWords = 1;
	chatCommands["TEST"].helpStr = "For testing - dont use";
}

void Phex::chatCmdHELP(std::vector<std::string> input) {
	for (std::pair<std::string, ChatCommand> element : chatCommands) {
		strToLower(element.first);
		if (strEquals(element.first, "test") || (strEquals(element.first, "life") && !bSendFakeLife)) continue;
		addCmdMessageToChatWindow(strCmdChar+element.first);
		addCmdMessageToChatWindow(element.second.helpStr);
	}
}

void Phex::chatCmdNAME(std::vector<std::string> input) {
	tcp.send("USERNAME "+input[1]);
	userNameWasChanged = true;
}

void Phex::chatCmdLIST(std::vector<std::string> input) {
	for (std::pair<std::string, User> element : users) {
		User *user = &element.second;
		if (!user->online) continue;
		
		LiveObject *player = NULL;
		if (user->inGameServerPlayerID >= 0) {
			player = HetuwMod::livingLifePage->getLiveObject(user->inGameServerPlayerID);
		}

		if (player || (time(NULL) - user->lastSeen) < 15*60) {
			std::string str = "";
			if (element.first.length() > ChatElement::maxHashDisplayLength) {
				str += element.first.substr(0, ChatElement::maxHashDisplayLength);
			} else {
				str += element.first;
			}
			if (user->name.length() > 0) str += " "+colorCodeNamesInChat+user->name;
			if (player) {
				const char *name = player->name;
				if (name == NULL || name[0] == 0) {
					name = "(unnamed)";
				}
				str += " "+colorCodeCmdInGameNames+string(name);
			}

			addCmdMessageToChatWindow(str);
		}

		/* log the hashes in addition to displaying them */
		std::stringstream ss;
		ss << element.first << hetuwLogSeperator << user->name << hetuwLogSeperator;
		if (player) {
			ss << user->inGameServerPlayerID;
		}
		ss << hetuwLogSeperator;
		if (player && player->name) {
			ss << player->name;
		}
		HetuwMod::writeLineToLogs("phex_list", ss.str());
	}
}

void Phex::chatCmdBLOCK(std::vector<std::string> input) {
	std::string matchedHash;
	for (std::pair<std::string, User> element : users) {
		User &user = element.second;
		std::string *displayName = getUserDisplayName(user.hash);
		if (displayName != NULL && input[1] == *displayName) {
			matchedHash = user.hash;
			break;
		}
	}

	std::stringstream ss;
	if (matchedHash == "") {
		ss << colorCodeCmdMessageError << "No user with that name.";
	} else {
		ss << colorCodeCmdMessage << "Blocking messages from " << input[1] << " (" << matchedHash.substr(0, ChatElement::maxHashDisplayLength) << ")";
		blockedUsers.insert(matchedHash);
	}
	addCmdMessageToChatWindow(ss.str());
}

void Phex::chatCmdLIFE(std::vector<std::string> input) {
	if (bSendFakeLife && HetuwMod::ourLiveObject != NULL) {
		sendServerLife(HetuwMod::ourLiveObject->id);
	}
}

void Phex::chatCmdOPTIN(std::vector<std::string> input) {
	if (HetuwMod::phexSendEmail || temporaryJasonAuthOptIn) {
		addCmdMessageToChatWindow("You have already opted in to sending your email to the Phex server.");
		return;
	}

	temporaryJasonAuthOptIn = true;
	tcp.reconnect();

	addCmdMessageToChatWindow("Opted in. Set phex_send_email in " yummylifeSettingsFileName " to opt in permanently.");
	addCmdMessageToChatWindow("Reconnecting...");
}

void Phex::chatCmdOPEN(std::vector<std::string> input) {
	if (lastURLOpenRequest.length() < 1) {
		addCmdMessageToChatWindow("Phex has not asked to open a url.", CMD_MSG_ERROR);
		return;
	}

	if (HetuwMod::curStepTime - lastURLOpenRequestTime > urlOpenRequestTimeout) {
		lastURLOpenRequest = "";
		addCmdMessageToChatWindow("That url request has expired.", CMD_MSG_ERROR);
		return;
	}

	std::string url_copy = lastURLOpenRequest;
	lastURLOpenRequest = ""; // single use, so a stale request cant be triggered later
	launchURL(&url_copy[0]);
}

void Phex::chatCmdTEST(std::vector<std::string> input) {
	if (true) return;
	serverCmdGET_ALL_PLAYERS(input);
	LiveObject *o = HetuwMod::ourLiveObject;
	ObjectRecord* obj = getObject(o->displayID);
	printf("Phex numSprites: %d", obj->numSprites);
	std::string str = "";
	for (int i=0; i< obj->numSprites; i++) {
		str = "";
		str += " "+to_string((int)(obj->spriteColor[i].r*255));
		str += " "+to_string((int)(obj->spriteColor[i].g*255));
		str += " "+to_string((int)(obj->spriteColor[i].b*255));
		printf("Phex %d: %s\n", i, str.c_str());
	}
}

// Respond to pokes for testing
void Phex::pokeResp(std::string message) {
	if(!beenPoked) return;
	if(message.length() < 1) return;
	tcp.send("POKE_RESPONSE " + lastPokeHash + " " + message);
}

void Phex::setArray(float arrDst[], const float arrSrc[], int size) {
	for (int i=0; i<size; i++) arrDst[i] = arrSrc[i];
}

void Phex::setArray(double arrDst[], const double arrSrc[], int size) {
	for (int i=0; i<size; i++) arrDst[i] = arrSrc[i];
}

void Phex::multipleArray(double arr[], double factor, int size) {
	for (int i=0; i<size; i++) arr[i] *= factor;
}

void Phex::hexToColors(std::string& hex, float rgba[], int size) {
	if (size < 0) size = hex.length()/2;
	for (int i=0; i<size; i++) {
		std::string s = "0x"+hex.substr(i*2, 2);
		unsigned int x = std::stoul(s, nullptr, 16);
		rgba[i] = x / 255.0f;
	}
}

std::string Phex::colorToHex(float f) {
	if (f > 1.0f) f = 1.0f;
	if (f < 0.0f) f = 0.0f;
	float a = f*255;
	float b = a/16;
	float c = b-(int)b;
	int digitA = (int)b;
	int digitB = (int)(c*16);
	//printf("Phex f:%f, a:%f, b:%f, c:%f, dA %d %c dB %d %c\n", f, a, b, c, digitA, hexDigits[digitA], digitB, hexDigits[digitB]);
	string str = ""; str += hexDigits[digitA]; str += hexDigits[digitB];
	return str;
}

std::string Phex::colorsToHex(float rgba[], int size) {
	std::string str="";
	for (int i=0; i<size; i++) {
		str += colorToHex(rgba[i]);
	}
	return str;
}

bool Phex::strEquals(std::string strA, std::string strB) {
	return strA.compare(strB) == 0;
}

void Phex::strToUpper(std::string &str) {
	for (size_t i=0; i < str.length(); i++) str[i] = toupper(str[i]);
}

void Phex::strToLower(std::string &str) {
	for (size_t i=0; i < str.length(); i++) str[i] = tolower(str[i]);
}

std::string Phex::joinStr(std::vector<std::string> strVector, string seperator, int offset) {
	std::string str = "";
	for (unsigned i=offset; i<strVector.size(); i++) {
		str += strVector[i];
		if (i+1 != strVector.size()) str += seperator;
	}
	return str;
}

doublePair Phex::getStringWidthHeight(doublePair startPos, string str) {
	HetuwMod::pointFromPercentToMapCoords(startPos.x, startPos.y);
	SimpleVector<doublePair> outPos;
	mainFont->getCharPos(&outPos, str.c_str(), startPos, alignLeft);
	doublePair widthHeight = { mainFont->hetuwWidth, mainFont->hetuwHeight };
	widthHeight.x /= HetuwMod::viewWidth; widthHeight.y /= HetuwMod::viewHeight;
	return widthHeight;
}

// YummyLife: getStringWidthHeight stops short of the last character's advance,
// which is near enough to center by but would hang right aligned text over the
// edge of the window.  getCharPos leaves hetuwNextCharPos one space short of
// where the line really ends, so adding that space back gives the full width.
double Phex::getStringDrawWidth(doublePair startPos, string str) {
	HetuwMod::pointFromPercentToMapCoords(startPos.x, startPos.y);
	SimpleVector<doublePair> outPos;
	mainFont->getCharPos(&outPos, str.c_str(), startPos, alignLeft);
	double lineEnd = mainFont->hetuwNextCharPos.x + mainFont->hetuwGetSpaceWidth();
	return (lineEnd - startPos.x) / HetuwMod::viewWidth;
}

double Phex::getLineHeight(HetuwFont *font) {
	double lineHeight = font->getFontHeight();
	lineHeight /= HetuwMod::viewHeight;
	return lineHeight;
}

void Phex::drawString(string str, doublePair startPos) {
	HetuwMod::pointFromPercentToMapCoords(startPos.x, startPos.y);
	startPos.y -= mainFont->hetuwGetHalfSpriteHeight();
	mainFont->drawString(str.c_str(), startPos, alignLeft);
}

void Phex::Text::getWidthHeight() {
	double scaleTemp = mainFont->hetuwGetScaleFactor();
	mainFont->hetuwSetScaleFactor(scaleTemp * scale);

	doublePair pos = drawStartPos;
	HetuwMod::pointFromPercentToMapCoords(pos.x, pos.y);
	SimpleVector<doublePair> outPos;
	mainFont->getCharPos(&outPos, str.c_str(), pos, alignLeft);
	width = mainFont->hetuwWidth / HetuwMod::viewWidth;
	height = mainFont->hetuwHeight / HetuwMod::viewHeight;

	doublePair cursorPos = mainFont->hetuwNextCharPos;
	cursorPos.y -= mainFont->getFontHeight() * 0.95;
	double halfSpaceWidth = mainFont->hetuwGetSpaceWidth() / 2;
	cursorRec[0] = cursorPos.x - halfSpaceWidth;
	cursorRec[2] = cursorPos.x + halfSpaceWidth;
	double halfSpriteHeight = mainFont->hetuwGetHalfSpriteHeight() * 0.8;
	cursorRec[1] = cursorPos.y - halfSpriteHeight;
	cursorRec[3] = cursorPos.y + halfSpriteHeight;
	double cursorPaddingY = halfSpriteHeight*0.15;
	cursorRec[1] += cursorPaddingY;
	cursorRec[3] += cursorPaddingY;
	HetuwMod::recFromMapToPercentCoords(cursorRec);
	HetuwMod::addToRec(cursorRec, -drawStartPos.x, -drawStartPos.y);

	mainFont->hetuwSetScaleFactor(scaleTemp);
}

void Phex::Text::setTextPosToCenter(double rec[4]) {
	double recWidthHalf = (rec[2]-rec[0])/2.0;
	double recHeightHalf = (rec[3]-rec[1])/2.0;
	drawStartPos.x = rec[0] + recWidthHalf - width/2.0;
	drawStartPos.y = rec[1] + recHeightHalf + height/2.0;

	double scaleTemp = mainFont->hetuwGetScaleFactor();
	mainFont->hetuwSetScaleFactor(scaleTemp * scale);

	// substract the special height of chracters like 'g' that go below the normal text position
	drawStartPos.y -= mainFont->hetuwGetHalfSpriteHeight()/8/HetuwMod::viewHeight;

	mainFont->hetuwSetScaleFactor(scaleTemp);
}

void Phex::Text::draw() {
	double scaleTemp = mainFont->hetuwGetScaleFactor();
	mainFont->hetuwSetScaleFactor(scaleTemp * scale);
	drawString(str, drawStartPos);
	mainFont->hetuwSetScaleFactor(scaleTemp);

	if (!bDrawCursor) return;
	if (lastChangedTime+1 < HetuwMod::curStepTime) {
		if ((unsigned long)(HetuwMod::curStepTime*2.0) % 2 == 0) return;
	}
	double drawRec[4];
	setArray(drawRec, cursorRec, 4);
	HetuwMod::addToRec(drawRec, drawStartPos.x, drawStartPos.y);
	HetuwMod::hDrawRecFromPercent(drawRec);
}

void Phex::createUser(std::string &hash, bool active) {
	users[hash].hash = hash;
	if (active) {
		users[hash].lastSeen = time(NULL);
	}
}

void Phex::createLifeProfile(int lifeID, std::string channel) {
    if (lifeIdToProfiles.find(lifeID) == lifeIdToProfiles.end()) {
        LifeProfile newProfile;
        newProfile.lifeID = lifeID;
		newProfile.channel = channel;
        // Insert the new profile into the map
        lifeIdToProfiles[lifeID] = newProfile;
    }
}

std::string* Phex::getUserDisplayName(std::string &hash) {
	createUser(hash, false);
	if (users[hash].displayName.length() > 0) return &users[hash].displayName;
	users[hash].displayName = string(users[hash].name);
	if (users[hash].displayName.length() < 1) {
		users[hash].displayName = users[hash].hash;
		if (users[hash].displayName.length() > ChatElement::maxHashDisplayLength)
			users[hash].displayName = users[hash].displayName.substr(0, ChatElement::maxHashDisplayLength);
	}
	return &users[hash].displayName;
}

time_t Phex::strToTimeT(std::string str) {
	return (time_t) strtol(str.c_str(), NULL, 10); // on some architectures it may be 32 bit integer and the cast will cause an overflow
}

void Phex::onZoom() {
	setMainFontScale();
	mainChatWindow.onZoom();
	if (!buttons.empty()) placeButtons();
}

static bool isWordSeperator(char c) {
	return c == ' ' || c == '\n' || c == '\r';
}

static std::string trimTrailingWhitespace(const std::string& str) {
    size_t end = str.find_last_not_of(" \t\n\r");
    if (end == std::string::npos) {
        return ""; // The string is all whitespace
    }
    return str.substr(0, end + 1);
}

// Note: We do not break up long words that don't fit on a line. We let other processes handle that
// YummyLife: Implement simple text-wrapping onto old code
std::string Phex::wrapText(std::string text) {
	size_t textLen = text.length();

	// the font wraps at a fixed x, so text has to be measured from the same
	// place it gets drawn or it wraps to the wrong width
	doublePair measurePos = { mainChatWindow.rec[0], 0 };

	// 'Ig' goes to max heigh and low, so we can use it to get the max height of a single line
	double singleLineHeight = getStringWidthHeight(measurePos, "Ig").y;

	std::string wrappedText = "";


	std::string line = "";
	size_t i = 0;
	while (i < textLen) {
		// Add any next whitespace
		while(i < textLen && isWordSeperator(text[i])) {
			line += text[i];
			i++;
		}

		// Get next whole word
		std::string word = "";
		while(i < textLen && !isWordSeperator(text[i])) {
			word += text[i];
			i++;
		}

		// If the word fits on the current line put it in; 'Wi' is just an extra bit of length to make sure the word ALWAYS fits
		if(getStringWidthHeight(measurePos, line + word + "Wi").y <= singleLineHeight*1.1) {
			line += word;
		} else {
			std::string finishedLine = trimTrailingWhitespace(line); // This could remove \n if there is multiple at the end of a line
			if (finishedLine.length() > 0) wrappedText += finishedLine + "\n";
			line = word;
		}
	}
	wrappedText += line;
	return wrappedText;
}

// 'detailed' not implemented
// YummyLife: Ask PhexPlus to send info (in form of SAY_RAW) about a cursename we hover over
void Phex::printLastOholCurseProfile(bool detailed) {
	if(!HetuwMod::bRequestLifeProfiles) return;
	double timeSinceLastHover = game_getCurrentTime() - HetuwMod::timeLastPlayerHover;
	int lifeID = HetuwMod::selectedPlayerID;

	// Too long since last hover or no player selected
	if(timeSinceLastHover > 2 || lifeID <= 0) {
		addCmdMessageToChatWindow("You need to hover over a player", CMD_MSG_ERROR);
		return;
	}

	LifeProfile &profile = lifeIdToProfiles[HetuwMod::selectedPlayerID];
	std::string n = profile.cursename;
	if(profile.lifeID == -1 || n.length() == 0) {
		addCmdMessageToChatWindow("No profile found for this player", CMD_MSG_ERROR);
		return; // No profile found
	}

	std::string life_id_str = std::to_string(lifeID);

	std::string msg = "Requesting profile data";
	addCmdMessageToChatWindow(msg);

	tcp.send("USER_CMD getprofile " + n);
}

void Phex::handlePlayerSays(int playerId, const char* msg, bool isCurse, int x, int y, int msg_x, int msg_y) {
	if(!doSendPS) return;
	if(!HetuwMod::bAllowPhexMessageSending) return;

	// Ignore some messages that aren't interesting
	if( strcmp( msg, "+FAMILY+" ) == 0 ) return;
	if( strcmp( msg, "+HOME+" ) == 0 ) return;
	if( strcmp( msg, "+HOMESICK+" ) == 0 ) return;
	if( strcmp( msg, "+MORE FOOD+" ) == 0 ) return;

	std::string fMsg = msg;
	if(fMsg.length() == 0) return;

    // Replace all spaces with underscores
    size_t pos = 0;
    while ((pos = fMsg.find(" ", pos)) != std::string::npos) {
        fMsg.replace(pos, 1, "_");
        pos += 1;
    }

	std::string isC = isCurse ? "1" : "0";
	std::string coord_str = " " + std::to_string(x) + " " + std::to_string(y) + " " + std::to_string(msg_x) + " " + std::to_string(msg_y);
	if(x == 1977 || y == 1977) coord_str = ""; // If the coordinates are 1977, we don't want to send them, that's the default value
	std::string str = "PLAYER_SAYS "+std::to_string(playerId)+" "+fMsg+" "+isC + coord_str;
	tcp.send(str);
}

void Phex::ChatWindow::addElement(ChatElement element) {
	doublePair pos = {rec[0], rec[1]};

	// measure once, here, so drawing a segment is only ever a draw call
	element.textHeight = 0;
	for (ChatSegment &segment : element.segments) {
		if (segment.kind == ChatSegment::Border) {
			// a divider takes a shorter row of its own; 'Ig' reaches highest and lowest, so it measures a full text line
			segment.height = getStringWidthHeight(pos, "Ig").y * borderLineHeightFactor;
		} else {
			segment.height = getStringWidthHeight(pos, segment.textToDraw).y;
			segment.drawX = rec[0];
			// anything not left aligned is always a single line, so its measured width is the width of the line we are about to draw
			if (segment.align != ChatSegment::AlignLeft) {
				double freeSpace = (rec[2] - rec[0]) - getStringDrawWidth(pos, segment.textToDraw);
				if (freeSpace < 0) freeSpace = 0;
				segment.drawX += segment.align == ChatSegment::AlignCenter ? freeSpace / 2.0 : freeSpace;
			}
		}
		element.textHeight += segment.height;
	}

	elements.push_back(element);
	if (!hasFocus || scrollPos == (int)elements.size() - 2) {
		scrollToBottom();
	}
}

void Phex::ChatWindow::onZoom() {
	if (true) return;
	textDrawPos.x = rec[0]*HetuwMod::viewWidth - (HetuwMod::viewWidth/2);
	textDrawPos.y = rec[1]*HetuwMod::viewHeight - (HetuwMod::viewHeight/2);
	for(int i=(int)elements.size()-1; i>=0; i--) {
		elements[i].textHeightScaled = elements[i].textHeight * HetuwMod::zoomScale;
		textDrawPos.y += elements[i].textHeightScaled;
	}
}

bool Phex::ChatWindow::onScroll(int dir) {
	scrollPos -= dir;
	if (scrollPos < 0) {
		scrollPos = 0;
	} else if (scrollPos >= (int)elements.size()) {
		scrollPos = (int)elements.size() - 1;
	}
	return true;
}

void Phex::ChatWindow::draw(bool bDraw) {
	double y = rec[1];
	topMinimum = 0;

	if (bDraw) setDrawColor(1.0f, 1.0f, 1.0f, 1.0f);

	// This should not happen, but making sure before we index with it
	if (scrollPos >= (int)elements.size()) {
		scrollPos = (int)elements.size() - 1;
	}

	for(int i=(int)scrollPos; i>=0; i--) {
		if (msgDisplayDur > 0)
			if ((int)(scrollPos + 1 - i) > drawMaxElements)
				if (elements[i].unixTimeStamp+msgDisplayDur < HetuwMod::curStepSecondsSince1970) break;

		// this message begins above the top of the window, everything above it is out of view
		if (y >= rec[3]) break;

		// y is the bottom of the message; its segments stack downwards from the top
		double segY = y + elements[i].textHeight;
		for (const ChatSegment &segment : elements[i].segments) {
			// Drop out of view segments
			if (segY <= rec[3]) {
				if (segY > topMinimum) topMinimum = segY;
				if (bDraw) {
					if (segment.kind == ChatSegment::Border) {
						double thickness = segment.height * borderThicknessFactor;
						double lineRec[4];
						lineRec[0] = rec[0];
						lineRec[2] = rec[2];
						lineRec[1] = segY - (segment.height + thickness) / 2.0;
						lineRec[3] = lineRec[1] + thickness;

						HetuwMod::hSetDrawColor(colorChatBorder);
						HetuwMod::hDrawRecFromPercent(lineRec);
						setDrawColor(1.0f, 1.0f, 1.0f, 1.0f); // restore for the text segments
					} else {
						drawString(segment.textToDraw.c_str(), {segment.drawX, segY});
					}
				}
			}
			segY -= segment.height;
		}
		y += elements[i].textHeight;
	}

	if (bDraw && isScrolledUp()) {
		drawString("...", { rec[0], rec[1] + HetuwMod::zoomScale*0.005 });
	}
}

double Phex::ChatWindow::getTopMinimum() {
	draw(false);
	return topMinimum;
}

void Phex::addCmdMessageToChatWindow(std::string msg, int type) {
	std::string colorCode = "";
	if (type == CMD_MSG_ERROR) colorCode = colorCodeCmdMessageError;
	else colorCode = colorCodeCmdMessage;

	ChatElement element;
	element.unixTimeStamp = time(NULL);
	element.segments = buildChatSegments(colorCode + msg + colorCodeWhite, colorCode);
	mainChatWindow.addElement(element);
}

void Phex::Button::draw() {
	if (!visible) return;
	HetuwMod::hSetDrawColor(colorBckgr);
	HetuwMod::hDrawRecFromPercent(rec);
	if (highlightIsActive) {
		HetuwMod::hSetDrawColor(colorBckgrHighlight);
		HetuwMod::hDrawRecFromPercent(rec);
	}
	setDrawColor(1.0, 1.0, 1.0, 1.0);
	if (bDrawBorder) {
		HetuwMod::hDrawRecsFromPercent(borderRecs, 4);
	}
	text.draw();
}

void Phex::Button::calcTextDimensions() {
	text.getWidthHeight();
	textPaddingY = text.height * textPadding;
	textPaddingX = textPaddingY * HetuwMod::viewHeightToWidthFactor * 1.05;
}

void Phex::Button::calcRecDimensions() {
	if (!widthIsSet)  rec[2] = rec[0] + text.width +  (textPaddingX*2);
	if (!heightIsSet) rec[3] = rec[1] + text.height + (textPaddingY*2);
}

void Phex::Button::calcDimensions() {
	calcTextDimensions();
	calcRecDimensions();
}

void Phex::Button::setBorderRecs() {
	double borderHeight = borderSize;
	double borderWidth = borderSize * HetuwMod::viewHeightToWidthFactor;
	if (!borderSizeIsSet) {
		borderHeight = HetuwMod::getRecHeight(rec) * 0.08;
		borderWidth = borderHeight * HetuwMod::viewHeightToWidthFactor;
	}
	HetuwMod::set4BorderRecs(rec, borderRecs, borderWidth, borderHeight);
}

void Phex::Button::setDrawData() {
	calcDimensions();
	text.setTextPosToCenter(rec);
	if (bDrawBorder) setBorderRecs();
}

void Phex::setInputRecDrawData() {
	recInput[0] = recBckgr[0]+(textInRecPaddingX/2);
	recInput[2] = recBckgr[2]-(textInRecPaddingX/2);
	recInput[1] = recBckgr[1]+textInRecPaddingY;
	inputText.drawStartPos.x = recInput[0]+(textInRecPaddingX/2);
	inputText.drawStartPos.y = recInput[1];

	inputText.getWidthHeight();
	double height = inputText.height;

	recInput[3] = recInput[1]+height;
	inputText.drawStartPos.y = recInput[3]+(textInRecPaddingY*0.07);
	recInput[3] += textInRecPaddingY/2.0;
}

void Phex::drawInputRec() {
	HetuwMod::hSetDrawColor(colorRecInput);
	HetuwMod::hDrawRecFromPercent(recInput);
	setDrawColor(1.0, 1.0, 1.0, 1.0);
	inputText.draw();
}

void Phex::handleChatCommand(std::string input) {
	std::vector<std::string> splittedMsg = HetuwMod::splitStrXTimes(input, ' ', 99);
	std::string command = splittedMsg[0];
	command = command.substr(1, command.length());
	strToUpper(command);
	if (command.length() <= 0) {
		addCmdMessageToChatWindow("invalid command", CMD_MSG_ERROR);
		return;
	}

	if (chatCommands.find(command) == chatCommands.end()) {
		addCmdMessageToChatWindow("unknown command "+command, CMD_MSG_ERROR);
		return;
	}
	if (chatCommands[command].minWords > (int)splittedMsg.size()) {
		addCmdMessageToChatWindow("command needs atleast "+to_string(chatCommands[command].minWords-1)+" arguments", CMD_MSG_ERROR);
		return;
	}
	if (tcp.status != TCPConnection::ONLINE && !chatCommands[command].allowOffline) {
		addCmdMessageToChatWindow("You are not connected to the Phex server.", CMD_MSG_ERROR);
		return;
	}
	chatCommands[command].func(splittedMsg);
}

void Phex::sendUserCommand(const std::string &command) {
	if (!HetuwMod::phexIsEnabled) {
		addCmdMessageToChatWindow("Phex is not enabled.", CMD_MSG_ERROR);
		return;
	}
	if (tcp.status != TCPConnection::ONLINE) {
		addCmdMessageToChatWindow("You are not connected to the Phex server.", CMD_MSG_ERROR);
		return;
	}
	tcp.send("USER_CMD " + command);
}

void Phex::sendInputStr() {
	if (inputText.str.length() < 1) return;
	if (inputText.str[0] == chatServerCmdChar) {
		std::string sendToServer = "USER_CMD "+inputText.str.substr(1, inputText.str.length()-1);
		tcp.send(sendToServer);
		return;
	}
	if (inputText.str[0] == chatCmdChar) {
		handleChatCommand(inputText.str);
		return;
	}
	tcp.send("SAY "+channelName+" "+inputText.str);

	if (users[publicHash].name.length() < 1) {
		addCmdMessageToChatWindow("to set your name type: /name yourName");
	}
}

bool Phex::addToInputStr(unsigned char c) {
	if (c == 13) { // enter
		if (tcp.status != TCPConnection::ONLINE && inputText.str[0] != chatCmdChar) return true;
		sendInputStr();
		inputText.str = "";
		mainChatWindow.scrollToBottom();
		return true;
	}
	inputText.setLastChangedTime();
	if (c == 8) { // backspace
		inputText.deleteLastChar();
		return true;
	}
	if (c < 32) return false;
	if (inputText.str.length() > PHEX_MAX_INPUT_STR_LENGTH) return false;
	inputText.str += c;
	return true;
}

void Phex::sendFirstMessage() {
	string clientName = "yummylife";
	string phexVersionNumber = to_string(PHEX_VERSION);
	string secretHash = getSecretHash();
	string ClinetVersion = to_string(softwareVersionNumber) + (yumSubVersion);
	string msg = "FIRST "+clientName+" "+phexVersionNumber+" "+secretHash+" v"+ClinetVersion;
	tcp.send(msg);
}

void Phex::joinChannel(std::string inChannelName) {
	if (channelName.length() > 0) tcp.send("LEAVE "+channelName);
	channelName = inChannelName;
	tcp.send("JOIN "+channelName);
	mainChatWindow.clear();
	tcp.send("GETLAST "+channelName+" 30");
	// Phex can come online after we already died (quick /die), when we have
	// no life; the next birth sends it instead
	if (bSendFakeLife) sendServerLife(1);
	else if (HetuwMod::ourLiveObject != NULL) sendServerLife(HetuwMod::ourLiveObject->id);
	if (!HetuwMod::phexSkipTOS) {
		tcp.send("USER_CMD tos");
	}
	lifeIdToProfiles.clear(); // Sendinf GET_LIFE_PROFILES will get us all of them again
	// First Phex protocol that supports life profiles is 8; PhexPlus
	if(HetuwMod::bRequestLifeProfiles){
		tcp.send("GET_LIFE_PROFILES "+channelName+" 1");
	}
}

void Phex::sendServerLife(int life) {
	std::string msg = "SERVER_LIFE ";
	msg += std::string(HetuwMod::serverIP)+" ";
	msg += std::to_string(life);
	tcp.send(msg);
}

void Phex::draw() {
	if (!HetuwMod::phexIsEnabled) return;

	lifeStarted = true;
	if (HetuwMod::bDrawBiomeInfo) testDrawBiomeChunks();
	fontSetMaxX();
	keyHandler.step();
	if (sendBiomeDataActive && intervalSendBiomeData.step()) loopBiomeChunks();
	if (sendPositionActive && intervalSendPosition.step()) sendPosition();
	if(sendCurseNamesActive && intervalSendCurseNames.step()) sendNewCurseNames();
	if (sendAllPlayerPosActive && intervalSendAllPlayerPos.step()) sendAllNewPlayerPositions();

	if (isMinimized) drawMinimized();
	else drawNormal();

	// corner buttons while nothing shows, otherwise the bar
	butPhex.visible = butVoice.visible = panelIdle;
	butPhexBar.visible = butVoiceBar.visible = !panelIdle;
	butPhex.draw();
	setArray(butPhexBar.colorBckgr, butPhex.colorBckgr, 4);
	butPhexBar.draw();
	drawVoiceButton();
}

void Phex::drawNormal() {
	panelIdle = false;
	setInputRecDrawData();

	HetuwMod::hSetDrawColor(colorRecBckgr);
	HetuwMod::hDrawRecFromPercent(recBckgr);

	setDrawColor(1.0, 1.0, 1.0, 1.0);
	mainChatWindow.rec[1] = recInput[3] + textInRecPaddingY;
	mainChatWindow.draw();

	// Phex can disconnect on its own, so the label follows the connection
	const char *turnLabel = tcp.keepConnected ? "Turn Off" : "Turn On";
	if (!strEquals(butTurnOff.text.str, turnLabel)) {
		butTurnOff.text.str = turnLabel;
		butTurnOff.setDrawData();
	}
	butTurnOff.draw();
	butMinimize.draw();

	//setDrawColor(0.6, 0.0, 1.0, 0.5);
	//HetuwMod::hDrawRecFromPercent(titleText.rec);
	titleText.draw();

	setDrawColor(1.0, 1.0, 1.0, 1.0);
	HetuwMod::hDrawRecFromPercent(recLineBelowTitle);
	textHotKeyInfo.draw();
	HetuwMod::hDrawRecFromPercent(recLineBelowHotKey);

	drawInputRec();
}

void Phex::drawMinimized() {
	if (bDrawRecInput) {
		setInputRecDrawData();
		mainChatWindow.rec[1] = recInput[3] + textInRecPaddingY;
		mainChatWindow.msgDisplayDur = ChatWindow::messageDisplayDurationInSec;
		mainChatWindow.drawMaxElements = 4;
	} else {
		mainChatWindow.rec[1] = recBckgr[1] + textInRecPaddingY;
		mainChatWindow.msgDisplayDur = ChatWindow::messageDisplayDurationInSec;
		mainChatWindow.drawMaxElements = 0;
	}

	butMaximize.visible = false;

	double chatTop = mainChatWindow.getTopMinimum();
	panelIdle = chatTop <= 0 && !bDrawRecInput;
	if (panelIdle) return;

	if (chatTop <= 0) {
		recBckgr[3] = mainChatWindow.rec[1];
	} else {
		recBckgr[3] = chatTop + textInRecPaddingY;
	}

	if (hasFocus) {
		butMaximize.visible = true;
		butMaximize.setY(recBckgr[3]);
		butMaximize.setDrawData();
		recBckgr[3] = butMaximize.rec[3];
	}

	HetuwMod::hSetDrawColor(colorRecBckgr);
	HetuwMod::hDrawRecFromPercent(recBckgr);

	if (hasFocus) butMaximize.draw();

	mainChatWindow.draw();

	if (bDrawRecInput) drawInputRec();
}

void Phex::minimize() {
	if (isMinimized) return;
	isMinimized = true;

	butTurnOff.visible = false;
	butMinimize.visible = false;
	onUpdateFocus(false);
}

void Phex::maximize() {
	if (!isMinimized) return;
	isMinimized = false;

	mainChatWindow.msgDisplayDur = -1;
	mainChatWindow.drawMaxElements = 99999;
	setArray(recBckgr, recBckgrBig, 4);
	butTurnOff.visible = true;
	butMinimize.visible = true;
	inputText.bDrawCursor = true;
	onUpdateFocus(true);
}

string Phex::getSecretHash() {
	char *accKey = getPureAccountKey();
	int keyLength = strlen(accKey)+5;
	char key[keyLength];
	sprintf(key, "%sphex", accKey);
	char *hash = hmac_sha1("phex", key);
	string strHash(hash);
	delete[] hash;
	delete[] accKey;
	return strHash;
}

void Phex::onReceivedMessage(std::string msg) {
	if (msg.length() <= 0) {
		printf("Phex Error: received empty message from server\n");
		return;
	}
	std::vector<std::string> splittedMsg = HetuwMod::splitStrXTimes(msg, ' ', 99);
	std::string command = splittedMsg[0];
	if (command.length() <= 0) {
		printf("Phex Error: received empty command from server\n");
		return;
	}
	if (serverCommands.find(command) == serverCommands.end()) {
		printf("Phex Error: unknown command '%s'\n", command.c_str());
		printf("Phex Error: message: '%s'\n", msg.c_str());
		tcp.send(std::string("IDK ") + command);
		return;
	}
	if (serverCommands[command].minWords > (int)splittedMsg.size()) {
		printf("Phex Error: server message to short, expected atleast %d words, but got %d\n", serverCommands[command].minWords, (int)splittedMsg.size());
		printf("Phex Error: message: '%s'\n", msg.c_str());
		std::stringstream ss;
		ss << "IDK " << command << " " << (splittedMsg.size() - 1);
		tcp.send(ss.str());
		return;
	}
	serverCommands[command].func(splittedMsg);
}

void Phex::onConnectionStatusChanged(TCPConnection::statusType status) {
	/* This causes a re-measure of the status text, so wrapping needs to be
	 * disabled for the duration.
	 */
	mainFont->hetuwMaxXActive = false;

	switch (status) {
		case TCPConnection::UNINITIALIZED:
		case TCPConnection::OFFLINE:
			HetuwMod::writeLineToLogs("phex_status", "offline");
			titleText.setToOffline();
			setArray(butPhex.colorBckgr, colorButPhexOffline, 4);
			break;
		case TCPConnection::CONNECTING:
			HetuwMod::writeLineToLogs("phex_status", "connecting");
			titleText.setToConnecting();
			setArray(butPhex.colorBckgr, colorButPhexConnecting, 4);
			initVariables(); // Reset variables on Connecting
			bSendFirstMsg = true;
			break;
		case TCPConnection::ONLINE:
			HetuwMod::writeLineToLogs("phex_status", "online");
			titleText.setToOnline();
			setArray(butPhex.colorBckgr, colorButPhexOnline, 4);
			channelName = "";
			if (bSendFirstMsg) {
				sendFirstMessage();
				bSendFirstMsg = false;
			}
			if (forceChannel.length() > 1) joinChannel(forceChannel);
			else joinChannel(string(HetuwMod::serverIP));
			break;
	}

	mainFont->hetuwMaxXActive = true;
}

void Phex::drawVoiceButton() {
	static const float colors[][4] = {
		{0.35f, 0.35f, 0.35f, 0.6f}, // off
		{0.3f, 0.3f, 0.0f, 0.6f},    // connecting
		{0.0f, 0.6f, 0.0f, 0.6f},    // ready
		{0.1f, 0.7f, 1.0f, 0.9f},    // talking
		{0.8f, 0.4f, 0.0f, 0.7f},    // no access yet
		{0.6f, 0.0f, 0.0f, 0.6f},    // problem
		{0.8f, 0.4f, 0.0f, 0.7f},    // mic off
	};
	const float *color = colors[VoiceChat::indicator()];
	setArray(butVoice.colorBckgr, color, 4);
	setArray(butVoiceBar.colorBckgr, color, 4);
	butVoice.draw();
	butVoiceBar.draw();
}

void Phex::onClickVoice() {
	VoicePanel::toggle();
}

bool Phex::isReadyForVoice() {
	return HetuwMod::phexIsEnabled && !bSendFakeLife
		&& tcp.status == TCPConnection::ONLINE && !channelName.empty();
}

void Phex::requestVoiceToken(const std::string &secretHash) {
	tcp.send("VOICE_TOKEN " + secretHash);
}

// VOICE_TOKEN <token> <host> <port>
void Phex::serverCmdVOICE_TOKEN(std::vector<std::string> input) {
	int port = atoi(input[3].c_str());
	if (port > 0 && port < 65536) VoiceChat::onToken(input[1], input[2], port);
}

// VOICE_DENIED <code> <explanation...>
void Phex::serverCmdVOICE_DENIED(std::vector<std::string> input) {
	std::string text;
	for (size_t i = 2; i < input.size(); i++) text += (i > 2 ? " " : "") + input[i];
	VoiceChat::onDenied(input[1], text);
}

void Phex::onClickPhex() {
	if (!isMinimized) minimize();
	else onUpdateFocus(!hasFocus);
}

void Phex::onClickTurnOff() {
	if (tcp.keepConnected) tcp.disconnect();
	else tcp.connect();
}

void Phex::onServerJoin() {
	if (!HetuwMod::phexIsEnabled) return;
}

void Phex::onPhexKeyPressed() {
	if (!hasFocus) {
		onUpdateFocus(true);
		return;
	}
	if (!isMinimized) {
		minimize();
		return;
	}
	onUpdateFocus(false);
}

void Phex::onPhexKeyPressed2() {
	if (isMinimized) {
		maximize();
		onUpdateFocus(true);
		return;
	}
	minimize();
	onUpdateFocus(false);
}

bool Phex::onUpdateFocus(bool focus) {
#ifdef MOBILE
	if (focus) androidShowKeyboard(true); // even if it has focus, the player may have closed it
#endif
	if (hasFocus == focus) return false;
	hasFocus = focus;
	bDrawRecInput = hasFocus;
	inputText.bDrawCursor = hasFocus;
#ifdef MOBILE
	if (!focus) androidShowKeyboard(false);
#endif
	if (!hasFocus) {
		mainChatWindow.scrollToBottom();
	}
	return true;
}

void Phex::onMouseEvent(float x, float y) {
	if (!HetuwMod::phexIsEnabled) return;
	HetuwMod::pointFromMapToPercentCoords(x, y);
	for(unsigned k=0; k<buttons.size(); k++) {
		buttons[k]->onMouseEvent(x, y);
	}
	mouseOverBckgr = HetuwMod::pointIsInsideRec(recBckgr, x, y);
}

bool Phex::onMouseDown(float x, float y) {
	if (!HetuwMod::phexIsEnabled) return false;
	if (HetuwMod::livingLifePage->hetuwIsAutoClick()) return false;
	HetuwMod::pointFromMapToPercentCoords(x, y);
	// these sit outside the panel background
	if (butPhex.onMouseDown(x, y) || butVoice.onMouseDown(x, y)
		|| butPhexBar.onMouseDown(x, y) || butVoiceBar.onMouseDown(x, y)) return true;
	if (!HetuwMod::pointIsInsideRec(recBckgr, x, y)) {
		onUpdateFocus(false);
		return false;
	}
	for(unsigned k=0; k<buttons.size(); k++) {
		if (buttons[k]->onMouseDown(x, y)) return true;
	}
	if (panelIdle) return false;
#ifdef MOBILE
	// new messages pile up under the player's thumbs, so while minimized
	// they are only to read; PH opens the panel
	if (isMinimized && !hasFocus) return false;
#endif
	onUpdateFocus(true);
	return true;
}

// same test onMouseDown uses to swallow a click, without the focus change
bool Phex::isPointOverPanel(float x, float y) {
	if (!HetuwMod::phexIsEnabled) return false;
	HetuwMod::pointFromMapToPercentCoords(x, y);
	for (Button *but : { &butPhex, &butVoice, &butPhexBar, &butVoiceBar }) {
		if (but->visible && HetuwMod::pointIsInsideRec(but->rec, x, y)) return true;
	}
#ifdef MOBILE
	if (isMinimized && !hasFocus) return false;
#endif
	return !panelIdle && HetuwMod::pointIsInsideRec(recBckgr, x, y);
}

bool Phex::onMouseUp(float x, float y) {
	if (!HetuwMod::phexIsEnabled) return false;
	HetuwMod::pointFromMapToPercentCoords(x, y);
	for(unsigned k=0; k<buttons.size(); k++) {
		if (buttons[k]->onMouseUp(x, y)) return true;
	}
	return false;
}

bool Phex::onScroll(int dir) {
	if (!mouseOverBckgr || !lifeStarted || !hasFocus || !HetuwMod::phexIsEnabled) {
		return false;
	}

	if (mainChatWindow.onScroll(dir)) return true;

	return false;
}

void Phex::onKey(unsigned char inASCII) {
	if (!hasFocus) return;
	addToInputStr(inASCII);
}

bool Phex::onKeyDown(unsigned char inASCII) {
	if (!HetuwMod::phexIsEnabled) return false;
	if (HetuwMod::isCharKey(inASCII, HetuwMod::charKey_Phex)) {
		if (isCommandKeyDown()) onPhexKeyPressed2();
		else onPhexKeyPressed();
		return true;
	}

	// 8 = backspace -> disable keyHandler except for backspace because of unknown bug
#ifdef MOBILE
	onKey(inASCII); // the on-screen keyboard repeats by itself
#else
	if (inASCII != 8) onKey(inASCII);
	else keyHandler.onKeyDown(inASCII);
#endif

	if (!hasFocus) return false;
	return true;
}

bool Phex::onKeyUp(unsigned char inASCII) {
	if (!HetuwMod::phexIsEnabled) return false;
	keyHandler.onKeyUp(inASCII);
	if (!hasFocus) return false;
	return true;
}

void Phex::onRingBell(int x, int y) {
	if (!HetuwMod::phexIsEnabled) return;
	tcp.send("BELL "+to_string(x)+" "+to_string(y)+" "+string(HetuwMod::serverIP));
}

void Phex::onRingApoc(int x, int y) {
	if (!HetuwMod::phexIsEnabled) return;
	tcp.send("APOC "+to_string(x)+" "+to_string(y)+" "+string(HetuwMod::serverIP));
}

void Phex::onBirth() {
	if (!HetuwMod::phexIsEnabled) return;
	if(YummyLife::AccountManager::loginSharedAccountIndex != -1) {
		return;
	} // Don't connect if we are using a shared account

	// Re-initialize Phex on birth when socket is online to ensure a clean state
	if (ALWAYS_RECONNECT_PHEX_ON_BIRTH && tcp.status != TCPConnection::OFFLINE) {
		HetuwMod::writeLineToLogs("phex_status", "reconnecting on birth");
		tcp.disconnect();
		tcp.step(); // Process disconnect immediately, and handle any lingering events
		initVariables(); // Reset variables
		if (!HetuwMod::phexStartOffline) tcp.connect();
	}

	if (tcp.status == TCPConnection::ONLINE) {
		std::string expectedChannel;
		if (forceChannel.length() > 1) {
			expectedChannel = forceChannel;
		} else {
			expectedChannel = HetuwMod::serverIP;
		}

		if (channelName != expectedChannel) {
			HetuwMod::writeLineToLogs("phex_status", channelName + " != " + expectedChannel + ", reconnecting");
			tcp.reconnect();
		} else {
			sendServerLife(bSendFakeLife ? 1 : HetuwMod::ourLiveObject->id);
		}
	}
	/*
	for (int x=0; x<biomeChunksSentSize; x++) {
		for (int y=0; y<biomeChunksSentSize; y++) {
			biomeChunksSent[x][y] = 0;
		}
	}
	*/
}

void Phex::onGlobalBirthSet(int globalBirthX, int globalBirthY) {
	if (!HetuwMod::phexIsEnabled) return;
	if(tcp.status != TCPConnection::ONLINE) return;
	tcp.send("GPS_SUCCESS " + to_string(globalBirthX) + " " + to_string(globalBirthY) + " " + string(HetuwMod::serverIP));
}

void Phex::onGameStep() {
	if (!HetuwMod::phexIsEnabled) return;

	// Phex originally tcp.step()'d on the livingLifePage draw loop, so this
	// condition is a bit of a kludge to avoid having to rework this module's
	// lifecycle assumptions.
	if (lifeStarted)
		tcp.step();

	if(LBNRequestInProgress) {
		const char* leaderboardName = getLeaderboardName();

		if (!leaderboardName || strlen(leaderboardName) < 1) {
			if(HetuwMod::curStepTime > LBNRequestStartTime + LBN_REQUEST_TIMEOUT) {
				printf("Phex timeout getting leaderboard name\n");
				tcp.send("UNABLE_LEADERBOARD_NAME");
				LBNRequestInProgress = false;
			}
		}
		// Got the leaderboard name - record and send it
		else {
			printf("Phex got leaderboard name: %s\n", leaderboardName);
			lastLBNemail = string(userEmail);
			lastLBNkey = getPureAccountKey();
			lastLBN = string(leaderboardName);
			std::string str = "LEADERBOARD_NAME ";
			str += lastLBN;
			tcp.send(str);
			LBNRequestInProgress = false;
		}
	}
}

void Phex::sendNewCurseNames() {
	if (!HetuwMod::gameObjects) return;
	string str = "CURSENAMES ";
	str += string(HetuwMod::serverIP) + " ";

	int found = 0;
	bool first = true;
	for(int i = 0; i < HetuwMod::gameObjects->size(); i++) {
		LiveObject *o = HetuwMod::gameObjects->getElement( i );
		if (!o) continue;
		ObjectRecord* obj = getObject(o->displayID);
		if (!obj) continue;

		if (!o->curseName || strlen(o->curseName) <= 1) continue;

		int id = o->id;
		std::string curseStr = o->curseName;

		if(curseNamesSentPlayerIDs.find(id) != curseNamesSentPlayerIDs.end()) {
			continue; // already sent cursename for this lifeID
		}

		for (char &ch : curseStr) if (ch == ' ') ch = '_';

		if (!first) str += ",";
		str += to_string(o->id) + " " + curseStr;
		curseNamesSentPlayerIDs.insert(id);
		first = false;
		found++;
	}
	if(found == 0) return; // nothing new to send
	tcp.send(str);
}

// Simplified version of GET_ALL_PLAYERS that only sends player IDs and positions of players in range and alive
// ALL_PLAYER_POS id xd yd,...
void Phex::sendAllNewPlayerPositions() {
	if (!HetuwMod::gameObjects) return;

	std::string str = "ALL_PLAYER_POS ";
	str += string(HetuwMod::serverIP) + " ";

	int found = 0;
	bool first = true;
	for(int i = 0; i < HetuwMod::gameObjects->size(); i++) {
		LiveObject *o = HetuwMod::gameObjects->getElement( i );
		if (!o) continue;
		ObjectRecord* obj = getObject(o->displayID);
		if (!obj) continue;
		if (o->outOfRange) continue;
		if (o->finalAgeSet) continue;

		int x = o->xd;
		int y = o->yd;
		doublePair pa = {(double)x, (double)y};

		auto it = lastSentPlayerPositions.find(o->id);
		if (it != lastSentPlayerPositions.end() && it->second.x == pa.x && it->second.y == pa.y) {
			continue; // position hasn't changed
		}

		if (!first) str += ",";
		str += to_string(o->id) + " " + to_string(x) + " " + to_string(y);
		lastSentPlayerPositions[o->id] = pa; // Use operator[] instead of insert_or_assign
		first = false;
		found++;
	}

	if(found == 0) return; // nothing new to send
	tcp.send(str);
}

// BIOME lifeID chunkX chunkY biomeData...
void Phex::sendBiomeChunk(int chunkX, int chunkY) {
	int tileX = chunkX * biomeChunkSize;
	int tileY = chunkY * biomeChunkSize;
	chunkX += biomeChunksSentSize;
	chunkY += biomeChunksSentSize;
	if (chunkX < 0 || chunkY < 0) return;

	unsigned int bitPos = (unsigned int)( (chunkX%2)+(chunkY%2)*2 );
	
	int arrX = chunkX / 2; // each char can hold the information for 4 chunks
	int arrY = chunkY / 2;
	if (arrX >= biomeChunksSentSize || arrY >= biomeChunksSentSize) return;
	char *c = &biomeChunksSent[arrX][arrY];

	if (*c & (1U << bitPos)) return; // bit is already set
	if(HetuwMod::ourLiveObject == NULL) return;
	if(HetuwMod::ourLiveObject->id <= 0) return;

	std::string sendStr = "BIOME ";
	sendStr += to_string(HetuwMod::ourLiveObject->id) + " ";
	sendStr += to_string(tileX) + " ";
	sendStr += to_string(tileY) + " ";
	for (int y=tileY; y < tileY+biomeChunkSize; y++) {
		for (int x=tileX; x < tileX+biomeChunkSize; x++) {
			int mapI = HetuwMod::livingLifePage->hetuwGetMapI(x, y);
			if (mapI < 0) return; // out of range
			int biomeType = HetuwMod::livingLifePage->mMapBiomes[mapI];
			if (biomeType < 0) return; // chunk contains unloaded areas
			sendStr += to_string(biomeType);
		}
	}
	
	if (HetuwMod::bDrawBiomeInfo) { // for debugging
		float *r = new float[4];
		r[0] = tileX * 128 - 64; // 128 == CELL_D
		r[1] = tileY * 128 - 64;
		r[2] = r[0] + biomeChunkSize*128;
		r[3] = r[1] + biomeChunkSize*128;
		biomeChunksDrawRecs.push_back(r);
		printf("Phex %s\n", sendStr.c_str());
	}

	tcp.send(sendStr);
	*c |= (1U << bitPos); // set bit
}

void Phex::loopBiomeChunks() {
	if (!HetuwMod::ourLiveObject) return;
	if (HetuwMod::livingLifePage->hetuwUsesGlobalOffset()) return;

	int chunkX = HetuwMod::ourLiveObject->xd / biomeChunkSize;
	int chunkY = HetuwMod::ourLiveObject->yd / biomeChunkSize;
	chunkX -= biomeChunksPerInterval/2;
	chunkY -= biomeChunksPerInterval/2;

	for (int x=chunkX; x < (chunkX+biomeChunksPerInterval); x++) {
		for (int y=chunkY; y < (chunkY+biomeChunksPerInterval); y++) {
			sendBiomeChunk(x, y);
		}
	}
}

void Phex::testDrawBiomeChunks() {
	for(unsigned k=0; k<biomeChunksDrawRecs.size(); k++) {
		if (k%4 == 0) setDrawColor(1.0, 0.0, 1.0, 0.5);
		else if (k%4 == 1) setDrawColor(0.0, 1.0, 1.0, 0.5);
		else if (k%4 == 2) setDrawColor(1.0, 1.0, 0.0, 0.5);
		else if (k%4 == 3) setDrawColor(0.0, 1.0, 0.0, 0.5);
		float *r = biomeChunksDrawRecs[k];
		HetuwMod::hDrawRect(r[0], r[1], r[2], r[3]);
	}
}

void Phex::queueGraveIdRequest( int x, int y, int id ) {
	for( const GrvIdEntry &e : pendingGraveIds ) {
		if( e.x == x && e.y == y ) return;
	}
	pendingGraveIds.push_back( { x, y, id } );
	graveIdDebounceStartTime = HetuwMod::curStepTime;
}

void Phex::flushGraveIdRequests() {
	if( pendingGraveIds.empty() ) return;
	if( HetuwMod::curStepTime - graveIdDebounceStartTime
		< graveIdDebounceDelay ) return;
	
	std::string msg = "GRV_IDS";
	for( const GrvIdEntry &e : pendingGraveIds ) {
		msg += " " + to_string( e.x )
		     + " " + to_string( e.y )
		     + " " + to_string( e.id );
	}
	tcp.send( msg );
	printf( "Phex: sent %zu grave id(s)\n", pendingGraveIds.size() );
	pendingGraveIds.clear();
}

void Phex::sendPosition() {
	if (!HetuwMod::ourLiveObject) return;

	int posX = HetuwMod::ourLiveObject->xd;
	int posY = HetuwMod::ourLiveObject->yd;
	if (posX == lastPositionSentX && posY == lastPositionSentY) return;
	lastPositionSentX = posX; lastPositionSentY = posY;
	std::string str = "POSITION "+to_string(posX)+" "+to_string(posY);
	tcp.send(str);
}
