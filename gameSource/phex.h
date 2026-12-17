#ifndef PHEX_H
#define PHEX_H

// YummyLife: Phex version 8 is PhexPlus
#define PHEX_VERSION 14
#define PHEX_CHAR_END 4
#define PHEX_MAX_INPUT_STR_LENGTH 254

#include <string>
#include <vector>
#include <unordered_map>
#include <unordered_set>

#include <time.h>

#include "hetuwmod.h"
#include "hetuwFont.h"
#include "hetuwTCPConnection.h"

class Phex {

public:

	struct Text {
		doublePair drawStartPos = {0,0};
		std::string str = "";
		double scale = 1.0;
		double width = 0;
		double height = 0;
		bool bDrawCursor = false;
		double cursorRec[4];
		double lastChangedTime = 0;

		void deleteLastChar() {
			if (str.length() <= 0) return;
			str = str.substr(0, str.length()-1);
		}
		void getWidthHeight();
		void setTextPosToCenter(double rec[4]);
		void setLastChangedTime() { lastChangedTime = HetuwMod::curStepTime; }
		void log(std::string desc) { printf("Phex %s: %s\n", desc.c_str(), str.c_str()); }
		void draw();
	};

	struct Button {
		Text text;
		double rec[4];
		float colorBckgr[4] = { 0.6, 0.6, 0.6, 0.6 };
		float colorBckgrHighlight[4] = { 0.8, 0.8, 0.8, 0.6 };
		void (*onClicked)();
		bool mouseDown = false;
		bool highlightIsActive = false;
		bool visible = true;
		bool widthIsSet = false;
		bool heightIsSet = false;
		static constexpr float textPadding = 0.1;
		float textPaddingX;
		float textPaddingY;
		bool bDrawBorder = false;
		double borderRecs[4][4];
		double borderSize;
		bool borderSizeIsSet = false;

		void init(std::string str, void (*inOnClicked)()) {
			text.str = str;
			onClicked = inOnClicked;
		}
		void setPosition(double x, double y) {
			float width = rec[2]-rec[0];
			float height = rec[3]-rec[1];
			rec[0] = x; rec[1] = y;
			rec[2] = rec[0]+width; rec[3] = rec[1]+height;
		}
		void setY(double y) {
			float height = rec[3]-rec[1];
			rec[1] = y;
			rec[3] = rec[1]+height;
		}
		void setWidth(double width) {
			rec[2] = rec[0] + width;
			widthIsSet = true;
		}
		void setHeight(double height) {
			rec[3] = rec[1] + height;
			heightIsSet = true;
		}
		void setBorderSize(double inBorderSize) {
			borderSize = inBorderSize;
			borderSizeIsSet = true;
		}
		bool onMouseEvent(float x, float y) {
			if (!visible) return false;
			highlightIsActive = false;
			if (!HetuwMod::pointIsInsideRec(rec, x, y)) return false;
			highlightIsActive = true;
			return true;
		}
		bool onMouseDown(float x, float y) {
			if (!visible) return false;
			if (!HetuwMod::pointIsInsideRec(rec, x, y)) return false;
			mouseDown = true;
			return true;
		}
		bool onMouseUp(float x, float y) {
			if (!mouseDown) return false;
			mouseDown = false;
			if (!visible) return false;
			if (!HetuwMod::pointIsInsideRec(rec, x, y)) return false;
			highlightIsActive = false;
			onClicked();
			return true;
		}
		void setDrawData();
		void draw();
	private:
		void calcTextDimensions();
		void calcRecDimensions();
		void calcDimensions();
		void setBorderRecs();
	};

	struct ChatSegment {
		enum Kind { Text, Border };
		enum Align { AlignLeft, AlignCenter, AlignRight };
		Kind kind = Text;
		Align align = AlignLeft;
		std::string textToDraw; // wrapped, Text only
		double height = 0;
		double drawX = 0; // set when measured, so aligning costs nothing to draw
	};

	struct ChatElement {
		static constexpr int maxHashDisplayLength = 8;
		std::string text;
		std::string hash;
		std::string name = "";
		time_t unixTimeStamp;
		double textHeight; // sum of the segment heights
		double textHeightScaled;
		std::vector<ChatSegment> segments;
	};

