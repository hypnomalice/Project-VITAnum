/* Know the original application by its initializer, including child apps.
 * Vita shadows the actual execution tree before presenting a different view. */
#include "ds_focus.h"

extern void Vitanum_FocusApplication(const void *owner, int mode);

extern const ApplicationManagerTemplate gMailAppArgsTemplate;
extern const ApplicationManagerTemplate Unk_020F2DBC;
extern const ApplicationManagerTemplate Unk_020F3050;
extern const ApplicationManagerTemplate Unk_020F3060;

#define FOCUS_APP(func) extern BOOL func(ApplicationManager *, int *)
FOCUS_APP(BerryTag_Init);
FOCUS_APP(SignatureApp_Init);
FOCUS_APP(EasyChat_Init);
FOCUS_APP(MailViewer_Init);
FOCUS_APP(BattleFactoryApp_Init);
FOCUS_APP(BattleHallApp_Init);
FOCUS_APP(BattleCastleSelfApp_Init);
FOCUS_APP(BattleCastleOpponentApp_Init);
FOCUS_APP(BattleFrontierRecordsApp_Init);
FOCUS_APP(BattleTowerRecordsApp_Init);
FOCUS_APP(GTSApplication_Init);
FOCUS_APP(ov61_0222BF44); /* Local VS. Recorder */
FOCUS_APP(ov69_0225C700); /* Geonet */
FOCUS_APP(ov92_021D0D80); /* Globe / location registration */
FOCUS_APP(ov65_0222E2A8); /* Wi-Fi Club */
FOCUS_APP(ov98_02246C20); /* Union Room communication menu */
FOCUS_APP(ov98_022471C8);
FOCUS_APP(ov88_0223B140); /* Wireless trade */
FOCUS_APP(ov109_021D0D80); /* Spin Trade */
FOCUS_APP(ov70_0225D9A4); /* Plaza */
FOCUS_APP(ov113_0225C700); /* Footprint board */
FOCUS_APP(ov115_02260440); /* Swalot Plop */
FOCUS_APP(ov116_022609B4); /* Mime Jr. Top */
FOCUS_APP(ov117_02260668); /* Wobbuffet Pop */
FOCUS_APP(ov117_02260440);
#undef FOCUS_APP

static int ApplicationFocusMode(OverlayFunc init)
{
    if (init == gMailAppArgsTemplate.init || init == Unk_020F3050.init || init == Unk_020F3060.init)
        return VITANUM_FOCUS_MAIL;
    if (init == Unk_020F2DBC.init) return VITANUM_FOCUS_TOUCH_WITH_DETAIL;

    static const struct { OverlayFunc init; int mode; } applications[] = {
        {BerryTag_Init, VITANUM_FOCUS_BERRY},
        {SignatureApp_Init, VITANUM_FOCUS_SIGNATURE},
        {EasyChat_Init, VITANUM_FOCUS_CHAT},
        {MailViewer_Init, VITANUM_FOCUS_MAIL},
        {BattleFactoryApp_Init, VITANUM_FOCUS_FACTORY},
        {BattleHallApp_Init, VITANUM_FOCUS_HALL},
        {BattleCastleSelfApp_Init, VITANUM_FOCUS_MAIN},
        {BattleCastleOpponentApp_Init, VITANUM_FOCUS_MAIN},
        {BattleFrontierRecordsApp_Init, VITANUM_FOCUS_MAIN},
        {BattleTowerRecordsApp_Init, VITANUM_FOCUS_MAIN},
        {ov61_0222BF44, VITANUM_FOCUS_MAIN_WITH_DETAIL},
        {ov69_0225C700, VITANUM_FOCUS_GEONET},
        {ov92_021D0D80, VITANUM_FOCUS_TOUCH_WITH_DETAIL},
        {GTSApplication_Init, VITANUM_FOCUS_MAIN_WITH_DETAIL},
        {ov65_0222E2A8, VITANUM_FOCUS_MAIN_WITH_DETAIL},
        {ov98_02246C20, VITANUM_FOCUS_MAIN_WITH_DETAIL},
        {ov98_022471C8, VITANUM_FOCUS_MAIN_WITH_DETAIL},
        {ov88_0223B140, VITANUM_FOCUS_MAIN_WITH_DETAIL},
        {ov109_021D0D80, VITANUM_FOCUS_TOUCH_WITH_DETAIL},
        {ov70_0225D9A4, VITANUM_FOCUS_TOUCH_WITH_DETAIL},
        {ov113_0225C700, VITANUM_FOCUS_TOUCH_WITH_DETAIL},
        {ov115_02260440, VITANUM_FOCUS_TOUCH_WITH_DETAIL},
        {ov116_022609B4, VITANUM_FOCUS_TOUCH_WITH_DETAIL},
        {ov117_02260440, VITANUM_FOCUS_TOUCH_WITH_DETAIL},
        {ov117_02260668, VITANUM_FOCUS_WOBBUFFET},
    };
    for (unsigned i = 0; i < sizeof(applications) / sizeof(*applications); ++i) {
        if (applications[i].init == init) return applications[i].mode;
    }
    return VITANUM_FOCUS_NONE;
}

static unsigned sApplicationDepth, sFocusLeafDepth;
static const ApplicationManager *sFocusLeaf;
static int sFocusLeafMode;

void Vitanum_FocusApplicationBegin(const ApplicationManager *app)
{
    if (sApplicationDepth++ == 0) sFocusLeafDepth = 0;
    if (sApplicationDepth >= sFocusLeafDepth) {
        sFocusLeaf = app;
        sFocusLeafMode = ApplicationFocusMode(app->template.init);
        sFocusLeafDepth = sApplicationDepth;
    }
}

void Vitanum_FocusApplicationEnd(const ApplicationManager *app, int finished)
{
    if (finished && sFocusLeaf == app) {
        sFocusLeaf = NULL;
        sFocusLeafMode = VITANUM_FOCUS_NONE;
    }
    if (--sApplicationDepth == 0) {
        Vitanum_FocusApplication(sFocusLeafMode ? sFocusLeaf : NULL, sFocusLeafMode);
        sFocusLeaf = NULL;
    }
}
