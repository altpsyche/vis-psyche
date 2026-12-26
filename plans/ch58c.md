# Ch 58c: Atmosphere

Status: done (2026-12-26)

## Goal

The sky is computed from the direction of the sun. Move the sun, and the color of the sky, the sunlight and the image-based light follow.

The one idea to keep: the sky is blue and the sunset is red for the same reason. Air scatters blue light more often than red.

## Decisions

| # | Question | Decision | Why |
|---|---|---|---|
| 1 | Technique | Hillaire 2020, reduced, no fog over distance | Decided in the grill of 58b, see `plans/sky.md` |
| 2 | How is the sky drawn? | From a third table, 192x108, with the whole sky, computed after a change. Each pixel looks it up and adds the sun disk. First answer was "for each pixel", from times of a fast card only | 1 ms instead of 36 ms on a small card, as Hillaire does it |
| 3 | What is the light of the sun? | `DirectionalLight::Diffuse` is the light above the air. The engine multiplies it by what the air lets through | As Unreal. A low sun colors the scene by itself |
| 4 | Controls | Style controls with plain names. The numbers of the Earth stay constants in `atmosphere.glsl`. First answer was "full physical controls" | User: "I don't need real planets. [...] The goal is users will modify the artstyle, or etc in their projects" |
| 5 | First sky of the Sandbox | The computed one. The dusk photo stays as a second environment, switched off | The reader sees the result at once |
| 6 | Night | A night color that fades in while the sun sets, and also lights the scene. Stars, moon, moonlight and the turning sun are Ch 58d, kept short | User: "simple night" |
| 7 | Color of the sunset | `SunsetColor` and `Sunset`, the amount. 0 is physical and the default | Without it, a pink sky has a green sunset. A color alone has no value that means "leave it as it is" |

Decided without a question:

| Topic | Decision |
|---|---|
| Component | `Atmosphere`, next to `Environment` on the same entity. If it is there, the sky file is not used |
| Fields | `SkyColor` (0.175, 0.41, 1), `Air` 1, `HazeColor` white, `Haze` 1, `GroundColor` 0.3, `SunSize` 0.53 degrees, `Brightness` 1, `SunsetColor` (1, 0.42, 0.1), `Sunset` 0, `NightColor` (0.004, 0.008, 0.022). 1 means Earth. Limits where the renderer reads them: amounts 0 to 10, `Sunset` 0 to 1, sun 0.1 to 10 degrees, colors at least 0 |
| Brightness | Of the sky and its light, not of the sun |
| Night color | Added in the sky table, so the screen and the image-based light both have it. From 4 degrees above to 8 below the horizon, brighter near the horizon, 30 % on the ground. Does not depend on the light of the sun |
| Sunset color | Mixed in the sky table: the brightness of the sky stays, its color moves to `SunsetColor`. Only when the sun is below 16 degrees (full from 2 on), near the horizon, and more towards the sun. The sunlight on the scene gets the same mix, in C++. A `SunsetColor` of black: no change |
| Dithering | One line of noise in the last pass of `tonemapping.shader`, below one step of 8 bits. The night shows bands without it |
| Who owns the textures | A new class `SkyAtmosphere` in `SceneRenderer`: three tables, cubemap, irradiance, prefiltered. The component has only numbers, so copies and files work, and no asset is written |
| Units | Kilometers, only inside the shader and the C++ function |
| Shaders | `atmosphere.glsl` with the shared functions, included by five small ones: transmittance, multiple scattering, sky table, cubemap (reads the sky table), sky on the screen. Fragment shaders, as everywhere. The book has no compute shaders |
| Steps | 32 for the sky table |
| Renewal | Only if the component, the sun or one of the shaders has changed. `Shader` gets a counter that goes up with each successful build, or hot reload (Ch 57) would change nothing in the tables. All in one frame, before both sides of a comparison |
| Sun disk | Only in the shader for the screen, not in the cubemap, so the sun does not count twice. True brightness would be 14700 times the light: limited, value by experiment |
| Sun | The first active `DirectionalLight`. No sun, or a direction without a length: night. A line in the log when two are active. `SkyAtmosphere` gets direction and color as arguments, apart from the light for the scene, so that 58d can add a moon |
| Light for the scene | Computed at height 0. When it is black: `ClearDirectionalLight()` after the sky has read the sun. That switches off shadow pass, sun light and debug view together |
| Height of the viewer | Fixed at 200 m. The position of the camera has no effect |
| Image-based light | Intensity 1 for this environment. The 0.3 of the photo was a correction by eye |

## Measured

Headless prototype with the real tables and the IBL shaders of the engine, RTX 5080, 2026-12-26. GPU times, best of 8.

