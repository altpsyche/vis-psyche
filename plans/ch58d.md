# Ch 58d: Day and Night

Status: done (2026-12-26)

## Goal

The hour of the day decides where the sun is. Drag it, or let it run, and the scene goes through morning, noon, sunset and a night with stars, a moon and moonlight.

The one idea to keep: a day is one number. The direction of the sun, the light, the stars and the moon all follow from the hour.

## Decisions

| # | Question | Decision | Why |
|---|---|---|---|
| 1 | Where is the time of day? | `Hour`, a field of `Atmosphere`. The renderer turns its own copy of the sun and writes nothing into the scene | One place for everything about the sky. The dusk photo keeps the direction of the Sun entity |
| 2 | Hour or own direction? | `UseTime`, a checkbox. On: the hour decides, and `Direction` of the sun is ignored. Off: `Direction` counts, as in 58c. Off is the default of the component | The day of 58c does not change. Its night does: stars and moon are there in every night, however the sun got there (asked again after the review) |
| 3 | Stars | Computed in the shader, random points on a grid around the sky | No file, style fields. No real constellations |
| 4 | Moon | Part of `Atmosphere`, always opposite the sun, with an artistic phase | One directional light with a shadow is enough: sun and moon are never up together |
| 5 | Start of the Sandbox | Time on, but standing still at the golden hour. The reader drags the hour or sets the length of a day | Same picture and GPU times in each run |
| 6 | Cost while time runs | The visible sky is new in every frame. Its light on objects is renewed in parts over several frames, as Unreal does by default. All at once after a jump or an edit | A renewal takes 1.9 ms on the RTX 5080, an estimated 7 to 10 ms on a very small GPU |

Decided without a question:

| Topic | Decision |
|---|---|
| Fields | `UseTime` false, `Hour` 17, `DayMinutes` 0 (stands still), `NoonHeight` 50 degrees (5 to 90), `North` 0 degrees (-180 to 180, counterclockwise seen from above), `Stars` 0.5, `StarBrightness` 1, `Twinkling` 0.5, `MoonColor` bluish white, `MoonBrightness` 1, `MoonSize` 0.53 degrees, `MoonPhase` 1 (full). Limited where the renderer reads them, as in 58c |
| Path of the sun | A circle. It rises at 6 and sets at 18 on every day. `NoonHeight` tilts it, `North` turns it, so that the sun can set where a level needs it. No date, no latitude |
| Start picture | `Hour` 17, `NoonHeight` 50, `North` turned by about 59 degrees: the sun is 11.4 degrees high, today 11.7, in the same direction |
| Who moves the time | `SkyAtmosphere::AdvanceTime(scene, deltaTime)`, static. The application calls it, as it calls `Scene::UpdateWorldTransforms()`. The Sandbox passes `deltaTime * m_AnimationSpeed` |
| Direction | One function makes a `mat3` from hour, `NoonHeight` and `North`: sun, side, axis. `GetSunDirection(atmosphere)`, static, is its first column, so it can be tested. The stars use all three |
| Night | One number for stars and moonlight: `1 - smoothstep(-r - 8 degrees, -r, height)`, with r the radius of the sun. Exactly 0 until the last sunlight is gone. Not the fade of `NightColor`, which starts at 4 degrees |
| Moonlight | Takes the one directional light when no sunlight is left: `MoonColor * MoonBrightness * MoonPhase` times a constant (start at 0.1, by eye), times what the air lets through, times the night number. The disk has a constant of its own. The air comes from `GetSunlight()` with a copy that has `Sunset` 0 and `SunSize = MoonSize`. Same shadow pass. A black moon clears the light, as in 58c |
| No sun entity | Night, as in 58c. The moon is then straight above, and gives its light. The orientation of its disk needs a guard there, or it is NaN |
| `UseTime` off | The moon is still opposite the sun. The stars do not turn |
| Where stars and moon are drawn | Only in `atmosphere_screen.shader`, as the sun disk. Not in the tables, so they give no image-based light |
| Stars | Grid on the six faces of a cube, with `atan` so that the cells are almost equal. Integer hash of face and cell. Each star stays away from the edge of its cell by its radius, which is at least 1.5 pixels, or it flickers. Pixel size from `fwidth(direction)`, not from the cell. Below the threshold of bloom. The whole block is skipped by day. Dimmed by the air near the horizon, fade in with the night number, covered by the whole moon disk. They turn around the axis of the path of the sun |
| Twinkling | From a real clock (`std::chrono::steady_clock`), not from the hour. Otherwise it would stop with the time. Kept small before it becomes a `float` |
| Panel "Lighting" | Its "Direction" does nothing while `UseTime` is on, so the panel shows the hour in its place. The Sun entity keeps its value for the dusk photo |

