# Wii U Cube Rendering Fix — Change Record

Date: 2026-12-12

## Hardware result

The Wii U Cube + Network Diagnostic Test 1 was launched on real hardware. The GamePad displayed the multicolour 3D cube. The Black phone's Termux receiver recorded these successful stages from the Wii U:

- `startup`: combined test started
- `network`: UDP receiver acknowledged the Wii U
- `shader_load`: embedded GX2 shader loaded successfully
- `position_buffer`: position vertex buffer created
- `colour_buffer`: colour vertex buffer created
- `graphics_setup`: shader and both vertex buffers ready
- `first_frame`: vertex data populated and TV/GamePad draw calls issued

The photograph independently confirms that the GamePad displayed the cube. The log confirms the TV draw call was issued, but a TV photograph or user confirmation is needed to independently confirm the TV image.

## Files compared

- Successful implementation: `wiiu-cube-netdiag-v1/source/main.c`
- Earlier cube rendering implementation available in the repository: `wiiu-smoke-test/source/main.c`
- Successful build workflow: `.github/workflows/wiiu-cube-netdiag-v1.yml`

The earlier and successful C sources share the same essential cube renderer: the same cube corner/face data, CPU-side rotation and projection, face sorting, vertex attribute names, GX2R buffer layout, shader setup calls, and TV/GamePad draw sequence. In other words, the successful test did not introduce a completely different 3D drawing method.

## Changes in the successful combined test

1. **Shader data is generated from the official devkitPro GX2 triangle example during the workflow.** The workflow downloads `pos_col_shader.gsh` and converts its exact bytes into `source/pos_col_shader.h`.
2. **The generated shader byte array is explicitly 64-byte aligned** with `__attribute__((aligned(64)))`.
3. **Shader data is checked before loading.** The code checks that the blob is at least four bytes and begins with the `Gfx2` signature, then calls `WHBGfxLoadGFDShaderGroup`.
4. **The shader-load result is checked and reported.** Attribute setup and fetch-shader initialization occur only after the load call reports success.
5. **Vertex-buffer creation results are checked.** Position and colour buffers are created in sequence; colour-buffer creation is attempted only if position-buffer creation succeeded.
6. **Vertex-buffer locks are checked.** The code checks both returned pointers before copying vertex data. A null lock stops the cube loop instead of blindly copying through a null pointer.
7. **A live diagnostic channel was added.** Each major stage is sent over UDP to the Black phone, with acknowledgements and retries. Local `OSReport` messages are also emitted.
8. **Failure handling was added.** If shader or buffer setup fails, the program skips dependent cube drawing and stays in its status-render loop while the Wii U process remains alive. This cannot guarantee recovery from a true GPU/system hang.
9. **The build workflow embeds the shader into the RPX.** The running game does not need to open a shader file from `/vol/content`.

## What most likely fixed the cube

**Leading candidate: the shader blob supplied to the Wii U is now the exact official GFD shader file, generated directly by the workflow, and its byte array is explicitly 64-byte aligned.**

This is the strongest specific difference in the shader-loading path that could explain why the GX2 shader now loads and the cube appears. The new log confirms the shader load succeeded, and the hardware image confirms rendering followed.

However, this is a well-supported hypothesis, not a proven single-variable diagnosis. The successful test changed several things together, and we did not run a controlled test changing only the shader source or only its alignment. The added validation checks report problems; by themselves, they do not make an invalid shader valid.

The new network diagnostics, ACK handling, and extra error checks are important for visibility and safer failure handling, but they are not themselves the likely cause of the cube becoming visible.

## What is confirmed versus not yet confirmed

### Confirmed
- The embedded shader passed the new signature check and the GX2 shader-load function returned success.
- Both GX2R vertex buffers were created.
- The first frame's vertex data was populated.
- TV and GamePad draw calls were issued.
- The GamePad photograph shows the multicolour cube.

### Still to verify
- Whether the cube is continuously rotating or is stationary.
- Whether the TV also displays the cube (the log says its draw call was issued, but the supplied photograph is of the GamePad).
- Whether the 64-byte alignment, the exact official shader bytes, or another simultaneous change was the decisive single cause.

## Preserve this known-good milestone

Do not overwrite or delete the earlier colour test, Cube Test 11, Network Diagnostic Test 1, or this combined test. Use the successful `wiiu-cube-netdiag-v1` renderer as the reference when building the next graphics test.


## Important earlier file-path issue: `/vol/content`

The earlier troubleshooting included an attempt to load the shader at runtime from:

```
/vol/content/pos_col_shader.gsh
```

That approach failed on the earlier cube attempts. Keep this detail in the record because it may be relevant when testing file access and WUHB packaging later.

The successful combined test takes a different route:

- During GitHub Actions, the workflow downloads the official `pos_col_shader.gsh` into `wiiu-cube-netdiag-v1/content/`.
- The workflow reads those exact bytes and generates `wiiu-cube-netdiag-v1/source/pos_col_shader.h`.
- The C program includes that generated header and passes the in-memory array `pos_col_shader_gsh` to `WHBGfxLoadGFDShaderGroup`.
- The C program does **not** open `/vol/content/pos_col_shader.gsh` at runtime.

So the known-good result proves the embedded-shader route works. It does not prove that runtime loading from `/vol/content` works. The shader file is also present in the WUHB content folder because the Makefile packages `../content`, but the successful renderer uses the embedded array rather than opening that file.

## How to reuse this result later

Treat `wiiu-cube-netdiag-v1` as a **known-good reference implementation / copy-from baseline**, not as something to overwrite. When another graphics test is made:

1. Make a separate version or folder; preserve this working one unchanged.
2. Start by copying the shader embedding and GX2 setup path from this version.
3. Change one major thing at a time (for example, embedded shader versus runtime `/vol/content` loading) so the result tells us which change mattered.
4. Keep the same Termux stage diagnostics so a failure can be located.
5. Record the exact workflow run, source revision, and hardware result for each experiment.

This is the controlled comparison approach: the working version is the reference, and each experiment is a separate copy with a clearly named change.


## User-reported `/vol/content` / `/volume/content` popup — unverified clue

The user clarified that they may have seen a popup or message during the upload/restart process mentioning something resembling `/vol/content` or `/volume/content`. They did not capture it and cannot confirm the exact text, source, or meaning. This is **not confirmed evidence** of a runtime file-loading failure or a successful content mount. Keep it as an unverified observation only.

What the repository does establish is that the successful build stages `pos_col_shader.gsh` in the project's `content/` directory and uses `APP_CONTENT := ../content` for WUHB packaging. The successful C program itself loads the generated embedded shader array; it does not open `/vol/content/pos_col_shader.gsh` at runtime. We therefore cannot connect the remembered popup to the corrected packaging path or claim that content packaging caused the cube to render.

If a similar message appears again, capture its exact wording/photo. Investigate it in a separate test while preserving `wiiu-cube-netdiag-v1` unchanged.
