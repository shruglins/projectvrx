# Project VRX --- Technical Specification

**Document status:** Initial project specification\
**Version:** 0.1\
**Date:** 6 December 2026 (S5 scope added 20 December 2026)\
**Working title:** Project VRX

## 1. Project overview

Project VRX is a new, original arcade racing game inspired by the visual
style and accessible racing feel of *Virtua Racing*. The first target
platform is the Sega Saturn, with a possible Sega 32X port later.

The game will use a higher-detail low-polygon presentation and a more
convincing, Gran Turismo-style arcade driving model than the original
*Virtua Racing*. It is a new game, not a modification or redistribution
of the original game's executable or assets.

### Core goals

-   Develop a portable game and simulation core in C99.
-   Use fixed-point arithmetic in the target-platform simulation.
-   Prototype and tune gameplay on PC first.
-   Target Sega Saturn hardware using YAUL and the Saturn's VDP1/VDP2
    graphics hardware.
-   Keep the architecture portable enough to investigate a later Sega
    32X backend.
-   Build specialised vehicle dynamics rather than relying on a
    general-purpose rigid-body engine.
-   Create original tracks, vehicles, code and other game assets.

## 2. Confirmed design choices

  -----------------------------------------------------------------------
  Area                                Decision
  ----------------------------------- -----------------------------------
  Primary platform                    Sega Saturn

  Possible later platform             Sega 32X

  Development platform                PC first

  Programming language                C99

  Architecture                        Shared, cross-platform engine

  Physics style                       Realistic arcade, broadly Gran
                                      Turismo-inspired

  Graphics style                      Virtua Racing-inspired low-poly
                                      graphics with more detail

  Simulation arithmetic               Fixed-point on target hardware

  First prototype                     One car, one circuit, chase camera,
                                      playable lap
  -----------------------------------------------------------------------

## 3. Architectural principles

1.  **Portable core:** Game logic, physics, track data and AI must not
    depend on SDL, YAUL or console hardware headers.
2.  **Renderer abstraction:** PC, Saturn and possible 32X renderers
    implement the same engine-facing interface.
3.  **Deterministic simulation:** Use a fixed simulation timestep and
    controlled arithmetic.
4.  **Data-driven content:** Track and vehicle parameters should live in
    editable source data and be converted to compact runtime formats.
5.  **Profile before optimising:** Begin with a simple single-CPU Saturn
    implementation, then profile and consider SH-2 parallelism.
6.  **Keep the first scope small:** Prove vehicle handling and one
    complete lap before adding opponents or multiple tracks.

## 4. High-level engine architecture

``` text
                    GAME LAYER
       Race manager | Input | Camera | HUD
                 AI (later)
                       |
          +------------+------------+
          |                         |
       PHYSICS                    WORLD
  Vehicle dynamics             Track geometry
  Tyres and suspension         Surface properties
  Drivetrain                   Track boundaries
  Collision                    Checkpoints
          |                         |
          +------------+------------+
                       |
              SHARED MATH / DATA
       Fixed-point | Vectors | Matrices
       Trigonometry | Asset definitions
                       |
              RENDERER INTERFACE
       Camera | Visibility | Clipping
       Polygon submission | Materials
             /          |          \
            /           |           \
          PC          SATURN       32X
       SDL2/software   VDP1/VDP2   Framebuffer
```

The shared core should compile independently of all platform SDKs.
Platform-specific code belongs in `platforms/`.

## 5. Technology choices

  -----------------------------------------------------------------------
  Component                           Initial choice
  ----------------------------------- -----------------------------------
  Core language                       C99

  PC window/input/audio               SDL2

  Saturn SDK                          YAUL / libyaul

  Saturn graphics                     VDP1 and VDP2

  Saturn audio                        SCSP, through the selected
                                      SDK/tooling

  Saturn compiler                     SH-2 GCC toolchain supplied by the
                                      development environment

  PC build                            CMake

  Console builds                      Platform-specific
                                      makefiles/toolchain configuration

  Physics                             Custom vehicle dynamics

  Physics reference                   TinyPhysicsEngine for selected
                                      experiments, not as the main
                                      vehicle solver

  Testing                             PC unit tests, telemetry and
                                      deterministic regression tests
  -----------------------------------------------------------------------

