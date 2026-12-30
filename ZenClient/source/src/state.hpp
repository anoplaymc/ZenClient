// ZenClient - shared state between the Unity main thread and the render thread.
#pragma once
#include <string>
#include <vector>
#include <mutex>
#include <functional>
#include <atomic>

// Elements of the custom menu that can have their own colour.
enum CuiColorSlot { CC_Button = 0, CC_Button2, CC_Text, CC_Border, CC_Title, CC_Title2, CC_Tag, CC_Group,
                    CC_Toggle, CC_Slider, CC_Primary, CC_PrimaryText, CC_Hint, CC_Shadow, CC_Count };
enum ItemCat { IT_Key = 0, IT_Tool, IT_Weapon, IT_Part, IT_Other, IT_Count };
enum ToastKind { TK_Info = 0, TK_Success, TK_Warning, TK_Error, TK_Count };
enum ToastCat { TC_General = 0, TC_Configs, TC_Themes, TC_Game, TC_Count };

// Actions that can be bound to a key; kBinds (state.cpp) describes them in the same order.
enum BindAct { BA_Restart = 0, BA_Pause, BA_ToMenu,             // actions of the game's pause menu
               BA_God, BA_Invisible, BA_Freeze, BA_Fly, BA_Noclip, BA_Speed, BA_Fov, BA_Time,
               BA_FullBright, BA_Hitboxes, BA_Radar, BA_Hud, BA_Clean,
               BA_Rewind, BA_Mark, BA_Return,
               BA_StepNext, BA_StepBack, BA_Guide, BA_MomentSave, BA_MomentLoad, BA_Crosshair,
               BA_Navi, BA_HideWay, BA_Helper, BA_FoeWays, BA_Ghost, BA_GhostStart, BA_Widgets, BA_Timer, BA_Native,
               BA_NetChat, BA_NetPing,
               BA_Slot1, BA_Slot2, BA_Slot3, BA_Slot4, BA_Slot5, BA_Slot6, BA_Count };
inline constexpr int kSlots = 6;

// Widgets of the "Студия HUD" tab, and the older blocks that can be put anywhere too.
enum { WG_Compass = 0, WG_Map, WG_Foes, WG_Escape, WG_Turn, WG_Use, WG_Ghost, WG_Timer };
inline constexpr int WG_Count = 8, PL_Count = 5;
struct Widget { bool on = false, accent = true, back = true; int look = 0; float x = -1.f, y = -1.f, scale = 1.f, alpha = 0.85f; float col[3] = {1.f, 1.f, 1.f}; };      // x, y: 0..1 of the free screen, -1 the usual place
enum { PL_Hud = 0, PL_Radar, PL_Route, PL_Keys, PL_Speed };

