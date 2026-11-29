# Native source

- `app/`: executable entry point.
- `core/`: game profiles, memory transport, and game scaling.
- `layout/`: layout loading and component expansion.
- `render/`: panel rendering and PNG support.
- `workshop/`: Workshop execution and file watching.

Install clang-format 19 (for example, `brew install clang-format` on macOS),
then run the following commands from the project root:

```sh
./build/native/retro-canvas-cli --workspace "$PWD" format
./build/native/retro-canvas-cli --workspace "$PWD" format --check
```

The formatter uses `.clang-format`. It controls code layout, not program behavior
or function responsibilities; review and refactor functions separately. The
compiler's warning checks remain enabled by CMake.
