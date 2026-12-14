#pragma once
#include "math3d.h"
#include <algorithm>
#include <cmath>
#include <string>

enum class PuzzleMode { None, Signal, LifeSupport, Reactor, Navigation, Escape, Choice, Override, EscapeLaunch };

struct CampaignState {
    bool started = false;
    bool paused = false;
    bool finished = false;
    bool failed = false;
    float time = 0.0f;
    int stage = 0;
    bool signalDecoded = false;
    bool lifeSupportRepaired = false;
    bool reactorRepaired = false;
    bool navigationRepaired = false;
    bool escapePodArmed = false;
    bool escapeLaunched = false;
    bool choiceMade = false;
    int choice = 0; // 1 crew, 2 archive, 3 AI
    bool overrideSolved = false;
    PuzzleMode puzzle = PuzzleMode::None;
    int puzzleStep = 0;
    int puzzleLength = 0;
    char puzzleKeys[6] = {};
    float puzzleSeconds = 0.0f;
    int puzzleFaults = 0;
    float oxygen = 100.0f;
    float hull = 100.0f;
    float stability = 100.0f;
    float alertSeconds = 0.0f;
    float toastSeconds = 0.0f;
    std::wstring toast;
    int ending = 0;
};

inline int campaignStage(float t) {
    if (t < 240.0f) return 0;
    if (t < 540.0f) return 1;
    if (t < 840.0f) return 2;
    if (t < 1080.0f) return 3;
    return 4;
}

inline void campaignToast(CampaignState& c, const std::wstring& s, float seconds = 4.0f) {
    c.toast = s;
    c.toastSeconds = seconds;
}

inline void campaignReset(CampaignState& c) { c = CampaignState{}; }

inline bool campaignRepairsDone(const CampaignState& c) {
    return c.lifeSupportRepaired && c.reactorRepaired && c.navigationRepaired && c.escapePodArmed;
}

inline Vec3 campaignTargetPosition(int id) {
    switch (id) {
        case 1: return {-1.58f, 1.12f, 0.48f};  // signal console, port
        case 2: return {-1.58f, 1.12f, 0.40f};  // life support
        case 3: return { 1.58f, 1.12f, 0.40f};  // reactor
        case 4: return { 0.00f, 1.12f,-1.53f};  // navigation
        case 5: return { 0.00f, 1.12f, 0.50f};  // captain's command table
        case 6: return { 0.00f, 1.12f,-1.10f};  // manual override
        case 7: return { 0.00f, 1.12f, 2.42f};  // emergency escape pod
        case 8: return { 0.00f, 1.12f, 2.42f};  // final escape launch
        default: return {0,1.12f,0};
    }
}

inline const wchar_t* campaignTargetName(int id) {
    switch (id) {
        case 1: return L"深空通讯台";
        case 2: return L"生命维持控制台";
        case 3: return L"反应堆控制台";
        case 4: return L"导航稳定器";
        case 5: return L"舰长决策台";
        case 6: return L"手动跃迁控制台";
        case 7: return L"紧急逃生舱闸门";
        case 8: return L"最后逃生舱";
        default: return L"";
    }
}

inline int campaignCurrentTarget(const CampaignState& c) {
    if (!c.started || c.finished || c.paused || c.puzzle != PuzzleMode::None) return 0;
    if (c.stage == 0) return c.signalDecoded ? 0 : 1;
    if (c.stage == 1) {
        if (!c.lifeSupportRepaired) return 2;
        if (!c.reactorRepaired) return 3;
        if (!c.navigationRepaired) return 4;
        if (!c.escapePodArmed) return 7;
        return 0;
    }
    if (c.stage == 2) return c.choiceMade ? 0 : 5;
    if (c.stage == 3) return c.overrideSolved ? 0 : 6;
    if (c.stage == 4) return (c.escapePodArmed && !c.escapeLaunched) ? 8 : 0;
    return 0;
}

