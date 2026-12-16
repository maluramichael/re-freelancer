# Architecture

## Layers

```
app/      freelancer(.exe): command line, the viewer window, -check
engine/   library without any dependency upwards
  core/     files, path lookup, bounds-checked byte views, vector math, BMP output
  assets/   one reader per file format (UTF, INI, mesh, model, sphere, material, texture, resource DLL)
  data/     what the game is made of, built from assets (installation, ships, texts, universe, scenery)
  render/   a scene (list of draws, built from a model or a star system) and two renderers for it: software and Direct3D 9
  platform/ the window (Win32)
tests/    freelancer_test, format cases without game data and data cases with it
tools/    build and check scripts
```

Dependencies point downwards only: `render` and `data` use `assets`, `assets` uses `core`, `platform` uses the image type of `assets`. Shared code of the sister projects comes from [anvil](https://github.com/maluramichael/anvil), pinned to a tag in `CMakeLists.txt`.

## Data flow

`open_install` reads `EXE/Freelancer.ini`, finds the data folder and resolves every listed file without regard to case. Format readers take the bytes of one file and return plain values. A damaged file ends in an exception; every read goes through `ByteView`, which checks the bounds.

## Drawing

`model_scene` turns a model and its materials into a `Scene`: vertices, indices, texture, colour and world matrix per draw, one view, one projection, one light. `system_scene` puts all bodies of a `Scenery` into one scene, placed in the world, with the sun at the origin as the light. A planet is built by `load_sphere` as an ordinary model, so nothing downstream knows about planets. Both renderers take the same scene, so a test compares their pictures pixel by pixel with a small tolerance. The software renderer is the fallback with GDI output and the reference that runs everywhere. `d3d9.dll` is loaded at run time.

The window stays hidden when `FREELANCER_BACKGROUND` is set. Tests drive it with window messages.

## Choices

- C++17 without `std::filesystem`: whether the v141 implementation runs on Windows XP has not been checked.
- No original code, hooks or DLLs. The game folder is read, never executed or written.