	struct ChatWindow {
		static constexpr int messageDisplayDurationInSec = 10;
		double rec[4];
		doublePair textDrawPos;
		std::vector<ChatElement> elements;
		int msgDisplayDur = -1;
		int drawMaxElements = 9999;
		int scrollPos = -1;
		double topMinimum;

		void init(double inRec[4]) { for(int i=0; i<4; i++) rec[i] = inRec[i]; }
		void addElement(ChatElement element);
		void onZoom();
		void draw(bool bDraw=true);
		double getTopMinimum();
		void clear() { elements.clear(); scrollPos = -1; }
		bool isScrolledUp() const { return scrollPos != (int)elements.size() - 1; }
		void scrollToBottom() { scrollPos = (int)elements.size() - 1; }
		bool onScroll(int dir);
	};

	struct PhexTitleText {
		Text phex;
		Text status;
		double rec[4];
		float color[4];
		double recBckgr[4];
		
		PhexTitleText() {
			phex.str = "P H E X";
			phex.scale = 2;
			status.scale = 0.9;
		}
		void init(double inRec[4]) {
			setArray(rec, inRec, 4);
			phex.getWidthHeight();
			phex.setTextPosToCenter(rec);
			setToOffline();
			phex.drawStartPos.y += phex.height/2.0;
			status.drawStartPos.y = phex.drawStartPos.y - phex.height;
		}
		void setStatusPostion() {
			status.getWidthHeight();
			status.setTextPosToCenter(rec);
			status.drawStartPos.y -= phex.height*0.1;
		}
		void setToOffline() {
			status.str = "offline";
			setArray(color, (const float[]){ 1.0f, 0.1f, 0.1f, 1.0f }, 4);
			setStatusPostion();
		}
		void setToOnline() {
			status.str = "online";
			setArray(color, (const float[]){ 0.1f, 1.0f, 0.2f, 1.0f }, 4);
			setStatusPostion();
		}
		void setToConnecting() {
			status.str = "connecting";
			setArray(color, (const float[]){ 1.0f, 0.8f, 0.0f, 1.0f }, 4);
			setStatusPostion();
		}
		void draw() {
			setDrawColor(0.0, 0.0, 0.0, 0.3);
			HetuwMod::hDrawRecFromPercent(recBckgr);
			HetuwMod::hSetDrawColor(color);
			status.draw();
			phex.draw();
		}
	};

	struct ServerCommand {
		void (*func)(std::vector<std::string>);
		int minWords = 1;
	};

	struct ChatCommand {
		void (*func)(std::vector<std::string>);
		int minWords = 1;
		std::string helpStr = "";
		bool allowOffline = false;
	};

	struct User {
		std::string hash = "";
		std::string name = ""; // might be empty
		std::string displayName = ""; // to read call getUserDisplayName(User user), might be hash or name
		std::string channel = ""; // might be empty
		bool online = false;
		int inGameServerPlayerID = -1;
		time_t lastSeen = 0;
	};

	// YummyLife: Explains data about a specific life
	struct LifeProfile {
		struct ClothingSet {
			int hat = -1;
			int tunic = -1;
			int front_shoe = -1;
			int back_shoe = -1;
			int bottom = -1;
			int backpack = -1;
		};

		int lifeID = -1;
		std::string channel = "";
		std::string title = "";
		int opinion = 0; // -2 = bad, -1 = suspicious, 0 = neutral, 1 = good
		float tagColor[4] = {0, 0, 0, 0}; // Overwrites opinion if not 0
		int specialID = -1; // Certain individuals have special things

		float speechColor[4] = {0, 0, 0, 0};
		float speechBubbleColor[4] = {0, 0, 0, 0};
		// Hat, tunic, front_shoe, back_shoe, bottom, backpack

		ClothingSet clothingSetOverride;
		std::unordered_map<int, int> heldItemOverrides; // itemID, overrideID

		std::string cursename = "";
		std::string leaderboardname = "";
		std::string leaderboardID = "";

		const std::string getDisplayName() const {
			if (title.length() > 0) return title;
			if (leaderboardname.length() > 0) return leaderboardname;
			if (cursename.length() > 0) return cursename;
			return "";
		}

