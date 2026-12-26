# Sky system: decisions for several chapters

Status: order and technique decided. 58c, 58d and the clouds each need their own grill and plan

| # | Question | Decision | Why |
|---|---|---|---|
| 1 | Technique | Hillaire 2020 (Unreal), reduced: transmittance table, multiple scattering table, sky table that each pixel looks up (changed in the grill of 58c), a small cubemap for the image-based light. No fog over distance | Right colors from noon to twilight |
| 2 | What else | Time of day, stars and moon, flat clouds, volumetric clouds | All chosen by the user |
| 3 | Order | 58b Environment, 58c Atmosphere, 58d Day and Night, then 59. Clouds are two chapters next to Ch 92 | The visual break comes now, scene files wait for two chapters |
| 4 | Both kinds of clouds? | Yes: flat for the high thin ones, volumetric for the low thick ones | As Unreal and Horizon. Low quality uses only the flat ones |

Facts: the sun disk has 0.53 degrees, about 3 pixels of a cubemap with 512 per face. So the sky shader draws it, not the cubemap. This also keeps the sun out of the IBL, where it would count twice next to the `DirectionalLight`.

## For the grills to come

- 58c: done, see `plans/ch58c.md`
- 58d: short. Turning sun, stars, moon disk, moonlight as the one light with a shadow. The night color comes from 58c, so no other exposure is needed. Low sun with a shadow map that covers only a fixed box (closed in Ch 81), pause and time scale (Ch 63)
- Goal of the user for all of them: a base whose style people change in their projects, not a simulation
- Clouds: reuse of old frames exists only in `SSREffect`, which keeps one camera
