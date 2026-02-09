# CSC8508_Group_Project

## Building

A list of presets can be found in the `buildPresets` section of the `CMakePresets.json` file.
Notably:

- `windows-vs-x64`: Works best when compiling within Visual Studio
- `ps5`: Build for PS5

To generate the project for a preset run:

```
cmake --preset <preset-name>
```

E.g. for the visual studio x64 preset for Windows:

```
cmake --preset windows-vs-x64
```

The project can then be build using the following command with the same preset:

```
cmake --build --preset <preset-name>
```

Build artifacts can be found at `__output/<preset-name>/`.

The `windows-vs-x64` preset in Debug will build the PS5Starter project to `__output/windows-vs-x64/PS5Starter/Debug/PS5Starter.exe`