Renewal in parts:

1. Air tables: only in a full renewal. They do not depend on the direction of the sun.
2. Sky table: in every frame in which the sun has moved.
3. Then one part per frame: (a) cubemap with its smaller versions and level 0 of the reflections, (b) irradiance, (c) levels 1 to 4. Level 0 needs only one sample, because without roughness all 128 read the same texel. That also makes a full renewal cheaper.
4. A new round starts when the last one is finished and the sun has moved since. So after a stop, the result is the same as from a full renewal.
5. What to draw (component, direction, color) is written in every frame. Where the round started is stored apart from it.
6. Each part binds its own inputs. Before, a table was bound only because it had just been drawn.
7. Everything at once if anything but the hour changes, or if the sun is more than 2 degrees away from where the round started.

## Review

| Finding | Consequence |
|---|---|
| `Update()` compares the whole component. A running hour would make it different in every frame, and nothing would be spread | Compare without `Hour` |
| The two air tables were renewed with the sun although they do not depend on it | Split, see above. Saves 0.16 ms per frame |
| The parts write into maps that are in use | Each level is complete after its frame. Levels can differ by a few frames, not by half a picture. No second set of maps |
| Sun and moon swap in one frame, and the shadow turns around | With the fade of the night color, the moon would start with a visible jump (red 0.04 at the default size of the sun, 0.46 at size 10). The night number starts at 0 for every size |
| A `float` hour is only exact to about 0.000002 | With a day of 24 real hours, one frame at 144 Hz adds about as much as that, so time runs wrong or stands still. `DayMinutes` is limited to 0 to 120. Even then, a very high frame rate or a very low animation speed can stop it: 120 minutes run 1 % slow at 144 Hz and stand still at 3500 Hz. Limit of the chapter |
| `Atmosphere` grows from 10 to 22 fields | Follows from decisions 1 and 4. Order in the inspector: time, sun and sky, night, moon. No groups, the registry has none |
| The low moon has the same long shadows as the low sun | Fixed box of the shadow map, closed in Ch 81 |
| `instanced.shader` has a fixed ambient light and glows at night | Known limit, Ch 83 |
| The clock for the twinkling ignores a pause | Ch 63 brings pause and time scale. Pictures that must be equal use `Twinkling` 0 |

| Moonlight of 1 would be brighter than the start picture | A constant, see above |
| With the fade of the night color, stars would be visible at 17:54, 40 times brighter than the sky | The night number |
| Seven parts: one frame would have 45 % of the work, three almost none | Three parts |
| In a day of 1 minute, the light of the sky steps by about 8 % at sunset with three parts, in a day of 10 minutes by about 1 % | Test. Limit of the chapter if visible |
| `AdvanceTime()` must leave out `Inactive`, which `UpdateWorldTransforms()` writes. It moves every active `Atmosphere` with `UseTime` | Test calls both |
| `MoonPhase` cannot tell a waxing from a waning moon | Limit |
| The shadow box turns with the sun, so edges of shadows can crawl | To try, limit until Ch 81 |
| Undo (Ch 73) must not bring back an old hour together with another field | Note in the roadmap |

