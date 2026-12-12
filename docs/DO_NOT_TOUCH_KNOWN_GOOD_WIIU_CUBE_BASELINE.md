# 🚫 DO NOT TOUCH — KNOWN-GOOD Wii U CUBE BASELINE

**Status: VERIFIED ON REAL Wii U HARDWARE — 2026-12-12**

> **DO NOT EDIT, REPLACE, RENAME, OR DELETE the known-good baseline files listed below.** Make a separate copy/version for every experiment. If a later test breaks, this version is the reference we return to.

## Protected working version

- Project folder: `wiiu-cube-netdiag-v1/`
- Main source: `wiiu-cube-netdiag-v1/source/main.c`
- Build workflow: `.github/workflows/wiiu-cube-netdiag-v1.yml`
- Makefile: `wiiu-cube-netdiag-v1/Makefile`
- WUHB artifact name: `wiiu-cube-network-diagnostic-test-v1`
- Hardware result: multicolour 3D cube visibly displayed on the Wii U GamePad.
- Termux receiver confirmed startup, network ACK, shader load, both vertex buffers, graphics setup, and first-frame draw calls.

The TV draw calls were issued according to the diagnostic log; separate visual confirmation of the TV output is still pending.

## What changed from the earlier unsuccessful/corrupted cube attempts

This is a record of known differences, not a claim that one specific line has been proven to be the only fix.

1. **Shader delivery was made deterministic in the build.** GitHub Actions downloads the official devkitPro GX2 example file `pos_col_shader.gsh` and generates a C header containing its bytes.
2. **The embedded shader byte array is 64-byte aligned.** The generated declaration uses `__attribute__((aligned(64)))`.
3. **The shader is validated before loading.** The program checks for a minimum size and the `Gfx2` signature.
4. **Shader loading is checked and reported.** It records whether `WHBGfxLoadGFDShaderGroup` succeeds before continuing to set attributes and initialize the fetch shader.
5. **Vertex buffer creation and locking are checked.** The code reports the position buffer, colour buffer, and lock stages, and avoids copying data if a lock returns null.
6. **The renderer is instrumented.** The Wii U sends acknowledged UDP stage reports to the Black phone's Termux receiver; local `OSReport` diagnostics are also present.
7. **The WUHB content packaging path was corrected.** The Makefile uses `APP_CONTENT := ../content`, and a visible content placeholder was added. The workflow downloads `pos_col_shader.gsh` into that content directory before packaging.

The core cube drawing method remains recognizably the same: six coloured faces, CPU-side rotation/projection and face sorting, GX2R vertex buffers, and GX2 draw calls for TV and GamePad.

## Important /vol/content and content-folder note

Earlier troubleshooting included a failed attempt to load a shader from the runtime path:

    /vol/content/pos_col_shader.gsh

Do not lose this clue. It may relate to how WUHB content was packaged or accessed.

There are two separate things to distinguish:

- **Packaged content:** the successful workflow downloads the shader into `wiiu-cube-netdiag-v1/content/pos_col_shader.gsh`, and the Makefile packages the content directory into the WUHB using `APP_CONTENT := ../content`.
- **Runtime file access:** the successful `main.c` does not open `/vol/content/pos_col_shader.gsh`. It includes the generated `pos_col_shader.h` and loads the shader from the embedded in-memory array.

So it is plausible that the corrected content-directory packaging added the shader file to the WUHB's content area. However, the hardware success does **not** prove that the running program successfully opened that file through `/vol/content`; it did not use that runtime file path. The embedded shader is the path proven to work.

## What most likely made it work

Leading candidates:
- **Exact official GFD shader bytes embedded into the executable.**
- **64-byte alignment of the embedded shader array.**
- **The build reliably obtains and packages the shader asset, with the WUHB content directory path corrected.**

The content packaging correction is a real change, but because the C code loads the embedded array, it is not established as the direct reason the cube rendered. Signature checks and diagnostics help catch/report faults; they do not repair invalid shader data by themselves.

**No single cause has been isolated yet.** Several changes landed together. A controlled test changing one factor at a time is needed to prove which one matters.

## Comparison source and caution

The earlier source currently present in the repository at `wiiu-smoke-test/source/main.c` already includes an embedded shader header and does not open `/vol/content` at runtime either. Its cube geometry and draw sequence are very similar to the successful renderer. Therefore, do not simplify the story to 'old source used a file path, new source embedded it': the inspected earlier source does not support that broad claim. The earlier failed runtime-path attempt belongs to a separate troubleshooting attempt and should be tested/documented separately.

## Rules for future work

1. **Never modify this protected v1 folder or workflow to run an experiment.**
2. Copy it to a new version/folder, such as `wiiu-cube-netdiag-v2`.
3. Change only one major variable per test.
4. Keep the Termux diagnostics and record the exact first failing stage.
5. Record the GitHub Actions run, artifact, source revision, and Wii U screen result.
6. If a new experiment fails, return to this v1 baseline.

## Full technical change record

See [Wii U Cube Rendering Fix — Change Record](WIIU_CUBE_RENDERING_FIX_2026-12-12.md).


## Correction: `/vol/content` observation is UNCONFIRMED

**Important clarification from the user:** During the upload/restart process, the user thinks they may have seen a popup or message mentioning something like `/vol/content` or `/volume/content`. They did not capture or verify the message and cannot confirm its exact wording, where it appeared, or what action produced it. Treat this only as an unverified recollection—not as proof that WUHB content packaging was corrected, that a file was installed at that path, or that the Wii U successfully accessed that path.

The known-good source code loads the shader from its embedded in-memory array. The workflow also stages the downloaded shader under the project's `content/` directory and the Makefile points WUHB packaging at `../content`. Those are verifiable build-side facts. They do not establish that the user's remembered popup referred to that process, nor that `/vol/content` was the cause of the earlier failure or later success.

For future investigation, preserve the user's recollection as a clue only. If the message appears again, capture its exact text or a photograph/screenshot before drawing conclusions. A separate controlled test can later investigate runtime access to `/vol/content`, without changing the protected v1 baseline.
