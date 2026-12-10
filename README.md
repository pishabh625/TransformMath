# Transform Math

An Unreal Engine editor plugin that makes the **Details → Transform** fields do arithmetic per object.

Select several actors whose Location, Rotation or Scale differ, type `+10`, `*2`, `/4`, `-5` or `%360` into a
field, and each actor's **own** value is updated. Without the plugin the field shows "Multiple Values" and
typing a number overwrites every actor with the same number.

![Operator cheat sheet with two actors](docs/images/operators.svg)

| You type | Each selected actor becomes |
|----------|-----------------------------|
| `+100`   | its value + 100 |
| `-5`     | its value − 5 (only when the selected values differ; with equal values `-5` sets −5, as in stock Unreal) |
| `*2`     | its value × 2 |
| `/4`     | its value ÷ 4 |
| `%360`   | its value mod 360 |
| `+2*3`   | its value + 6 (the operand can be an expression) |
| `50`     | set to 50 (unchanged stock behaviour) |

Dividing or taking the modulo by zero is rejected with a log warning and changes nothing.

![Before and after: the same +50 with and without the plugin](docs/images/before-after.svg)

New here? Read the friendly version: **[Why this exists](docs/WHY.md)**.

## See it

Select several actors that differ and the stock panel shows **Multiple Values**. That is exactly where the plugin
steps in:

![Two actors selected: the Transform fields show Multiple Values](docs/images/multiple-values.png)

Type an operator and a number, press Enter:

![Typing +100 into the Location X field of two selected actors](docs/images/typing-operator.png)

Everything else looks like the stock Transform section you already know:

![The Transform section for one actor](docs/images/transform-panel.png)

![The Location dropdown with Relative and World](docs/images/location-dropdown.png)

## Features

- Works in the normal Details panel; the Transform section looks and behaves like the stock one
  (axis colours, reset arrows, scale lock, Relative/World dropdown, Mobility row, slider drag).
- Location, Rotation and Scale, each axis independently.
- One undo step per edit, however many actors are selected.
- Selected components take priority over their actors.
- Right-click a row for **Copy** / **Paste** (works on every selected object), and on Scale for **Mirror X / Y / Z**.
- Also adds a dockable **Transform Math** panel (Window → Developer Tools → Misc) with explicit channel,
  operator, axis and World-space controls.
- Editor-only module: nothing is added to packaged games.

## Install

**From source (any project):**

1. Copy this folder to `<YourProject>/Plugins/TransformMath/`.
2. Right-click the `.uproject` → *Generate Visual Studio project files*, then build the editor target
   (a C++ project and a compiler are required), or open the project and accept the rebuild prompt.
3. Enable *Transform Math* under Edit → Plugins → Editor, then restart.

**Pre-built:** download the zip for your engine version from the Releases page and unzip it to
`<YourProject>/Plugins/` (or `<Engine>/Engine/Plugins/Marketplace/` for all projects).

**Build a distributable package yourself:**

```powershell
& "<Engine>\Engine\Build\BatchFiles\RunUAT.bat" BuildPlugin -Plugin="<path>\TransformMath.uplugin" -Package="<out>\TransformMath" -TargetPlatforms=Win64
```

## Usage

1. Select two or more actors in the viewport or Outliner.
2. In Details → Transform, click a field, type an operator and a number, press Enter.
3. `Ctrl+Z` undoes the whole edit. (Selection clicks are separate undo steps in Unreal.)

The Location / Rotation / Scale dropdowns offer *Relative* and *World*; the lock beside Scale scales the other
axes by the same factor.

### Turning the replacement off

The plugin hides the stock Transform section and shows its own. To get the stock section back without
disabling the plugin, run in the editor console:

```
TransformMath.ReplaceNativeTransform 0
```

(The dockable panel keeps working.)

## Compatibility

- Developed and tested on **Unreal Engine 5.8**, Windows (Win64) only. Other platforms are untested.
- Not tested on 5.5–5.7; the Details hook uses `OnExtendActorDetails` and `FMobilityCustomization`, which may
  differ between versions.

## Known limitations

- Mobility always offers Static / Stationary / Movable; stock Unreal restricts the choices for some actor types.
  The code that decides this is not in the engine headers, so it could not be copied faithfully.
- Rotation arithmetic is done on the Roll / Pitch / Yaw numbers you see in the fields, exactly like typing maths into a stock rotation field (by design). It is not a rotate-by-angle operation, so `*` and `/` across several axes can give surprising orientations.
- The scale lock keeps each object's own proportions rather than matching stock behaviour exactly.
- Another plugin that restyles Details widgets can leave the Details panel blank in 5.8; disable it to use this one.

## How it works

![What happens when you press Enter](docs/images/how-it-works.svg)

The plugin registers a handler on the public `OnExtendActorDetails` delegate, hides the stock Transform category
(`TransformCommon`) and adds its own rows. The numeric boxes use a custom type interface that spots a leading
operator while parsing, remembers it, and on commit applies it to every selected object instead of writing one
shared value. The arithmetic lives in `TransformMathCore` and is covered by the `TransformMath.Apply`
automation test (`Automation RunTests TransformMath`).

## Contributing

Issues and pull requests are welcome. Please run the automation test before submitting.

## License

[MIT](LICENSE)