Tooling and SDK versions should be pinned once the repository is
created. Confirm current YAUL build instructions and examples before
implementing the console backend.

## 6. Numeric model

The target simulation is intended to use signed 32-bit fixed-point
values, initially Q16.16 for many scalar quantities.

For Q16.16:

`real_value = fixed_value / 65536`

Proposed initial conventions:

-   Position: metres, Q16.16.
-   Velocity: metres per second, Q16.16.
-   Acceleration: metres per second squared, Q16.16.
-   Angular velocity: radians per second, Q16.16.
-   Angles: consider 16-bit wrapping turn units for storage and
    lookup-table indexing.
-   Matrix and vector calculations: fixed-point, with wider intermediate
    products.

**Implementation caution:** Q16.16 is a starting proposal, not a
universal representation for every quantity. Multiplication and division
should use 64-bit intermediates, explicit rounding and saturation/range
checks where appropriate. Validate precision and range with test cases.
Trigonometry should use tested lookup tables or carefully bounded
fixed-point approximations.

The PC development build may include a floating-point reference
implementation for comparison. The target fixed-point implementation
remains the authoritative version for console behaviour.

## 7. Simulation timing

Initial target:

-   Physics: 60 fixed updates per second, subject to Saturn profiling.
-   Saturn rendering: stable 30 FPS initial target.
-   Later investigation: 60 FPS rendering if the workload and hardware
    budget permit.
-   PC rendering: uncapped or display-synchronised, with interpolation
    between simulation states.

The simulation must not depend on rendering frame rate.

Use an accumulator-based fixed timestep on PC. On console, use hardware
timing and integer tick accounting rather than assuming floating-point
`double` timing is appropriate. If 60 Hz simulation is too expensive or
unstable on hardware, evaluate a 30 Hz simulation with appropriate
tuning.

## 8. Vehicle physics

### 8.1 Vehicle model

Use a specialised four-wheel vehicle model rather than a full
general-purpose rigid-body engine.

Initial vehicle state may include:

``` c
typedef struct {
    fx32 position[3];
    fx32 velocity[3];

    fx32 rotation[3];
    fx32 angular_velocity[3];

    fx32 engine_rpm;
    fx32 steering_angle;
    fx32 throttle;
    fx32 brake;

    fx32 wheel_speed[4];
    fx32 suspension_length[4];

    fx32 mass;
    fx32 yaw_inertia;
} Vehicle;
```

`fx32` is a project-defined fixed-point type. The exact coordinate
convention, angle convention, units and structure layout must be
documented before implementation.

### 8.2 Tyre forces

For each wheel:

1.  Determine the wheel contact point and its velocity.
2.  Resolve velocity into longitudinal and lateral components.
3.  Calculate longitudinal slip and slip angle.
4.  Calculate longitudinal and lateral tyre forces.
5.  Limit combined force using an approximate friction circle.
6.  Apply forces and moments to the chassis.

Initial lateral-force approximation:

`Fy = -cornering_stiffness * slip_angle`

Initial combined-force constraint:

`sqrt(Fx*Fx + Fy*Fy) <= friction_coefficient * normal_load`

The square root and force limiting must be implemented in a
fixed-point-safe way on target hardware. A simpler squared comparison or
lookup-based approximation may be preferable.

Later refinements may include nonlinear tyre curves, load sensitivity
and combined-slip behaviour.

### 8.3 Suspension

Begin with a simplified spring/damper model:

`Fs = spring_rate * compression + damping * compression_velocity`

Implement per-wheel suspension travel and normal load estimation. Add
full chassis pitch/roll and more detailed four-wheel contact only after
the basic vehicle is stable.

### 8.4 Drivetrain

Initial prototype:

-   Engine torque curve.
-   Automatic five-speed gearbox.
-   Differential approximation.
-   Engine RPM and gear state.
-   Throttle and brake inputs.

Later: selectable gear ratios, configurable differential behaviour,
engine braking and more detailed drivetrain losses.

### 8.5 Required handling characteristics

The vehicle should demonstrate:

