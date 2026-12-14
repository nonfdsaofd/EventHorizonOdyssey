#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <GL/gl.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <string>
#include <vector>
#include <algorithm>

#include "math3d.h"
#include "gl_loader.h"
#include "shaders.h"
#include "cockpit_mesh.h"
#include "gameplay.h"
#include "chinese_hud.h"
#include "campaign_assets.h"

#ifndef WGL_CONTEXT_MAJOR_VERSION_ARB
#define WGL_CONTEXT_MAJOR_VERSION_ARB 0x2091
#define WGL_CONTEXT_MINOR_VERSION_ARB 0x2092
#define WGL_CONTEXT_PROFILE_MASK_ARB  0x9126
#define WGL_CONTEXT_CORE_PROFILE_BIT_ARB 0x00000001
#endif

typedef HGLRC (WINAPI *PFNWGLCREATECONTEXTATTRIBSARBPROC)(HDC, HGLRC, const int*);
typedef BOOL (WINAPI *PFNWGLSWAPINTERVALEXTPROC)(int);

struct AppState {
    int width = 1280;
    int height = 720;
    bool running = true;
    bool mouseLocked = false;
    bool autoApproach = true;
    bool showHud = true;
    bool fullscreen = false;
    LONG_PTR windowedStyle = 0;
    WINDOWPLACEMENT windowedPlacement = {};
    float yaw = 0.0f;
    float pitch = -0.08f;
    Vec3 camPos = {0.0f, 1.62f, 1.70f};
    float distRs = 30.0f;
    float simTime = 0.0f;
    CampaignState campaign;
    bool interactPressed = false;
    POINT lastMouse = {0, 0};
};

static AppState g_app;

static GLuint compileShader(GLenum type, const char* src, const char* label) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[2048];
        glGetShaderInfoLog(s, sizeof(log), nullptr, log);
        char title[128];
        std::snprintf(title, sizeof(title), "Shader Compile Error (%s)", label);
        MessageBoxA(nullptr, log, title, MB_ICONERROR | MB_OK);
        return 0;
    }
    return s;
}

static GLuint linkProgram(const char* vsSrc, const char* fsSrc, const char* label) {
    GLuint vs = compileShader(GL_VERTEX_SHADER, vsSrc, label);
    GLuint fs = compileShader(GL_FRAGMENT_SHADER, fsSrc, label);
    if (!vs || !fs) return 0;
    GLuint p = glCreateProgram();
    glAttachShader(p, vs);
    glAttachShader(p, fs);
    glLinkProgram(p);
    glDeleteShader(vs);
    glDeleteShader(fs);
    GLint ok = 0;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[2048];
        glGetProgramInfoLog(p, sizeof(log), nullptr, log);
        char title[128];
        std::snprintf(title, sizeof(title), "Program Link Error (%s)", label);
        MessageBoxA(nullptr, log, title, MB_ICONERROR | MB_OK);
        return 0;
    }
    return p;
}

struct MeshGPU {
    GLuint vao = 0, vbo = 0;
    GLsizei count = 0;
};

static MeshGPU uploadMesh(const Mesh& m) {
    MeshGPU g;
    g.count = (GLsizei)m.verts.size();
    glGenVertexArrays(1, &g.vao);
    glGenBuffers(1, &g.vbo);
    glBindVertexArray(g.vao);
    glBindBuffer(GL_ARRAY_BUFFER, g.vbo);
    glBufferData(GL_ARRAY_BUFFER, m.verts.size() * sizeof(Vertex), m.verts.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, pos));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, normal));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, color));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, uv));
    glEnableVertexAttribArray(4);
    glVertexAttribPointer(4, 1, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, matType));
    glBindVertexArray(0);
    return g;
}

struct HudVert {
    float x, y, u, v;
    float r, g, b, a;
};

static void pushHudRect(std::vector<HudVert>& v, float x, float y, float w, float h,
                        float r, float g, float b, float a) {
    HudVert a0 = {x, y, 0, 0, r, g, b, a};
    HudVert a1 = {x + w, y, 0, 0, r, g, b, a};
    HudVert a2 = {x + w, y + h, 0, 0, r, g, b, a};
    HudVert a3 = {x, y + h, 0, 0, r, g, b, a};
    v.push_back(a0); v.push_back(a1); v.push_back(a2);
    v.push_back(a0); v.push_back(a2); v.push_back(a3);
}

static void setCursorLock(HWND hwnd, bool lock) {
    g_app.mouseLocked = lock;
    if (lock) {
        RECT rc;
        GetClientRect(hwnd, &rc);
        POINT center = {(rc.right - rc.left) / 2, (rc.bottom - rc.top) / 2};
        ClientToScreen(hwnd, &center);
        SetCursorPos(center.x, center.y);
        ShowCursor(FALSE);
    } else {
        ShowCursor(TRUE);
    }
}

