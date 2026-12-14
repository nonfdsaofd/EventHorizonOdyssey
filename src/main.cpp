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
    Vec3 camPos = {0.0f, 1.62f, 0.95f};
    float distRs = 30.0f;
    float simTime = 0.0f;
    float missionTime = 0.0f;
    int storyChoice = 0; // 1: save crew, 2: save data, 3: trust the AI
    bool choiceLocked = false;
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

static void pushHudText(std::vector<HudVert>& v, float x, float y, float scale,
                        const char* text, float r, float g, float b, float a) {
    float adv = 8.0f * scale;
    for (const char* p = text; *p; ++p) {
        int ch = (unsigned char)*p;
        if (ch >= 32 && ch <= 126) {
            int idx = ch - 32;
            float u0 = float((idx % 16) * 8) / 128.0f;
            float v0 = float((idx / 16) * 8) / 64.0f;
            float u1 = u0 + 8.0f / 128.0f;
            float v1 = v0 + 8.0f / 64.0f;
            HudVert q0 = {x, y, u0, v0, r, g, b, a};
            HudVert q1 = {x + adv, y, u1, v0, r, g, b, a};
            HudVert q2 = {x + adv, y + adv, u1, v1, r, g, b, a};
            HudVert q3 = {x, y + adv, u0, v1, r, g, b, a};
            v.push_back(q0); v.push_back(q1); v.push_back(q2);
            v.push_back(q0); v.push_back(q2); v.push_back(q3);
        }
        x += adv;
    }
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
            if (!g_app.mouseLocked) setCursorLock(hwnd, true);
            return 0;
        case WM_KEYDOWN:
            if (wp == VK_F11 && (lp & (1L << 30)) == 0) {
                toggleFullscreen(hwnd);
            } else if (wp == VK_ESCAPE) {
                setCursorLock(hwnd, !g_app.mouseLocked);
            } else if (wp == VK_SPACE) {
                g_app.autoApproach = !g_app.autoApproach;
            } else if (wp == 'H') {
                g_app.showHud = !g_app.showHud;
            } else if (wp == '1' || wp == '2' || wp == '3') {
                if (!g_app.choiceLocked && g_app.missionTime >= 520.0f && g_app.missionTime < 900.0f) {
                    g_app.storyChoice = int(wp - '0');
                    g_app.choiceLocked = true;
                }
            } else if (wp == 'R') {
                g_app.distRs = 30.0f;
                g_app.missionTime = 0.0f;
                g_app.storyChoice = 0;
                g_app.choiceLocked = false;
                g_app.camPos = {0.0f, 1.62f, 0.95f};
                g_app.yaw = 0.0f;
                g_app.pitch = -0.08f;
            }
            return 0;
        case WM_MOUSEWHEEL: {
            short delta = GET_WHEEL_DELTA_WPARAM(wp);
            g_app.distRs = std::clamp(g_app.distRs - float(delta) / 120.0f * 0.8f, 2.3f, 42.0f);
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
    HWND hwnd = CreateWindowExA(0, wc.lpszClassName, "Event Horizon Odyssey v7 - AETHER-VII Bridge",
                                WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
                                wr.right - wr.left, wr.bottom - wr.top,
                                nullptr, nullptr, hInst, nullptr);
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

    unsigned char fontData[128 * 64];
    buildFontAtlas(fontData);
    GLuint fontTex = 0;
    glGenTextures(1, &fontTex);
    glBindTexture(GL_TEXTURE_2D, fontTex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RED, 128, 64, 0, GL_RED, GL_UNSIGNED_BYTE, fontData);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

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
        if (g_app.missionTime < 1200.0f) g_app.missionTime += dt;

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

        Vec3 fwd = { -std::sin(g_app.yaw), 0.0f, -std::cos(g_app.yaw) };
        Vec3 right = { std::cos(g_app.yaw), 0.0f, -std::sin(g_app.yaw) };
        float walkSpeed = (GetAsyncKeyState(VK_SHIFT) & 0x8000) ? 3.2f : 1.8f;
        if (GetAsyncKeyState('W') & 0x8000) g_app.camPos += fwd * (walkSpeed * dt);
        if (GetAsyncKeyState('S') & 0x8000) g_app.camPos -= fwd * (walkSpeed * dt);
        if (GetAsyncKeyState('D') & 0x8000) g_app.camPos += right * (walkSpeed * dt);
        if (GetAsyncKeyState('A') & 0x8000) g_app.camPos -= right * (walkSpeed * dt);
        g_app.camPos.x = std::clamp(g_app.camPos.x, -1.85f, 1.85f);
        g_app.camPos.z = std::clamp(g_app.camPos.z, -1.75f, 3.15f);
        g_app.camPos.y = (g_app.camPos.z < -0.7f) ? 1.70f : 1.62f;

        float approachRate = (GetAsyncKeyState(VK_SHIFT) & 0x8000) ? 1.4f : 0.42f;
        if (GetAsyncKeyState(VK_UP) & 0x8000) g_app.distRs -= 3.0f * dt;
        if (GetAsyncKeyState(VK_DOWN) & 0x8000) g_app.distRs += 3.0f * dt;
        if (g_app.autoApproach) {
            g_app.distRs -= approachRate * dt * (0.35f + 0.65f * (g_app.distRs / 30.0f));
        }
        g_app.distRs = std::clamp(g_app.distRs, 2.35f, 42.0f);

        Vec3 lookDir = normalize({
            -std::sin(g_app.yaw) * std::cos(g_app.pitch),
             std::sin(g_app.pitch),
            -std::cos(g_app.yaw) * std::cos(g_app.pitch)
        });

        float aspect = float(g_app.width) / float(g_app.height);
        Mat4 projSpace = Mat4::perspective(62.0f * 3.14159265f / 180.0f, aspect, 0.2f, 500.0f);
        Mat4 projShip  = Mat4::perspective(62.0f * 3.14159265f / 180.0f, aspect, 0.05f, 40.0f);

        // Keep the exterior camera closer to the accretion-disk plane so the
        // black hole sits higher in the panoramic canopy instead of behind the
        // ship's lower hull, especially during the final approach.
        const float elevY = 0.25f; // Fixed observer height: distant scenery must not slide as the black hole approaches.
        Vec3 camWorld = {g_app.camPos.x, g_app.camPos.y + elevY, g_app.camPos.z};
        Mat4 viewSpace = Mat4::lookAt(camWorld, camWorld + lookDir, {0, 1, 0});
        Mat4 vpSpace = projSpace * viewSpace;
        Mat4 invVPSpace = vpSpace.inverse();

        Mat4 viewShip = Mat4::lookAt(g_app.camPos, g_app.camPos + lookDir, {0, 1, 0});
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

        glClear(GL_DEPTH_BUFFER_BIT);
        glUniformMatrix4fv(glGetUniformLocation(progScene, "uViewProj"), 1, GL_FALSE, vpShip.m);
        glUniform3f(glGetUniformLocation(progScene, "uCamPos"), g_app.camPos.x, g_app.camPos.y, g_app.camPos.z);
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

        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDisable(GL_CULL_FACE);
        glDepthMask(GL_FALSE);
        glUniformMatrix4fv(glGetUniformLocation(progScene, "uModel"), 1, GL_FALSE, id.m);
        glBindVertexArray(gpuGlass.vao);
        glDrawArrays(GL_TRIANGLES, 0, gpuGlass.count);
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);

        if (g_app.showHud) {
            std::vector<HudVert> hv;
            pushHudRect(hv, 16, 16, 700, 56, 0.03f, 0.07f, 0.12f, 0.72f);
            char buf[128];
            const char* status = g_app.autoApproach ? "[APPROACH]" : "[PAUSED]";
            std::snprintf(buf, sizeof(buf), "AETHER-VII | DIST: %.2f Rs %s", g_app.distRs, status);
            pushHudText(hv, 28, 26, 2.0f, buf, 0.35f, 0.90f, 1.0f, 1.0f);
            pushHudText(hv, 28, 48, 1.5f, "WASD:Move  Mouse:Look  Space:Pause  F11:Fullscreen  H:HUD", 0.75f, 0.85f, 0.95f, 0.9f);

            int mm = int(g_app.missionTime) / 60;
            int ss = int(g_app.missionTime) % 60;
            int act = g_app.missionTime < 240.0f ? 1 : g_app.missionTime < 540.0f ? 2 : g_app.missionTime < 840.0f ? 3 : g_app.missionTime < 1080.0f ? 4 : 5;
            const char* actName = act == 1 ? "ACT I - THE SILENT PLANET" : act == 2 ? "ACT II - GHOSTS IN THE HULL" : act == 3 ? "ACT III - THE LAST TRANSMISSION" : act == 4 ? "ACT IV - POINT OF NO RETURN" : "ACT V - BEYOND THE HORIZON";
            const char* storyLine = act == 1 ? "AURELIA IS BREAKING APART. A DISTRESS SIGNAL IS INSIDE THE STATIC." : act == 2 ? "LIFE SUPPORT SABOTAGED. SOMETHING IS ANSWERING FROM THE EMPTY DECK." : act == 3 ? "THE COLONY ARK IS CAUGHT IN THE DISK. CHOOSE WHAT MUST SURVIVE." : act == 4 ? "THE AI HAS LOCKED THE HELM. MANUAL OVERRIDE OR TRUST ITS FINAL CALCULATION." : (g_app.storyChoice == 1 ? "THE CREW SURVIVED. THEIR VOICES FOLLOW YOU INTO THE DARK." : g_app.storyChoice == 2 ? "THE ARCHIVE SURVIVED. A THOUSAND WORLDS MAY LIVE AGAIN." : g_app.storyChoice == 3 ? "THE AI OPENED THE WAY. WAS IT A RESCUE - OR A REWRITE?" : "THE EVENT HORIZON IS HERE. MAKE YOUR FINAL RUN.");
            pushHudRect(hv, 16, 82, 700, 72, 0.015f, 0.035f, 0.075f, 0.78f);
            char missionBuf[96];
            std::snprintf(missionBuf, sizeof(missionBuf), "MISSION %02d:%02d / 20:00   %s", mm, ss, actName);
            pushHudText(hv, 28, 91, 1.6f, missionBuf, 0.35f, 0.92f, 1.0f, 1.0f);
            pushHudText(hv, 28, 113, 1.1f, storyLine, 1.0f, 0.78f, 0.48f, 1.0f);
            if (g_app.missionTime >= 540.0f && g_app.missionTime < 900.0f) pushHudText(hv, 28, 136, 1.25f, g_app.choiceLocked ? "CHOICE LOCKED - YOUR DECISION WILL SHAPE THE EPILOGUE" : "1: SAVE THE CREW   2: SAVE THE ARCHIVE   3: TRUST THE AI", 0.58f, 1.0f, 0.72f, 1.0f);
            else if (g_app.missionTime >= 1200.0f) pushHudText(hv, 28, 136, 1.0f, "MISSION COMPLETE - PRESS R TO REPLAY", 0.55f, 1.0f, 0.68f, 1.0f);
            else if (g_app.missionTime >= 1080.0f) pushHudText(hv, 28, 136, 1.0f, "FINAL MINUTES - APPROACH THE SINGULARITY TO COMPLETE THE VOYAGE", 1.0f, 0.55f, 0.42f, 1.0f);

            glDisable(GL_DEPTH_TEST);
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glUseProgram(progHud);
            glUniform2f(glGetUniformLocation(progHud, "uScreen"), float(g_app.width), float(g_app.height));
            glBindVertexArray(vaoHud);
            glBindBuffer(GL_ARRAY_BUFFER, vboHud);
            glBufferSubData(GL_ARRAY_BUFFER, 0, hv.size() * sizeof(HudVert), hv.data());

            glUniform1i(glGetUniformLocation(progHud, "uUseTex"), 0);
            glDrawArrays(GL_TRIANGLES, 0, 6);

            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, fontTex);
            glUniform1i(glGetUniformLocation(progHud, "uFontTex"), 0);
            glUniform1i(glGetUniformLocation(progHud, "uUseTex"), 1);
            glDrawArrays(GL_TRIANGLES, 6, (GLsizei)hv.size() - 6);
            glDisable(GL_BLEND);
        }

        SwapBuffers(hdc);
    }

    wglMakeCurrent(nullptr, nullptr);
    wglDeleteContext(ctx);
    ReleaseDC(hwnd, hdc);
    return 0;
}
