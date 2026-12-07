# Presenter notes

The main talk is **15:30**. The reference slide is available for questions. Elapsed times mark when each slide should end. To replace a screenshot placeholder, save the capture as a PNG in figures/ using the filename shown on the slide, then rebuild.

| Segment | PDF pages | Time |
| --- | --- | --- |
| Context and objectives | 1–3 | 1:30 |
| Implementation | 4–17 | 11:45 |
| Discussion | 18–20 | 2:15 |

## Context and objectives · 1:30

**1 · Mesh Fracture in Godot · 0:15 · 0:15 elapsed**\
Introduce the project as a Godot extension that generates the pieces of a convex object at the moment it breaks.

**2 · Development environment (A native fracture extension for Godot) · 0:45 · 1:00 elapsed**\
Explain why a GDExtension fits the project. Godot loads the compiled shared library and sees a native node, while the geometry code can operate on Eigen matrices and call libigl. SCons builds and installs the binary for the demo. Mention the MIT license and the decision to stay outside libigl's copyleft modules.

**3 · Project objectives · 0:30 · 1:30 elapsed**\
Introduce the project as a sequence of geometry operations. Start by getting a mesh through the native extension, then use capped cuts to build closed Voronoi cells. Collision contact shapes the pattern, and the final pieces carry exterior and interior UVs into the simulation.

## Implementation · 11:45

**4 · Mesh conversion (From Eigen matrices to Godot meshes) · 0:55 · 2:25 elapsed**\
Explain how the conversion transfers positions and triangle indices and reverses the winding to match Godot's convention. Godot's single index selects all vertex attributes, so the renderer needs separate vertices when neighboring faces need different normals. Point out the difference between the two cube screenshots.

**5 · Plane clipping (Plane clipping leaves an open boundary) · 1:00 · 3:25 elapsed**\
Walk an edge from one endpoint to the other. A sign change means there is a hit along the segment. When one triangle vertex survives, the clipped polygon is a triangle. When two survive, it is a quad. The polygon fan reconstructs the exterior faces and leaves the new boundary open. A wireframe problem during this milestone traced back to Godot node initialization.

**6 · Plane clipping (The plane cut in Godot) · 0:25 · 3:50 elapsed**\
Point to the clipped triangle in the diagram, then compare the shape of the solid cube with the cut triangles visible in wireframe.

**7 · Watertight caps (A watertight cut shares its boundary) · 1:10 · 5:00 elapsed**\
The cut leaves an opening. Follow the open edges on the cut plane to find its rim, then fill it with triangles. Point to the thick outline in the diagram. Every edge on that outline connects one cap triangle to one triangle from the clipped surface. The code shares intersection vertices between neighboring triangles and orients the cap triangles outward.

**8 · Watertight caps (Three ways to triangulate the same cap) · 1:10 · 6:10 elapsed**\
Explain what an ear is and why a triangle containing another boundary vertex is rejected. The first Delaunay implementation used libigl intrinsic flips and stalled during a 64-seed sweep. The current planar implementation bounds the number of flips. A fan can be cheap when its first origin works, but collinear vertices can invalidate an origin. Save the timing results for the discussion.

**9 · Watertight caps (Inspecting the cap in wireframe) · 0:25 · 6:35 elapsed**\
Use the solid view to identify the cap. In wireframe, trace the boundary and point out how the cap triangles meet the exterior along the same edges.

**10 · Convex Voronoi fracture (A Voronoi cell is a series of capped cuts) · 1:15 · 7:50 elapsed**\
For uniform seeds, connect each shell triangle to an interior point and select a tetrahedron in proportion to its volume. The impact mode can replace that uniform candidate with a Gaussian sample around the hit. Cell construction then uses the same bisectors for either type of seed. Point to a shared face in the 3D example. Every point on its bisector plane is equally distant from the two seeds. Keep the side containing the active seed and repeat with its neighbors. Later cuts can shorten an earlier cap.

