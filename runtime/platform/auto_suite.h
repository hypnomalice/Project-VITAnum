#ifndef VITANUM_AUTO_SUITE_H
#define VITANUM_AUTO_SUITE_H

enum AutoProbe {
    QA_OVERWORLD, QA_CATCH, QA_DOUBLES, QA_BAG, QA_PARTY, QA_SUMMARY, QA_DEX,
    QA_POKETCH, QA_MART, QA_PC, QA_MINING, QA_COOK, QA_FEED, QA_SCRATCH, QA_SEALS,
    QA_DRESS, QA_VISUAL, QA_DANCE, QA_ACTING, QA_MAP, QA_FLY, QA_CARD, QA_RADAR,
    QA_ARCADE, QA_NAMING, QA_BERRY, QA_SIGNATURE, QA_CHAT, QA_KEYPAD, QA_MAIL,
    QA_FRONTIER, QA_FACTORY, QA_FACTORY_SWAP, QA_HALL, QA_CASTLE, QA_RECORDER, QA_GEONET, QA_BASE,
    QA_TRAP_TOUCH, QA_TRAP_BLOW,
    QA_EVOLUTION, QA_SUMMARY_EDGE, QA_CHAMPION, QA_HM_SURF, QA_STRESS, QA_HALL_OF_FAME,
};
enum { AUTO_VIEW_SUMMARY_MOVE_DETAILS = 20 };

enum { AUTO_PASS_ROUTE = 1, AUTO_PASS_BAG = 2, AUTO_PASS_SWAP = 4, AUTO_PASS_MOVE = 8 };

#ifdef __cplusplus
extern "C" {
#endif
struct FieldSystem_t;
int Vitanum_AutoSuiteResume(void);
void Vitanum_AutoSuiteStart(unsigned preludePassed);
void Vitanum_AutoSuiteField(struct FieldSystem_t *field);
unsigned Vitanum_AutoSuiteInput(int *x, int *y);
unsigned Vitanum_AutoSuiteStick(void);
void Vitanum_AutoSuiteFrame(double milliseconds);
int Vitanum_AutoSuiteView(enum AutoProbe probe);
int Vitanum_AutoSuiteUndergroundReady(void);
void Vitanum_AutoTestRadarAccepted(void);
int Vitanum_AutoTestStartTrap(int blow);
void Vitanum_AutoTestReleaseTrap(void);
int Vitanum_AutoSuiteLaunch(struct FieldSystem_t *field, enum AutoProbe probe);
int Vitanum_AutoGauntletStatus(enum AutoProbe probe, char *detail, unsigned detailSize);
int Vitanum_AutoGauntletVerifyHOF(struct FieldSystem_t *field, char *detail, unsigned detailSize);
#ifdef __cplusplus
}
#endif
#endif
