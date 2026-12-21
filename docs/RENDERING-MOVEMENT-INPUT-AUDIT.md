# Platinum rendering, character movement and input

Source review and local test evidence, 6 December 2026. This report separates the original game-facing code, the upstream portable SDK/desktop changes, and our Vita integration. Source presence and software replay are not proof of retail DS fidelity or physical Vita behavior.

The current visible build retains the partial vertex-upload improvement. Sophie reports that buildings no longer flicker, but black squares and occasional odd movement visuals remain. **Those remaining defects are unresolved.** Further renderer changes were held while completing this review, as requested.

## The architecture in one view

```mermaid
flowchart TD
    A[Vita controller and front touch] --> B[Native PAD and touch bridge]
    B --> C[Original input snapshot and button options]
    C --> D[Application or field input owner]
    D --> E[Tile events, scripts, collision and movement actions]
    E --> F[Map-object world position and animation]
    F --> G[Original camera and scene submission]
    G --> H[Nitro geometry commands and portable G3 processing]
    H --> I[VitaGL 3D render target]
    J[Original BG, OBJ, palette and window state] --> K[Portable 2D raster and compositor]
    I --> K
    K --> L[Fixed 720 by 540 center on Vita]
```

The native port runs the compiled game logic. It does not emulate the NDS CPU or load DS overlay machine code. Original resource data comes from the verified local ROM. The portable SDK translates the graphics/input interfaces that the game expects; Vita3K then runs the resulting Vita executable. Fidelity problems can therefore originate in either the portable DS-graphics translation or the Vita graphics integration, even when game logic is correct.

## Rendering

### What the original field code submits

The town is a 3D scene with textured map models and props. The character art looks like sprites, but field characters are submitted through the billboard/model path inside that scene. They are not all independent flat overlays pasted over the finished town image. This is why transparent character borders, depth and draw order mattered for Barry.

The field draw function `ov5_021D15F4` in `engine/src/overlay005/fieldmap.c` performs this sequence:

1. Reset the game's 3D state and compute the active camera view matrix. The Distortion World has a separate rolled-camera path.
2. Render loaded terrain/maps through `LandDataManager_RenderLoadedMaps`.
3. Render map props through `MapPropManager_Render2`, with additional Distortion World handling where applicable.
4. Save the projection matrix and temporarily adjust its `_32` component by `FX_Mul(_22, 4 * FX32_ONE)` for the field-effect/billboard pass.
5. Render field effects and `BillboardLists_Draw`, then restore the projection matrix.
6. Request the original geometry swap with `GX_SORTMODE_AUTO` and the current Z/W buffer mode.

That projection adjustment belongs to the original scene composition. It must not be removed merely to hide a clipping problem. The fixed Vita center is a presentation constraint; the original camera must still follow the player normally inside it.

`LandDataManager_RenderLoadedMaps` iterates the loaded map quadrants. The upstream camera-distance extension can add extra chunks, but the Vita configuration uses multiplier **1**, so it is not requesting an expanded camera view. A chunk/VRAM upload problem could appear only while traveling; that needs to be distinguished from a bad static texture.

`BillboardList_Draw` runs an optional callback, resolves the current texture/palette addresses or VRAM transfer, and passes the billboard's render object, position, rotation and scale to `Easy3D_DrawRenderObj`. Animation-frame resource ownership is therefore part of the rendering pipeline.

### How it becomes a Vita frame

The game issues Nitro/NNS geometry commands. The portable path dispatches them to `g3_handler.cpp`, which handles matrix state, fixed-point vertices, lighting/material data, texture coordinates, clipping and polygon attributes. It generates GL triangle vertices. Quads become two triangles.

`g3_draw.cpp` resolves the emulated texture/palette VRAM banks, decodes DS texture formats into RGBA, caches decoded GPU textures, and submits batches. The cache uses texture/palette contents as well as format/size information; an address alone is insufficient because animated resources reuse VRAM.

The vertex shader restores clip W for perspective-correct texture/color interpolation. The Vita adaptation also preserves the original non-perspective coordinate varying through a W/reciprocal-W conversion. These transformations need comparisons against actual geometry inputs; a visually plausible static screenshot is not sufficient.