**11 · Impact-driven seed placement (Contact controls where the fragments get smaller) · 1:15 · 9:05 elapsed**\
Point to the half-cloud around the contact. The sampler proposes points, checks that they lie inside the convex mesh, and accepts the first one that passes. If 32 focused proposals fail, it keeps the uniform candidate. The Concentration setting lets the presenter tune how tightly the fragments cluster near the contact.

Math for questions. Let c be the contact point, n the unit outward normal of the selected face, and z a vector with three independent standard normal components. The proposal is p = c + σ[z − 2 max(0, z · n)n]. The reflection preserves the tangential components and gives inward depth σ|z · n|. The containment test accepts p if (p − a) · n ≤ 0 for every outward face normal n and a point a on that face. For a Concentration fraction C and bounding-box diagonal D, the probability of trying a focused seed is C and σ = (0.70 − 0.65C)D. At 80%, the focused probability is 0.8 and σ = 0.18D.

**12 · Impact-driven seed placement (Concentration changes fragment size near contact) · 0:25 · 9:30 elapsed**\
Open the presentation/videos folder in a separate player. Play Video 1 (01-impact-concentration-0.mp4), then Video 2 (02-impact-concentration-80.mp4). Compare where the smaller pieces appear. The runs use different random seeds.

**13 · Fragment physics (The cube breaks on floor impact) · 1:15 · 10:45 elapsed**\
A single contact impulse missed the 2 m drop during development because Jolt distributed the impulse across contacts. Take the magnitude of their vector sum and use the strongest contact as the focus point. Explain that the pre-contact motion comes from the previous physics step, because the breaking step can already include the floor response. Interpret the cross product as the sideways velocity a rotating body gives to a point off its center.

**14 · Fragment physics (A low drop stays intact) · 0:25 · 11:10 elapsed**\
Play Video 3 (03-low-drop.mp4), then Video 4 (04-high-drop.mp4) to explain the threshold. The low drop settles and the higher drop produces moving rigid pieces after contact.

**15 · Exterior UVs (Exterior UVs follow the original surface) · 0:50 · 12:00 elapsed**\
Point to the edge split in the diagram. Compute positions and UVs with the same interpolation parameter. Geometry welding can join coincident positions across the UV seam because attributes live on individual face corners. Different source surfaces also keep their material assignments.

**16 · Interior UVs (Interior faces share one UV projection) · 0:50 · 12:50 elapsed**\
The initial implementation gave each cut plane its own isometric mapping. The shared projection in mesh space gives matching positions the same UVs, preserving texture continuity along cap edges and across fragments. The trade-off is visible checker compression when a cap is almost edge-on to the projection.

**17 · Interior UVs (Reading the checker patterns on the fragments) · 0:25 · 13:15 elapsed**\
Trace the exterior checker to a cut edge, then inspect the cap checker. Point out the change in scale caused by the orientation of the shared projection.

## Discussion · 2:15

**18 · Discussion (Cube count) · 0:45 · 14:00 elapsed**\
Use 32 seeds per cube and ear clipping for this comparison. Show that accumulated work rises with cube count, while the displayed average per impact stays near 39–45 ms from 4 through 64 cubes. The 64-cube run recorded 2,847.97 ms total and 44.50 ms per impact. The total adds up fracture and body-creation work across callbacks. Avoid interpreting it as wall-clock time or a measured frame stall.

**19 · Discussion (Cap modes) · 0:50 · 14:50 elapsed**\
At 64 cubes and 32 seeds, fan and ear clipping were almost tied in the captured comparison. The second ear-clipping result, 44.50 ms per impact, shows why this is a snapshot rather than a ranking of the algorithms. The results include the full fracture and spawn path. There are also two earlier captures at 16 seeds. Ear clipping shows 64 of 64 cubes fractured, while Delaunay shows 63 of 64. Keep those out of the direct comparison.

**20 · Discussion (Implementation limits) · 0:40 · 15:30 elapsed**\
Synchronous fracture can stall a frame. One possible improvement is to generate geometry on worker threads and leave mesh and rigid-body creation on the main thread. Convex input remains a scope limit. For the interior, a procedural shader could sample a 3D pattern using shared mesh-space positions. Faces would sample the same pattern at shared edges and avoid the compression caused by a flat UV projection.