| What | Result |
|---|---|
| Transmittance table 256x64, 40 steps | 0.002 ms |
| Multiple scattering table 32x32, 64 directions, 20 steps | 0.16 ms |
| Sky for each pixel, 32 steps | 0.32 ms at 1920x1080, 1.25 ms at 3840x2160 if the sky fills the picture |
| Error against 512 steps | 16 steps: 0.6 % mean, 3.5 % max. 32 steps: 0.1 % mean, 1 % max |
| `irradiance_convolution.shader`, 32 per face | 21 ms |
| `prefilter_environment.shader`, 512 per face | 15 ms, 128 per face 7 ms |

Light, for sunlight of 1 above the air, computed on the CPU:

| Height of the sun | Sunlight at the ground | Mean of the sky |
|---|---|---|
| 60 degrees | 0.93 0.85 0.74 | 0.011 0.023 0.048 |
| 10 degrees | 0.72 0.47 0.23 | 0.007 0.012 0.021 |
| 0 degrees | 0.12 0.01 0.00 | 0.003 0.003 0.004 |
| -6 degrees | 0 | below 0.0001 |

The dusk photo has a mean of 1.44 1.15 1.58.

Fast image-based light, computed from a sky cubemap of 128 with mipmaps, against the slow shaders on 512:

| What | Time | Mean error, sun at 40 degrees | Mean error, sun at 3 degrees |
|---|---|---|---|
| Cubemap 128 with mipmaps | 0.19 ms | | |
| Irradiance, step 0.1, mip 2 | 0.86 ms | 1.5 % | 1.1 % |
| Prefiltered, 64 samples | 0.49 ms | up to 1.5 % | up to 5.5 % |
| Prefiltered, 128 samples | 0.89 ms | up to 0.6 % | up to 2.6 % |

With both tables, one renewal takes about 2 ms instead of 37. Single pixels at the bright horizon are off by up to 61 % with 128 samples when the sun is low.

Drawing, two graphics cards of this computer, with the right dust:

| What | RTX 5080 | Radeon 610M (very small, integrated) |
|---|---|---|
| Each pixel, 32 steps, 1080p | 0.32 ms | 36.3 ms |
| Each pixel, 16 steps, 1080p | 0.16 ms | 18.4 ms |
| Sky table 192x108, only after a change | 0.008 ms | 0.37 ms |
| Picture from the sky table, 1080p | 0.014 ms | 0.97 ms |
| Picture from the sky table, 4K | 0.05 ms | 3.9 ms |

The sky table differs from the exact picture by 0.1 to 0.3 % in the mean. Under 0.01 % of the values differ by more than 5 %, all of them where sky and ground meet.

## Review

| Finding | Consequence |
|---|---|
| `CubemapUtils` compiles its shader and makes new textures and framebuffers at each call | Not usable while the sun moves. `SkyAtmosphere` keeps its shaders and textures and writes into them |
| Both IBL shaders have fixed sample counts and read mip 0 | New uniforms with the old values as defaults, so the photo gives the same picture as before |
| "Ground intensity" also adds its color where the sky is dark (below 0.1). The computed sky has a mean below 0.1 for sunlight of 4, so the whole scene would get a wrong tint | With an `Atmosphere`, the renderer passes 0. The cubemap has a ground of its own |
| The computed sky is about 15 times darker than the photo at noon | Physically right next to a sun of 4. The environment of the Sandbox gets a higher exposure, about 2.5 in the prototype |
| The light falls by more than 20 times from 60 to -3 degrees, so a physical night needs a very high exposure | The night color. Tried: one exposure of 2.5 works from 40 to -10 degrees. The range of `Exposure` stays |
| After sunset the sun shines from below, and the debug view would show the shadow map of an earlier frame | See "Light for the scene" |
| `instanced.shader` has a fixed ambient light of 0.15 and does not divide by pi. At a high exposure the cubes glow in the evening | Limit, Ch 83. They stay off in the pictures |
| The same formula in C++ and in the shader can drift apart | A test for the C++ side with known values, and a comparison with the table in the experiment |
| Very bright pixels: the format ends at 65504, and the bloom of a true sun would cover the picture | Limit on the disk, see above |
| Slow gradients in 8 bits show bands in the night, seen in the prototype | Dithering, see above. It changes all pictures by at most one step |
| The dark line at the horizon is real: below it the ray ends at the dark ground, and there is no anti-aliasing until Ch 92. More steps change nothing | An edge of about one pixel with `fwidth` |
| Shadows at a low sun leave the fixed box of the shadow map | Named as a limit, closed in Ch 81 |
| A mistake in the prototype: a new texture was bound over the table, and the sky read its own target. It gave blocks | Good entry for "Common Pitfalls" |
| `(1 - exp(-e * dt)) / e` is NaN when `e` is 0 in one color, far up in thin air. Tried: pure red air with 0.5 km of dust gives 2048 bad values of 3072 in the table, and the whole sky is NaN | `max(e, 1e-9)`. Tried: 0 bad values |
| The dust of the prototype absorbed 10 times too much (4.4 instead of 0.444 per 1000 km). The published code of Hillaire has 4.44 as scattering and absorption together | Corrected here. Low sun gets redder. The numbers of the light here have the new value |
| The sunset gets the opposite color of the sky: pink sky, green sunset. Tried with pink and green | It follows from the one idea of the chapter, so the chapter shows it first, and then `Sunset`. Tried: orange in a pink sky, gold in a green one, magenta in a blue one. Noon does not change |
| `SAMPLE_COUNT` is `uint`, `Shader` has only `SetInt()` | `uniform int`, cast in the shader |
| A fixed limit for the sun disk must work for noon and evening | Tested at 60, 2 and 0 degrees |

