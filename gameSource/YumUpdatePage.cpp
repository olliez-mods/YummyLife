#include "YumUpdatePage.h"

#include "buttonStyle.h"
#include "yummyLife.h"

#include "minorGems/game/game.h"
#include "minorGems/game/drawUtils.h"
#include "minorGems/util/stringUtils.h"


extern Font *mainFont;
extern Font *smallFont;

extern int softwareVersionNumber;
extern const char *yumSubVersion;

// who is on screen right now, owned by game.cpp
extern GamePage *currentGamePage;

typedef YummyLife::Updater Updater;


YumUpdatePage *YumUpdatePage::sActivePage = NULL;


// the notes well, in page units
static const double sWellTop = 255;
static const double sWellBottom = -235;
static const double sTextLeft = -585;
static const double sTextRight = 560;
static const double sScrollbarX = 600;

static const double sBodyLineHeight = 26;

static const float sBodyColor = 0.9f;
static const float sHeadingColor[3] = { 0.98f, 0.80f, 0.32f };
// GitHub's look for `code`, roughly
static const float sCodeColor[3] = { 0.95f, 0.72f, 0.55f };



// The game font only has plain ASCII. Swap the typographic characters an
// editor likes to put in and drop anything else, emoji and so on.
static std::string toASCII( const std::string &inText ) {
    static const char *swaps[][2] = {
        { "\xE2\x80\x94", "-" },    // em dash
        { "\xE2\x80\x93", "-" },    // en dash
        { "\xE2\x80\x98", "'" }, { "\xE2\x80\x99", "'" },
        { "\xE2\x80\x9C", "\"" }, { "\xE2\x80\x9D", "\"" },
        { "\xE2\x80\xA6", "..." },
        };

    std::string out;
    size_t i = 0;

    while( i < inText.size() ) {
        unsigned char c = inText[i];

        if( c < 0x80 ) {
            if( c == '\t' ) out += "    ";
            else if( c >= 0x20 ) out += (char)c;
            i++;
            continue;
            }

        size_t length = ( c & 0xE0 ) == 0xC0 ? 2 : ( c & 0xF0 ) == 0xE0 ? 3 : 4;

        for( auto &swap : swaps ) {
            if( inText.compare( i, length, swap[0] ) == 0 ) {
                out += swap[1];
                break;
                }
            }
        i += length;
        }

    return out;
    }


static std::string trim( const std::string &inText ) {
    size_t start = inText.find_first_not_of( ' ' );
    if( start == std::string::npos ) return "";
    return inText.substr( start, inText.find_last_not_of( ' ' ) - start + 1 );
    }



// One word of a line, ready to be wrapped
struct Word {
    std::string text;
    int style;
    bool spaceBefore;
    };