		const float* getTagColor() const {
			static const float defaultColor[4] = {1, 1, 1, 1};
			static const float badColor[4] = {1, 0, 0, 1};
			static const float suspiciousColor[4] = {1, 0.5, 0, 1};
			static const float goodColor[4] = {0, 1, 0, 1};

			if (tagColor[0] > 0 || tagColor[1] > 0 || tagColor[2] > 0 || tagColor[3] > 0) return tagColor;
			if (opinion == -2) return badColor;
			if (opinion == -1) return suspiciousColor;
			if (opinion == 1) return goodColor;
			return defaultColor;
		}
	};

	static TCPConnection tcp;
	static bool bSendFirstMsg;
	static bool lifeStarted;

	static std::unordered_map<std::string, ServerCommand> serverCommands;
	static std::unordered_map<std::string, ChatCommand> chatCommands;

	static int phexServerVersion;

	static char chatServerCmdChar;

	static char chatCmdChar;
	static std::string strCmdChar;

	static std::string publicHash;
	static std::unordered_map<std::string, User> users;
	static std::unordered_map<int, std::string> playerIdToHash;
	// If switching channels, old profiles will exist, but channel attribute can be used to filter
	static std::unordered_map<int, Phex::LifeProfile> lifeIdToProfiles; // YummyLife
	static std::unordered_set<std::string> blockedUsers;
	
	static bool hasFocus;
	static bool isMinimized;
	static bool bDrawRecInput;

	static double textScale;

	static double textInRecPaddingX;
	static double textInRecPaddingY;

	static double recBckgr[4];
	static double recBckgrBig[4];
	static float colorRecBckgr[4];
	static float colorRecBckgrHighlight[4];

	static double recInput[4];
	static float colorRecInput[4];
	static void handleChatCommand(std::string input);
	static void sendInputStr();
	// Send a free-form Phex user command ("USER_CMD <command>"), the same as
	// typing ServerCmdChar + command in the Phex chat. No-op (with an error
	// message) if Phex is disabled or not connected.
	static void sendUserCommand(const std::string &command);
	static bool addToInputStr(unsigned char c);
	static Text inputText;

	static float colorWhite[4];
	static float colorNamesInChat[4];
	static float colorCmdMessage[4];
	static float colorCmdInGameNames[4];
	static float colorCmdMessageError[4];
	static float colorChatBorder[4];
	static std::string colorCodeWhite;
	static std::string colorCodeNamesInChat;
	static std::string colorCodeCmdMessage;
	static std::string colorCodeCmdInGameNames;
	static std::string colorCodeCmdMessageError;

	static float colorButPhexOffline[4];
	static float colorButPhexConnecting[4];
	static float colorButPhexOnline[4];

	static constexpr int CMD_MSG_ERROR = 2;
	static bool userNameWasChanged;

	static std::string channelName;

	static double butHeight;
	static double butBorderSize;
	static std::vector<Button*> buttons;
	static Button butPhex;
	static Button butVoice;
	static Button butPhexBar;
	static Button butVoiceBar;
	static void drawVoiceButton();
	static void onClickVoice();
	static Button butTurnOff;
	static Button butMinimize;
	static Button butMaximize;

	static PhexTitleText titleText;
	static double recLineBelowTitle[4];
	static Text textHotKeyInfo;
	static double recLineBelowHotKey[4];

	static HetuwFont *mainFont;
	static double mainFontScaleFactor;

	static ChatWindow mainChatWindow;

	static HetuwMod::KeyHandler keyHandler;

	static bool allowServerCoords;

	static bool doSendPS;

	static std::string forceChannel;

	static bool bSendFakeLife;

	static bool beenPoked;
	static std::string lastPokeHash;

	static std::string lastSayString;

	static constexpr char hexDigits[16] = { '0','1','2','3','4','5','6','7','8','9','a','b','c','d','e','f' };

	static void init();
	static void initServerCommands();
	static void initChatCommands();
	static void initFont();
	static void setMainFontScale();
	static void onGuiScaleChange();
	static void setButtonStyle(Button *but);

