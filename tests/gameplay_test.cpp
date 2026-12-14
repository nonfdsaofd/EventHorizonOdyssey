#include "../src/gameplay.h"
#include <cassert>
#include <iostream>
#include <string>

static void playSequence(CampaignState& c, const char* keys) {
    for (const char* p = keys; *p; ++p) campaignKey(c, *p);
}
static void testStageTimeline() {
    assert(campaignStage(0.0f) == 0);
    assert(campaignStage(239.9f) == 0);
    assert(campaignStage(240.0f) == 1);
    assert(campaignStage(540.0f) == 2);
    assert(campaignStage(840.0f) == 3);
    assert(campaignStage(1080.0f) == 4);
    assert(campaignStage(1200.0f) == 4);
}
static void testAllInteractionSequences() {
    CampaignState c; c.started = true;
    campaignBeginPuzzle(c, 1); playSequence(c, "WAD");
    assert(c.signalDecoded && c.puzzle == PuzzleMode::None);
    campaignBeginPuzzle(c, 2); playSequence(c, "SDW");
    assert(c.lifeSupportRepaired);
    campaignBeginPuzzle(c, 3); playSequence(c, "ASDW");
    assert(c.reactorRepaired);
    campaignBeginPuzzle(c, 4); playSequence(c, "WDSA");
    assert(c.navigationRepaired);
    campaignBeginPuzzle(c, 7); playSequence(c, "ADWSD");
    assert(c.escapePodArmed && campaignRepairsDone(c));
    campaignBeginPuzzle(c, 6); playSequence(c, "WASDW");
    assert(c.overrideSolved);
    c.stage = 4;
    assert(campaignCurrentTarget(c) == 8);
    campaignBeginPuzzle(c, 8); playSequence(c, "WSSDD");
    assert(c.escapeLaunched && campaignCurrentTarget(c) == 0);
}
static void testChoiceBranches() {
    for (int choice = 1; choice <= 3; ++choice) {
        CampaignState c; campaignBeginPuzzle(c, 5);
        campaignKey(c, char('0' + choice));
        assert(c.choiceMade && c.choice == choice && c.puzzle == PuzzleMode::None);
    }
}
static void testWrongInputCostsHullAndResetsSequence() {
    CampaignState c; campaignBeginPuzzle(c, 1);
    campaignKey(c, 'W'); campaignKey(c, 'S');
    assert(c.puzzleStep == 0 && c.puzzleFaults == 1);
    assert(c.hull < 100.0f && c.puzzleSeconds < 32.0f);
}
static void testMissionPressureAndEndings() {
    CampaignState c; c.started = true; c.time = 239.99f;
    campaignUpdate(c, 0.02f);
    assert(c.stage == 1);
    assert(c.oxygen < 100.0f && c.hull < 100.0f && c.stability < 100.0f);

    CampaignState ending;
    ending.started = true; ending.time = 1199.99f; ending.stage = 4;
    ending.signalDecoded = true;
    ending.lifeSupportRepaired = ending.reactorRepaired = true;
    ending.navigationRepaired = ending.escapePodArmed = true;
    ending.choiceMade = true; ending.choice = 2; ending.overrideSolved = true; ending.escapeLaunched = true;
    campaignUpdate(ending, 0.02f);
    assert(ending.finished && !ending.failed && ending.ending == 2);
    assert(campaignEnding(ending).find(L"文明档案") != std::wstring::npos);

    CampaignState failed; failed.started = true; failed.oxygen = 0.0f;
    campaignUpdate(failed, 0.02f);
    assert(failed.finished && failed.failed && failed.ending == 4);
}
int main() {
    testStageTimeline();
    testAllInteractionSequences();
    testChoiceBranches();
    testWrongInputCostsHullAndResetsSequence();
    testMissionPressureAndEndings();
    std::cout << "All LAST LIGHT gameplay tests passed.\n";
    return 0;
}