-   Acceleration and braking weight transfer.
-   Understeer when entering corners too quickly.
-   Power oversteer when rear grip is exceeded.
-   Wheelspin under acceleration.
-   Reduced grip on grass and other low-grip surfaces.
-   Suspension response over uneven track sections.
-   Configurable handling through vehicle setup parameters (the four S5
    settings in section 15, Milestone 5).

## 9. Track and world representation

Represent the road as an ordered series of spline-based segments. Track
data should be shared by physics, rendering and AI to prevent
visual/collision disagreement.

Example initial data structure:

``` c
typedef struct {
    fx32 center[3];
    fx32 tangent[3];
    fx32 width;
    fx32 banking;
    fx32 elevation;
    fx32 friction;
    fx32 roughness;
    u16 surface_type;
} TrackSegment;
```

The runtime track system should generate or provide:

-   Left and right road edges.
-   Road surface polygons.
-   Curbs and barriers.
-   Terrain and collision boundaries.
-   Surface properties.
-   Checkpoints and lap timing.
-   A racing line for the AI, plus at most one secondary line for
    overtaking, both generated from the circuit (S5).

Initial editable surface types and tuning multipliers:

  Surface         Initial grip multiplier
  ------------- -------------------------
  Dry asphalt                        1.00
  Wet asphalt                        0.70
  Grass                              0.45
  Gravel                             0.55
  Kerbs                              0.85

These are gameplay tuning starting points, not measured physical
coefficients.

A small PC track editor is a recommended development tool. It should
edit spline control points, road width, banking, elevation, surface type
and checkpoints, then export a compact binary track format. The format
is chosen to suit the Saturn, so exported data is big-endian (SH-2 byte
order).

## 10. Rendering direction

### Visual target

-   Low-polygon 1990s arcade racing aesthetic.
-   More detailed cars, trackside objects and terrain than the original
    reference.
-   Flat shading as the baseline.
-   Selective textured polygons for cars, road markings and important
    objects.
-   Optional Gouraud shading where performance allows.
-   Readable road geometry and stable horizon presentation.

### Saturn renderer

Proposed responsibilities:

-   VDP1: 3D road, cars, scenery and polygon objects.
-   VDP2: sky/background layers and suitable HUD/background elements.
-   CPU-side visibility, clipping and polygon preparation.
-   Explicit polygon ordering/visibility strategy because the Saturn
    does not provide a conventional general-purpose Z-buffer.

Exploit the known structure of a racing track rather than attempting a
fully general 3D renderer. Render visible track sections in a controlled
order and use a simple object visibility system.

### Performance targets

  Item               Initial target
  ------------------ -------------------------------------------------
  Display mode       320 × 224, subject to SDK/video-mode validation
  Saturn rendering   Stable 30 FPS
  Simulation         Target 60 Hz, subject to profiling
  Player cars        1
  Track              1 compact closed circuit

The car and track rows are for the first Saturn build (Milestone 4).
Milestone 5 raises them to 6 cars (the player and 5 opponents) and adds an
off-road circuit; whether the Saturn can run that at these frame rates is not
known until it is measured.

These are design targets, not verified performance results. Actual
polygon throughput, memory use and frame timing must be measured on
emulator and real hardware.

## 11. Saturn CPU and hardware allocation

A possible later division of work:

  -----------------------------------------------------------------------
  Component                           Proposed responsibility
  ----------------------------------- -----------------------------------
  SH-2 Master                         Main game loop, physics, input,
                                      race state

  SH-2 Slave                          Selected geometry transformation,
                                      clipping or visibility work

  VDP1                                Polygon drawing

  VDP2                                Background and HUD layers

  SCU/DMA                             Transfers where beneficial and
                                      supported by the implementation

  SCSP                                Audio
  -----------------------------------------------------------------------

Do not assume that assigning work to both SH-2 processors automatically
improves performance. Begin with a single-CPU implementation, profile
bottlenecks, then introduce explicit job/data ownership and
synchronisation.

## 12. Memory planning

The Saturn has 2 MB of main RAM, but the game must share resources with
SDK/runtime code, graphics command lists, CD buffers, audio and
temporary data.