inline void campaignBeginPuzzle(CampaignState& c, int target) {
    c.puzzleStep = 0;
    c.puzzleFaults = 0;
    c.puzzleSeconds = 28.0f;
    c.puzzleLength = 0;
    auto set = [&](PuzzleMode mode, const char* keys, int n, float seconds) {
        c.puzzle = mode; c.puzzleLength = n; c.puzzleSeconds = seconds;
        for (int i=0;i<n;++i) c.puzzleKeys[i] = keys[i];
    };
    switch (target) {
        case 1: set(PuzzleMode::Signal, "WAD", 3, 32.0f); break;
        case 2: set(PuzzleMode::LifeSupport, "SDW", 3, 28.0f); break;
        case 3: set(PuzzleMode::Reactor, "ASDW", 4, 32.0f); break;
        case 4: set(PuzzleMode::Navigation, "WDSA", 4, 30.0f); break;
        case 7: set(PuzzleMode::Escape, "ADWSD", 5, 26.0f); break;
        case 8: set(PuzzleMode::EscapeLaunch, "WSSDD", 5, 20.0f); break;
        case 5: c.puzzle = PuzzleMode::Choice; c.puzzleSeconds = 0.0f; break;
        case 6: set(PuzzleMode::Override, "WASDW", 5, 24.0f); break;
        default: break;
    }
    const wchar_t* label = campaignTargetName(target);
    campaignToast(c, std::wstring(L"已接入：") + label + L"。按提示完成操作。", 4.0f);
}

inline void campaignPuzzleComplete(CampaignState& c) {
    switch (c.puzzle) {
        case PuzzleMode::Signal:
            c.signalDecoded = true;
            campaignToast(c, L"信标已解码！方舟坐标已锁定。", 5.0f);
            c.alertSeconds = 2.0f;
            break;
        case PuzzleMode::LifeSupport:
            c.lifeSupportRepaired = true; c.oxygen = std::min(100.0f, c.oxygen + 18.0f);
            campaignToast(c, L"生命维持恢复！舱压正在回升。", 4.5f);
            break;
        case PuzzleMode::Reactor:
            c.reactorRepaired = true; c.hull = std::min(100.0f, c.hull + 12.0f);
            campaignToast(c, L"反应堆输出稳定，主电网恢复。", 4.5f);
            break;
        case PuzzleMode::Navigation:
            c.navigationRepaired = true; c.stability = std::min(100.0f, c.stability + 20.0f);
            campaignToast(c, L"导航稳定器上线，飞船姿态恢复。", 4.5f);
            break;
        case PuzzleMode::Escape:
            c.escapePodArmed = true;
            campaignToast(c, L"紧急逃生舱已解锁。最终阶段可执行弹射。", 5.0f);
            break;
        case PuzzleMode::Override:
            c.overrideSolved = true; c.stability = std::min(100.0f, c.stability + 25.0f);
            campaignToast(c, L"手动控制权夺回！跃迁窗口已打开。", 5.0f);
            c.alertSeconds = 3.0f;
            break;
        case PuzzleMode::EscapeLaunch:
            c.escapeLaunched = true;
            campaignToast(c, L"逃生舱弹射成功！最后的航程交给命运。", 7.0f);
            c.alertSeconds = 3.5f;
            break;
        default: break;
    }
    c.puzzle = PuzzleMode::None;
    c.puzzleStep = c.puzzleLength = 0;
}

