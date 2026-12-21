/* Guided hardware checks. The journal is separate from game saves. */
enum DevTestLaunch {
    TEST_MANUAL, TEST_ROUTE, TEST_WILD, TEST_ROOM, TEST_COOK, TEST_SCRATCH,
    TEST_SEALS, TEST_MINE, TEST_POFFINS,
};

typedef struct {
    const char *id, *name, *steps[3];
    enum DevTestLaunch launch;
} DevTestCheck;

static const DevTestCheck sTestChecks[] = {
    {"route-202", "Route 202 to Sandgem", {"Run south into Sandgem, then back north.", "Repeat quickly 3 times. Watch for freezes,", "hitches and the stretched area title card."}, TEST_ROUTE},
    {"overworld", "Overworld pacing", {"Run outside and weave around buildings.", "Check scrolling, turns and door transitions.", "Look for flickering tiles or black squares."}, TEST_MANUAL},
    {"battle-swap", "Live Pokemon swap", {"Bring two healthy Pokemon to this check.", "Use Pokemon to switch twice on the field.", "Wait for each send-out animation to finish."}, TEST_WILD},
    {"battle-bag", "Battle Bag and turn pacing", {"Open Bag. Switch from Balls to TMs/other tabs.", "Check text, item details and prompt placement.", "Return to battle and use a move with effects."}, TEST_WILD},
    {"catch", "Capture and new Pokedex entry", {"Catch a species you have not registered yet.", "Watch the ball fade, entry and nickname prompt.", "Leave the battle and check return to the field."}, TEST_MANUAL},
    {"doubles", "Double battles", {"Enter a double battle with two usable Pokemon.", "Inspect all four HP plates and move targets.", "Check full-width intros, attacks and effects."}, TEST_MANUAL},
    {"bag", "Field Bag", {"Open Bag and cycle pockets, including TMs.", "Check labels, item detail, use and cancel.", "Watch for pauses as each pocket loads."}, TEST_MANUAL},
    {"party", "Field Party and Summary", {"Open Pokemon. Switch party slots and watch the swap.", "Open Summary, cycle through pages and Pokemon,", "then inspect a move. Watch for resizing or a crash."}, TEST_MANUAL},
    {"pokedex", "Pokedex browsing and entries", {"Scroll the list, open an entry and change pages.", "Try search and a cry or form if available.", "Exit to the field and look for black squares."}, TEST_MANUAL},
    {"poketch", "Poketch and movement", {"Open the watch with L after obtaining it.", "Move across the field with it open. Switch apps", "with both buttons and check LCD transparency."}, TEST_MANUAL},
    {"mart", "Poke Mart layout", {"Open any Poke Mart and choose Buy.", "Scroll items and inspect the green description box.", "Look for seams, wrong colours and clipping."}, TEST_MANUAL},
    {"pc", "PC storage", {"Use the PC in the back right of the dev room.", "Switch boxes. Pick up and place a Pokemon.", "Check both red controls, Party and Close."}, TEST_ROOM},
    {"mining", "Mining", {"Hit both tools and dig across the centre and edges.", "Check full-scene shake, colour, tool motion", "and the centred textbox on entry and exit."}, TEST_MINE},
    {"cooking", "Poffin cooking", {"Stir with touch and the right stick, both ways.", "Check the results and centred Yes/No buttons.", "Tap the visible buttons and watch their animation."}, TEST_COOK},
    {"feeding", "Poffin Case and feeding", {"Try all six flavour buttons, then choose Give.", "Select the test Pokemon and watch the animation.", "Check that the reaction sits below the Pokemon."}, TEST_POFFINS},
    {"scratch", "Scratch-Off tickets", {"Switch cards several times and watch the slide.", "Check centred prompts and continuous scratching.", "Finish or cancel, then check the field is restored."}, TEST_SCRATCH},
    {"capsules", "Ball Capsule and Seals", {"Drag Seals onto a capsule and play the test.", "Check the full-screen animation and quick fade back.", "Confirm the Seals are still where you placed them."}, TEST_SEALS},
    {"dress-up", "Dress-Up studio", {"Open the photo studio in Jubilife TV.", "Drag accessories and change the backdrop.", "Check the Pokemon and tray remain visible."}, TEST_MANUAL},
    {"contests", "Super Contest rounds", {"In Hearthome, check Visual, Dance and Acting.", "Check the timer, theme, count and Dance controls.", "In Acting, select a move and then a judge."}, TEST_MANUAL},
    {"map", "Town Map and Fly", {"Open Town Map and tap the magnifying glass.", "Try Fly with a Pokemon that knows it.", "Check destinations, confirmation and cancel."}, TEST_MANUAL},
    {"trainer", "Trainer Card and badges", {"Open Trainer Card and slide out the badge case.", "Tap/polish a badge, then slide the case back.", "Check touch offsets and the return fade."}, TEST_MANUAL},
    {"underground", "Underground map and radar", {"Use the Explorer Kit outside and open the map.", "Tap for a radar pulse and check the yellow rim.", "Exit to the field and check that touch works."}, TEST_MANUAL},
    {"arcade", "Battle Arcade roulette", {"Go to the Battle Frontier's Arcade.", "Stop the roulette with the original button.", "Check the wheel, result and transition to battle."}, TEST_MANUAL},
    {"entry", "Title, first-run and naming", {"On a separate test save, wait at the title.", "Check Rowan, the Poke Ball tap and naming.", "Return here to record the result."}, TEST_MANUAL},
    {"berry-tag", "Berry Tag", {"Open a Berry Tag from the Bag. Switch berries.", "Check the graphic, flavour chart and description.", "Tap to exit and check the Bag cursor returned."}, TEST_MANUAL},
    {"signature", "Trainer signature", {"Use the autograph screen and draw a few strokes.", "Switch views with L plus R and return to the canvas.", "Confirm the signature using the original prompt."}, TEST_MANUAL},
    {"small-editors", "Mail, Easy Chat and keypad", {"Choose a word using the side controls in Easy Chat.", "Check Mail preview and keypad entry/erase.", "Check that Done and Cancel return to the caller."}, TEST_MANUAL},
    {"base-traps", "Secret Base and trap recovery", {"Place, move and put away a Secret Base decoration.", "Try touch traps and hold R for blow traps.", "Watch for a jump when returning to Underground."}, TEST_MANUAL},
    {"frontier", "Frontier selection and records", {"Check Factory rentals/swaps, Hall types and Castle.", "Check records, preview details and return flow.", "Skip any facility that is still locked."}, TEST_MANUAL},
    {"comms-views", "Recorder, Geonet and wireless views", {"Try Recorder and Geonet while offline first.", "If a wireless mode connects, check both views.", "Skip any service you cannot connect to."}, TEST_MANUAL},
};