A preliminary planning envelope:

  Resource category               Initial planning allowance
  ----------------------------- ----------------------------
  Game and physics                                    256 KB
  Track and world data                                256 KB
  Working geometry                                    256 KB
  Game state and AI                                   128 KB
  Stack and temporary buffers                         128 KB
  Remaining allowance                                   1 MB

This is not a final memory map or guarantee of availability. Measure the
actual linker map and runtime allocations. Keep large assets on CD-ROM
and stream them where practical.

## 13. Proposed repository layout

``` text
vrx/
├── CMakeLists.txt
├── README.md
├── docs/
│   ├── specification.md
│   ├── coordinate_system.md
│   ├── fixed_point.md
│   └── track_format.md
├── engine/
│   ├── core/
│   ├── math/
│   ├── physics/
│   ├── world/
│   ├── graphics/
│   └── ai/
├── platforms/
│   ├── pc/
│   ├── saturn/
│   └── sega32x/
├── third_party/
│   └── tinyphysicsengine/
├── assets/
│   ├── cars/
│   ├── tracks/
│   └── textures/
├── tools/
│   ├── track_editor/
│   └── model_converter/
└── tests/
    ├── test_fixed.c
    ├── test_vehicle.c
    ├── test_tyres.c
    └── test_track.c
```

The `sega32x/` directory is reserved for a possible future backend; it
is not part of the first implementation milestone.

## 14. First playable prototype: VRX Prototype 01 --- Test Circuit

### Scope

Build a PC executable with:

-   One original four-wheel racing car.
-   One simple closed spline-based circuit.
-   Third-person chase camera.
-   Keyboard and controller input.
-   Throttle, brake and steering.
-   Automatic five-speed transmission.
-   Tyre friction and basic suspension.
-   Track boundary collision.
-   Flat-shaded low-poly graphics.
-   Speed, RPM, gear and lap-time HUD.
-   Debug telemetry.

### Debug telemetry

Display or log:

-   Vehicle speed.
-   Engine RPM and current gear.
-   Steering angle.
-   Each tyre's slip angle and longitudinal slip.
-   Suspension travel at each wheel.
-   Tyre force estimates.
-   Physics update time.
-   Rendering frame time.

### Prototype acceptance criteria

The prototype is considered successful when:

1.  The car can complete a full lap.
2.  Steering response is stable and tunable.
3.  Braking and acceleration produce observable weight transfer.
4.  Understeer and oversteer can be induced predictably.
5.  Grass produces a meaningful reduction in grip.
6.  Track boundaries prevent the car from driving indefinitely through
    the terrain.
7.  Physics tests run automatically on PC.
8.  The shared core builds without SDL or Saturn SDK dependencies.

Do not add AI opponents, multiple cars, multiple tracks or elaborate
scenery until these criteria are met.

## 15. Development milestones

### Milestone 1 --- Core mathematics

-   Define units and coordinate conventions.
-   Implement fixed-point arithmetic.
-   Implement vectors, matrices and rotations.
-   Implement trigonometric lookup tables.
-   Add unit tests and overflow checks.

**Exit criterion:** mathematical operations pass tests over the intended
racing-world ranges.

### Milestone 2 --- Vehicle simulation

-   Implement chassis state.
-   Implement four wheel contact points.
-   Implement steering and drivetrain.
-   Implement tyre forces.
-   Implement basic suspension.
-   Add a PC telemetry/debug view.

**Exit criterion:** a car can accelerate, brake, corner and slide in a
physics test environment.

### Milestone 3 --- PC renderer and track

-   Implement a simple polygon renderer.
-   Add spline-based track generation.
-   Add chase camera.
-   Add car model and basic scenery.
-   Add lap timing and HUD.

**Exit criterion:** a complete, playable lap on the test circuit.

### Milestone 4 --- Saturn port

-   Set up YAUL build environment.
-   Implement controller and timer integration.
-   Implement VDP1 polygon backend.
-   Add VDP2 background/HUD layers as appropriate.
-   Measure memory and frame timing.
-   Test on emulator and real hardware.

**Exit criterion:** a playable Saturn build with stable performance at
the selected target.

### Milestone 5 --- Racing features

-   5 AI opponents, so 6 cars in a race. They follow a racing line
    generated from the circuit and use at most one secondary line to
    overtake, similar to Gran Turismo 1 and 2.