The 3D result is then used by the 2D composition path. The game-facing 2D interfaces include BG layers, OBJ sprites, palettes, scrolling/affine state, windows and blending. The portable CPU rasterizer and Vita compositor reconstruct the selected display from these states. Main/sub graphics engines and physical top/bottom screens are not permanently interchangeable; the original display-swap register matters.

The current native frontend composes only the selected engine into the fixed **720×540 viewport at x120/y2**. It does not continuously render two shrunken screens. Naming, setup and the Dev Menu explicitly select their required input surface; broader menu routing is still being implemented.

### Frame timing is a compatibility boundary

The original main loop reads input, runs the current application and tasks, waits for VBlank, runs callbacks and updates sound. Our current configuration forces approximately 30 game-loop updates/s while maintaining 60 virtual VBlanks/presentation frames/s. That is the current port policy, not evidence that every original application has identical timing needs.

Under `SDK_PORT`, `OS_WaitIrq` for VBlank synchronously calls:

```text
SIM_PreRenderVBlank -> SIM_Render -> SIM_PostRenderVBlank
```

The Vita implementation polls input in PreRender. Render flushes deferred G3 work, switches to the display framebuffer, composes the selected G2 display, invokes the VBlank IRQ callback, presents, and restores the G3 target. PostRender clears the G3 target when the portable geometry-swap flag is set.

This means “one render call” and “one completed game/geometry frame” are not automatically the same thing. The original `G3_RequestSwapBuffers`, its eventual dispatch, deferred batches, VBlank transfers and the native clear must be traced together. Forcing more game updates or changing movement speed would conceal this distinction rather than fix it.

### Findings from the outdoor investigation

| Finding | Evidence and limit |
|---|---|
| The video has real defects | Consecutive frames show dark rectangular regions across roof/chimney surfaces and changing appearance during camera movement. The earlier assessment focused on progression and missed them. |
| One static capture is misleading | The first outdoor capture matched its software replay within two channel values except for 25 pixels. That frame did not clearly reproduce the moving bands. It did not establish correct outdoor rendering. |
| Native frames can diverge while scenery inputs stay unchanged | In a 12-capture sequence, four native frames differed from their corresponding software replay by 25 pixels; eight differed by roughly 6,158–6,286 pixels. A checked good/bad pair had matching geometry and unchanged shared textures, with two NPC animation texture bindings changing. The bad native image showed the dark house bands; the software replay did not. |
| Fog is not the cause in these captures | The captured outdoor frames had no fog-enabled draws and no W-buffer draws. This does not establish fog correctness in other scenes. |
| The desktop streaming optimization is unsuitable for this VitaGL path | Its 96,000-vertex arena is 3,840,000 bytes. VitaGL handles the requested `GL_MAP_INVALIDATE_RANGE_BIT` by allocating/copying the whole buffer when it is in use. Small batches therefore caused large repeated copies. |
| The batch-sized upload is a partial improvement | The native generator now uploads exactly the current batch with the driver's ordinary `glBufferData` lifetime handling and draws from vertex zero. It does not alter vertices, camera, UVs, assets or viewport. Six later moving-camera captures differed from the original-shader software replay by 7–48 pixels. Sophie confirms building flicker is gone. These samples do not establish that the remaining black squares are fixed. |

The captured good/bad pair points toward native state/resource handling for the roof bands, not corrupt ROM artwork. It does **not** identify the cause of every remaining black square or movement anomaly.

### Concrete rendering compatibility gaps to investigate next

These are source findings, not confirmed explanations for the remaining symptoms:

