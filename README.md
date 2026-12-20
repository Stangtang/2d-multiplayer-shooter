# Multiplayer Shooter

A top-down 2D multiplayer shooter built with raylib and ENet.
Supports up to eight players by default. To change the player limit, modify `server::max_peers` in [networking.h](src/inc/networking.h).

## Dependencies

- Raylib is downloaded automatically during the build process.
- ENet is included in the repository.

## Supported Platforms

- Windows
- Linux
- macOS

## Building

1. Navigate to the `build` directory.
2. Run the appropriate command for your platform.

   | Platform | Command |
   |----------|---------|
   | Windows  | `./premake5.exe gmake` |
   | Linux    | `./premake5 gmake` |
   | macOS    | `./premake5.osx gmake` |

3. Return to the project root.
4. Run `make`.

## Build Output

Build artifacts are located in the `bin/` directory.
