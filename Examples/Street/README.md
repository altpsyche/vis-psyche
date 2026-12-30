# The Street

A street at night, as an example for the VizPsyche engine. Walk through it with **W A S D** and the mouse. **Shift** runs, **F** uses the switch that you are near, and **Escape** lets go of the mouse. A click takes it back.

Open `Street.vizproject` in the editor and press **F5**. The code is in `src/Street.cpp`:

| Component | What it does |
|---|---|
| `Walker` | The player. Walks, looks around, and stops in front of a closed barrier |
| `Switch` | Sends a message to another entity if the player presses F near it |
| `Barrier` | Opens when it gets the message, waits, and closes |
| `Lamp` | Goes on and off when it gets the message |
| `Spin` | Turns the duck |

## Models and Textures

All of them are from [Poly Haven](https://polyhaven.com) (CC0). They are part of the download of this example, but not of the repository. If you have cloned the repository, download each of them as glTF with 1K textures, and unpack it into a folder with its name in `assets/polyhaven`:

[cobblestone_floor_04](https://polyhaven.com/a/cobblestone_floor_04), [concrete_pavement](https://polyhaven.com/a/concrete_pavement), [modular_factory_facade](https://polyhaven.com/a/modular_factory_facade), [modular_urban_apartments_facade](https://polyhaven.com/a/modular_urban_apartments_facade), [rubber_duck_toy](https://polyhaven.com/a/rubber_duck_toy), [street_lamp_01](https://polyhaven.com/a/street_lamp_01), [utility_box_01](https://polyhaven.com/a/utility_box_01)
