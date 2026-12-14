TextData and BinaryIpl source from [openSA at 4ec5242](https://github.com/LakoMoor/openSA/tree/4ec5242c8cbdb628566ea6459d2658b4b40c0d3f/sa_port/src), copyright LakoMoor under the accompanying MIT notice. Source headers attribute layouts to observation of original executables and the car-generator layout to gta-reversed. This import contains parser source only. Aura adds stream entry points, checked integer and placement float conversion, binary count checks, and bounded inputs. Desktop viewer, game assets, executables, game logic and code of unresolved provenance are excluded.

ColBounds was added from the same pinned revision. Aura uses the COL2/3/4 triangle tables and tightens their vertex extent to end before the face table. Original game collision data is supplied separately by the owner.

The ANP3 IFP reader also comes from the pinned openSA revision. Aura adds a size-bounded clip adapter and its own pose sampler. No animation data is bundled.

`Handling.h/.cpp` and `VehiclePhysics.h/.cpp` are imported from the same MIT revision. The rigid-body implementation remains under the `vp` namespace and is compiled as an isolated library so Aura's existing vehicle controller remains unchanged until an adapter is validated against lawful handling data.

`Timecyc.h/.cpp` and `WaterDat.h/.cpp` are imported from the same MIT revision as isolated environment-data components. They parse user-provided `timecyc.dat` and `water.dat`; no game assets are bundled.

`PathNodes.h/.cpp` and `PopCycle.h/.cpp` are imported from the same pinned MIT revision. PathNodes loads bounded `nodesN.dat` navigation areas; PopCycle parses population schedules and car groups. They remain data/runtime services and do not bundle game data.

`AudioBank.h/.cpp`, `RadioStream.h/.cpp` and `stb_vorbis.c` are imported from the same pinned revision. `stb_vorbis` is the public-domain single-file decoder by Sean Barrett (upstream notice retained). Aura links the decoder once through RadioStream and exposes loading/track selection through GameplaySession; platform playback remains a host responsibility.