struct Config {
    // Client
    bool watermark = true;
    // Visuals
    bool hitboxes = false;
    bool hbNpc = true;
    bool hbItems = true;
    bool hbLabels = true;
    bool fullBright = false;       // no darkness / fog on any difficulty
    bool fbNoFog = true;
    float fbStrength = 1.f;
    // Player
    bool god = false;
    bool invisible = false;
    bool freezeEnemies = false;
    bool fly = false;
    bool noclip = false;
    bool speed = false;
    float speedMul = 2.0f;
    float flySpeed = 7.0f;
    // Unlocks
    bool unlockAll = false;
    // Interface
    bool customUi = false;
    bool cuiPause = true;          // the pause (ESC) menu too, while customUi is on
    std::string cuiPauseTitle = "Пауза";
    // ---- custom main-menu UI (cui*) ----
    bool cuiEdit = false;          // editor mode (not saved)
    int cuiSubTab = 0;             // sub-section of the Interface tab
    // layout
    int cuiLayout = 0;             // 0 left panel, 1 right panel, 2 centre column, 3 floating card
    float cuiPanelW = 0.40f;       // panel width, fraction of the screen
    float cuiOffX = 0.f, cuiOffY = 0.f;  // shift in px (1080p units)
    float cuiScale = 1.f;          // element and text size
    int cuiColumns = 1;            // grid columns for buttons/toggles
    // backdrop
    int cuiBg = 0;                 // 0 gradient, 1 solid, 2 glass, 3 none, 4 two colours, 5 aurora
    float cuiDim = 0.30f;          // dim of the 3D scene
    float cuiPanelAlpha = 0.92f;
    float cuiPanelCol[3] = {0.031f, 0.035f, 0.047f};
    float cuiGlow = 0.06f;         // accent glow at the bottom
    bool cuiOwnAccent = false;
    float cuiAccent[3] = {0.27f, 0.87f, 0.55f};
    // header
    bool cuiHeader = true, cuiTag = true, cuiCoins = true, cuiHint = true, cuiBackBtn = true;
    int cuiHeaderAlign = 0;        // 0 left, 1 centre
    float cuiTitleScale = 1.f;
    std::string cuiTitle1 = "Granny", cuiTitle2 = "Legacy";
    std::string cuiTagText = "Z E N C L I E N T   ·   E D I T I O N";
    // elements
    int cuiBtnStyle = 0;           // 0 card, 1 flat, 2 outline, 3 pill, 4 minimal, 5 glass, 6 gradient, 7 neon, 8 line
    float cuiItemH = 46.f, cuiGap = 7.f, cuiRadius = 12.f, cuiItemAlpha = 0.85f;
    int cuiAlign = 0;              // text: 0 left, 1 centre, 2 right
    bool cuiArrows = true, cuiBar = true, cuiHoverShift = true, cuiGroups = true;
    // primary (Play / Start)
    int cuiPrimaryPlace = 0;       // 0 pinned at the bottom, 1 top of the list, 2 in the game's order
    int cuiPrimaryStyle = 0;       // 0 fill, 1 gradient, 2 outline, 3 neon
    float cuiPrimaryH = 54.f;
    bool cuiPulse = false;
    int cuiPrimaryEdge = 0;        // outline: 0 as the style has it, 1 none, 2 own
    float cuiPrimaryEdgeW = 2.f, cuiPrimaryLine[3] = {1.f, 1.f, 1.f};
    bool cuiPrimaryGlow = true;    // light around it under the cursor
    int cuiPrimaryAlign = 0;       // text: 0 as before, 1 left, 2 centre, 3 right
    float cuiPrimaryText = 1.f, cuiPrimaryW = 1.f;
    int cuiPrimarySide = 1;        // a narrow one: 0 left, 1 centre, 2 right
    bool cuiPrimaryOwnR = false; float cuiPrimaryRadius = 12.f;
    bool cuiItemEdge = true, cuiPanelEdge = true, cuiTopLine = true, cuiLine = true;   // outlines: buttons, panel and popups; accent strip; line above the pinned buttons
    bool cuiNativeHint = true;     // tell that the game's own look is shown
    // sub-screens & popups
    int cuiSubMode = 0;            // screens deeper than the first: 0 list, 1 popup, 2 bottom sheet, 3 side drawer
    int cuiPopupAnim = 0;          // 0 scale, 1 slide up, 2 spring, 3 fade, 4 from the side
    float cuiPopupW = 560.f, cuiPopupR = 24.f, cuiPopupDim = 0.55f;
    bool cuiPopupOutside = true;   // click outside = back / close
    bool cuiPopupPrimaryIn = true; // Play/Start inside the popup
    bool cuiAutoMore = false;      // settings next to a Play button go to the "More" popup
    std::string cuiMoreLabel = "Дополнительно";
    // animation
    int cuiPageAnim = 0;           // 0 slide, 1 rise, 2 fade, 3 none, 4 scale, 5 bounce
    float cuiPageSpeed = 1.f;
    bool cuiStagger = true;
    float cuiStaggerDelay = 0.035f;
    // ---- extended look; the defaults draw exactly what earlier versions drew
    bool cuiColOn[CC_Count] = {};
    float cuiCol[CC_Count][3] = {{0.09f, 0.10f, 0.13f}, {0.16f, 0.10f, 0.28f}, {0.93f, 0.94f, 0.95f}, {1.f, 1.f, 1.f},
                                 {0.93f, 0.94f, 0.95f}, {0.27f, 0.87f, 0.55f}, {0.27f, 0.87f, 0.55f}, {0.36f, 0.38f, 0.43f},
                                 {0.27f, 0.87f, 0.55f}, {0.27f, 0.87f, 0.55f}, {0.27f, 0.87f, 0.55f}, {0.05f, 0.06f, 0.07f},
                                 {0.36f, 0.38f, 0.43f}, {0.f, 0.f, 0.f}};
    float cuiPanelCol2[3] = {0.10f, 0.05f, 0.20f};   // second colour of the two-colour backdrop
    float cuiGradAngle = 0.f;      // degrees, 0 = top to bottom
    float cuiGradMid = 0.5f;       // where the two colours meet
    int cuiPattern = 0;            // 0 none, 1 dots, 2 grid, 3 diagonals
    float cuiPatternA = 0.06f, cuiVignette = 0.f;
    float cuiTagScale = 1.f, cuiGroupScale = 1.f, cuiHintScale = 1.f, cuiTextScale = 1.f;
    float cuiHeaderA = 1.f, cuiTextA = 1.f, cuiToggleA = 1.f, cuiSliderA = 1.f, cuiPrimaryA = 1.f, cuiHintA = 1.f;
    float cuiGlowK = 1.f;          // strength of every glow
    float cuiHeaderSpeed = 1.f, cuiPanelSpeed = 1.f, cuiItemSpeed = 1.f, cuiPopupSpeed = 1.f;
    int cuiHoverAnim = 0;          // 0 none, 1 grow, 2 lift
    float cuiShadowA = 1.f, cuiShadowSize = 1.f, cuiItemShadow = 0.f;
    float cuiBorderW = 1.f, cuiBorderA = 1.f;
    float cuiPadX = 1.f, cuiTopPad = 0.f, cuiHeaderGap = 0.f, cuiTextPad = 18.f;
    // ---- ZenClient menu
    float menuScale = 1.f;         // whole ZenClient UI scale (fonts are rebuilt)
    float menuW = 800.f, menuH = 580.f, menuSide = 210.f, menuRadius = 16.f;
    float menuDim = 0.35f;         // backdrop dim while the menu is open
    float menuBg[3] = {0.043f, 0.047f, 0.063f};
    int menuAnim = 0;              // 0 rise, 1 slide, 2 fade, 3 none
    int menuKey = 0;               // index into kMenuKeys (ui.cpp)
    bool menuStatus = true;        // game state in the sidebar
    int menuStyle = 2;             // 2 tabs on top, 3 side panel (0 was the window, gone in 3.0.5; 1 the list, gone in 3.0.2)
    int menuDecor = 0;             // 0 none, 1 New Year, 2 Halloween, 3 sakura, 4 matrix, 5 space
    float menuDecorK = 1.f;        // how much of it
    bool menuSideRight = false;    // the tabs on the right side of the window
    int menuHide = 0;              // hidden tabs, bit per section
    std::string menuOrder;         // order of the tabs: "4,0,1", the rest follows as usual
    // the tabs: groups of them in the first row, the tabs of the open group in the second
    int menuRows = 0;              // 0 groups and their tabs, 1 all the tabs at once in several rows
    float menuTabH = 38.f; int menuTabLook = 0;  // height of a tab; 0 plates, 1 lines, 2 filled
    bool menuGroupCaps = true;     // names of the groups in the side panel
    std::string menuGroups, menuGroupName[5];    // tabs moved to other groups "17:3,4:1"; own names of the groups
    int menuFont = 0;              // 0 Inter, then fonts of Windows (kMenuFonts in ui.cpp)
    float menuRow = 1.f, menuGap = 6.f;          // height of the rows, space between them
    int menuFill = 0;              // background: 0 one colour, 1 two colours
    float menuBg2[3] = {0.11f, 0.06f, 0.19f};
    float menuFillAngle = 30.f;
    int menuPattern = 0;           // 0 none, 1 dots, 2 grid, 3 diagonals
    float menuPatternA = 0.06f;
    int menuOutline = 0;           // 0 thin, 1 accent, 2 none
    float menuShadow = 1.f;
    float menuText[3] = {236 / 255.f, 238 / 255.f, 242 / 255.f}, menuText2[3] = {140 / 255.f, 146 / 255.f, 158 / 255.f};
    // cards (rows) of the menu
    float menuCard[3] = {24 / 255.f, 27 / 255.f, 34 / 255.f};
    float menuCardA = 1.f, menuCardRadius = 11.f, menuCardBorder = 1.f;
    int menuSwitch = 0;            // 0 switch, 1 square switch, 2 check box, 3 lamp
    int menuSlider = 0;            // 0 thin with a knob, 1 thick bar, 2 line with a mark
    bool accentRainbow = false;    // the accent colour goes round the colour wheel
    float accentRainbowSpeed = 1.f;
    // ---- blur (frosted glass)
    bool blurOn = true;
    float blurPower = 0.5f;        // 0..1
    float blurTint = 0.62f;        // density of the colour over the blurred picture
    float blurSat = 1.15f;         // saturation of the blurred picture
    bool blurMenu = true, blurCui = true, blurToast = true, blurHud = false;
    bool blurBack = false;         // the whole game behind the open menu
    // ---- game modes
    int pvpMode = 0;               // GameModeId (modes.hpp) chosen in the mode tab, the short ones only
    int pvpBestWave = 0, pvpBestKills = 0;      // records
    float pvpBestTime = 0.f;
    int pvpLevel = 1;              // enemies: speed, reaction and sight: the game's difficulty 0..5
    int pvpRounds = 5;             // wins needed
    float pvpHpMine = 100.f, pvpHpHis = 150.f;
    float pvpDmgMine = 60.f, pvpDmgHis = 34.f;
    float pvpRespawn = 4.f;        // seconds until Grandpa is back
    bool pvpHunt = true;           // he looks for the player by himself
    bool pvpGrab = false;          // he can also grab the player up close
    bool pvpHeal = true;           // a won round restores the health
    bool pvpFx = true;             // red edges and the hit mark
    // ---- the first tab; homeHide: bits of kHome
    bool homeQuick = true, homeTabs = true, homeInfo = true; int homeFirst = 0, homeHide = 0;
    // ---- playing together
    int netAccess = 0, netSize = 4; bool netAuto = true, netInvites = true, netToasts = true;       // access: steam::Access
    bool netDoors = true, netItems = true, netPuzzles = true, netFoes = true, netEscape = true;      // what the host shares
    int netHat = 0; bool netAccent = true; float netCol[3] = {0.27f, 0.87f, 0.55f};                  // how the friends see me
    int netFigure = 0; float netGlow = 0.30f, netTall = 1.f, netWide = 1.f;      // 0 a body in the house, 1 drawn over the walls, 2 only the name
    bool netTag = true, netTagOwn = true, netTagDist = true, netTagItem = true, netTagState = true, netArrow = true; float netTagScale = 1.f, netTagFar = 60.f;
    float netPingTime = 8.f; bool netPingBeam = true;
    bool netDays = false;                  // the host's rule: the days of a shared run do not end
    // the window of the party beside the custom main menu; side: 0 by itself, 1 right, 2 left; align: 0 top, 1 middle, 2 bottom
    int partyStyle = 0; float partyStripW = 72.f, partyStripSpeed = 14.f, partyStripStay = 0.2f; bool partyPin = false, partyStripPals = true;      // style: 0 a window, 1 a strip that opens under the mouse
    bool partyOn = true, partyPause = false, partyOpen = true, partyPics = true, partyRound = true, partyEdge = true, partyPing = true, partyFriends = true, partyChat = true; int partySide = 0, partyAlign = 0, partyRows = 5; float partyScale = 1.f, partyW = 340.f, partyAlpha = 0.9f, partyRadius = 16.f;
    bool netChatOn = true, netChatBack = true; int netChatPos = 0, netChatRows = 6; float netChatTime = 9.f, netChatScale = 1.f, netChatAlpha = 0.85f;      // pos: bit 0 at the top, bit 1 on the right
    // ---- map, rewind, rules, sense
    bool worldLog = true;          // the map and the log of the runs are kept
    float rewindSpeed = 3.f; bool rewindFoes = true;
    bool autoOn = true; std::string autoRules;   // world::RulesText
    float autoSlow = 0.4f;         // time speed of the rule "slow down"
    bool senseOn = false; float senseDist = 15.f;
    // ---- the pointer to the goal, routes
    bool guideOn = true; int guideStyle = 0;     // 0 mark and arrow, 1 arrow, 2 mark
    bool guideAccent = true, guideName = true, guideDist = true, guideLine = false;
    float guideCol[3] = {1.f, 0.80f, 0.30f};
    float guideSize = 1.f, guideAlpha = 1.f, guideRing = 0.16f;    // ring: distance of the arrow from the middle, part of the screen height
    bool routeOn = true, routeAuto = true, routeEarly = true, routeTell = true;
    std::string routeName; float routeReach = 2.f;
    bool routePanel = true, routeTexts = true, routeCount = true;
    int routePos = 1, routeNext = 3; float routeScale = 1.f, routeAlpha = 0.85f, routeOffY = 0.f;
    // ---- training
    int momentSlot = 0; bool momentFoes = true, momentItem = true;
    int caughtAct = 0;             // after being caught: 0 nothing, 1 restart the run, 2 back to the moment
    bool kitOn = false, kitDay = false; std::string kitItem, kitMark;
    std::string slotItem[kSlots];
    // ---- crosshair, keys and speed on the screen
    bool crossOn = false, crossOutline = true, crossDot = false, crossAccent = false; int crossStyle = 0;    // 0 cross, 1 dot, 2 circle, 3 T, 4 square, 5 X
    float crossSize = 7.f, crossThick = 2.f, crossGap = 4.f, crossAlpha = 1.f, crossCol[3] = {1.f, 1.f, 1.f};
    bool keysOn = false, keysMove = true, keysExtra = true, keysMouse = true, keysAccent = true; int keysPos = 2, keysLook = 0;      // 0 plates, 1 outlines, 2 letters
    float keysScale = 1.f, keysAlpha = 0.8f, keysRad = 8.f, keysOffX = 0.f, keysOffY = 0.f, keysCol[3] = {0.4f, 0.75f, 1.f};
    std::string keysOwn = "E";
    bool speedOn = false, speedTop = true, speedBar = true, speedAccent = true; int speedPos = 0;     // 0 under the crosshair, 1 at the bottom
    float speedScale = 1.f, speedOff = 60.f, speedCol[3] = {1.f, 1.f, 1.f};
    // ---- the way over the floor, the plans of the enemies, hiding places
    bool navOn = true, navAccent = true, navAvoid = true, navEnd = true; int navStyle = 0;       // 0 chevrons, 1 ribbon, 2 dots, 3 line
    float navCol[3] = {0.35f, 0.85f, 1.f}, navWidth = 1.f, navAlpha = 0.85f, navSpeed = 1.f, navFar = 30.f, navAvoidR = 8.f;
    bool foeWay = false, foeDest = true, foeLook = false, foeState = false, foeMain = true, foeStateCol = true; float foeAlpha = 0.7f, foeFar = 40.f;
    bool hideShow = false; float hideFar = 15.f, hideCol[3] = {0.72f, 0.55f, 1.f};
    // ---- the escapes
    int escExit = 0; bool escHelp = false, escTell = true;      // escExit: 0 the best one, then nav::Exit + 1
    // ---- the ghost
    bool ghostRec = true, ghostOn = false, ghostLoop = false, ghostTrail = true, ghostLabel = true, ghostAccent = false; int ghostLook = 0; std::string ghostFile;     // 0 a figure, 1 a pillar, 2 an orb
    float ghostSec = 4.f, ghostAlpha = 0.6f, ghostCol[3] = {0.45f, 0.80f, 1.f};
    // ---- the edges of the screen warn of an enemy
    bool dangOn = false, dangPulse = true, dangState = true; int dangStyle = 0; float dangDist = 14.f, dangPower = 0.7f, dangCol[3] = {1.f, 0.22f, 0.28f};      // 0 all the edges, 1 a frame, 2 the side where the enemy is
    // ---- widgets
    Widget wid[WG_Count] = {{}, {}, {}, {}, {}, {}, {}, {true}};      // only the timer is there from the start
    bool wdTheme = true, wdAlarm = true; float wdTint = 0.14f, wdEdge = 0.40f, wdRound = 1.f;      // theme: everything in the accent colour, otherwise a colour for every meaning; alarm: a hunting enemy stays red
    int tmDigits = 2, tmSplits = 3; bool tmLabel = true, tmBest = true, tmBar = true, tmGrad = true, tmHideGame = true; float tmGlow = 0.45f;
    float place[PL_Count][2] = {{-1.f, -1.f}, {-1.f, -1.f}, {-1.f, -1.f}, {-1.f, -1.f}, {-1.f, -1.f}};
    float cmpW = 560.f, cmpView = 180.f; bool cmpFoes = true, cmpItems = false, cmpMarks = true, cmpHide = false, cmpGoal = true;
    float mapSize = 220.f, mapRange = 18.f; bool mapTurn = true, mapItems = true, mapFoes = true;
    int foesMost = 3, escRows = 4;
    bool hudSnap = true;
    // ---- watermark
    int wmPos = 0;                 // 0 top centre, 1 top left, 2 top right, 3 bottom left, 4 bottom centre, 5 bottom right
    int wmStyle = 0;               // 0 pill, 1 rectangle, 2 text only, 3 a capsule for each element, 4 a bar across the screen
    bool wmName = true, wmFps = true, wmTime = false, wmCoins = false, wmStatus = false, wmDot = true;
    bool wmDay = true;             // current day while in a run
    std::string wmText = "ZenClient";
    float wmScale = 1.f, wmAlpha = 0.93f;
    bool wmFrame = false, wmGraph = false, wmBorder = true, wmTextAccent = false;
    float wmBgCol[3] = {0.024f, 0.027f, 0.035f};
    float wmOffX = 0.f, wmOffY = 0.f;
    std::string wmNote = "{date}", wmOrder;      // own text; order of the elements (WmEl), "" = the usual one
    bool wmNoteOn = false, wmDate = false, wmRun = false, wmEnemy = false, wmMods = false, wmVersion = false;
    int wmTimeFmt = 0, wmGraphKind = 0; float wmGraphW = 66.f;
    bool wmColumn = false, wmRadOn = false, wmUpper = false, wmOutline = false, wmPulse = true;
    float wmHeight = 34.f, wmPad = 14.f, wmGap = 9.f, wmRad = 10.f, wmTextK = 1.f, wmSpace = 0.f;
    int wmFont = 0, wmSep = 0, wmLine = 0, wmIcon = 0;
    int wmFill = 0;                // 0 one colour, 1 two colours, 2 two colours that move
    float wmFillCol[3] = {0.05f, 0.22f, 0.16f}, wmOpacity = 1.f;
    bool wmColOn = false;          // the colours below are used
    float wmNameCol[3] = {0.925f, 0.933f, 0.949f}, wmTextCol[3] = {0.784f, 0.804f, 0.839f}, wmSepCol[3] = {1, 1, 1}, wmDotCol[3] = {0.204f, 0.827f, 0.471f}, wmEdgeCol[3] = {1, 1, 1}, wmGlowCol[3] = {0.27f, 0.87f, 0.55f};
    int wmFx = 0; bool wmFxAll = false; float wmFxSpeed = 1.f;
    int wmEdge = 0; float wmEdgeW = 1.f, wmEdgeA = 0.08f, wmGlow = 0.f, wmShadow = 0.55f;
    int wmShow = 0, wmEnter = 0;   // 0 always, 1 in a run, 2 in the main menu, 3 while this menu is closed; 0 slides in, 1 fades in
    // ---- information panel, radar
    bool hudOn = false;
    int hudPos = 1;                // 0 top left, 1 top right, 2 bottom left, 3 bottom right
    float hudScale = 1.f, hudAlpha = 0.85f, hudOffY = 0.f;
    bool hudDay = true, hudEnemy = true, hudItems = true, hudCoins = false, hudCoords = false, hudMods = true;
    bool radarOn = false, radarItems = true;
    int radarPos = 2;
    float radarSize = 170.f, radarRange = 20.f;
    // ---- hidden elements
    bool cleanScreen = false;      // hides the whole overlay except the menu itself
    bool menuDesc = true, menuIcons = true, menuGlow = true;
    // ---- hitboxes
    int espBox = 0;                // 0 3D box, 1 2D box, 2 corners, 3 ellipse, 4 marker
    float espNpcCol[3] = {1.f, 0.33f, 0.41f};
    bool espItemAccent = true;     // items use the accent colour
    float espItemCol[3] = {0.27f, 0.87f, 0.55f};
    float espThick = 1.f, espFill = 0.f, espLabelScale = 1.f, espMaxDist = 70.f;
    bool espDist = true, espTracers = false;
    int espNpcMask = 0x7FFFFFFF;   // one bit per NPC type (index = EspEntry::type)
    float espNpcDist = 300.f;
    bool espNear = false;          // enemies turn red as they get closer
    int espLabelStyle = 0;         // 0 pill, 1 text, 2 outline, 3 accent
    bool espCatOn = false;         // items use the colour of their category
    int espCatMask = 31;
    float espCatCol[IT_Count][3] = {{1.f, 0.80f, 0.25f}, {0.35f, 0.75f, 1.f}, {1.f, 0.42f, 0.42f}, {0.70f, 0.52f, 1.f}, {0.75f, 0.78f, 0.84f}};
    // ---- notifications
    bool toastOn = true;
    int toastPos = 0;              // 0 bottom right, 1 bottom left, 2 top right, 3 top left, 4 top centre, 5 bottom centre
    float toastTime = 3.6f;
    int toastAnim = 0;             // 0 slide, 1 fade, 2 scale, 3 drop
    int toastStyle = 0;            // 0 card, 1 compact, 2 filled
    int toastMute = 0;             // bit per ToastCat
    int toastMax = 5;
    float toastSpeed = 1.f, toastAlpha = 0.96f;
    bool toastIcon = true, toastBar = true, toastColOn = false;
    float toastCol[TK_Count][3] = {{0.47f, 0.67f, 1.f}, {0.27f, 0.87f, 0.55f}, {1.f, 0.73f, 0.28f}, {1.f, 0.40f, 0.45f}};
    // ---- player view / world
    bool fovOn = false;
    float fov = 75.f;
    bool timeOn = false;
    float timeScale = 1.f;
    // ---- loading
    bool skipIntro = false;        // no "DAY N" screen / waking up in bed when a run starts or restarts
    bool skipIntroNewDay = true;   // ...also when a new day starts after being caught
    bool skipLoading = true;       // no 3.5 s loading screen after "Play" in the main menu (while skipIntro is on)
    // Theme
    float accent[3] = {0.27f, 0.87f, 0.55f};
    float opacity = 0.95f;
    bool animations = true;
    float animSpeed = 1.0f;
    int tab = 0;
    // ---- key binds: virtual-key codes, 0 = not bound. They belong to the player, not to a config file.
    int binds[BA_Count] = {};
    bool bindConfirm = false;      // restart / leave only on the second press
    bool bindToast = true;
    std::string profile;           // active config name (configs\<name>.json)
    std::string theme;             // last applied theme
};

