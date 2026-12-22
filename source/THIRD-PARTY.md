# Integrated transparency removal

Dear ImGui v1.92.5-docking headers, MIT license, are retained in overlay-sdk.
The view-switch overlay uses the matching ReShade 19250 function table.

Camera baseline: 0.4.0-reshade.2-regions.1, frozen regions-build-01 source.

Transparency shader implementation: WuwaTFR v1.1.0, commit
cc225b839f507aec1e0294f72025ee86c9b5f048, GPL-3.0-only.
https://github.com/wuwatfr/wuthering-waves-transparency-filter-remover
The integrated build is a derivative work distributed under GPL-3.0-only.
Retain the corresponding source and build scripts with any binary redistribution.
Upstream source and notices are retained in vendor/wuwatfr.

ReShade SDK v6.8.0, commit 18deaa52de0c425a78b329e9cb3c497281cd00ec,
API20. See vendor/reshade/LICENSE.md and the SPDX notices in the headers.

Microsoft DirectX Shader Compiler v1.9.2602.24: the original signed x64 runtime
is embedded unchanged and extracted to the mod's versioned runtime cache.
The three upstream runtime licenses are retained in vendor/dxc.
Resource SHA256: 9b5e10ed756c461b4ec2c83a99f1d6ace20e97826e9c0b0e966b7b1cd6f2aec6.

The upstream matcher and patcher are unchanged. Camera mode admission, embedded
runtime handling, and integration are new in this workspace. No standalone
WuwaTFR addon or WuwaTFR.ini is required by this build.