1. **Geometry completion versus presentation.** Add a bounded trace of logical game tick, geometry-swap request/dispatch, opaque/deferred submission, VBlank transfer and G3 clear. Verify that a displayed scene belongs to one completed geometry generation and retains the correct target between presentations.
2. **Depth lifetime across render passes.** VitaGL exposes `vglSetFramebufferStoreLoadMode`. Its offscreen depth setup can use per-FBO store/load flags unless built with `STORE_DEPTH_STENCIL`. The project's build recipe does not explicitly request that build option, and the current frontend does not explicitly set G3 store/load mode. Check the actual library configuration and a controlled framebuffer-switch test before changing it. A color target surviving while its depth does not would make occlusion incorrect.
3. **Automatic polygon sorting.** The field requests `GX_SORTMODE_AUTO`, but the portable swap dispatcher forwards only the Z/W mode. `G3SIM_DrawItems` still has a sorting TODO and draws deferred items in their recorded order. Retail automatic-sort behavior is not demonstrated by this implementation.
4. **Polygon modes and depth rules.** The fragment shader has a special decal branch, while other polygon modes share its general path. Polygon IDs exist in the portable attributes, but complete shadow/toon and related DS semantics need a specific coverage audit. Do not assume an OpenGL blend/depth state is a complete substitute.
5. **Viewport commands.** The inspected `DRAW_CMD_G3_VIEWPORT` dispatch is a TODO. This matters for applications that use a non-default DS 3D viewport. Implementing that logical viewport must stay inside the emulated DS render surface; it is not a reason to resize the fixed Vita center.
6. **Travel/resource transitions.** Capture a remaining black square at the moment it occurs, including the referenced VRAM banks, decoded texture, cache key and draw-generation ownership. A stationary image and a clean decoder test do not cover animated or chunk-loading resource reuse.

The next fidelity baseline should include a matching scene/input sequence in the retail NDS game through a trusted DS reference. Replaying already-transformed portable draw data isolates Vita differences but cannot catch a transformation or command-translation error that happened before capture.

## Character movement

### The player is a tile-action state machine

Movement is not a free-moving physics capsule. The map object has tile coordinates, fixed-point world coordinates, facing/moving directions, movement actions and action-step state. `map_object.c` places tile centers at `tile * 16 + 8` world units, represented with `FX32_ONE`. Position can advance between tile centers during an action; the tile grid remains authoritative for field events and collision.

The main route is:

```text
FieldSystem::HandleFieldInput
  -> PlayerAvatar_UpdatePlayerMoveState
  -> FieldInput_Update / FieldInput_Process
  -> PlayerAvatar_MoveMain
  -> direction, start-move, tile-behavior and collision checks
  -> walking / running / cycling / surfing / special action
  -> MapObject_Move and MapObject_DoMovementAction
  -> action-step callbacks, fixed-point position, start/end flags
  -> animation/billboard resources and camera tracking
```

`MapObject_DoMovementAction` executes the current movement action's step callbacks until they yield or the action ends. `MapObject_Move` handles start/end movement/jump flags, terrain effects and paused/scripted state. Therefore replacing this with a per-frame “move sprite by N pixels” implementation would break step events, ledges, doors, encounters, terrain behavior and scripts.

### Direction and movement eligibility

`PlayerAvatar_CalcFaceDirectionInternal` resolves one cardinal direction. Within an axis, Left precedes Right and Up precedes Down. When both axes are held, the decision uses the existing movement direction and remembered horizontal/vertical input; while idle, its final fallback is the vertical direction. It does not start diagonal walking.

`PlayerAvatar_MoveMain` checks whether a new movement can start, changes avatar state where appropriate, handles the current tile's special behavior, chooses an action, and performs movement/footstep bookkeeping. Collision can turn the avatar or produce an on-the-spot action instead of translating it.

Walking, cycling, surfing and special maps have different paths. Ordinary running checks both the Running Shoes flag and the held B button. Terrain can replace the chosen walk/run action, such as deep-snow movement. Distortion World gravity/platform movement is a separate branch and cannot be validated by walking around Twinleaf.

### Camera and animation

`Camera_ComputeViewMatrix` reads the change in its tracked target, applies the camera's enabled axes/history, moves its look-at state and sends the resulting view to NNS. Field code can track `PlayerAvatar_GetPos(...)`; scripts can temporarily retarget the camera.

The camera should follow the original world position and retain the original perspective/history behavior. The fixed central viewport does not mean freezing the camera. Camera smoothing or changing FOV to hide a renderer defect would change the game view and would also fail to address bad depth or resource state.

