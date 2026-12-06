# Godot Runtime Fracture

A C++ GDExtension for capped plane cuts and impact-driven Voronoi fracture of convex meshes in Godot.

## Build and run

Install Python, SCons, a C++ toolchain, and Godot 4.7 or later. From the repository root, initialize the dependencies and build the extension.

```sh
git submodule update --init --recursive
scons
```

The build copies the library into `project/bin/<platform>/`. Open `project/project.godot` in Godot and run the project, or run `scons run` with the compatible Godot executable on PATH. Restart Godot after rebuilding the native library.

## Demos

The project opens the plane-cut scene. Use **F2** to animate the cut planes, **WASD** to fly, and the **right mouse button** to look around. The cube works in a clean checkout. Add `project/utah_teapot.obj` and let Godot import it to see the teapot cut alongside the cube.

Press **F1** to switch between the plane-cut scene and the fracture demo. In the demo, click the blue cube to fracture it. In Impact and Physics modes, **Shift-click** applies a stronger hit.

| Key | Fracture lab action |
| --- | --- |
| **1** | Preview uniform Voronoi fragments |
| **2** | Preview fragments with impact-biased seeds |
| **3** | Spawn rigid fragments with Jolt Physics |
| **F2** | Toggle wireframe |
| **R** | Restore the cube |

## Extension API

- Use `DestructibleMesh.update_cut()` and `update_cuts()` to clip against world-space planes. Call `fracture()` or `fracture_at()` to generate source-local fragments from a closed, convex mesh, and `shatter()` to spawn rigid bodies. Set `interior_material` to give caps a separate material. [DestructibleMesh class reference](doc_classes/DestructibleMesh.xml)

Run `scons compiledb=yes compile_commands.json` to generate a compilation database, or `scons docs` to generate the Godot class reference source.
