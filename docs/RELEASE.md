# VOLANO Release Runbook

This is the repeatable checklist for a Windows x64 release. It documents the
flow used for **v1.2.1** so the next iteration does not depend on memory.

## 0. Prerequisites

```bash
# WSL2 / Ubuntu
cmake --version          # 3.22+
x86_64-w64-mingw32-g++ --version
makensis -VERSION        # NSIS 3.x
gh --version             # GitHub CLI
gh auth status
```

JUCE lives in `external/JUCE`. The Python analysis environment is `.venv`.

## 1. Version bump

Update all four places:

- `CMakeLists.txt` → `project(VOLANO VERSION x.y.z ...)`
- `CMakeLists.txt` → `JUCE_APPLICATION_VERSION_STRING`
- `src/ui/AboutOverlayComponent.cpp` → visible About version
- `src/scripts/deploy_vst3.sh` → `-version x.y.z` for `moduleinfo.json`
- `installer/volano_installer.nsi` → `VERSION`
- `src/scripts/package_release.sh` → `VERSION`

## 2. Build and validate

```bash
cmake -S . -B build_linux -DCMAKE_BUILD_TYPE=Release
cmake --build build_linux --target volante_cli volante_ui_snapshot sat_probe -j 4

.venv/bin/python src/scripts/validate_iter_7.py
.venv/bin/python src/scripts/validate_iter_6.py
```

Windows cross-build:

```bash
cmake -S . -B build_win \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-mingw-w64-x86_64.cmake \
  -DCMAKE_BUILD_TYPE=Release
PATH="$PWD/cmake/wsl-bin:$PATH" \
  cmake --build build_win --target VOLANO_VST3 VOLANO_Standalone -j 4
```

Verify strip and exports:

```bash
V=build_win/VOLANO_artefacts/Release/VST3/VOLANO.vst3/Contents/x86_64-win/VOLANO.vst3
x86_64-w64-mingw32-objdump -h "$V" | grep -c debug          # expect 0
x86_64-w64-mingw32-objdump -p "$V" | grep -E 'GetPluginFactory|InitDll|ExitDll'
```

Regenerate icons, installer bitmaps and marketing images:

```bash
.venv/bin/python src/scripts/prepare_release_branding.py
.venv/bin/python src/scripts/audit_visual_assets.py
```

## 3. Package the release

```bash
./src/scripts/package_release.sh
```

Produces:

```text
dist/VOLANO_vx.y.z_Windows_x64_Setup.exe
dist/VOLANO_vx.y.z_Windows_x64_Portable.zip
dist/SHA256SUMS.txt
```

Run the NSIS compiler manually if needed:

```bash
cd installer && makensis volano_installer.nsi
```

## 4. Deploy to Windows

Per-user (no UAC):

```bash
./src/scripts/deploy_vst3.sh
```

System-wide (UAC, Ableton must be closed):

```bash
./src/scripts/deploy_vst3.sh --system
```

Verify:

```bash
md5sum "/mnt/c/Program Files/Common Files/VST3/VOLANO.vst3/Contents/x86_64-win/VOLANO.vst3"
grep '"Version"' "/mnt/c/Program Files/Common Files/VST3/VOLANO.vst3/Contents/Resources/moduleinfo.json"
```

## 5. Git commit and tag

```bash
git add -A
git commit -m "feat(iter-N): ..."
git tag -a vx.y.z -m "VOLANO vx.y.z"
git push origin main
git push origin vx.y.z
```

Do **not** commit `dist/` or `backups/`; both are ignored.

## 6. GitHub Release

```bash
gh release create vx.y.z \
  dist/VOLANO_vx.y.z_Windows_x64_Setup.exe \
  dist/VOLANO_vx.y.z_Windows_x64_Portable.zip \
  dist/SHA256SUMS.txt \
  --title "VOLANO vx.y.z" \
  --notes-file reports/iter_N_report.md
```

Check:

```bash
gh release view vx.y.z --json tagName,isDraft,isPrerelease,assets
```

## 7. Post-release

1. Open Ableton Live and run `Rescan` / `Scan for Plug-Ins`.
2. Confirm `VST3 → FEDOROV → VOLANO` reports version `x.y.z`.
3. Listen to `REPEATS 65 / 95 / 115 %` on real material.
4. Archive the release binaries locally under `backups/vx.y.z/`.
5. Upload `docs/images/volano_social_preview.png` manually in
   **Settings → Social preview** (GitHub has no API for this image).