extern Config g_cfg;
struct BindInfo { const char* key; const char* name; const char* desc; bool Config::*flag; };   // flag: the setting it switches
extern const BindInfo kBinds[BA_Count];
std::string KeyName(int vk);
bool KeyBindable(int vk);       // left / right mouse button, Escape and the Windows keys stay free
void ConfigLoad();
void ConfigSave();          // writes ZenClient/config.ini
void ConfigMarkDirty();     // debounced save (render thread calls ConfigTick)
void ConfigTick(float dt);
void ConfigFlush();         // writes pending changes right away (the game is closing)

extern std::string g_baseDir;   // ...\ZenClient\  (with trailing backslash)

// Main-thread command queue (render/UI thread -> Unity thread).
void PostMain(std::function<void()> fn);
void RunMainQueue();

// Toast notifications (any thread -> UI).
void Toast(const std::string& text, int kind = TK_Info, int cat = TC_General);

// ---------- snapshots produced by the main thread ----------
struct EspEntry {
    float pts[8][2];
    bool npc;
    std::string label;
    float dist;
    int type = 0;                       // NPC index or ItemCat
};
struct RadarDot { float x, z; bool npc; int type; float dist; };  // metres relative to the camera, z = forward

enum class UiKind { Button, Toggle, Slider, Dropdown };
struct UiElem {
    UiKind kind;
    uint32_t handle;      // gchandle of the Selectable
    uintptr_t id = 0;     // stable identity (object address; IL2CPP's GC does not move objects)
    std::string label;
    std::string group;
    bool on = false;
    float value = 0, vmin = 0, vmax = 1;
    bool whole = false;
    int count = 0;
    float sx = 0, sy = 0;  // screen position (for ordering)
    bool primary = false;  // main call-to-action (Play)
    bool external = false; // opens a game screen shown without the custom UI (Game Jolt)
    bool enabled = true;   // false: shown, but cannot be pressed at the moment
    bool back = false;     // leaves this screen (pause menu)
    bool native = false;   // a press: show what it opens in the game's own look
    std::string note;      // value on the right side of a button
};