Checked by a second agent on 2026-12-26: 14 findings, all in this plan. In order: the prototype on CPU and GPU agree, no factor of pi is missing between sun and sky, the photo stays bit-equal with the new uniforms.

Later chapters: Clouds use the tables for their light. Ch 59 saves the component without a special case. 58d: a renewal takes about 2 ms on a fast card and 7 to 10 ms on a small one, so it may still have to be spread over frames there.

## Left out

- Fog over distance, other planets, own sky shaders of a project (see Ch 83b), seen from space, eclipse, moon and stars (58d), clouds

## Work

Engine: new `Renderer/SkyAtmosphere.h/.cpp`, `atmosphere.glsl` and five shaders. Changed: `Components.h`, `ComponentRegistry.cpp`, `SceneRenderer`, `Shader`, `LightManager`, `irradiance_convolution.shader`, `prefilter_environment.shader`, `tonemapping.shader`, `CMakeLists.txt`, `VizEngine.h`. Tests: `SkyAtmosphereTests.cpp`, `Tests/CMakeLists.txt`. Book: `INDEX.md`, `chapters.yaml`, `CLAUDE.md`.

Sandbox: environment with `Atmosphere`, dusk switched off, new values for sun and exposure, "Atmosphere" in the list of GPU times.

Steps: 1. Why the sky is blue: scattering and what is left of the light. 2. Transmittance table, color of the sun. 3. Sky table with single scattering, sky on the screen, sun disk. 4. Light that scatters many times. 5. Cubemap and fast image-based light. 6. Night color and dithering. 7. A sky in another style.

What the reader sees: after step 2 a colored sun under the old photo, after 3 and 4 the new sky without image-based light and SSR, after 5 everything. The chapter says so.

Derive: loss of light over distance, scattering along a ray. State: the numbers of the Earth, the phase functions, the formula for many scatterings with its idea.

Tests: sunlight at 60, 10 and 0 degrees, red above blue at sunset, 0 below the horizon, no air and no haze means full light, `Sunset` 0 changes nothing.

Roadmap: row 58c (comes with 58b). `A_Reference.md`: new shaders and class.

## Images

| Name | Shows | How it is taken |
|---|---|---|
| 58c-noon, 58c-evening, 58c-twilight | The Sandbox at three heights of the sun | One run |
| 58c-single, 58c-many | Twilight without and with the second table | Pair |
| 58c-tables | The three tables | RenderDoc |
| 58c-style | Pink sky at sunset, without and with `Sunset` | Pair from one run |
| 58c-night | The Sandbox at night | `chapter-images` |

## To try

| Experiment | Decides |
|---|---|
| Dusk photo switched on, against Ch 58b | Equal in every pixel without dithering, at most one step of 255 with it |
| Start pictures with several directions of the sun | The user chooses |
| Brightness of the sun disk with bloom | Largest value without a white picture |
| Bands and the edge at the horizon, 1080p and 4K | Strength of the noise, width of the edge |
| Sun moved in every frame, 20000 frames | Time stays near 2 ms, memory stays the same |
| All paths, comparison, 1x1, no sun, pure red sky, no air, no haze, all fields at both ends | No OpenGL error, no NaN |
| Edit `atmosphere.glsl` while the program runs | Sky and image-based light change together |

Not checked: other graphics cards. The times are from a very fast one.

## Result

- Start picture: sun at 12 degrees, direction (0.35, -0.2, -0.9), exposure 2, camera at (0, 4, -15) with pitch 0.08. Chosen by the user from four pictures.
- Brightness of the sun disk: 8 times its light. 20 looked too white in the evening.
- Colors of the component are limited to 0 to 1, not only to at least 0. More has no use that `Air` and `Haze` do not have.
- The dusk photo is equal to Ch 58b in every pixel without the dithering, and at most one step of 255 apart with it. All three paths.
- In the engine at 1280x720: 1.87 ms for a frame in which the sun moved, 0.004 ms otherwise. 6000 frames: time and memory stay the same.
- A `Sky` can be made from finished maps. So the renderer needed only one new test, in the pass that draws the background.
- Guard for a sun exactly above, limit against 0 / 0 and noise: removed one by one, each time the picture got worse. Taking the tables off their units and saving the viewport made no visible difference here. They stay, because the result without them is undefined.

## Open

Pictures of other chapters that show an older start picture: `00-finished-scene.png`, `A-panels.png`.