// Turns inline markdown into words: `code` (and ``code with a ` in it``),
// **bold**, [links](url) keep just their text, and \ escapes.
static std::vector<Word> parseInline( const std::string &inText, int inBaseStyle,
                                      int inBoldStyle, int inCodeStyle ) {
    std::vector<Word> words;
    std::string current;
    bool spaceBefore = false;
    bool bold = false;

    auto endWord = [&]( int inStyle ) {
        if( !current.empty() ) {
            words.push_back( { current, inStyle, spaceBefore } );
            spaceBefore = false;
            current = "";
            }
        };

    size_t i = 0;
    while( i < inText.size() ) {
        char c = inText[i];
        int style = bold ? inBoldStyle : inBaseStyle;

        if( c == ' ' ) {
            endWord( style );
            spaceBefore = true;
            i++;
            }
        else if( c == '\\' && i + 1 < inText.size() && ispunct( inText[i + 1] ) ) {
            current += inText[i + 1];
            i += 2;
            }
        else if( c == '*' && inText.compare( i, 2, "**" ) == 0 &&
                 ( bold || inText.find( "**", i + 2 ) != std::string::npos ) ) {
            // only opens when it gets closed again
            endWord( style );
            bold = !bold;
            i += 2;
            }
        else if( c == '[' && inText.find( "](", i ) != std::string::npos &&
                 inText.find( ')', inText.find( "](", i ) ) != std::string::npos ) {
            size_t textEnd = inText.find( "](", i );
            current += inText.substr( i + 1, textEnd - i - 1 );
            i = inText.find( ')', textEnd ) + 1;
            }
        else if( c == '`' ) {
            // the closing run of backticks has to be as long as the opening one
            size_t run = inText.find_first_not_of( '`', i );
            if( run == std::string::npos ) run = inText.size();
            std::string ticks = inText.substr( i, run - i );

            size_t close = run;
            while( ( close = inText.find( ticks, close ) ) != std::string::npos &&
                   close + ticks.size() < inText.size() &&
                   inText[close + ticks.size()] == '`' ) {
                close = inText.find_first_not_of( '`', close );
                }

            if( close == std::string::npos ) {
                // never closed, so they were just backticks
                current += ticks;
                i = run;
                continue;
                }

            std::string code = inText.substr( run, close - run );
            // `` ` `` - one space either side is padding, not content
            if( code.size() >= 2 && code.front() == ' ' && code.back() == ' ' &&
                code.find_first_not_of( ' ' ) != std::string::npos ) {
                code = code.substr( 1, code.size() - 2 );
                }

            endWord( style );
            for( size_t start = 0; start <= code.size(); ) {
                size_t end = code.find( ' ', start );
                if( end == std::string::npos ) end = code.size();
                current = code.substr( start, end - start );
                endWord( inCodeStyle );
                if( end < code.size() ) spaceBefore = true;
                start = end + 1;
                }
            i = close + ticks.size();
            }
        else {
            current += c;
            i++;
            }
        }

    endWord( bold ? inBoldStyle : inBaseStyle );
    return words;
    }



YumUpdatePage::YumUpdatePage()
        : mNotesHeight( 0 ), mScroll( 0 ), mRelaunchCountdown( -1 ),
          mBackButton( mainFont, -500, -300, "BACK" ),
          mBrowserButton( mainFont, 420, -300, "OPEN IN BROWSER" ),
          mUpdateButton( mainFont, 0, -300, "UPDATE NOW" ) {

    TextButton *buttons[] = { &mBackButton, &mBrowserButton, &mUpdateButton };
    for( TextButton *button : buttons ) {
        setButtonStyle( button );
        addComponent( button );
        button->addActionListener( this );
        }
    }


YumUpdatePage::~YumUpdatePage() {
    if( sActivePage == this ) sActivePage = NULL;
    }



void YumUpdatePage::addGap( double inHeight, bool inRule ) {
    Line line = {};
    line.isRule = inRule;
    line.top = mNotesHeight;
    line.height = inHeight;
    mLines.push_back( line );
    mNotesHeight += inHeight;
    }


void YumUpdatePage::addText( const std::string &inMarkdown, Font *inFont,
                             float inR, float inG, float inB,
                             double inIndent, double inLineHeight,
                             bool inBullet ) {

    std::vector<Word> words = parseInline( inMarkdown, PLAIN, BOLD, CODE );
    if( words.empty() ) return;

    double spaceWidth = inFont->measureString( " " );
    double left = sTextLeft + inIndent;

    Line line = {};
    line.font = inFont;
    line.r = inR;
    line.g = inG;
    line.b = inB;
    line.height = inLineHeight;
    line.bulletX = inBullet ? left - 16 : 0;

    auto finishLine = [&]() {
        line.top = mNotesHeight;
        mLines.push_back( line );
        mNotesHeight += inLineHeight;
        line.pieces.clear();
        line.bulletX = 0;
        };

    double x = left;

    for( const Word &word : words ) {
        Style style = (Style)word.style;
        double width = inFont->measureString( word.text.c_str() );
        double gap = word.spaceBefore ? spaceWidth : 0;

        // a code box is drawn 4 wider than its text each side, so give it room
        if( !line.pieces.empty() &&
            ( style == CODE ) != ( line.pieces.back().style == CODE ) ) {
            gap += 6;
            }

        if( !line.pieces.empty() && x + gap + width > sTextRight ) {
            finishLine();
            x = left;
            }

        if( line.pieces.empty() ) {
            line.pieces.push_back( { word.text, style, x, width } );
            }
        else if( line.pieces.back().style == style ) {
            // same style as what's before it on the line, one piece
            Piece &previous = line.pieces.back();
            if( word.spaceBefore ) previous.text += " ";
            previous.text += word.text;
            previous.width = inFont->measureString( previous.text.c_str() );
            }
        else {
            line.pieces.push_back( { word.text, style, x + gap, width } );
            }

        x = line.pieces.back().x + line.pieces.back().width;
        }

    finishLine();
    }