	static void serverCmdVERSION(std::vector<std::string> input);
	static void serverCmdHASH(std::vector<std::string> input);
	static void serverCmdUSERNAME(std::vector<std::string> input);
	static void serverCmdUSERNAME_ERR(std::vector<std::string> input);
	static void serverCmdSAY(std::vector<std::string> input);
	static void serverCmdSAY_RAW(std::vector<std::string> input);
	static void serverCmdHASH_USERNAME(std::vector<std::string> input);
	static void serverCmdONLINE(std::vector<std::string> input);
	static void serverCmdOFFLINE(std::vector<std::string> input);
	static void serverCmdJOINED_CHANNEL(std::vector<std::string> input);
	static void serverCmdLEFT_CHANNEL(std::vector<std::string> input);
	static void serverCmdDISCONNECT(std::vector<std::string> input);
	static void serverCmdCOORD(std::vector<std::string> input);
	static void serverCmdSEND_BIOMES(std::vector<std::string> input);
	static void serverCmdSEND_POSITION(std::vector<std::string> input);
	static void serverCmdHASH_SERVER_LIFE(std::vector<std::string> input);
	static void serverCmdGET_ALL_PLAYERS(std::vector<std::string> input);
	static void serverCmdGET_ALL_CURSENAMES(std::vector<std::string> input);
	static void serverCmdJASON_AUTH(std::vector<std::string> input);
	static void serverCmdIDK(std::vector<std::string> input);
	// Phex v8...
	static void serverCmdLIFE_PROFILE(std::vector<std::string> input);
	static void serverCmdSEND_MESSAGES(std::vector<std::string> input);
	static void serverCmdPOKE(std::vector<std::string> input);
	static void serverCmdSTOP_POKE(std::vector<std::string> input);
	// Phex v10...
	static void serverCmdGET_LEADERBOARD_NAME(std::vector<std::string> input);
	static void serverCmdSEND_ALL_PLAYER_POS(std::vector<std::string> input);
	static void serverCmdSEND_CURSENAMES(std::vector<std::string> input);
	// Phex v11...
	static void serverCmdURL_OPEN(std::vector<std::string> input);
	static void serverCmdSAY_INGME(std::vector<std::string> input);
	// Phex v12...
	static void serverCmdTEXT_COPY(std::vector<std::string> input);
	static void serverCmdAPPLY_EMOTE(std::vector<std::string> input);
	static void serverCmdSEND_WORLD_BLOB(std::vector<std::string> input);
	static void serverCmdVOICE_TOKEN(std::vector<std::string> input);
	static void serverCmdVOICE_DENIED(std::vector<std::string> input);
	// Phex v13...
	static void serverCmdURL_OPEN_PRE(std::vector<std::string> input);
	static void serverCmdSET_GPS(std::vector<std::string> input);

	static void chatCmdHELP(std::vector<std::string> input);
	static void chatCmdNAME(std::vector<std::string> input);
	static void chatCmdLIST(std::vector<std::string> input);
	static void chatCmdBLOCK(std::vector<std::string> input);
	static void chatCmdLIFE(std::vector<std::string> input);
	static void chatCmdOPTIN(std::vector<std::string> input);
	static void chatCmdOPEN(std::vector<std::string> input);
	static void chatCmdTEST(std::vector<std::string> input);

	// Respond to a poke
	static void pokeResp(std::string message);

	static void setArray(float arrDst[], const float arrSrc[], int size);
	static void setArray(double arrDst[], const double arrSrc[], int size);
	static void multipleArray(double arr[], double factor, int size);
	static void hexToColors(std::string& hex, float rgba[], int size=4);
	static std::string colorToHex(float f);
	static std::string colorsToHex(float rgba[], int size=4);

	static bool strEquals(std::string strA, std::string strB);
	static void strToUpper(std::string &str);
	static void strToLower(std::string &str);
	static std::string joinStr(std::vector<std::string> strVector, std::string seperator=" ", int offset=0);
	static doublePair getStringWidthHeight(doublePair startPos, std::string str);
	static double getStringDrawWidth(doublePair startPos, std::string str);
	static double getLineHeight(HetuwFont *font);
	static std::string wrapText(std::string text);
	static std::vector<ChatSegment> buildChatSegments(const std::string &text, const std::string &baseColorCode);
	static void drawString(std::string str, doublePair startPos);

