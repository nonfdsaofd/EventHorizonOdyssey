# Agent 开发说明

## 项目概况

LAST LIGHT（最后的微光）是一款约 20 分钟的第一人称科幻生存冒险。目标平台是 Windows x64，渲染使用 Win32 + OpenGL 3.3 Core。核心是玩家在 AETHER-VII 舰桥中自由移动、与目标控制台交互、完成按键序列、修复飞船并决定殖民方舟的命运。

## 目录

    .github/workflows/build.yml
    src/main.cpp              窗口、输入、渲染和界面布局
    src/gameplay.h            任务状态机、目标、谜题、资源和结局
    src/chinese_hud.h         Windows GDI 中文文字纹理
    src/campaign_assets.h     殖民方舟程序模型
    src/shaders.h             GLSL 330 Core 着色器
    src/cockpit_mesh.h        舰桥和程序几何
    src/gl_loader.h           OpenGL 3.3 函数加载器
    src/math3d.h              向量和矩阵数学
    tests/gameplay_test.cpp   任务逻辑单元测试
    docs/GAME_DESIGN.md       游戏设计说明

## 开发原则

- 可以重构任何文件；不要为了保留旧代码而牺牲游戏体验。
- 不依赖外部运行库；优先使用程序几何和 GLSL 生成场景。
- 玩家必须通过移动和交互完成关键剧情，不能用 HUD 文本冒充玩法。
- 中文 UI 使用 ChineseHud，不要重新引入 ASCII-only 的 8×8 字体。
- 任务逻辑集中在 gameplay.h；渲染代码通过 CampaignState 获取状态。
- 新增剧情分支时，必须为任务状态和结局补充单元测试。
- GLSL 330 Core 不要使用保留关键字；CI 会扫描 shaders.h。
- 不要向 main 直接推送本游戏的功能开发；在 game/last-light-zh-gameplay 上提交，经过检查再决定是否合并。

## 本地 / Colab 编译

    x86_64-w64-mingw32-g++ -O3 -std=c++17 -Isrc \
      -static -static-libgcc -static-libstdc++ \
      -Wall -Wextra -Wno-missing-field-initializers \
      src/main.cpp -o LastLight.exe \
      -lopengl32 -lgdi32 -luser32 -lwinmm -mwindows

任务逻辑测试：

    g++ -std=c++17 -Wall -Wextra -Isrc tests/gameplay_test.cpp -o gameplay_test
    ./gameplay_test
