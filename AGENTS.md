pdp11 or Pluto is a PDP-11/20 Emulator written in C++.

- `documents/` contains the KA11 CPU Manual.
- `src/` is the program source
  - `src/instructions` directory contains implementation of the ISA
- `tests/` directory should contain:
  - All tests as prompted to generate, run and output
  - A `main.cpp` file that compiles the tests
  - A `CMakeLists.txt` to use with CMake and compiling using this
  - Always use subdirectories to categorize tests.
- `llm/` for LLM suggested, associated, produced changes.

## Work Policy

1. Prioritize using `llm/`, and `tests/` directories for producing output, matching with source and testing. You are allowed to modify project source as well.

2. Make sure to work with git.

3. Always work defensively, making sure to document changes and revisit refactoring possibility after major changes.

4. Prefer running tool calls for gathering information than manual token wastage.

5. if no suitable option is available, do above things manually

6. Do not install new tools on your own without asking the user.

7. If installing new programs or grabbing things from the internet, keep them contained in the project directory.

8. WE are using modern C++, always prefer modern compile time features rather than offloading to runtime.
