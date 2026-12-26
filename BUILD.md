# WuWaCamera 1.3.2 · Wuthering Waves 4.0

[中文首页](README.md) · [English overview](README.en.md)

| Distribution | Internal build | SHA-256 of WuWaCamera.addon64 |
|---|---|---|
| Universal 1.3.2 | `1.3.2-4.0-universal` | `0d2edaeba02488c67578ef1069c1507dd2bffd435e684cf7e52f4f2372ac14d4` |
| Universal 1.3 | `1.3-4.0-universal` | `b3d457b553962253da224b3d8cf98ce601ca54ce78193f21b393a15709951a9b` |
| Universal 1.2.1 · `v1.2.1` | `1.0.3.85-4.0-universal-r16-cachefix1` | `08dbeb44c11888ebbbabbecd379d5cd9229a0b331362df1299cccc9b4ddfaf25` |
| Universal 1.2 · `v1.2` | `1.0.3.85-4.0-universal-r16` | `1fcebeb891ba6ecfa09813245694e46916280923258326b69799372cf68a3de9` |
| GitHub 1.1 · tag `v1.1-r84` | `1.0.3.84-interaction-universal` | `e9e40b963ae2de468e3e60f3334e2173ab34fb6185e9b96c4fe894a770f9a4f4` |
| Previous GameBanana 1.1 · historical only | `1.0.3.19-fp-sensory-v5-clean-universal` | `4d6c837b001f351f7b4e5748eb1fae02e45fc925c1c6cef4bed9b4d99cc89322` |

安装包 `WuWaCamera-1.3.2-Universal.zip` 的 SHA-256 为 `4b45add63cc1ed4c22431124f19b8d89977921fe659c82500f14cd1cda65c05f`。重编会产生新的模块 ID 和文件哈希。缓存目录由组件的 SHA-256 前缀决定，加载时仍核对完整哈希。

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
