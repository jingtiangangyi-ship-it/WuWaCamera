# WuWaCamera 1.1 · source revision 1.0.3.84

[中文首页](README.md) · [English overview](README.en.md)

| Distribution | Internal build | SHA-256 of WuWaCamera.addon64 |
|---|---|---|
| This source baseline · tag `v1.1-r84` | `1.0.3.84-interaction-universal` | `e9e40b963ae2de468e3e60f3334e2173ab34fb6185e9b96c4fe894a770f9a4f4` |
| Previous GameBanana 1.1 · historical only | `1.0.3.19-fp-sensory-v5-clean-universal` | `4d6c837b001f351f7b4e5748eb1fae02e45fc925c1c6cef4bed9b4d99cc89322` |

新版源码包含自适应转身、广角畸变校正、世界标点对齐和 InteractionViewV3。仅以 3.8 官服反馈为基础。表中记录原构建指纹，公开重编的文件会不同。旧版 1.1 与 GitHub 旧下载不属于本标签。

## Build on Windows x64

Install Visual Studio 2022 with Desktop development with C++, MSVC v143, Windows SDK, CMake 3.24+ and Git. Use Windows PowerShell 5.1 with CMake on PATH and the .NET Framework 4.x compiler installed. From the repository root run

```powershell
cmake -S . -B build-deps -G "Visual Studio 17 2022" -A x64
cmake --build build-deps --config Release --parallel 6
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\Build.ps1
```

The first build needs network access. Output is `build-camera/out/WuWaCamera.addon64`. For another build pass a fresh `-OutputDirectory`. Compilation never launches the game.

The public build uses upstream SafetyHook 0.5.4 in place of the historical local variant, Zydis 4.0.0 with Zycore, and Lua 5.4.4. CMake pins the inputs. Build.ps1 downloads and verifies Microsoft DXC, recompiles the three managed helpers and updates their cache hashes in a temporary source copy. The topology files are generated head visibility masks and hair classification tables (WWTOP002 and WWDEV005). The readers live in [HeadTopologyRuntime.hpp](source/reshade-addon/HeadTopologyRuntime.hpp) and [DeveloperTopology.hpp](source/reshade-addon/DeveloperTopology.hpp). The public entry point uses the current process path and omits the historical local test path.

Start at [AddonMain.cpp](source/reshade-addon/AddonMain.cpp), [camera pipeline](source/project/dev/desktop/native-inspection/inprocess/ShoulderPipeline.hpp) and [managed tools](source/tools). This tag contains the normal Universal build. Developer-only and diagnostic configurations are outside this snapshot.

## Licensing

WuWaCamera source and integration changes are distributed under [GPL-3.0-only](LICENSE). The transparency implementation includes WuwaTFR v1.1.0 under GPL-3.0-only. See [component origins](source/THIRD-PARTY.md), [WuwaTFR notices](source/vendor/wuwatfr/NOTICE), [dependency notices](source/dependencies/notices), [Dear ImGui](source/overlay-sdk/LICENSE.txt) and the licenses in [vendor](source/vendor). UEVR is a historical research reference only. The code license does not grant rights to game content, artwork or third-party trademarks. Development and build preparation used AI assistance.

This source release does not establish game 4.0 support, anti-cheat compatibility or account safety.