enum { TEST_COUNT = sizeof(sTestChecks) / sizeof(*sTestChecks) };
enum DevTestResult { TEST_UNCHECKED, TEST_PASS, TEST_ISSUE, TEST_SKIPPED };

static enum DevTestResult sTestResults[TEST_COUNT];
static unsigned sTestCursor, sTestFrames, sTestSlow, sTestVerySlow;
static double sTestLongest;
static int sTestStarted = -1;
static enum DevTestLaunch sTestLaunch;
static BOOL sTestLoaded, sTestRunning, sTestClockReset, sTestAutosavePaused;
static const char *sTestMessage;
static const char *const sTestOutcomes[] = {"Unchecked", "Passed", "Issue", "Skipped"};
static const char *const sTestActions[] = {"", "pass", "issue", "skip"};

int Vitanum_DevTestPausesAutosave(void) { return sTestAutosavePaused; }

int Vitanum_DevTestTiming(void)
{
    if (!sTestRunning) return 0;
    if (sDev.active) {
        sTestClockReset = TRUE;
        return 0;
    }
    if (sTestClockReset) {
        sTestClockReset = FALSE;
        return 1;
    }
    return 2;
}

void Vitanum_DevTestFrame(double ms)
{
    ++sTestFrames;
    if (ms > sTestLongest) sTestLongest = ms;
    if (ms > 40.0) ++sTestSlow;
    if (ms > 100.0) ++sTestVerySlow;
}