struct PvpFoe { bool on = false; float hp = 0, hpMax = 1, respawn = 0; };
struct PvpSnap {
    bool on = false, fight = false;     // on: a mode is running (or loading), fight: the level is there
    int mode = 0;
    float hp = 0, hpMax = 100, clock = 0, msgT = 0;
    PvpFoe foe[2];                      // Granny, Grandpa
    int mine = 0, his = 0, need = 5, ammo = 2, hits = 0, hurts = 0, wave = 1, lives = 0;
    bool over = false, won = false, record = false, cheated = false, dead = false, hidden = false;
    std::string msg;
};
struct Snapshot {
    std::mutex mtx;
    std::vector<EspEntry> esp;
    std::vector<RadarDot> radar;
    std::string nearName;               // closest enemy
    float nearDist = -1.f;
    int itemCount = 0;
    float pos[3] = {0, 0, 0};           // player
    int screenW = 0, screenH = 0;
    bool inMainMenu = false;
    bool inGame = false;
    bool inPause = false;               // the pause menu is open and shown by the custom UI
    float coins = 0;
    int day = 0;                        // current day of the run (0 = unknown / not in a run)
    int dayMax = 0;                     // last day (5, or 6 with the extra day)
    PvpSnap pvp;
    int held = -1;                      // item in the hands (kGameItems), only while the menu is open
    std::vector<UiElem> ui;
    std::vector<std::string> uiTexts;   // texts of the pause screen; "name\tvalue" = two columns
    bool uiLoading = false;
    bool uiSuspended = false;           // custom UI temporarily hidden: a screen in the game's own look
};
extern Snapshot g_snap;