inline void campaignKey(CampaignState& c, char key) {
    if (c.puzzle == PuzzleMode::Choice) {
        if (key >= '1' && key <= '3') {
            c.choice = key - '0'; c.choiceMade = true; c.puzzle = PuzzleMode::None;
            if (c.choice == 1) campaignToast(c, L"决定已记录：优先救出方舟船员。文明档案将被放弃。", 6.0f);
            else if (c.choice == 2) campaignToast(c, L"决定已记录：优先保存文明档案。救援舱将失去能源。", 6.0f);
            else campaignToast(c, L"决定已记录：把最后的希望交给舰载 AI。", 6.0f);
            c.alertSeconds = 2.0f;
        }
        return;
    }
    if (c.puzzle == PuzzleMode::None) return;
    if (key != c.puzzleKeys[c.puzzleStep]) {
        ++c.puzzleFaults;
        c.puzzleStep = 0;
        c.puzzleSeconds = std::max(0.0f, c.puzzleSeconds - 3.5f);
        c.hull = std::max(0.0f, c.hull - 1.5f);
        campaignToast(c, L"输入错误！线路过载，重新输入序列。", 2.5f);
        if (c.puzzleSeconds <= 0.0f) {
            c.puzzle = PuzzleMode::None;
            campaignToast(c, L"操作超时。靠近控制台再次按 E 重试。", 4.0f);
        }
        return;
    }
    ++c.puzzleStep;
    if (c.puzzleStep >= c.puzzleLength) campaignPuzzleComplete(c);
}

inline void campaignUpdate(CampaignState& c, float dt) {
    if (c.toastSeconds > 0.0f) c.toastSeconds = std::max(0.0f, c.toastSeconds - dt);
    if (c.alertSeconds > 0.0f) c.alertSeconds = std::max(0.0f, c.alertSeconds - dt);
    if (!c.started || c.paused || c.finished) return;
    c.time = std::min(1200.0f, c.time + dt);
    const int newStage = campaignStage(c.time);
    if (newStage != c.stage) {
        c.stage = newStage;
        c.alertSeconds = 4.5f;
        if (c.stage == 1) campaignToast(c, L"警报：船体遭到碎片撞击！立即修复三处系统。", 7.0f);
        else if (c.stage == 2) campaignToast(c, L"发现殖民方舟！救援窗口只剩最后几分钟。", 7.0f);
        else if (c.stage == 3) campaignToast(c, L"AI 锁死驾驶权限。前往手动控制台夺回飞船！", 7.0f);
        else if (c.stage == 4) campaignToast(c, L"事件视界正在逼近。准备迎接最终穿越。", 7.0f);
    }
    if (c.stage >= 1) {
        if (!c.lifeSupportRepaired) c.oxygen = std::max(0.0f, c.oxygen - dt * 0.085f);
        if (!c.reactorRepaired) c.hull = std::max(0.0f, c.hull - dt * 0.042f);
        if (!c.navigationRepaired) c.stability = std::max(0.0f, c.stability - dt * 0.055f);
    }
    if (c.puzzle != PuzzleMode::None && c.puzzle != PuzzleMode::Choice) {
        c.puzzleSeconds -= dt;
        if (c.puzzleSeconds <= 0.0f) {
            c.puzzle = PuzzleMode::None; c.puzzleStep = c.puzzleLength = 0;
            c.hull = std::max(0.0f, c.hull - 4.0f);
            campaignToast(c, L"倒计时归零，控制台自动断开。按 E 重新尝试。", 4.5f);
        }
    }
    if (c.oxygen <= 0.0f || c.hull <= 0.0f || c.stability <= 0.0f) {
        c.failed = true; c.finished = true; c.ending = 4;
        campaignToast(c, L"任务失败：飞船关键系统已崩溃。按 R 重新开始。", 30.0f);
    } else if (c.time >= 1200.0f) {
        c.finished = true;
        c.ending = (campaignRepairsDone(c) && c.signalDecoded && c.overrideSolved && c.escapeLaunched) ? c.choice : 4;
        if (c.ending == 0) c.ending = 4;
    }
}

inline std::wstring campaignEnding(const CampaignState& c) {
    if (c.failed || c.ending == 4) return L"飞船没有穿过黑洞。AETHER-VII 的最后一束信号，消失在引力透镜之外。";
    if (c.ending == 1) return L"救援舱成功弹射，方舟船员得以生还。你失去了文明档案，却让人类的故事继续。";
    if (c.ending == 2) return L"文明档案被完整送出吸积盘。没有人知道船员的最后命运，但数千年后，人类将从档案中重生。";
    return L"AI 接管了最后一次跃迁。飞船消失了，信号却在另一端重新亮起——其中有所有船员的声音。";
}