The upstream `game_speed.c` extension scales movement duration and moving-object animation only when speed units exceed the native baseline. The Vita configuration sets `movementSpeed=0`; `GameSpeed_ApplySettings` converts that to two units, the x1 baseline. At that value, `GameSpeed_ScaleWalk` leaves the normal distance/duration unchanged and `GameSpeed_AnimationFrames` has a factor of one.

This source check rules out the previous x2 default as the current intentional setting. It does not prove that every observed movement frame is timed or rendered correctly.

### How to separate a movement fault from a drawing fault

Record, for a short repeatable walk:

- Input snapshot and logical game tick.
- Movement action/step, start/end flags, current/previous tile and fixed-point position.
- Animation frame and the camera target/view/projection matrices used for that draw.
- Geometry generation and presentation frame.

If positions/actions match the reference while the image changes incorrectly, investigate rendering. If a tile completes too early, input persists after release or an action executes twice, investigate simulation/input scheduling. If world position is correct but the camera delta is not, inspect tracking/history and the draw boundary. Do not adjust all three systems together.

## Inputs

### Current Vita bridge

`runtime/platform/vita_platform.c::Vitanum_PollInput` reads positive controller state, maps it to the DS bit layout, and writes active-low emulated keypad registers. New edges are latched atomically so a short press between game input reads is not simply lost.

| Vita input | Game-facing input |
|---|---|
| Cross / Circle | A / B |
| Triangle / Square | X / Y |
| D-pad | Original four directional bits |
| L / R | Original L / R |
| Start / Select | Original Start / Select |
| Front touch | Routed DS stylus position/contact for the active supported surface |

The current bridge enables analog sampling but **does not read the stick axes**. That is a source-level limitation, not a tested analog-movement feature. If stick movement is added, it should produce stable digital directions with a dead zone/hysteresis, then let the original direction/tile rules act. Do not introduce 360-degree world movement accidentally.

The upstream desktop code includes extra L2/R2/L3/R3 shortcuts. The Vita has no such extra buttons/stick clicks, and our bridge does not generate them. Core menus must remain accessible through their native routes and the planned contextual UI rather than rely on those shortcuts.

### Original snapshot and routing

`ReadKeypadAndTouchpad` reads PAD state and derives pressed, held and repeating key fields. Under the portable SDK, PAD reading combines the current held state with the latched short presses. The upstream port uses monotonic-time autorepeat; the retail branch uses the original repeat counter. Button-mode options can map Start to X, swap X/Y or use L as A before the application receives input.

Held input and new presses are different concepts. Movement uses held direction and existing action state. Menu confirmation generally uses an edge; menu scrolling can use repeat. Treating every held frame as a new A press, or every short tap as a long hold, would change gameplay.

The field accepts input only when the process manager is not paused, a field map is running, and a field task is not already owning control. `FieldInput_Update` records possible interaction/menu/item/transition requests at allowed movement states. `FieldInput_Process` gives scripts, trainers, step events and interactions their priority before ordinary avatar movement. Contexts such as Underground and Union Room have their own handlers.

For example, X requests the field menu, Y requests the registered item and A requests interaction when the movement state permits them. A menu-opening press is not an instruction to keep moving the character behind that menu. The future held Pokétch overlay must respect this ownership boundary as well.

### Touch is more than clicking

The game maintains stylus coordinates, validity, a new-contact edge and held contact. It can obtain a latest sample or an auto-sampled ring, depending on the active application. Freehand/flick/scratch features consume sampled history, while many menus only need a tap.

The current Vita bridge reads `report[0]`, scales raw values by two and writes one latest `s_tpData` point per poll. It has special routing for Rowan and automatically focused input applications. It does not yet provide robust contact-ID ownership or prove the auto-sampled path used by all gesture features.

The SDK latest-point and ring paths must be reviewed together: `tp.c` has SDK_PORT reads from `s_tpData`, while auto-sampling callbacks copy system-work touch-panel state to the ring. A working naming keyboard does not validate a signature or a flick velocity.