void YumUpdatePage::layoutNotes( const std::string &inMarkdown ) {
    mLines.clear();
    mNotesHeight = 0;

    bool lastWasGap = true;     // so the notes never start with a gap
    size_t start = 0;

    while( start <= inMarkdown.size() ) {
        size_t end = inMarkdown.find( '\n', start );
        if( end == std::string::npos ) end = inMarkdown.size();

        std::string text = toASCII( inMarkdown.substr( start, end - start ) );
        start = end + 1;

        std::string trimmed = trim( text );
        size_t indent = text.find_first_not_of( ' ' );

        if( trimmed.empty() ) {
            if( !lastWasGap ) addGap( 12, false );
            lastWasGap = true;
            continue;
            }

        // --- or longer
        if( trimmed.size() >= 3 &&
            trimmed.find_first_not_of( '-' ) == std::string::npos ) {
            addGap( 20, true );
            lastWasGap = true;
            continue;
            }

        lastWasGap = false;

        size_t hashes = trimmed.find_first_not_of( '#' );

        if( hashes > 0 && hashes <= 6 && trimmed[hashes] == ' ' ) {
            std::string heading = trim( trimmed.substr( hashes ) );
            if( mNotesHeight > 0 ) addGap( 10, false );

            if( hashes == 1 ) {
                addText( heading, mainFont, 1, 1, 1, 0, 48, false );
                }
            else {
                addText( heading, smallFont, sHeadingColor[0], sHeadingColor[1],
                         sHeadingColor[2], 0, hashes == 2 ? 32 : 30, false );
                mLines.back().underline = hashes == 2;
                }
            }
        else if( trimmed.size() >= 2 && trimmed[1] == ' ' &&
                 ( trimmed[0] == '-' || trimmed[0] == '*' || trimmed[0] == '+' ) ) {
            // bullets, one level for every two spaces in front
            addText( trim( trimmed.substr( 2 ) ), smallFont, sBodyColor,
                     sBodyColor, sBodyColor, 26 + ( indent / 2 ) * 26,
                     sBodyLineHeight, true );
            }
        else if( trimmed[0] == '>' ) {
            addText( trim( trimmed.substr( 1 ) ), smallFont, 0.65f, 0.65f,
                     0.65f, 20, sBodyLineHeight, false );
            }
        else {
            addText( trimmed, smallFont, sBodyColor, sBodyColor, sBodyColor,
                     0, sBodyLineHeight, false );
            }
        }

    if( mLines.empty() ) {
        addText( "This release has no notes.", smallFont, 0.6f, 0.6f, 0.6f,
                 0, sBodyLineHeight, false );
        }
    }



bool YumUpdatePage::isBusy() {
    Updater::State state = Updater::getState();
    return state == Updater::DOWNLOADING || state == Updater::INSTALLING ||
           state == Updater::DONE;
    }


void YumUpdatePage::updateButtons() {
    bool busy = isBusy();

    mBackButton.setVisible( !busy );
    mBrowserButton.setVisible( !busy );
    mUpdateButton.setVisible( !busy && mCannotUpdateReason.empty() );
    mUpdateButton.setLabelText( Updater::getState() == Updater::FAILED ?
                                "TRY AGAIN" : "UPDATE NOW" );
    }


void YumUpdatePage::makeActive( char inFresh ) {
    sActivePage = this;

    mCannotUpdateReason = "";
    if( !Updater::canSelfUpdate( &mCannotUpdateReason ) &&
        mCannotUpdateReason.empty() ) {
        mCannotUpdateReason = "this copy can't update itself";
        }

    if( inFresh ) {
        layoutNotes( Updater::getLatestRelease().notes );
        mScroll = 0;
        }

    updateButtons();
    }



