# Ch 42c: Alpha and Double-Sided Surfaces

Status: done

## Goal

The parts of a glTF material that decide about the shape of a surface: alpha mode, cutoff and double-sided. The one idea to keep: all passes that draw a shape must agree on it.

Started from the question which engine features the Sandbox and the book never show. There was no grill session: the decisions below are recommendations that were not asked one by one.

## Decisions

| Topic | Decision | Why |
|---|---|---|
| Place in the book | Right after 42b | The next step for the same material. Part XII then writes its passes with it from the start |
| Alpha test | A function `TestAlpha()` in each shader that draws the shape. Cutoff 0 = keep all | One rule, no shader variants. Chapter 47 introduces `#include` and moves it to `alpha_test.glsl` |
| Transparent | `IsTransparent()`: Blend, or Opaque with an alpha below 1 | Stricter glTF rule would break the alpha slider of the panel |
| Shadow of blended surfaces | Cutoff 0.5 in the shadow pass | Otherwise the vase puts its own flowers into the shade. The shadow of the glass pane disappears |
| Culling | Back faces are culled unless `DoubleSided`, not in the shadow pass | What glTF expects |
| Home of `BindAlpha()` | `SceneObject`, from Chapter 52 on `Material` | `SceneObject` has its own copy of the fields until then |
| Model | Glass Vase with Flowers, CC0: mask, double-sided and blend in one file | The mask only trims edges, so the chapter adds a temporary leaf box |

Related pieces that are taught elsewhere: vertex colors in the lit shader and lights with one color (37), presets in the panel (42), the AO factor (42b).
