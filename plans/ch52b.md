# Ch 52b: Finishing the Material

Status: done

## Goal

Every field that `Material` stores reaches the screen: alpha mode, cutoff, double-sided, AO, vertex colors. The one idea to keep: all passes that draw a shape must agree on it, so the decision lives in one shader file.

Started from the question which engine features the Sandbox and the book never show. The user asked to fix all findings before Chapter 53. There was no grill session: the decisions below are recommendations that were not asked one by one.

## Decisions

| Topic | Decision | Why |
|---|---|---|
| Place in the book | After 52 as 52b, not inside Part XII | Earlier diffs stay untouched, no renumbering |
| Alpha test | `alpha_test.glsl`, included by `defaultlit`, `gbuffer`, `depth_normal`, `shadow_depth`, `outline`. Cutoff 0 = keep all | One rule, no shader variants |
| Transparent | `Material::IsTransparent()`: Blend, or Opaque with `BaseColor.a < 1` | Stricter glTF rule would break the alpha slider of the panel |
| Shadow of blended surfaces | Cutoff 0.5 in the shadow pass | Otherwise the vase puts its own flowers into the shade. The shadow of the glass pane disappears |
| Culling | Back faces are culled unless `DoubleSided`, not in the shadow pass | What glTF expects |
| Vertex colors | RGB only | Alpha would be needed in all passes |
| `Material::Bind()` | Replaced by `BindAlpha()` | Nothing ever called it |
| `Ambient`, `Specular` of lights | Removed here, not in Ch 37 | Later diffs have them as context |
| Presets | The panel copies four values out of the factory's `PBRMaterial` | An entity stores a `Material` |
| `UnlitMaterial` | Stays a tool for own drawing code, the chapter says so | It has its own shader, the paths draw with a shared one |
| Model | Glass Vase with Flowers, CC0: mask, double-sided and blend in one file | The mask only trims edges, so the chapter adds a temporary leaf box |

## Results

RTX 5080, Linux, 2026-12-25.

- Ch 52 against 52b at 960x720 without vase, lamp and glass pane: three paths, SSAO and SSR on and off, instancing, outlines. At most 3 pixels differ. With the pane only its shadow differs.
- 15 seconds of random alpha modes, cutoffs, AO, deleting, disabling, path switches, comparison and render sizes from 1x1 to 1920x1080: no crash, no OpenGL error.
- GPU ms, start view, total: Forward 0.350, now 0.364, with vase 0.382. Deferred 0.368, 0.384, 0.395. Shadow pass 0.011 to 0.017.
- The book replays without failures. The reader's code builds after each step.
- No warnings with `-Wall -Wextra`.

Not tested: Windows, 4K, clicking the new controls by hand (the captures set the same values in code).

Retaken: `00-finished-scene.png`, `A-panels.png`.