double YumUpdatePage::maxScroll() {
    double extra = mNotesHeight - ( sWellTop - sWellBottom );
    return extra > 0 ? extra : 0;
    }


void YumUpdatePage::scrollBy( double inAmount ) {
    mScroll += inAmount;
    if( mScroll > maxScroll() ) mScroll = maxScroll();
    if( mScroll < 0 ) mScroll = 0;
    }


void YumUpdatePage::pointerDown( float inX, float inY ) {
    mLastDragY = inY;
    }


void YumUpdatePage::pointerDrag( float inX, float inY ) {
#ifdef MOBILE
    // the notes follow the finger
    scrollBy( inY - mLastDragY );
#endif
    mLastDragY = inY;
    }


bool YumUpdatePage::handleScroll( int inDir ) {
    // nothing in game.cpp calls base_makeNotActive, so ask who is actually on
    // screen rather than trusting a flag
    if( sActivePage == NULL || currentGamePage != (GamePage *)sActivePage ) {
        return false;
        }

    sActivePage->scrollBy( -inDir * sBodyLineHeight * 3 );
    return true;
    }


void YumUpdatePage::keyDown( unsigned char inASCII ) {
    if( inASCII == 27 && !isBusy() ) setSignal( "back" );
    }


void YumUpdatePage::specialKeyDown( int inKeyCode ) {
    double page = sWellTop - sWellBottom - sBodyLineHeight;

    switch( inKeyCode ) {
        case MG_KEY_UP:        scrollBy( -sBodyLineHeight ); break;
        case MG_KEY_DOWN:      scrollBy( sBodyLineHeight ); break;
        case MG_KEY_PAGE_UP:   scrollBy( -page ); break;
        case MG_KEY_PAGE_DOWN: scrollBy( page ); break;
        }
    }



void YumUpdatePage::actionPerformed( GUIComponent *inTarget ) {
    if( isBusy() ) return;

    if( inTarget == &mBackButton ) {
        setSignal( "back" );
        }
    else if( inTarget == &mBrowserButton ) {
        std::string url = Updater::getLatestRelease().pageURL;
        if( url.empty() ) {
            url = "https://github.com/olliez-mods/YummyLife/releases/latest";
            }
        char *urlCopy = stringDuplicate( url.c_str() );
        launchURL( urlCopy );
        delete [] urlCopy;
        }
    else if( inTarget == &mUpdateButton ) {
        Updater::startUpdate();
        updateButtons();
        }
    }


void YumUpdatePage::step() {
    updateButtons();

    if( Updater::getState() != Updater::DONE ) return;

    // a few frames so "Restarting..." gets drawn before the window goes
    if( mRelaunchCountdown < 0 ) mRelaunchCountdown = 3;
    if( mRelaunchCountdown-- > 0 ) return;

    // only comes back if starting the new copy failed; the new version is
    // already in place, so a manual restart picks it up
    Updater::relaunch();
    setSignal( "relaunchFailed" );
    }