extern std::atomic<bool> g_menuOpen;
extern std::atomic<bool> g_ready;       // il2cpp + hooks ready
extern std::atomic<bool> g_splashSkipped;
extern std::atomic<bool> g_overlayReady;
extern std::atomic<bool> g_disclaimerOpen;
extern std::atomic<unsigned long long> g_escPassUntil;  // GetTickCount64 deadline: an Escape sent by the custom UI reaches the game
extern std::atomic<bool> g_escBackRequest;   // real Escape pressed under the custom UI -> UI goes back   // startup disclaimer is on screen
extern std::atomic<bool> g_gameKeyWait;      // the game waits for a new key (its own "Rebind Keys")
extern std::atomic<bool> g_uiModal;          // a ZenClient window is open above the pause menu: Escape is not for the game
extern std::atomic<int> g_shotRequest;  // dev: screenshot request counter
extern std::string g_shotName;

// Category of an item by the English name of its object ("Car Key" -> IT_Key).
int ItemCategory(const std::string& name);

bool ConfigSetByName(const std::string& key, const std::string& value);
void CuiResetSettings();        // custom UI settings back to defaults (rules are kept)

// ---------- custom UI rules (render thread only) ----------
enum CuiPlace { CP_Auto = 0, CP_List, CP_Pinned, CP_More, CP_Hidden };
// Own look of one element. The defaults mean "like all the others".
struct CuiLook {
    int style = -1;                // 0..8 like Config::cuiBtnStyle, 9..12 like Config::cuiPrimaryStyle
    int edge = 0;                  // outline: 1 none, 2 own
    int align = -1, side = 0;      // text: left, centre, right; a narrow element: left, centre, right
    int icon = 0;                  // kLookIcons (ui_buttons.inl)
    int glow = -1, shadow = -1, arrow = -1, bar = -1;    // 0 off, 1 on
    float edgeW = 2.f, radius = -1.f, height = 0.f, width = 1.f, text = 1.f, alpha = 1.f, gap = 0.f;   // gap: space above
    bool fillOn = false, textOn = false, edgeOn = false, accOn = false;
    float fill[3] = {0.09f, 0.10f, 0.13f}, textCol[3] = {0.93f, 0.94f, 0.95f}, edgeCol[3] = {1.f, 1.f, 1.f}, acc[3] = {0.27f, 0.87f, 0.55f};
    std::string sub;               // small second line
    bool operator==(const CuiLook&) const = default;
};
std::string LookText(const CuiLook& l);          // "style:3;edge:1", only what differs from the defaults
CuiLook LookParse(const std::string& s);
struct CuiElemRule {
    int place = CP_Auto;
    int order = 0;                 // lower = higher in the list
    bool accent = false;           // highlighted
    bool wide = false;             // full row in grid layouts
    std::string orig;              // the game's label (for the rules list)
    std::string label;             // custom label (empty = original)
    bool native = false;           // a button: what it opens is shown in the game's own look
    CuiLook look;
};
struct CuiPageRule {
    int mode = -1;                 // -1 = global setting, otherwise like Config::cuiSubMode
    std::string title;
};
// The user's own button of the custom menu. Its place and look are an ordinary rule with the key CuiButtonKey(id).
enum CuiAct { CA_Tab = 0, CA_Bind, CA_Mode, CA_Config, CA_Text, CA_Line, CA_Count };
struct CuiButton {
    int id = 0;
    int where = 0;                 // first screen of: 0 the main menu, 1 the pause menu, 2 both
    int act = CA_Tab, arg = 0;     // arg: tab or game mode
    std::string label, text;       // text: key of the bind ("bind_god") or name of the config
    bool operator==(const CuiButton&) const = default;
};
inline constexpr int kMaxButtons = 24;
extern std::vector<CuiButton> g_cuiButtons;
inline std::string CuiButtonKey(int id) { return "btn" + std::to_string(id); }
int CuiButtonNewId();
#include <map>
extern std::map<std::string, CuiElemRule> g_cuiRules;   // key: hash of kind|group|label
extern std::map<std::string, CuiPageRule> g_cuiPages;   // key: hash of the screen's main group

