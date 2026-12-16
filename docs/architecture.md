# Architecture

## Layers

```
app/      freelancer(.exe): command line, later the window and the game loop
engine/   library without any dependency upwards
  core/     files, path lookup, bounds-checked byte views
  assets/   one reader per file format (UTF, INI)
  data/     what the game is made of, built from assets (installation)
tests/    freelancer_test, format cases without game data and data cases with it
tools/    build and check scripts
```

Dependencies point downwards only: `data` uses `assets`, `assets` uses `core`. Shared code of the sister projects comes from [anvil](https://github.com/maluramichael/anvil), pinned to a tag in `CMakeLists.txt`.

## Data flow

`open_install` reads `EXE/Freelancer.ini`, finds the data folder and resolves every listed file without regard to case. Format readers take the bytes of one file and return plain values. A damaged file ends in an exception; every read goes through `ByteView`, which checks the bounds.

## Choices

- C++17 without `std::filesystem`: the v141 implementation imports functions that Windows XP does not have.
- No original code, hooks or DLLs. The game folder is read, never executed or written.