Checked by a second agent on 2026-12-26: 16 findings, all in this plan. It found that hour 17, `NoonHeight` 50 and `North` 59 are 0.27 degrees away from the sun of 58c.

Not a hack, but not physics: the moon is always full for the path and its phase is only drawn, moonlight and night color are far too bright for a real night. The chapter says so.

## Measured

RTX 5080, in the Sandbox.

| What | Result |
|---|---|
| Atmosphere, day of 10 minutes | 0.53 ms per frame |
| Full renewal in every frame | 1.0 ms, was 1.9 ms. One sample instead of 128 for level 0 |
| Sky at night, camera up | 0.044 ms at 1080p, 0.165 ms at 4K. At noon 0.020 and 0.074 ms |
| Lag against a full renewal, evening | 10 minutes: at most 1 of 255. 1 minute: under 0.1 % of the values differ by more than 1 |
| Time stops | Equal in every pixel, day and night |
| `UseTime` off by day, against 58c | At most 1 of 255 in all three paths. Dusk photo equal |
| Swap of sun and moon | No frame stands out, `SunSize` 0.53 and 10 |
| Brightest star while the camera turns, 1080p | Changes by less than 6 % |

Values by eye: moonlight 0.2, disk 1.0.

Found while testing: a NaN in `TintSunset()` of 58c, exactly opposite the sun, made all objects black for a round. Fixed in `atmosphere.glsl` and in the text of 58c. Afterwards 20000 positions of the sun without a bad value.

Not measured: a small GPU. Not tested: Windows, clicking in the inspector. Not looked at: trembling edges of shadows while the time runs.

## Left out

Date, latitude, sun and moon in the sky together, real constellations, Milky Way, eclipse, pause and time scale (Ch 63), clouds, night as image-based light of the moon.

## Work

Engine: `Components.h`, `ComponentRegistry.cpp`, `SkyAtmosphere.h/.cpp`, `SceneRenderer.cpp`, `atmosphere_screen.shader`. No new files. Sandbox: values, one call. Tests: `SkyAtmosphereTests.cpp`: sun at 6, 12, 18 and 24, height at noon, `North` with its sign, the three axes at a right angle, time wraps at midnight, 0 minutes stands still, a disabled entity does not advance.

Steps: 1. From the hour to a direction. 2. Let the time run. 3. Spread the work. 4. Stars. 5. Moon. 6. Moonlight.

Book: chapter, 58c Next link, `INDEX.md`, `chapters.yaml`, `A_Reference.md`, `ROADMAP.md` (row 58d, its entry about the cost), `CLAUDE.md`.

## Images

| Name | Shows | How it is taken |
|---|---|---|
| `58d-morning`, `-noon`, `-sunset`, `-night` | One scene, four hours | Sandbox, only `Hour` differs |
| `58d-stars-off`, `-on` | Stars | Night, `Stars` 0 and 0.5 |
| `58d-moon` | Moon disk with a phase | Camera to the moon, larger `MoonSize` |
| `58d-moonlight` | Shadow of the moonlight | Night, camera with the moon behind |
| `58d-style` | A night in another style | Many stars, colored large moon |
| `58d-inspector` | The new fields | Inspector |

## To try

| What | Decides |
|---|---|
| Swap of sun and moon | Slow day, `SunSize` 0.53 and 10: no visible change between two frames around 18:00 |
| Lag of the spread light | Difference to a full renewal in every frame, for days of 1 and 10 minutes, worst at sunset |
| Limit of 2 degrees | Same test |
| Cost of each part | If one part is much more expensive than the others, split it by faces |
| Brightness of stars, moon and moonlight | By eye at exposure 2, no bloom that covers the picture |
| Stars at 240x180 and 4K, with a turning camera | No flicker, no cut stars at the edges of the grid |
| Time stops | Picture bit-equal with a full renewal |
| `UseTime` off by day | Equal with 58c, except for level 0 of the reflections, at most rounding |
| Stars on the small GPU at 4K | Cost, for the chapter |

## Open

Nothing.