// ---------- JSON configs (render thread) ----------
struct ProfileInfo {
    std::string name, modified, description, error;   // error: the file cannot be loaded
    float accent[3] = {}, bg[3] = {}, panel[3] = {};  // thumbnail
    int layout = 0, btnStyle = 0;
    float radius = 12.f, opacity = 1.f;
    bool customUi = false;
};
struct ConfigData {                      // a parsed config that is not applied yet
    Config cfg;
    std::map<std::string, CuiElemRule> rules;
    std::map<std::string, CuiPageRule> pages;
    std::vector<CuiButton> buttons;
    std::string name, description;
};
struct SettingDiff { std::string key, label, a, b; };
std::string ConfigToJson(const std::string& name, const std::string& description = "");
bool ConfigParse(const std::string& text, ConfigData& out, std::string* err);
bool ConfigFromJson(const std::string& text, std::string* name, std::string* err);  // applies all settings
void ConfigCurrent(ConfigData& out);
std::vector<SettingDiff> ConfigCompare(const ConfigData& a, const ConfigData& b);
void ConfigResetAll();
std::vector<ProfileInfo> ProfileList();
bool ProfileExists(const std::string& name);
bool ProfileRead(const std::string& name, ConfigData& out, std::string* err);
bool ProfileSave(const std::string& name, std::string* err);              // keeps the description, backs the old file up
bool ProfileLoad(const std::string& name, std::string* err);
bool ProfileRename(const std::string& from, const std::string& to, std::string* err);
bool ProfileDelete(const std::string& name);
bool ProfileDuplicate(const std::string& name, std::string* outName, std::string* err);
bool ProfileDescribe(const std::string& name, const std::string& description, std::string* err);
std::vector<std::string> ProfileBackups(const std::string& name);         // newest first
bool ProfileRestore(const std::string& name, const std::string& backup, std::string* err);
bool ProfileImport(const std::string& text, const std::string& fallbackName, std::string* outName, std::string* err);
std::string ProfilesFolder();
std::string ProfileSafeName(const std::string& n);
bool ReadFileU8(const std::string& path, std::string& out);
bool WriteFileUtf8(const std::string& path, const std::string& data);
std::wstring WidePath(const std::string& utf8);
std::string Utf8Path(const std::wstring& w);

// ---------- themes: the visual part of the settings (render thread) ----------
int ThemeBuiltinCount();
const char* ThemeBuiltinName(int i);
bool ThemeBuiltinConfig(int i, Config& out);           // current settings with the theme applied
void ThemeApplyBuiltin(int i);
std::string ThemeToJson(const std::string& name);
bool ThemeFromJson(const std::string& text, std::string* name, std::string* err);
bool ThemeRead(const std::string& name, Config& out, std::string* err);
std::vector<std::string> ThemeList();
bool ThemeSave(const std::string& name, std::string* err);
bool ThemeLoad(const std::string& name, std::string* err);
bool ThemeDelete(const std::string& name);
std::string ThemesFolder();
void ThemePushUndo();                                  // call before changing the look
bool ThemeUndo();
void ThemeResetWindow();                               // the look of the ZenClient window: defaults
size_t ThemeUndoCount();
// Preview: the look changes on screen but nothing is written until it is accepted.
void ThemePreviewBegin();
void ThemePreviewEnd(bool keep);
bool ThemePreviewActive();