void YumUpdatePage::draw( doublePair inViewCenter, double inViewSize ) {
    doublePair pos;

    // ---- heading ----
    setDrawColor( 1, 1, 1, 1 );
    pos.x = sTextLeft;
    pos.y = 305;
    mainFont->drawString( "YUMMYLIFE UPDATE", pos, alignLeft );

    char *versions = autoSprintf( "v%d%s  ->  %s", softwareVersionNumber,
                                  yumSubVersion,
                                  Updater::getLatestRelease().tag.c_str() );
    setDrawColor( sHeadingColor[0], sHeadingColor[1], sHeadingColor[2], 1 );
    pos.x = sTextRight;
    pos.y = 302;
    smallFont->drawString( versions, pos, alignRight );
    delete [] versions;

    // ---- the notes ----
    doublePair wellCenter = { 0, ( sWellTop + sWellBottom ) / 2 };
    setDrawColor( 0, 0, 0, 0.30 );
    drawRect( wellCenter, 625, ( sWellTop - sWellBottom ) / 2 + 14 );

    double viewHeight = sWellTop - sWellBottom;

    for( const Line &line : mLines ) {
        // only lines that fit entirely in the well, there's no clipping
        if( line.top < mScroll - 0.5 ) continue;
        if( line.top + line.height > mScroll + viewHeight + 0.5 ) break;

        double centerY = sWellTop - ( line.top - mScroll ) - line.height / 2;

        if( line.isRule ) {
            setDrawColor( 1, 1, 1, 0.25 );
            drawRect( sTextLeft, centerY - 0.5, sTextRight, centerY + 0.5 );
            }

        if( line.bulletX != 0 ) {
            setDrawColor( line.r, line.g, line.b, 0.8 );
            doublePair dot = { line.bulletX, centerY };
            drawSquare( dot, 2.5 );
            }

        for( const Piece &piece : line.pieces ) {
            // text sits a little under the middle of its line
            pos.x = piece.x;
            pos.y = centerY - 4;

            if( piece.style == CODE ) {
                setDrawColor( 1, 1, 1, 0.12 );
                drawRect( piece.x - 4, centerY - 11,
                          piece.x + piece.width + 4, centerY + 11 );
                setDrawColor( sCodeColor[0], sCodeColor[1], sCodeColor[2], 1 );
                }
            else {
                setDrawColor( line.r, line.g, line.b, 1 );
                }

            line.font->drawString( piece.text.c_str(), pos, alignLeft );

            // the font has no bold, so draw it again a hair to the right
            if( piece.style == BOLD ) {
                pos.x += 1.2;
                line.font->drawString( piece.text.c_str(), pos, alignLeft );
                }
            }

        if( line.underline ) {
            setDrawColor( line.r, line.g, line.b, 0.35 );
            double y = centerY - line.height / 2 + 2;
            drawRect( sTextLeft, y - 0.5, sTextRight, y + 0.5 );
            }
        }

    // ---- scrollbar, to show there's more ----
    if( maxScroll() > 0 ) {
        setDrawColor( 1, 1, 1, 0.10 );
        drawRect( sScrollbarX - 3, sWellBottom, sScrollbarX + 3, sWellTop );

        double thumbHeight = viewHeight * viewHeight / mNotesHeight;
        if( thumbHeight < 30 ) thumbHeight = 30;
        double thumbTop = sWellTop -
            ( mScroll / maxScroll() ) * ( viewHeight - thumbHeight );

        setDrawColor( 1, 1, 1, 0.45 );
        drawRect( sScrollbarX - 3, thumbTop - thumbHeight,
                  sScrollbarX + 3, thumbTop );
        }

    // ---- the line under the notes ----
    Updater::State state = Updater::getState();

    pos.x = sTextLeft;
    pos.y = -258;

    if( state == Updater::FAILED ) {
        std::string message = "Update failed: " + Updater::getError();
        setDrawColor( 1, 0.45f, 0.4f, 1 );
        smallFont->drawString( message.c_str(), pos, alignLeft );
        }
    else if( !isBusy() && !mCannotUpdateReason.empty() ) {
        std::string message = "Can't update from here: " + mCannotUpdateReason;
        setDrawColor( 0.72f, 0.72f, 0.72f, 1 );
        smallFont->drawString( message.c_str(), pos, alignLeft );
        }

    if( !isBusy() ) return;

    // ---- progress, where the buttons were ----
    long long done, total;
    Updater::getProgress( &done, &total );

    double fraction = 1;
    char status[128];

    if( state == Updater::DOWNLOADING ) {
        fraction = total > 0 ? (double)done / total : 0;
        if( fraction > 1 ) fraction = 1;
        snprintf( status, sizeof(status), "Downloading   %.1f / %.1f MB",
                  done / 1048576.0, total / 1048576.0 );
        }
    else if( state == Updater::INSTALLING ) {
        snprintf( status, sizeof(status), "Installing..." );
        }
    else {
        snprintf( status, sizeof(status), "Restarting..." );
        }

    setDrawColor( 1, 1, 1, 1 );
    pos.x = 0;
    pos.y = -278;
    smallFont->drawString( status, pos, alignCenter );

    setDrawColor( 1, 1, 1, 0.15 );
    drawRect( -300, -312, 300, -300 );
    setDrawColor( 0.55f, 0.95f, 0.55f, 1 );
    drawRect( -300, -312, -300 + 600 * fraction, -300 );
    }
