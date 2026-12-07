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

The project opens the plane-cut demo. The cube works in a clean checkout. Add the optional teapot at `project/utah_teapot.obj` and let Godot import it to see both meshes cut together.

| Key | Action |
| --- | --- |
| **F1 / F2 / F3** | Open Plane Cuts / Fracture / Benchmark |
| **1** | Toggle wireframe |
| **R** | Reset the current demo |
| **2** | Start or pause the cut planes, or run the benchmark |
| **WASD / Right-click** | Fly / Toggle mouse look |

In the fracture demo, set Drop Height and press **2** or click **Drop cube**. The cube breaks when the floor collision exceeds the impact threshold. A low drop leaves it intact. Press **R** to reset and try another height. Cells sets the piece count, and Concentration ranges from uniform seeds at 0% to a tight cluster near the contact at 100%. Use **WASD** and **right-click** to inspect the fragments with the fly camera.

The benchmark sliders set the cube count from 1 to 64 and the seeds per cube from 2 to 128. Press **2** or click **Drop cubes** to release the grid onto the floor. Seed placement is biased toward each cube's strongest floor contact, with a distinct random seed tied to its grid index. The timing covers fracture generation and rigid-body creation. It excludes the fall, physics simulation steps, and rendering. Press **R** to reset. Use **WASD** to fly around the grid and **right-click** to toggle mouse look.

## Extension API

- Use `DestructibleMesh.update_cut()` and `update_cuts()` to clip against world-space planes. Call `fracture()` or `fracture_at()` to generate source-local fragments from a closed, convex mesh, and `shatter()` to spawn rigid bodies. Set `interior_material` to give caps a separate material. [DestructibleMesh class reference](doc_classes/DestructibleMesh.xml)

Run `scons compiledb=yes compile_commands.json` to generate a compilation database, or `scons docs` to generate the Godot class reference source.