static void DevTestSelectNext(unsigned after)
{
    for (unsigned offset = 0; offset < TEST_COUNT; ++offset) {
        unsigned i = (after + offset) % TEST_COUNT;
        if (sTestResults[i] == TEST_UNCHECKED) {
            sTestCursor = i;
            return;
        }
    }
    sTestCursor = TEST_COUNT;
}

static void DevTestLoad(void)
{
    if (sTestLoaded) return;
    sTestLoaded = TRUE;
    FILE *file = fopen("test-run.log", "r");
    if (file) {
        char line[256], action[16], id[32];
        while (fgets(line, sizeof(line), file)) {
            unsigned frames, slow, verySlow;
            double longest;
            if (!strchr(line, '\n') || sscanf(line, "v1 %15s %31s frames=%u max_ms=%lf over40=%u over100=%u",
                action, id, &frames, &longest, &slow, &verySlow) != 6) continue;
            if (!strcmp(action, "begin") && !strcmp(id, "-")) {
                memset(sTestResults, 0, sizeof(sTestResults));
                sTestStarted = -1;
                continue;
            }
            for (unsigned i = 0; i < TEST_COUNT; ++i) {
                if (strcmp(id, sTestChecks[i].id)) continue;
                if (!strcmp(action, "start")) {
                    sTestStarted = (int)i;
                    sTestResults[i] = TEST_UNCHECKED;
                }
                for (unsigned result = TEST_PASS; result <= TEST_SKIPPED; ++result) {
                    if (strcmp(action, sTestActions[result])) continue;
                    sTestResults[i] = (enum DevTestResult)result;
                    if (sTestStarted == (int)i) sTestStarted = -1;
                }
                break;
            }
        }
        fclose(file);
    }
    if (sTestStarted >= 0) sTestCursor = sTestStarted;
    else DevTestSelectNext(0);
}

static BOOL DevTestWrite(const char *action, const char *id)
{
    FILE *file = fopen("test-run.log", "a");
    if (file) {
        // A leading newline isolates any record interrupted by a shutdown.
        int result = fprintf(file, "\nv1 %s %s frames=%u max_ms=%.1f over40=%u over100=%u\n",
            action, id, sTestFrames, sTestLongest, sTestSlow, sTestVerySlow);
        int closed = fclose(file);
        if (result >= 0 && closed == 0) return TRUE;
    }
    sTestMessage = "Could not write the test-run report.";
    return FALSE;
}

static void DevTestCloseForPlay(void)
{
    sDev.active = FALSE;
    sDev.releaseGate = TRUE;
    sTestClockReset = TRUE;
}