Required input work is therefore: preserve one stylus contact, calibrated bounds, timestamped history, press/hold/release, native auto-sampling cadence and application ownership. Transitioning contexts must release/gate an old contact so it cannot activate the next screen. Those changes belong in the adapter; they should not replace native game action validation.

## What this changes about implementation

1. Keep original movement, collision, camera and game-action ownership. The current evidence does not justify rewriting how the player moves.
2. Diagnose the remaining graphics with completed-frame/resource/depth-state evidence before changing more shader math. Retain the user-confirmed partial improvement, but do not label the outdoor renderer correct.
3. Establish a retail DS reference for geometry, ordering and motion, not just a portable-GL reference for already-translated vertices.
4. Implement Vita input adaptation at the PAD/stylus/context boundaries. Keep the game-facing meaning of held direction, A/B and touch intact.
5. Route bottom-screen features through their owning applications and native action paths, as specified in [the bottom-screen plan](BOTTOM-SCREEN-IMPLEMENTATION-PLAN.md).

## Source map

All paths are relative to the project root; function names identify the reviewed integration points.

| Area | Owning source |
|---|---|
| Original/portable main-loop split | `engine/src/main.c`: `NitroMain`; `engine/subprojects/libntr/libraries/os/src/os_irqHandler.c`: `OS_WaitIrq` |
| Field scene order | `engine/src/overlay005/fieldmap.c`: `ov5_021D15F4` |
| Terrain/props | `engine/src/overlay005/land_data.c`: `LandDataManager_RenderLoadedMaps`; `engine/src/overlay005/map_prop.c`: `MapPropManager_Render2` |
| Field billboards | `engine/src/billboard.c`: `BillboardLists_Draw`, `BillboardList_Draw` |
| Camera tracking | `engine/src/camera.c`: `Camera_ComputeViewMatrix`, `Camera_TrackTarget`; `engine/src/unk_02056B30.c` field tracking callers |
| Portable geometry | `engine/subprojects/libntr/libraries/sim/src/g3_handler.cpp`, `g3_draw.cpp`, `shaders/g3_vertex.glsl`, `shaders/g3_fragment.glsl` |
| Portable command dispatch / 2D composition | `engine/subprojects/libntr/libraries/sim/src/sim_main.cpp`, `sim_g2.cpp` |
| Native presentation and shader adaptation | `runtime/platform/vita_frontend.inc`; `tools/generate_frontend_build.py`, `tools/generate_vita_shaders.py`, `tools/generate_g3_trace_build.py` |
| Native resource lifetime behavior | `toolchain/vitaGL/source/buffers.c`, `framebuffers.c`, `gxm.c` |
| Field input ownership | `engine/src/field_system.c`: `HandleFieldInput`; `engine/src/overlay005/field_control.c`: `FieldInput_Update`, `FieldInput_Process` |
| Movement choices | `engine/src/player_move.c`: `PlayerAvatar_MoveMain`, `PlayerAvatar_CalcFaceDirectionInternal`, `PlayerAvatar_IsRunButtonHeld` |
| Map-object coordinates and actions | `engine/src/map_object.c`; `engine/src/map_object_move.c`: `MapObject_Move`; `engine/src/unk_020655F4.c`: `MapObject_DoMovementAction` |
| Upstream speed/camera extensions | `engine/src/port/game_speed.c`, `engine/src/port/camera_distance.c` |
| Vita input and defaults | `runtime/platform/vita_platform.c`, `runtime/platform/vita_main.cpp` |
| Original keypad/touch snapshots | `engine/src/system.c`: `ReadKeypadAndTouchpad`, `ApplyButtonModeToInput`; `engine/subprojects/libntr/include/nitro/pad/common/pad.h`: `PAD_Read` |
| Touch sampling | `engine/src/touch_pad.c`; `engine/subprojects/libntr/libraries/spi/src/tp.c` |

The review used the local owning sources and the supplied recording/captures. No physical Vita, network gameplay or push was used. Captures and video-review images remain ignored local data under `local-data/reports/twinleaf-render-20261206/` and `local-data/reports/gameplay-video-20261206/`.