-   Additional circuits: at least one second circuit, off-road, with
    uneven ground and loose surfaces. The total number is open.
-   Vehicle tuning, kept minimal. Four settings, each from 1 to 5 with a
    default of 3: steering speed, front suspension stiffness, rear
    suspension stiffness and tyre hardness.
-   Audio and sound effects.
-   Race modes and menus. The race modes are open; a circuit mode and an
    off-road mode, or two separate games, are being considered.

Details and open points: `docs/tasks/S5_racing_features.md`.

### Milestone 6 --- 32X feasibility study

-   Evaluate the shared simulation's CPU and memory cost.
-   Implement a 32X framebuffer renderer if feasible.
-   Reduce geometry and asset budgets as required.
-   Profile both SH-2 processors.
-   Decide whether a full port is worthwhile.

## 16. Testing and performance strategy

The PC build is the main rapid iteration environment, but it must not
conceal target-specific problems.

Required testing:

-   Fixed-point unit tests, including boundary and overflow cases.
-   Vehicle regression tests using repeatable input sequences.
-   Comparison against a floating-point reference model.
-   Track geometry and collision tests.
-   Determinism checks for repeatable simulation runs.
-   Per-frame CPU timing and memory accounting.
-   Saturn emulator testing followed by real-hardware profiling.

Record a small set of standard driving scenarios: straight acceleration,
straight braking, constant-radius corner, slalom, bump response and
low-grip surface. These become repeatable handling benchmarks.

## 17. Risks and open technical questions

  -----------------------------------------------------------------------
  Risk/question                       Mitigation or next action
  ----------------------------------- -----------------------------------
  Fixed-point precision and overflow  Establish numeric ranges and test
                                      with 64-bit intermediates

  Saturn performance at 60 Hz physics Profile early; retain a 30 Hz
                                      fallback

  VDP1 visibility and polygon         Build a track-specific visibility
  ordering                            pipeline

  Dual-SH-2 complexity                Start single-threaded; parallelise
                                      only measured bottlenecks

  Memory pressure                     Track linker/runtime memory from
                                      the first Saturn build

  Physics tuning                      Use telemetry and repeatable
                                      benchmark scenarios

  Saturn CPU time with 6 cars         Measure one car in Milestone 4;
                                      consider a lighter motion model
                                      for opponents

  32X constraints                     Treat as a separate feasibility
                                      milestone

  TinyPhysicsEngine fit               Use selectively; keep vehicle
                                      dynamics custom
  -----------------------------------------------------------------------

## 18. Immediate next tasks

The first coding iteration should do only the following:

1.  Create the repository and build a minimal C99 PC executable.
2.  Define `fx32`, conversion helpers and safe arithmetic operations.
3.  Implement fixed-point vector and matrix functions.
4.  Define world units, axes, handedness and angle conventions.
5.  Create a basic vehicle state and deterministic 60 Hz simulation
    harness.
6.  Add a simple straight-line acceleration/braking test.
7.  Add telemetry output and automated tests.

Do not begin with the Saturn renderer. First prove that the shared core
is numerically sound and that the vehicle can be simulated and tuned on
PC.

## 19. Reference projects and documentation

-   YAUL / libyaul: https://github.com/yaul-org/libyaul
-   YAUL examples: https://github.com/yaul-org/libyaul-examples
-   TinyPhysicsEngine: https://github.com/charlie-x/tinyphysicsengine
-   SDL: https://www.libsdl.org/
-   Virtua Racing 32X reverse-engineering reference:
    https://github.com/matiaszanolli/sega-vr-disasm
-   Virtua Racing Saturn track extraction reference:
    https://github.com/ppeltriaux/virtua-racing-extended

These are reference resources, not project dependencies unless
explicitly adopted and reviewed.

------------------------------------------------------------------------

## Summary

Project VRX will be an original C99 racing game with a portable
fixed-point simulation core, specialised four-wheel vehicle dynamics,
spline-based tracks and a low-poly arcade renderer. Development begins
on PC with one car and one test circuit. The first console target is
Sega Saturn through YAUL, with a 32X port considered only after the
Saturn version is proven.

The first priority is a reliable, measurable vehicle simulation---not
graphics, AI or content volume.