static void DevTestApply(int action, int context)
{
    sTestMessage = NULL;
    if (action == DEV_TEST_RUN) {
        DevTestLoad();
        sDev.testPanel = TRUE;
    } else if (action == DEV_TEST_PREVIOUS || action == DEV_TEST_NEXT) {
        if (sTestStarted < 0) {
            unsigned step = action == DEV_TEST_NEXT ? 1 : TEST_COUNT;
            sTestCursor = (sTestCursor + step) % (TEST_COUNT + 1);
        }
    } else if (action == DEV_TEST_RETRY || (action == DEV_TEST_CONFIRM && sTestStarted < 0)) {
        if (context != 1) {
            sTestMessage = "Return to the field before starting a check.";
        } else if (sTestCursor == TEST_COUNT) {
            if (DevTestWrite("begin", "-")) {
                memset(sTestResults, 0, sizeof(sTestResults));
                sTestCursor = 0;
            }
        } else {
            sTestFrames = sTestSlow = sTestVerySlow = 0;
            sTestLongest = 0;
            if (DevTestWrite("start", sTestChecks[sTestCursor].id)) {
                sTestAutosavePaused = TRUE;
                sTestStarted = sTestCursor;
                sTestResults[sTestCursor] = TEST_UNCHECKED;
                sTestLaunch = sTestChecks[sTestCursor].launch;
                sTestRunning = TRUE;
                DevTestCloseForPlay();
            }
        }
    } else if (sTestCursor < TEST_COUNT && (sTestStarted >= 0 || action == DEV_TEST_SKIP)) {
        enum DevTestResult result = action == DEV_TEST_CONFIRM ? TEST_PASS
            : action == DEV_TEST_FAIL ? TEST_ISSUE : TEST_SKIPPED;
        if (DevTestWrite(sTestActions[result], sTestChecks[sTestCursor].id)) {
            sTestResults[sTestCursor] = result;
            sTestStarted = -1;
            sTestRunning = FALSE;
            sTestLaunch = TEST_MANUAL;
            sTestFrames = sTestSlow = sTestVerySlow = 0;
            sTestLongest = 0;
            DevTestSelectNext(sTestCursor + 1);
        }
    }
    ++sDev.revision;
}

static void DevTestDraw(uint32_t ink)
{
    char line[96];
    const BOOL classic = Vitanum_QoLEnabled(VITANUM_QOL_CLASSIC_CONTROLS);
    const char *confirm = classic ? "Circle" : "Cross";
    const char *back = classic ? "Cross" : "Circle";
    unsigned totals[] = {0, 0, 0, 0};
    for (unsigned i = 0; i < TEST_COUNT; ++i) ++totals[sTestResults[i]];
    snprintf(line, sizeof(line), "%u passed    %u issues    %u skipped    %u unchecked",
        totals[TEST_PASS], totals[TEST_ISSUE], totals[TEST_SKIPPED], totals[TEST_UNCHECKED]);
    DevText(line, 22, 44, ink);
    if (sTestCursor == TEST_COUNT) {
        DevText(totals[TEST_UNCHECKED] ? "Run overview" : "Run complete", 22, 75, ink);
        DevText("Up/down to review checks or retry one.", 22, 110, ink);
        snprintf(line, sizeof(line), "%s starts a new run and keeps the old report.", confirm);
        DevText(line, 22, 135, ink);
    } else {
        const DevTestCheck *check = &sTestChecks[sTestCursor];
        snprintf(line, sizeof(line), "%u/%u    %s", sTestCursor + 1, TEST_COUNT, check->name);
        DevText(line, 22, 75, ink);
        DevText(sTestStarted >= 0 ? (sTestRunning ? "In progress" : "Interrupted. Record an issue or retry.")
            : sTestOutcomes[sTestResults[sTestCursor]], 22, 98, ink);
        for (unsigned i = 0; i < 3; ++i) DevText(check->steps[i], 22, 126 + i * 17, ink);
        const char *actions = sTestStarted >= 0 ? "Pass   Square Issue   Triangle Skip   R Retry"
            : check->launch == TEST_MANUAL ? "Begin   Triangle Skip   Up/Down Browse"
            : "Launch   Triangle Skip   Up/Down Browse";
        snprintf(line, sizeof(line), "%s %s", confirm, actions);
        DevText(line, 22, 188, ink);
    }
    DevText(sTestMessage ? sTestMessage : sTestAutosavePaused
        ? "Autosave paused until restart. Don't save test progress."
        : "After the check, return here with L+Start.", 22, 217, ink);
    snprintf(line, sizeof(line), "%s Back   L+Start Return to game", back);
    DevText(line, 22, 242, ink);
}