static void toggleFullscreen(HWND hwnd) {
    if (!g_app.fullscreen) {
        g_app.windowedStyle = GetWindowLongPtrA(hwnd, GWL_STYLE);
        g_app.windowedPlacement.length = sizeof(WINDOWPLACEMENT);
        if (!GetWindowPlacement(hwnd, &g_app.windowedPlacement)) return;

        MONITORINFO monitorInfo = {};
        monitorInfo.cbSize = sizeof(monitorInfo);
        HMONITOR monitor = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
        if (!GetMonitorInfoA(monitor, &monitorInfo)) return;

        SetWindowLongPtrA(hwnd, GWL_STYLE,
                          (g_app.windowedStyle & ~static_cast<LONG_PTR>(WS_OVERLAPPEDWINDOW)) |
                          WS_POPUP | WS_VISIBLE);
        SetWindowPos(hwnd, HWND_TOP,
                     monitorInfo.rcMonitor.left, monitorInfo.rcMonitor.top,
                     monitorInfo.rcMonitor.right - monitorInfo.rcMonitor.left,
                     monitorInfo.rcMonitor.bottom - monitorInfo.rcMonitor.top,
                     SWP_FRAMECHANGED | SWP_NOOWNERZORDER);
        g_app.fullscreen = true;
    } else {
        SetWindowLongPtrA(hwnd, GWL_STYLE, g_app.windowedStyle);
        SetWindowPlacement(hwnd, &g_app.windowedPlacement);
        SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
                     SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        g_app.fullscreen = false;
    }
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CLOSE:
        case WM_DESTROY:
            g_app.running = false;
            PostQuitMessage(0);
            return 0;
        case WM_SIZE:
            g_app.width = std::max(1, (int)LOWORD(lp));
            g_app.height = std::max(1, (int)HIWORD(lp));
            return 0;
        case WM_LBUTTONDOWN:
            if (g_app.campaign.started && !g_app.campaign.paused && !g_app.mouseLocked)
                setCursorLock(hwnd, true);
            return 0;
        case WM_KEYDOWN: {
            const bool firstPress = (lp & (1L << 30)) == 0;
            if (!firstPress) return 0;
            if (wp == VK_F11) {
                toggleFullscreen(hwnd);
            } else if (wp == VK_ESCAPE) {
                if (g_app.mouseLocked) setCursorLock(hwnd, false);
                else if (g_app.campaign.puzzle != PuzzleMode::None) {
                    g_app.campaign.puzzle = PuzzleMode::None;
                    campaignToast(g_app.campaign, L"已退出控制台操作。", 2.5f);
                }
            } else if (wp == VK_RETURN && !g_app.campaign.started) {
                g_app.campaign.started = true;
                g_app.campaign.time = 0.0f;
                g_app.campaign.stage = 0;
                campaignToast(g_app.campaign, L"任务开始。前往左侧通讯台，恢复求救信标。", 6.0f);
            } else if (wp == 'P' && g_app.campaign.started && !g_app.campaign.finished) {
                g_app.campaign.paused = !g_app.campaign.paused;
                campaignToast(g_app.campaign, g_app.campaign.paused ? L"任务已暂停。按 P 继续。" : L"任务继续。", 2.5f);
            } else if (wp == 'E') {
                g_app.interactPressed = true;
            } else if (wp == 'H') {
                g_app.showHud = !g_app.showHud;
            } else if (wp == 'R') {
                campaignReset(g_app.campaign);
                g_app.distRs = 30.0f;
                g_app.camPos = {0.0f, 1.62f, 1.70f};
                g_app.yaw = 0.0f;
                g_app.pitch = -0.08f;
                g_app.autoApproach = true;
                campaignToast(g_app.campaign, L"准备就绪。按 ENTER 开始任务。", 5.0f);
            } else if (g_app.campaign.started && !g_app.campaign.paused) {
                if (wp == 'W' || wp == 'A' || wp == 'S' || wp == 'D')
                    campaignKey(g_app.campaign, (char)wp);
                else if (wp >= '1' && wp <= '3')
                    campaignKey(g_app.campaign, (char)wp);
                else if (wp == VK_SPACE)
                    g_app.autoApproach = !g_app.autoApproach;
            }
            return 0;
        }
        case WM_MOUSEWHEEL: {
            short delta = GET_WHEEL_DELTA_WPARAM(wp);
            g_app.distRs = std::clamp(g_app.distRs - float(delta) / 120.0f * 0.8f, 2.35f, 42.0f);
            return 0;
        }
    }
    return DefWindowProcA(hwnd, msg, wp, lp);
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int nCmdShow) {
    WNDCLASSA wc = {};
    wc.style = CS_OWNDC;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.lpszClassName = "AetherVIIBridgeClass";
    RegisterClassA(&wc);

    RECT wr = {0, 0, g_app.width, g_app.height};
    AdjustWindowRect(&wr, WS_OVERLAPPEDWINDOW, FALSE);
    HWND hwnd = CreateWindowExA(0, wc.lpszClassName, "Last Light | AETHER-VII",
                                WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
                                wr.right - wr.left, wr.bottom - wr.top,
                                nullptr, nullptr, hInst, nullptr);
    SetWindowTextW(hwnd, L"最后的微光 | AETHER-VII 深空生存行动");
    HDC hdc = GetDC(hwnd);

    PIXELFORMATDESCRIPTOR pfd = {};
    pfd.nSize = sizeof(pfd);
    pfd.nVersion = 1;
    pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pfd.iPixelType = PFD_TYPE_RGBA;
    pfd.cColorBits = 32;
    pfd.cDepthBits = 24;
    pfd.cStencilBits = 8;
    int pf = ChoosePixelFormat(hdc, &pfd);
    SetPixelFormat(hdc, pf, &pfd);

    HGLRC tmpCtx = wglCreateContext(hdc);
    wglMakeCurrent(hdc, tmpCtx);
    auto wglCreateContextAttribsARB = (PFNWGLCREATECONTEXTATTRIBSARBPROC)(void*)wglGetProcAddress("wglCreateContextAttribsARB");
    auto wglSwapIntervalEXT = (PFNWGLSWAPINTERVALEXTPROC)(void*)wglGetProcAddress("wglSwapIntervalEXT");
    HGLRC ctx = tmpCtx;
    if (wglCreateContextAttribsARB) {
        int attribs[] = {
            WGL_CONTEXT_MAJOR_VERSION_ARB, 3,
            WGL_CONTEXT_MINOR_VERSION_ARB, 3,
            WGL_CONTEXT_PROFILE_MASK_ARB, WGL_CONTEXT_CORE_PROFILE_BIT_ARB,
            0
        };
        HGLRC coreCtx = wglCreateContextAttribsARB(hdc, nullptr, attribs);
        if (coreCtx) {
            wglMakeCurrent(hdc, coreCtx);
            wglDeleteContext(tmpCtx);
            ctx = coreCtx;
        }
    }
    if (!loadGLFunctions()) {
        MessageBoxA(hwnd, "Failed to load OpenGL 3.3 functions.", "Error", MB_ICONERROR | MB_OK);
        return 1;
    }
    if (wglSwapIntervalEXT) wglSwapIntervalEXT(1);

    ShowWindow(hwnd, nCmdShow);

    GLuint progBH = linkProgram(VS_BLACKHOLE, FS_BLACKHOLE, "BlackHole");
    GLuint progScene = linkProgram(VS_SCENE, FS_SCENE, "Scene");
    GLuint progHud = linkProgram(VS_HUD, FS_HUD, "HUD");
    if (!progBH || !progScene || !progHud) return 1;

    GLuint vaoEmpty = 0;
    glGenVertexArrays(1, &vaoEmpty);

    Mesh mOpaque, mGlass, mHolo, mSphere, mRing;
    buildCockpitMesh(mOpaque, mGlass, mHolo);
    buildUnitSphere(mSphere, 32, 48);
    buildUnitRing(mRing, 64, 1.35f, 2.35f);

    MeshGPU gpuOpaque = uploadMesh(mOpaque);
    MeshGPU gpuGlass  = uploadMesh(mGlass);
    MeshGPU gpuHolo   = uploadMesh(mHolo);
    MeshGPU gpuSphere = uploadMesh(mSphere);
    MeshGPU gpuRing   = uploadMesh(mRing);

    std::vector<Asteroid> asteroids;
    buildAsteroids(asteroids);
    Mesh mArk;
    buildColonyArk(mArk);
    MeshGPU gpuArk = uploadMesh(mArk);

    ChineseHud hud;
    if (!hud.init(g_app.width, g_app.height)) {
        MessageBoxW(hwnd, L"中文界面初始化失败。", L"启动错误", MB_ICONERROR | MB_OK);
        return 1;
    }

    GLuint vaoHud = 0, vboHud = 0;
    glGenVertexArrays(1, &vaoHud);
    glGenBuffers(1, &vboHud);
    glBindVertexArray(vaoHud);
    glBindBuffer(GL_ARRAY_BUFFER, vboHud);
    glBufferData(GL_ARRAY_BUFFER, 65536, nullptr, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(HudVert), (void*)offsetof(HudVert, x));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(HudVert), (void*)offsetof(HudVert, u));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(HudVert), (void*)offsetof(HudVert, r));
    glBindVertexArray(0);

    int lastSoundStage = g_app.campaign.stage;
    LARGE_INTEGER freq, prevT;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&prevT);

    while (g_app.running) {
        MSG msg;
        while (PeekMessageA(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }

        LARGE_INTEGER nowT;
        QueryPerformanceCounter(&nowT);
        float dt = float(double(nowT.QuadPart - prevT.QuadPart) / double(freq.QuadPart));
        prevT = nowT;
        dt = std::clamp(dt, 0.0001f, 0.05f);
        g_app.simTime += dt;
        hud.resize(g_app.width, g_app.height);
        campaignUpdate(g_app.campaign, dt);
        if (g_app.campaign.alertSeconds > 4.0f && lastSoundStage != g_app.campaign.stage) {
            lastSoundStage = g_app.campaign.stage;
            MessageBeep(MB_ICONWARNING);
        }

        if (g_app.interactPressed) {
            g_app.interactPressed = false;
            CampaignState& c = g_app.campaign;
            if (c.started && !c.paused && !c.finished && c.puzzle == PuzzleMode::None) {
                const int target = campaignCurrentTarget(c);
                if (target == 0) {
                    campaignToast(c, L"当前没有需要操作的目标。查看任务目标等待下一阶段。", 3.0f);
                } else {
                    const Vec3 p = campaignTargetPosition(target);
                    const float dx = g_app.camPos.x - p.x, dy = g_app.camPos.y - p.y, dz = g_app.camPos.z - p.z;
                    const float d = std::sqrt(dx*dx + dy*dy + dz*dz);
                    if (d < 1.55f) campaignBeginPuzzle(c, target);
                    else campaignToast(c, std::wstring(L"距离目标过远：前往") + campaignTargetName(target) + L"附近再按 E。", 3.5f);
                }
            }
        }

        if (g_app.mouseLocked && GetForegroundWindow() == hwnd) {
            RECT rc;
            GetClientRect(hwnd, &rc);
            POINT center = {(rc.right - rc.left) / 2, (rc.bottom - rc.top) / 2};
            POINT centerScr = center;
            ClientToScreen(hwnd, &centerScr);
            POINT cur;
            GetCursorPos(&cur);
            g_app.yaw   -= float(cur.x - centerScr.x) * 0.0022f;
            g_app.pitch -= float(cur.y - centerScr.y) * 0.0022f;
            g_app.pitch = std::clamp(g_app.pitch, -1.35f, 1.35f);
            SetCursorPos(centerScr.x, centerScr.y);
        }

        CampaignState& c = g_app.campaign;
        const bool activePlay = c.started && !c.paused && !c.finished;
        if (activePlay && c.puzzle == PuzzleMode::None) {
            Vec3 fwd = { -std::sin(g_app.yaw), 0.0f, -std::cos(g_app.yaw) };
            Vec3 right = { std::cos(g_app.yaw), 0.0f, -std::sin(g_app.yaw) };
            float walkSpeed = (GetAsyncKeyState(VK_SHIFT) & 0x8000) ? 3.0f : 1.75f;
            if (GetAsyncKeyState('W') & 0x8000) g_app.camPos += fwd * (walkSpeed * dt);
            if (GetAsyncKeyState('S') & 0x8000) g_app.camPos -= fwd * (walkSpeed * dt);
            if (GetAsyncKeyState('D') & 0x8000) g_app.camPos += right * (walkSpeed * dt);
            if (GetAsyncKeyState('A') & 0x8000) g_app.camPos -= right * (walkSpeed * dt);
            g_app.camPos.x = std::clamp(g_app.camPos.x, -1.82f, 1.82f);
            g_app.camPos.z = std::clamp(g_app.camPos.z, -1.92f, 2.75f);
            g_app.camPos.y = (g_app.camPos.z < -0.7f) ? 1.70f : 1.62f;
        }

        if (activePlay) {
            const float progress = std::clamp(c.time / 1200.0f, 0.0f, 1.0f);
            const float cinematicDistance = 30.0f - 27.65f * std::pow(progress, 1.32f);
            if (g_app.autoApproach) g_app.distRs = std::min(g_app.distRs, cinematicDistance);
            if (GetAsyncKeyState(VK_SHIFT) & 0x8000) g_app.distRs -= 0.10f * dt;
            if (GetAsyncKeyState(VK_UP) & 0x8000) g_app.distRs -= 1.2f * dt;
            if (GetAsyncKeyState(VK_DOWN) & 0x8000) g_app.distRs += 1.2f * dt;
        }
        g_app.distRs = std::clamp(g_app.distRs, 2.35f, 42.0f);

        const float alertShake = (c.alertSeconds > 0.0f && activePlay)
            ? 0.012f * std::sin(g_app.simTime * 68.0f) * std::min(1.0f, c.alertSeconds) : 0.0f;
        const float gravityInstability = (c.stage >= 3 && !c.overrideSolved && activePlay)
            ? (1.0f - c.stability/100.0f) : 0.0f;
        const float gravityShake = gravityInstability * 0.055f * std::sin(g_app.simTime * 31.0f);
        const float shake = alertShake + gravityShake;

        Vec3 lookDir = normalize({
            -std::sin(g_app.yaw) * std::cos(g_app.pitch) + gravityShake*0.65f,
             std::sin(g_app.pitch) + gravityShake*0.35f,
            -std::cos(g_app.yaw) * std::cos(g_app.pitch)
        });

        float aspect = float(g_app.width) / float(g_app.height);
        Mat4 projSpace = Mat4::perspective(62.0f * 3.14159265f / 180.0f, aspect, 0.2f, 500.0f);
        Mat4 projShip  = Mat4::perspective(62.0f * 3.14159265f / 180.0f, aspect, 0.05f, 40.0f);

        // Keep the exterior camera closer to the accretion-disk plane so the
        // black hole sits higher in the panoramic canopy instead of behind the
        // ship's lower hull, especially during the final approach.
        const float elevY = 0.25f; // Fixed observer height: distant scenery must not slide as the black hole approaches.
        Vec3 camWorld = {g_app.camPos.x + shake, g_app.camPos.y + elevY + shake*0.35f, g_app.camPos.z};
        Mat4 viewSpace = Mat4::lookAt(camWorld, camWorld + lookDir, {0, 1, 0});
        Mat4 vpSpace = projSpace * viewSpace;
        Mat4 invVPSpace = vpSpace.inverse();

        Vec3 shipCam = {g_app.camPos.x + shake*0.8f, g_app.camPos.y + shake*0.35f, g_app.camPos.z};
        Mat4 viewShip = Mat4::lookAt(shipCam, shipCam + lookDir, {0, 1, 0});
        Mat4 vpShip = projShip * viewShip;

        glViewport(0, 0, g_app.width, g_app.height);
        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glEnable(GL_DEPTH_TEST);
        glDepthMask(GL_TRUE);
        glDepthFunc(GL_LEQUAL); // allow sky pixels (depth 1) to write their color
        glDisable(GL_BLEND);
        glUseProgram(progBH);
        glUniform2f(glGetUniformLocation(progBH, "uResolution"), float(g_app.width), float(g_app.height));
        glUniform1f(glGetUniformLocation(progBH, "uTime"), g_app.simTime);
        glUniform1f(glGetUniformLocation(progBH, "uDist"), g_app.distRs);
        glUniformMatrix4fv(glGetUniformLocation(progBH, "uInvViewProj"), 1, GL_FALSE, invVPSpace.m);
        glUniformMatrix4fv(glGetUniformLocation(progBH, "uViewProj"), 1, GL_FALSE, vpSpace.m);
        glUniform3f(glGetUniformLocation(progBH, "uCamWorldPos"), camWorld.x, camWorld.y, camWorld.z);
        glBindVertexArray(vaoEmpty);
        glDrawArrays(GL_TRIANGLES, 0, 3);

        glDepthFunc(GL_LESS);
        glEnable(GL_DEPTH_TEST);
        glEnable(GL_CULL_FACE);
        glCullFace(GL_BACK);
        glUseProgram(progScene);
        glUniformMatrix4fv(glGetUniformLocation(progScene, "uViewProj"), 1, GL_FALSE, vpSpace.m);
        glUniform3f(glGetUniformLocation(progScene, "uCamPos"), camWorld.x, camWorld.y, camWorld.z);
        glUniform1f(glGetUniformLocation(progScene, "uTime"), g_app.simTime);
        glUniform1f(glGetUniformLocation(progScene, "uDist"), g_app.distRs);

        auto drawPlanet = [&](const Vec3& center, float radius, float rotY, float tiltZ,
                              int matId, const Vec3& col, bool hasAtmo, const Vec3& atmoCol) {
            Mat4 m = Mat4::translation(center) * Mat4::rotateZ(tiltZ) * Mat4::rotateY(rotY) * Mat4::scale({radius, radius, radius});
            glUniformMatrix4fv(glGetUniformLocation(progScene, "uModel"), 1, GL_FALSE, m.m);
            glUniform1f(glGetUniformLocation(progScene, "uMatOverride"), float(matId));
            glUniform3f(glGetUniformLocation(progScene, "uPlanetColor"), col.x, col.y, col.z);
            glUniform3f(glGetUniformLocation(progScene, "uPlanetCenter"), center.x, center.y, center.z);
            glUniform1f(glGetUniformLocation(progScene, "uPlanetRadius"), radius);
            glBindVertexArray(gpuSphere.vao);
            glDrawArrays(GL_TRIANGLES, 0, gpuSphere.count);

            if (hasAtmo) {
                glEnable(GL_BLEND);
                glBlendFunc(GL_SRC_ALPHA, GL_ONE);
                glDepthMask(GL_FALSE);
                Mat4 ma = Mat4::translation(center) * Mat4::scale({radius * 1.055f, radius * 1.055f, radius * 1.055f});
                glUniformMatrix4fv(glGetUniformLocation(progScene, "uModel"), 1, GL_FALSE, ma.m);
                glUniform1f(glGetUniformLocation(progScene, "uMatOverride"), 15.0f);
                glUniform3f(glGetUniformLocation(progScene, "uPlanetColor"), atmoCol.x, atmoCol.y, atmoCol.z);
                glDrawArrays(GL_TRIANGLES, 0, gpuSphere.count);
                glDepthMask(GL_TRUE);
                glDisable(GL_BLEND);
            }
        };

        // The black hole moves toward the ship as distRs decreases. Translate
        // the whole local star system by the same amount so every planet keeps
        // its authored position relative to the black hole, not to the cockpit.
        // Positions below were authored around the initial black-hole distance (30 Rs).
        const Vec3 sceneDrift = {0.0f, 0.0f, 30.0f - g_app.distRs};

        Vec3 aureliaPos = Vec3{-52.0f, 16.0f, -68.0f} + sceneDrift;
        drawPlanet(aureliaPos, 11.5f, g_app.simTime * 0.04f, 0.34f, 9, {1,1,1}, true, {0.95f, 0.72f, 0.42f});
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDisable(GL_CULL_FACE);
        glDepthMask(GL_FALSE);
        {
            Mat4 mr = Mat4::translation(aureliaPos) * Mat4::rotateZ(0.34f) * Mat4::rotateX(0.28f) * Mat4::scale({11.5f, 11.5f, 11.5f});
            glUniformMatrix4fv(glGetUniformLocation(progScene, "uModel"), 1, GL_FALSE, mr.m);
            glUniform1f(glGetUniformLocation(progScene, "uMatOverride"), 10.0f);
            glUniform3f(glGetUniformLocation(progScene, "uPlanetCenter"), aureliaPos.x, aureliaPos.y, aureliaPos.z);
            glUniform1f(glGetUniformLocation(progScene, "uPlanetRadius"), 11.5f);
            glBindVertexArray(gpuRing.vao);
            glDrawArrays(GL_TRIANGLES, 0, gpuRing.count);
        }
        glDepthMask(GL_TRUE);
        glEnable(GL_CULL_FACE);
        glDisable(GL_BLEND);

        // Aurelia begins shedding luminous debris after the first distress event.
        if (c.time > 155.0f) {
            glUniform1f(glGetUniformLocation(progScene, "uMatOverride"), 8.0f);
            glBindVertexArray(gpuSphere.vao);
            for (int i = 0; i < 18; ++i) {
                const float a = float(i) * 0.34906585f + g_app.simTime * (0.12f + 0.008f*float(i));
                const float r = 12.5f + 1.6f * std::sin(float(i)*2.1f + g_app.simTime*0.7f);
                Vec3 dp = aureliaPos + Vec3{std::cos(a)*r, std::sin(a*1.7f)*2.7f, std::sin(a)*r*0.66f};
                Mat4 dm = Mat4::translation(dp) * Mat4::rotateY(a) * Mat4::scale({0.20f+0.05f*float(i%3),0.16f,0.24f});
                glUniformMatrix4fv(glGetUniformLocation(progScene, "uModel"), 1, GL_FALSE, dm.m);
                glDrawArrays(GL_TRIANGLES, 0, gpuSphere.count);
            }
        }

        Vec3 thalassaPos = Vec3{46.0f, -6.0f, -52.0f} + sceneDrift;
        drawPlanet(thalassaPos, 6.2f, g_app.simTime * 0.07f, 0.18f, 11, {1,1,1}, true, {0.28f, 0.68f, 1.0f});
        float moonAng = g_app.simTime * 0.25f;
        Vec3 moonPos = thalassaPos + Vec3{std::cos(moonAng) * 12.5f, std::sin(moonAng) * 2.2f, std::sin(moonAng) * 12.5f};
        drawPlanet(moonPos, 1.55f, g_app.simTime * 0.12f, 0.05f, 12, {1,1,1}, false, {0,0,0});

        // Pyros shares the same black-hole-centered coordinate frame.
        const Vec3 pyrosPos = Vec3{24.0f, -11.0f, -38.5f} + sceneDrift;
        drawPlanet(pyrosPos, 3.8f, g_app.simTime * 0.09f, 0.12f, 13, {1,1,1}, true, {1.0f, 0.35f, 0.10f});

        Vec3 boreasPos = Vec3{-78.0f, 34.0f, -110.0f} + sceneDrift;
        drawPlanet(boreasPos, 9.2f, g_app.simTime * 0.035f, -0.25f, 14, {0.42f, 0.78f, 0.96f}, true, {0.45f, 0.85f, 1.0f});

        Vec3 kaelenPos = Vec3{65.0f, 22.0f, -88.0f} + sceneDrift;
        drawPlanet(kaelenPos, 3.2f, g_app.simTime * 0.06f, 0.10f, 14, {0.72f, 0.60f, 0.54f}, false, {0,0,0});

        glUniform1f(glGetUniformLocation(progScene, "uMatOverride"), 8.0f);
        glBindVertexArray(gpuSphere.vao);
        for (const auto& ast : asteroids) {
            Mat4 ma = Mat4::translation(ast.pos + sceneDrift) * Mat4::rotateY(ast.angle + g_app.simTime * ast.speed) * Mat4::scale(ast.scale);
            glUniformMatrix4fv(glGetUniformLocation(progScene, "uModel"), 1, GL_FALSE, ma.m);
            glDrawArrays(GL_TRIANGLES, 0, gpuSphere.count);
        }

        // The player's escape capsule becomes a visible object after the final launch sequence.
        if (c.escapeLaunched) {
            const float flight = std::max(0.0f, c.time - 1080.0f);
            Vec3 podPos = {0.0f, 2.8f + 0.35f*std::sin(g_app.simTime*2.5f), -10.0f + flight*0.035f};
            glUniform1f(glGetUniformLocation(progScene, "uMatOverride"), 2.0f);
            if (c.choice==1) glUniform3f(glGetUniformLocation(progScene, "uPlanetColor"), 1.0f,0.40f,0.10f);
            else if (c.choice==2) glUniform3f(glGetUniformLocation(progScene, "uPlanetColor"), 0.12f,0.62f,1.0f);
            else glUniform3f(glGetUniformLocation(progScene, "uPlanetColor"), 0.18f,1.0f,0.72f);
            Mat4 podModel = Mat4::translation(podPos) * Mat4::rotateY(g_app.simTime*0.25f) * Mat4::scale({0.28f,0.22f,0.55f});
            glUniformMatrix4fv(glGetUniformLocation(progScene, "uModel"), 1, GL_FALSE, podModel.m);
            glBindVertexArray(gpuSphere.vao); glDrawArrays(GL_TRIANGLES, 0, gpuSphere.count);
        }

        // The colony ark enters the visible scene during Act III.
        if (c.time > 500.0f) {
            Vec3 arkPos = Vec3{15.0f, -1.8f, -38.0f} + sceneDrift;
            Mat4 arkModel = Mat4::translation(arkPos) * Mat4::rotateY(0.22f + 0.02f*std::sin(g_app.simTime)) * Mat4::scale({1.65f,1.65f,1.65f});
            glUniform1f(glGetUniformLocation(progScene, "uMatOverride"), -1.0f);
            glUniformMatrix4fv(glGetUniformLocation(progScene, "uModel"), 1, GL_FALSE, arkModel.m);
            glBindVertexArray(gpuArk.vao);
            glDrawArrays(GL_TRIANGLES, 0, gpuArk.count);

            // The chosen objective changes what visibly launches from the ark.
            if (c.choiceMade) {
                glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE); glDepthMask(GL_FALSE);
                glUniform1f(glGetUniformLocation(progScene, "uMatOverride"), 2.0f);
                if (c.choice == 1) {
                    glUniform3f(glGetUniformLocation(progScene, "uPlanetColor"), 1.0f, 0.46f, 0.16f);
                    for (int pod=0; pod<3; ++pod) {
                        Vec3 pp = arkPos + Vec3{(float(pod)-1.0f)*1.35f, 0.15f+0.4f*std::sin(g_app.simTime*2.0f+pod), 3.8f+g_app.simTime*0.32f};
                        Mat4 pm = Mat4::translation(pp) * Mat4::scale({0.22f,0.22f,0.42f});
                        glUniformMatrix4fv(glGetUniformLocation(progScene, "uModel"), 1, GL_FALSE, pm.m);
                        glBindVertexArray(gpuSphere.vao); glDrawArrays(GL_TRIANGLES, 0, gpuSphere.count);
                    }
                } else {
                    glUniform3f(glGetUniformLocation(progScene, "uPlanetColor"),
                                c.choice == 2 ? 0.18f : 0.25f,
                                c.choice == 2 ? 0.76f : 0.95f,
                                c.choice == 2 ? 1.0f : 0.58f);
                    Vec3 pp = arkPos + Vec3{0.0f,1.3f,2.7f+0.25f*std::sin(g_app.simTime*2.0f)};
                    Mat4 pm = Mat4::translation(pp) * Mat4::scale({0.62f,0.62f,0.62f});
                    glUniformMatrix4fv(glGetUniformLocation(progScene, "uModel"), 1, GL_FALSE, pm.m);
                    glBindVertexArray(gpuSphere.vao); glDrawArrays(GL_TRIANGLES, 0, gpuSphere.count);
                }
                glDepthMask(GL_TRUE); glDisable(GL_BLEND);
            }
        }

        glClear(GL_DEPTH_BUFFER_BIT);
        glUniformMatrix4fv(glGetUniformLocation(progScene, "uViewProj"), 1, GL_FALSE, vpShip.m);
        glUniform3f(glGetUniformLocation(progScene, "uCamPos"), shipCam.x, shipCam.y, shipCam.z);
        glUniform1f(glGetUniformLocation(progScene, "uMatOverride"), -1.0f);

        Mat4 id = Mat4::identity();
        glUniformMatrix4fv(glGetUniformLocation(progScene, "uModel"), 1, GL_FALSE, id.m);
        glBindVertexArray(gpuOpaque.vao);
        glDrawArrays(GL_TRIANGLES, 0, gpuOpaque.count);

        Mat4 mh = Mat4::translation({0.0f, 1.02f + 0.03f * std::sin(g_app.simTime * 2.0f), 0.45f})
                * Mat4::rotateZ(0.28f) * Mat4::rotateY(g_app.simTime * 0.65f);
        glUniformMatrix4fv(glGetUniformLocation(progScene, "uModel"), 1, GL_FALSE, mh.m);
        glBindVertexArray(gpuHolo.vao);
        glDrawArrays(GL_TRIANGLES, 0, gpuHolo.count);

        // Floating guidance beacon points to the next walk-up interaction.
        const int targetId = campaignCurrentTarget(c);
        if (targetId > 0 && c.puzzle == PuzzleMode::None) {
            Vec3 beacon = campaignTargetPosition(targetId) + Vec3{0.0f,0.58f+0.08f*std::sin(g_app.simTime*3.2f),0.0f};
            glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE); glDepthMask(GL_FALSE);
            glUniform1f(glGetUniformLocation(progScene, "uMatOverride"), 2.0f);
            glUniform3f(glGetUniformLocation(progScene, "uPlanetColor"), 0.20f, 0.90f, 1.0f);
            Mat4 bm = Mat4::translation(beacon) * Mat4::rotateY(g_app.simTime*1.2f) * Mat4::scale({0.12f,0.12f,0.12f});
            glUniformMatrix4fv(glGetUniformLocation(progScene, "uModel"), 1, GL_FALSE, bm.m);
            glBindVertexArray(gpuSphere.vao); glDrawArrays(GL_TRIANGLES, 0, gpuSphere.count);
            Mat4 br = Mat4::translation(beacon + Vec3{0,-0.40f,0}) * Mat4::scale({0.28f,0.28f,0.28f});
            glUniformMatrix4fv(glGetUniformLocation(progScene, "uModel"), 1, GL_FALSE, br.m);
            glBindVertexArray(gpuRing.vao); glDrawArrays(GL_TRIANGLES, 0, gpuRing.count);
            glDepthMask(GL_TRUE); glDisable(GL_BLEND);
        }

        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDisable(GL_CULL_FACE);
        glDepthMask(GL_FALSE);
        glUniformMatrix4fv(glGetUniformLocation(progScene, "uModel"), 1, GL_FALSE, id.m);
        glBindVertexArray(gpuGlass.vao);
        glDrawArrays(GL_TRIANGLES, 0, gpuGlass.count);
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);

        if (g_app.showHud || !c.started || c.finished || c.paused) {
            std::vector<HudVert> hv;
            hud.begin();
            const float sx = float(g_app.width) / 1280.0f;
            const float sy = float(g_app.height) / 720.0f;
            auto X = [&](float v) { return v*sx; };
            auto Y = [&](float v) { return v*sy; };
            auto T = [&](int x, int y, int size, COLORREF col, const std::wstring& str, bool bold=false, int width=0) {
                hud.text((int)X((float)x), (int)Y((float)y), std::max(12,(int)(size*std::min(sx,sy))), col, str, bold, width ? (int)X((float)width) : 0);
            };
            const COLORREF white = RGB(232,244,255);
            const COLORREF cyan = RGB(75,220,255);
            const COLORREF amber = RGB(255,190,90);
            const COLORREF red = RGB(255,96,85);
            const COLORREF green = RGB(100,245,180);

            if (!c.started) {
                pushHudRect(hv, X(56), Y(64), X(1168), Y(592), 0.015f,0.035f,0.075f,0.90f);
                pushHudRect(hv, X(56), Y(64), X(1168), Y(4), 0.12f,0.78f,1.0f,0.9f);
                T(112,145,60,white,L"最后的微光",true);
                T(116,222,26,cyan,L"LAST LIGHT  /  事件视界生存行动");
                T(116,292,25,amber,L"一艘飞船。一个黑洞。人类最后一次选择。",true);
                T(116,356,20,white,L"你是深空巡航舰 AETHER-VII 的代理舰长。求救信号来自一艘失联的殖民方舟。");
                T(116,392,20,white,L"生命维持正在崩溃，舰载 AI 隐瞒了部分航行记录。距离事件视界还有 20 分钟。");
                T(116,460,22,cyan,L"任务目标：解码信标 · 修复飞船 · 决定谁能活着离开");
                T(116,520,18,white,L"WASD 移动   左键锁定鼠标 / ESC 解锁   E 交互   Shift 快跑   P 暂停   F11 全屏");
                T(116,560,18,white,L"靠近闪烁的蓝色目标标记，按 E 启动控制台操作；按提示输入 W/A/S/D。");
                T(116,615,25,green,L"按 ENTER 开始任务",true);
            } else {
                pushHudRect(hv, X(14), Y(12), X(790), Y(88), 0.015f,0.035f,0.075f,0.82f);
                pushHudRect(hv, X(14), Y(12), X(5), Y(88), c.alertSeconds>0 ? 0.95f:0.12f, c.alertSeconds>0 ? 0.12f:0.75f, c.alertSeconds>0 ? 0.08f:1.0f, 0.95f);
                const int mm = int(c.time)/60, ss = int(c.time)%60;
                wchar_t timeLine[128];
                const wchar_t* acts[] = {L"第一幕 · 沉默的星球",L"第二幕 · 船体幽灵",L"第三幕 · 最后的通讯",L"第四幕 · 不可逆点",L"第五幕 · 事件视界"};
                swprintf(timeLine,128,L"任务时间  %02d:%02d / 20:00    %ls",mm,ss,acts[c.stage]);
                T(34,24,24,cyan,L"AETHER-VII  /  深空巡航舰",true);
                T(34,58,19,white,timeLine);
                wchar_t distanceLine[80];
                swprintf(distanceLine,80,L"黑洞距离  %.2f Rs",g_app.distRs);
                T(625,58,18,amber,distanceLine);

                pushHudRect(hv, X(826), Y(12), X(440), Y(88), 0.015f,0.035f,0.075f,0.82f);
                T(846,22,17,white,L"生命维持");
                T(846,51,17,white,L"船体完整");
                T(846,80,17,white,L"导航稳定");
                const float ox = c.oxygen/100.0f, hu=c.hull/100.0f, st=c.stability/100.0f;
                pushHudRect(hv,X(955),Y(26),X(260),Y(10),0.16f,0.19f,0.23f,0.95f);
                pushHudRect(hv,X(955),Y(55),X(260),Y(10),0.16f,0.19f,0.23f,0.95f);
                pushHudRect(hv,X(955),Y(84),X(260),Y(10),0.16f,0.19f,0.23f,0.95f);
                pushHudRect(hv,X(955),Y(26),X(260*ox),Y(10),ox<0.3f?0.85f:0.12f,ox<0.3f?0.18f:0.75f,0.30f,0.95f);
                pushHudRect(hv,X(955),Y(55),X(260*hu),Y(10),hu<0.3f?0.85f:0.95f,0.27f,0.18f,0.95f);
                pushHudRect(hv,X(955),Y(84),X(260*st),Y(10),0.12f,0.65f,1.0f,0.95f);

                pushHudRect(hv,X(14),Y(114),X(390),Y(150),0.015f,0.035f,0.075f,0.78f);
                T(34,126,21,amber,L"当前任务",true);
                std::wstring objective;
                const int target = campaignCurrentTarget(c);
                if (c.finished) objective = L"任务结束";
                else if (target==1) objective = L"前往左侧通讯台，解码殖民方舟的求救信标。";
                else if (target==2) objective = L"生命维持失效：前往左舷控制台重启氧循环。";
                else if (target==3) objective = L"反应堆过载：前往右舷控制台重新分配功率。";
                else if (target==4) objective = L"姿态失控：前往后方导航台校准稳定器。";
                else if (target==7) objective = L"最后一道防线：前往舰尾解锁紧急逃生舱。";
                else if (target==8) objective = L"最后两分钟：前往舰尾，输入弹射程序逃离事件视界。";
                else if (target==5) objective = L"前往中央决策台，选择最后的救援方案。";
                else if (target==6) objective = L"AI 已锁死驾驶权限：夺回手动控制权。";
                else if (c.stage==4) objective = L"稳住飞船，迎接最终穿越。";
                else objective = L"等待下一阶段指令；检查驾驶舱外的异常。";
                T(34,163,19,white,objective,false,345);
                const wchar_t* radio = c.stage==0 ? L"通讯官：信号里不止一艘船的心跳……" : c.stage==1 ? L"AI：生命维持异常。请忽略舱内的敲击声。" : c.stage==2 ? L"方舟船长：我们只剩最后一点推进剂！" : c.stage==3 ? L"AI：关闭驾驶权限，是为了让你活下去。" : L"未知信号：越过视界后，不要回头。";
                T(34,207,16,amber,radio,false,345);
                T(34,238,15,cyan,L"蓝色浮标 = 当前交互目标");

                pushHudRect(hv,X(14),Y(278),X(390),Y(196),0.015f,0.035f,0.075f,0.72f);
                T(34,290,19,cyan,L"任务记录");
                T(34,324,17,c.signalDecoded?green:amber,c.signalDecoded?L"✓ 求救信标已解码":L"○ 解码求救信标");
                T(34,353,17,c.lifeSupportRepaired?green:amber,c.lifeSupportRepaired?L"✓ 生命维持已恢复":L"○ 恢复生命维持");
                T(34,382,17,c.reactorRepaired?green:amber,c.reactorRepaired?L"✓ 反应堆已稳定":L"○ 稳定反应堆");
                T(34,411,17,c.navigationRepaired?green:amber,c.navigationRepaired?L"✓ 导航系统已校准":L"○ 校准导航系统");
                T(34,440,17,c.escapePodArmed?green:amber,c.escapePodArmed?L"✓ 紧急逃生舱已解锁":L"○ 解锁紧急逃生舱");
                if (c.escapeLaunched) T(34,469,17,green,L"✓ 最终逃生舱已弹射");

                pushHudRect(hv,X(14),Y(654),X(700),Y(48),0.015f,0.035f,0.075f,0.74f);
                T(30,666,16,white,L"WASD 移动  ·  鼠标环视  ·  E 交互  ·  Shift 快跑  ·  P 暂停  ·  R 重来");

                if (target>0 && c.puzzle==PuzzleMode::None) {
                    const Vec3 p=campaignTargetPosition(target);
                    const float dx=g_app.camPos.x-p.x, dz=g_app.camPos.z-p.z;
                    const bool close=(dx*dx+dz*dz)<2.1f;
                    pushHudRect(hv,X(430),Y(608),X(420),Y(42),0.02f,0.10f,0.15f,0.82f);
                    T(456,618,19,close?green:cyan,close?L"按 E 与目标交互":L"寻找蓝色目标标记");
                }

                if (c.puzzle != PuzzleMode::None) {
                    pushHudRect(hv,X(425),Y(220),X(735),Y(300),0.015f,0.04f,0.09f,0.92f);
                    pushHudRect(hv,X(425),Y(220),X(735),Y(4),0.1f,0.75f,1.0f,0.95f);
                    if (c.puzzle==PuzzleMode::Choice) {
                        T(466,251,30,amber,L"最后的通讯：你只能救下一样东西",true);
                        T(470,322,22,white,L"1  救出方舟船员       人类幸存，但文明档案将丢失");
                        T(470,374,22,white,L"2  保存文明档案       留下知识火种，但放弃船员");
                        T(470,426,22,white,L"3  相信舰载 AI         让 AI 决定人类的未来");
                        T(470,482,19,cyan,L"按数字键 1 / 2 / 3 作出不可撤销的选择");
                    } else {
                        const wchar_t* puzzleTitle = c.puzzle==PuzzleMode::Signal?L"信标解码":c.puzzle==PuzzleMode::LifeSupport?L"生命维持重启":c.puzzle==PuzzleMode::Reactor?L"反应堆功率重分配":c.puzzle==PuzzleMode::Navigation?L"导航稳定器校准":c.puzzle==PuzzleMode::Escape?L"紧急逃生舱解锁":c.puzzle==PuzzleMode::EscapeLaunch?L"最后弹射程序":c.puzzle==PuzzleMode::Override?L"手动控制权夺回":L"操作控制台";
                        T(466,251,30,amber,puzzleTitle,true);
                        std::wstring pattern=L"操作序列：";
                        for(int i=0;i<c.puzzleLength;++i){ if(i)pattern+=L"  →  "; pattern+=(wchar_t)c.puzzleKeys[i]; }
                        T(470,330,27,cyan,pattern,true);
                        wchar_t prog[80]; swprintf(prog,80,L"已完成 %d / %d 步    剩余时间 %.1f 秒",c.puzzleStep,c.puzzleLength,c.puzzleSeconds);
                        T(470,390,21,white,prog);
                        T(470,447,19,white,L"按键顺序必须准确。输入错误会造成额外船体损伤。");
                    }
                }

                if (c.toastSeconds>0.0f && !c.toast.empty()) {
                    pushHudRect(hv,X(430),Y(548),X(770),Y(54),0.10f,0.045f,0.015f,0.86f);
                    T(454,560,19,amber,c.toast,false,720);
                }
                if (c.alertSeconds>0.0f) {
                    pushHudRect(hv,X(0),Y(0),X(1280),Y(7),0.85f,0.08f,0.05f,0.70f);
                    pushHudRect(hv,X(0),Y(713),X(1280),Y(7),0.85f,0.08f,0.05f,0.70f);
                }
                if (c.paused) {
                    pushHudRect(hv,X(0),Y(0),X(1280),Y(720),0.005f,0.008f,0.02f,0.78f);
                    T(510,290,48,white,L"任务已暂停",true);
                    T(492,370,22,cyan,L"按 P 继续 · 按 R 重新开始");
                }
                if (c.finished) {
                    pushHudRect(hv,X(0),Y(0),X(1280),Y(720),0.005f,0.008f,0.02f,0.86f);
                    T(470,152,52,c.failed?red:cyan,c.failed?L"任务失败":L"任务完成",true);
                    T(315,280,24,white,campaignEnding(c),false,650);
                    if (c.ending==1) T(470,400,21,amber,L"结局：幸存者之光");
                    else if (c.ending==2) T(470,400,21,cyan,L"结局：文明火种");
                    else if (c.ending==3) T(470,400,21,green,L"结局：彼岸回声");
                    else T(470,400,21,red,L"结局：黑暗吞噬");
                    T(480,520,24,white,L"按 R 重新开始这段旅程",true);
                }
            }

            hud.upload();
            glDisable(GL_DEPTH_TEST);
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glUseProgram(progHud);
            glUniform2f(glGetUniformLocation(progHud, "uScreen"), float(g_app.width), float(g_app.height));
            glBindVertexArray(vaoHud);
            glBindBuffer(GL_ARRAY_BUFFER, vboHud);

            if (!hv.empty()) {
                glBufferSubData(GL_ARRAY_BUFFER, 0, hv.size() * sizeof(HudVert), hv.data());
                glUniform1i(glGetUniformLocation(progHud, "uUseTex"), 0);
                glDrawArrays(GL_TRIANGLES, 0, (GLsizei)hv.size());
            }

            HudVert q[6] = {
                {0,0,0,0,1,1,1,1},
                {(float)g_app.width,0,1,0,1,1,1,1},
                {(float)g_app.width,(float)g_app.height,1,1,1,1,1,1},
                {0,0,0,0,1,1,1,1},
                {(float)g_app.width,(float)g_app.height,1,1,1,1,1,1},
                {0,(float)g_app.height,0,1,1,1,1,1}
            };
            glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(q), q);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, hud.texture());
            glUniform1i(glGetUniformLocation(progHud, "uFontTex"), 0);
            glUniform1i(glGetUniformLocation(progHud, "uUseTex"), 1);
            glDrawArrays(GL_TRIANGLES, 0, 6);
            glDisable(GL_BLEND);
        }SwapBuffers(hdc);
    }

    hud.release();
    wglMakeCurrent(nullptr, nullptr);
    wglDeleteContext(ctx);
    ReleaseDC(hwnd, hdc);
    return 0;
}