	static void createLifeProfile(int lifeID, std::string channel);
	static void createUser(std::string &hash, bool active);
	static std::string* getUserDisplayName(std::string &hash);

	static void printLastOholCurseProfile(bool detailed = false);

	// Actualy player says, not Phex says
	static void handlePlayerSays(int playerId, const char* msg, bool isCurse = false, int x = 1977, int y = 1977, int msg_x = 1977, int msg_y = 1977);

	static time_t strToTimeT(std::string str);
	static void addCmdMessageToChatWindow(std::string msg, int type = 1);

	static void onZoom();

	static void sendFirstMessage();
	static void joinChannel(std::string inChannelName);
	static void sendServerLife(int life);

	// in a channel with our real life ID, which voice tokens need
	static bool isReadyForVoice();
	static void requestVoiceToken(const std::string &secretHash);

	static void setInputRecDrawData();
	static void drawInputRec();

	static void draw();
	static void drawNormal();
	static void drawMinimized();

	static void minimize();
	static void maximize();

	static std::string getSecretHash();

	static void onReceivedMessage(std::string msg);
	static void onConnectionStatusChanged(TCPConnection::statusType status);

	static void onClickPhex();
	static void onClickTurnOff();
	static void onServerJoin();
	static void onPhexKeyPressed();
	static void onPhexKeyPressed2();
	static bool onUpdateFocus(bool focus);

	static void onMouseEvent(float x, float y);
	static bool onMouseDown(float x, float y);
	static bool onMouseUp(float x, float y);
	static bool isPointOverPanel(float x, float y);
	static bool onScroll(int dir);
	static void onKey(unsigned char inASCII);
	static bool onKeyDown(unsigned char inASCII);
	static bool onKeyUp(unsigned char inASCII);

	static void onBirth();
	static void onRingBell(int x, int y);
	static void onRingApoc(int x, int y);
	static void onGameStep();
	static void onGlobalBirthSet(int globalX, int globalY);

	static LifeProfile* getLifeProfile(int lifeID);
	static void queueGraveIdRequest( int x, int y, int id );
	static void flushGraveIdRequests();
	struct GrvIdEntry { int x, y, id; };

private:

	static void initVariables();

	static void fontSetMaxX();
	static void initButtons();
	static void placeButtons();

	static bool sendBiomeDataActive;
	static constexpr int biomeChunkSize = 12;
	static constexpr int biomeChunksPerInterval = 3;
	static constexpr int biomeChunksSentSize = 256;
	static constexpr int biomeChunksSentSizeHalf = biomeChunksSentSize/2;
	static char biomeChunksSent[biomeChunksSentSize][biomeChunksSentSize];
	static HetuwMod::IntervalTimed intervalSendBiomeData;
	static std::vector<float*> biomeChunksDrawRecs;
	static void loopBiomeChunks();
	static void sendBiomeChunk(int chunkX, int chunkY);
	static void testDrawBiomeChunks();

	static bool sendPositionActive;
	static HetuwMod::IntervalTimed intervalSendPosition;
	static int lastPositionSentX;
	static int lastPositionSentY;
	static void sendPosition();

	static bool sendCurseNamesActive;
	static HetuwMod::IntervalTimed intervalSendCurseNames;
	static void sendNewCurseNames();
	static std::unordered_set<int> curseNamesSentPlayerIDs;

	static bool sendAllPlayerPosActive;
	static HetuwMod::IntervalTimed intervalSendAllPlayerPos;
	static void sendAllNewPlayerPositions();
	static std::unordered_map<int, doublePair> lastSentPlayerPositions;

	static std::string lastLBNemail;
	static std::string lastLBNkey;
	static std::string lastLBN;
	static bool LBNRequestInProgress;
	static double LBNRequestStartTime;

	// YummyLife: batched grave-id requests to Phex
	static std::vector<GrvIdEntry> pendingGraveIds;
	static double graveIdDebounceStartTime;
	static constexpr double graveIdDebounceDelay = 0.5;	
};

#endif
