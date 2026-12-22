# Software Requirements Specification

## Gunsmith: Procedural Rifle Generation and Customization Workbench

| Field | Value |
|---|---|
| Document | Software Requirements Specification (IEEE 830 structure) |
| Product | Gunsmith |
| Version | 2.0 |
| Date | 2026-12-22 |
| Tracks | DSA Complex Computing Problem, Software Requirements Engineering |
| Status | Baseline for semester release |

**Revision history**

| Version | Date | Change |
|---|---|---|
| 1.0 | 2026-12-13 | First baseline. |
| 2.0 | 2026-12-22 | Stakeholder requests: keyboard shortcuts in text fields (FR-21, UC17, TC-32) and unselecting a component by clicking empty space (FR-22, UC18, TC-33). Added harness tests TC-34 to TC-36. Corrected AC-09.1, AC-09.2, AC-14.2, TC-08, TC-12, TC-27, and the program names. Updated Sections 1.2, 2.2, 3.4 to 3.7, 3.9, 4, 5.1, 5.2, 5.7, 7, and Appendix E. |

---

## Table of Contents

1. [Introduction](#1-introduction)
   1.1 [Purpose](#11-purpose)
   1.2 [Scope](#12-scope)
   1.3 [Definitions, Acronyms and Abbreviations](#13-definitions-acronyms-and-abbreviations)
   1.4 [References](#14-references)
   1.5 [Overview](#15-overview)
2. [General Description](#2-general-description)
   2.1 [Product Perspective](#21-product-perspective)
   2.2 [Product Function Summary](#22-product-function-summary)
   2.3 [User Characteristics](#23-user-characteristics)
   2.4 [General Constraints](#24-general-constraints)
   2.5 [Assumptions and Dependencies](#25-assumptions-and-dependencies)
3. [Specific Requirements](#3-specific-requirements)
   3.1 [Priority Scheme](#31-priority-scheme)
   3.2 [Business Requirements](#32-business-requirements)
   3.3 [System Requirements](#33-system-requirements)
   3.4 [Functional Requirements](#34-functional-requirements)
   3.5 [External Interface Requirements](#35-external-interface-requirements)
   3.6 [Performance Requirements](#36-performance-requirements)
   3.7 [Design Constraints](#37-design-constraints)
   3.8 [Attributes](#38-attributes)
   3.9 [Other Requirements](#39-other-requirements)
4. [Requirements Traceability Matrix](#4-requirements-traceability-matrix)
5. [UML and Design Diagrams](#5-uml-and-design-diagrams)
6. [Appendices](#6-appendices)
   A [CSV Schemas](#appendix-a-csv-schemas)
   B [Part Dependency Rules](#appendix-b-part-dependency-rules)
   C [Dimension Ranges and Fit Constraints](#appendix-c-dimension-ranges-and-fit-constraints)
   D [Export File Structure](#appendix-d-export-file-structure)
   E [Test Cases](#appendix-e-test-cases)
7. [Index](#7-index)

---

## 1. Introduction

### 1.1 Purpose

This Software Requirements Specification (SRS) defines the functional and non-functional requirements of Gunsmith, an offline desktop tool that procedurally generates modular rifles and rifle parts from a seed, fits the parts to one another, previews the result in 3D, persists parts and whole guns in CSV files, and exports models as GLB and OBJ files.

The document serves two purposes. It is the requirements baseline for the DSA Complex Computing Problem implementation, and it is the Software Requirements Engineering portfolio artifact against which UML diagrams, MoSCoW priorities, the Requirements Traceability Matrix (RTM), and the verification test suite are checked.

Intended audience:

- The two-member development team, who implement and verify the system.
- The DSA Lab instructor, who grades the data-structure implementation against the requirements in Section 3.4 and the test cases in Appendix E.
- The SRE instructor, who grades requirement quality, traceability (Section 4), and UML coverage (Section 5).
- Studio users (artists, technical artists, gameplay developers) who need to know what the tool does and does not do.

### 1.2 Scope

**Product name**: Gunsmith.

**What the product does**

Gunsmith is a single-window C++17 desktop application built on raylib. It:

1. Generates a complete rifle, or a single rifle part, from a text seed. The same seed always produces the same result.
2. Models a rifle as ten components: Muzzle device, Barrel, Handguard, Optic, Receiver, Stock, Foregrip, Magazine, Trigger, and Grip. Five are required (Receiver, Barrel, Magazine, Trigger, Grip); five are optional.
3. Resizes each component so that it fits the component it mounts on, and blocks equipping a component whose prerequisite part is absent.
4. Shows the rifle in an interactive 3D viewport with click-drag orbit, scroll zoom, camera reset, and an Explode toggle that separates all components for inspection.
5. Lets the user recolor individual components, undo and redo up to 50 edits, clear the configuration, save parts and whole guns, list, sort, search, load, compare, and delete saved items.
6. Exports the assembled rifle or any single part as a glTF 2.0 binary (.glb) file and as a Wavefront (.obj) file with a material (.mtl) file, to a user-specified path, for use in Blender and other 3D tools.
7. Supports select all, copy, cut, and paste shortcuts in every text field.
8. Stores all persistent data in plain CSV files, including developer-editable configuration for part dimension ranges and compatibility rules.

**What the product does not do**

Gunsmith is not a game. It has no playable combat, no ballistics or physics simulation, no AI, no weapon performance statistics, no multiplayer or networking, no user accounts, and no internet access. It does not read external 3D model files; all geometry is built from part dimensions.

**Benefits, objectives, and goals**

- Give a game studio a lightweight asset pipeline that produces varied, consistent rifle models without hand-modelling every combination.
- Guarantee that generated parts always assemble cleanly, so exported models need no manual repair.
- Keep the implementation small and legible by building the core on hand-written data structures: an N-ary tree, an AVL tree, dual stacks, a doubly linked list, and sorting, with no third-party engine.
- Provide a verifiable core that runs and is tested without a window, so correctness does not depend on the graphical layer.

### 1.3 Definitions, Acronyms and Abbreviations

| Term | Definition |
|---|---|
| AVL tree | Self-balancing binary search tree in which the heights of the two child subtrees of any node differ by at most one. Used as the saved-part catalogue index. |
| Assembled layout | The normal view in which every component sits at its mount position. |
| Bore axis | The front-to-back line through the Receiver along which Stock, Receiver, Handguard, Barrel, and Muzzle are chained. |
| Catalogue | The set of saved parts, indexed by part ID in the AVL tree and persisted in `parts.csv`. |
| Component, Part | One of the ten rifle elements listed in FR-01. The terms are interchangeable. |
| Connector | The rectangular cross-section (height by width) at the face where one part meets another. The fit pass equalises connectors at every joint. |
| CSV | Comma-separated values text file, UTF-8, one record per line, first line a header. |
| Dual stacks | Two stacks, undo and redo, holding edit commands. |
| EditCommand | Record of one reversible edit: slot, previous part ID, new part ID, previous color, new color. |
| Exploded layout | The view in which every component is translated away from its mount so all parts are visible separately. |
| Fit pass | The algorithm that walks the weapon tree and resizes connectors so neighbouring parts match. |
| FNV-1a | Fowler-Noll-Vo hash, variant 1a, 64-bit. Converts seed text to an integer. |
| GLB | glTF 2.0 binary container: a 12-byte header, a JSON chunk, and a binary buffer chunk. |
| glTF | GL Transmission Format, Khronos Group 3D asset format, version 2.0. |
| Hanger | A part mounted on the top or bottom of a spine part: Optic, Magazine, Trigger, Grip, Foregrip. |
| MoSCoW | Priority scheme: Must, Should, Could, Won't. |
| MTL | Wavefront material library file accompanying an OBJ file. |
| N-ary tree | Tree in which a node may have more than two children. The weapon tree: Receiver root, each part node with Front, Back, Top, and three Bottom child pointers. |
| OBJ | Wavefront OBJ, plain-text 3D geometry format. |
| Orbit | Camera motion that rotates around a fixed target point. |
| Part ID | Unique positive integer assigned to a saved part. AVL key. |
| PRNG | Pseudo-random number generator. Gunsmith uses xorshift64\*. |
| raygui | Immediate-mode GUI header library for raylib. |
| raylib | C library for windowing, input, 2D and 3D rendering. Version 5.x. |
| Required part | Receiver, Barrel, Magazine, Trigger, Grip. A rifle is not valid without all five. |
| RTM | Requirements Traceability Matrix. |
| Seed | Any text entered by the user. Hashed to a 64-bit integer that initialises the PRNG. |
| Slot | The position in the weapon tree a component occupies. Each of the ten component types has exactly one slot. |
| Spine | The doubly linked chain along the bore axis: Stock, Receiver, Handguard, Barrel, Muzzle. |
| SRE | Software Requirements Engineering. |
| SRS | Software Requirements Specification. |
| Unit | Model length unit. One unit is one millimetre in exported files. |
| Workbench | The main screen: 3D viewport plus controls. |

### 1.4 References

1. Gunsmith Project Specification (raylib), combined DSA CCP and SRE project proposal, PDF, 2026.
2. Team requirement list: Business, System, Functional, and Non-Functional Requirements with RTM, December 2026.
3. Handwritten requirement notes R1 to R12 and exploded-view sketch (IMG 1), December 2026.
4. CustomX prototype source: `gun.h`, `main.cpp`, `globals.h`, `build.bat`, and `rifle_parts_side_view.png`.
5. IEEE Std 830-1998, IEEE Recommended Practice for Software Requirements Specifications.
6. Khronos Group, glTF 2.0 Specification, https://registry.khronos.org/glTF/specs/2.0/glTF-2.0.html
7. Wavefront OBJ and MTL file format descriptions.
8. raylib 5.x API reference, https://www.raylib.com/cheatsheet/cheatsheet.html
9. raygui header library, https://github.com/raysan5/raygui
10. Fowler-Noll-Vo hash, http://www.isthe.com/chongo/tech/comp/fnv/
11. Vigna, S., "An experimental exploration of Marsaglia's xorshift generators, scrambled", 2016 (xorshift64\*).
12. Mermaid diagram syntax, https://mermaid.js.org/

### 1.5 Overview

Section 2 describes the product in context: its position as a self-contained desktop tool, its functions, its users, its constraints, and its assumptions. Section 3 states the requirements. It opens with the MoSCoW priority scheme, then lists business requirements (BR), system requirements (SR), functional requirements (FR) with acceptance criteria, external interfaces, performance, design constraints, quality attributes, and other requirements (NFR). Section 4 is the Requirements Traceability Matrix linking every requirement to a priority, a design artifact, and a test case. Section 5 holds the UML and design diagrams in Mermaid source. The appendices give the CSV schemas, the part dependency rules, the dimension ranges and fit constraints, the export file structures, and the test case catalogue. The index closes the document.

Requirement identifiers follow the pattern `BR-nn`, `SR-nn`, `FR-nn`, `NFR-nn`, test cases `TC-nn`. Where a functional requirement originates from a handwritten note, its source `R#` is cited in the requirement's Source field.

---

## 2. General Description

### 2.1 Product Perspective

Gunsmith is independent and self-contained. It is not a component of a larger system and has no runtime dependency on any other application or service. Its only external interactions are through files on the local disk:

- It reads and writes CSV files in its own data folder.
- It writes GLB and OBJ/MTL files to a user-chosen folder.
- Third-party tools such as Blender read the exported files. Gunsmith never reads them back.

**Principal external interfaces**

| Interface | Direction | Form |
|---|---|---|
| User interface | In and out | Single raylib window, mouse and keyboard |
| Data files | In and out | `parts.csv`, `guns.csv`, `gun_parts.csv` in `data/` |
| Configuration files | In | `part_types.csv`, `rules.csv` in `data/` |
| Export files | Out | `.glb`, `.obj`, `.mtl` in a user-chosen folder, default `exports/` |
| Log | Out | `gunsmith.log` in the working directory and the console |

**Hardware and peripheral equipment**

| Item | Requirement |
|---|---|
| CPU | Any x86-64 desktop or laptop processor |
| GPU | OpenGL 3.3 capable, integrated graphics sufficient |
| RAM | 512 MB free |
| Disk | 50 MB for the application, CSV data, and exports |
| Display | 1200 by 600 pixels minimum, the fixed window size |
| Input | Three-button mouse with scroll wheel, keyboard |
| Network | None |

**Block diagram**

```mermaid
flowchart TB
    subgraph App["Presentation layer (raylib, raygui)"]
        Screens["Screen state machine<br/>Workbench, Library, Compare"]
        Viewport["Viewport3D<br/>orbit camera, explode layout"]
        Widgets["UI widgets and Theme"]
        MeshBuilder["Mesh uploader<br/>core geometry to raylib Mesh"]
    end
    subgraph Core["Core engine (pure C++17)"]
        Workbench["Workbench facade<br/>equip, strip, recolor, undo, redo, clear, explode"]
        WeaponTree["WeaponTree<br/>N-ary tree of Gun_Part"]
        AVL["AttachmentAVL<br/>saved-part catalogue by part ID"]
        History["HistoryStacks<br/>undo and redo, capacity 50"]
        GunList["LoadoutList<br/>doubly linked list of saved guns"]
        Gen["Generator<br/>FNV-1a hash, xorshift64*, dimension roll"]
        Fit["FitPass<br/>connector matching, dependency check"]
        Geom["Geometry<br/>parametric boxes and prisms"]
        Sort["Sort<br/>insertion sort by name, type, ID"]
    end
    subgraph Storage["Storage layer"]
        CSV["CsvStore<br/>read, validate, write"]
        Export["Exporters<br/>GlbWriter, ObjWriter"]
    end
    subgraph Disk["Local disk"]
        DataFiles[("data/*.csv")]
        ExportFiles[("exports/*.glb, *.obj, *.mtl")]
        Log[("gunsmith.log")]
    end
    Harness["Console test harness"]

    Screens --> Workbench
    Viewport --> Workbench
    MeshBuilder --> Geom
    Workbench --> WeaponTree
    Workbench --> AVL
    Workbench --> History
    Workbench --> GunList
    Workbench --> Gen
    Workbench --> Fit
    Gen --> Fit
    Fit --> WeaponTree
    Workbench --> Sort
    Workbench --> CSV
    Workbench --> Export
    Export --> Geom
    CSV --> DataFiles
    Export --> ExportFiles
    Workbench --> Log
    Harness --> Workbench
    Harness --> CSV
    Blender["Blender or other 3D tool"] -. reads .-> ExportFiles
```

Dependencies point downward only. The presentation layer depends on the core and storage. The core depends on nothing but the C++17 standard library. The storage layer depends on the core types. The console harness links the core and storage without the presentation layer.

### 2.2 Product Function Summary

Functions are grouped as the user meets them.

**Generate**

- Enter any text as a seed, or leave it blank for a random seed, and generate a complete rifle.
- Generate a single part of a chosen type into its slot, keeping the rest of the rifle.
- Identical seed text always yields the identical rifle or part.

**Customize**

- Click a component or its callout to select it; click empty space in the viewport to unselect it.
- Open a drawer of saved parts compatible with the selected slot and equip one; the part is resized to fit its neighbours.
- Swap, remove, or recolor a component.
- Clear the rifle back to the five required parts with default dimensions.
- Undo and redo up to 50 edits.
- Select all, copy, cut, and paste in text fields with the keyboard.
- Equipping is refused, with a message, when the required mount is absent.

**Inspect**

- Rotate and yaw the rifle by click-drag, zoom with the scroll wheel, reset the camera.
- Toggle Explode to separate all components, and toggle back to reassemble. Orbit works in both states.

**Persist**

- Save the current rifle under a name, or save a single selected part.
- Browse saved parts and guns, sorted by name, type, or ID, with text search.
- Load a saved gun or part, delete saved items, compare two saved guns side by side.
- All data lives in human-readable CSV files that survive restarts.

**Export**

- Export the assembled rifle or a single part as GLB and as OBJ with MTL, to a file name and folder typed in the UI.
- Component colors are carried into the exported materials.

**Configure (developers)**

- Edit `part_types.csv` to change dimension ranges per component type.
- Edit `rules.csv` to change which part requires which mount.

### 2.3 User Characteristics

| User class | Description | Technical expertise | Frequency |
|---|---|---|---|
| Studio artist | Produces weapon assets for a game. Uses Gunsmith to generate variants, pick the ones worth keeping, and export them to Blender for finishing. | Expert in 3D tools, no programming required. | Daily during asset production |
| Gameplay developer | Builds prototypes and needs many distinct rifles quickly. | Programmer, comfortable with seeds and file paths. | Weekly |
| Content maintainer | Adjusts the generation envelope: dimension ranges and compatibility rules. | Comfortable editing CSV files in a spreadsheet or text editor; no C++ required. | Occasional |
| Development team | The two students who implement, test, and document the system. | C++17, raylib, data structures. | Continuous |
| Instructors | Evaluate the DSA implementation and SRE artifacts. | Domain experts. | At milestones |

Educational level of end users is undergraduate or professional. No user needs training beyond a one-page quick start; every action is a labelled button or a direct mouse gesture.

### 2.4 General Constraints

| Constraint area | Statement |
|---|---|
| Regulatory policies | None apply. The product generates fictional 3D geometry and contains no real-weapon data, no personal data, and no payment or licensing enforcement. Third-party licences: raylib and raygui are zlib-licensed and permit redistribution. |
| Hardware limitations | Fixed window of 1200 by 600 pixels. OpenGL 3.3 required. No GPU compute, no multi-monitor handling. |
| Interfaces to other applications | File-based only. Exported GLB files must open in Blender 3.x or later and in any glTF 2.0 viewer. Exported OBJ files must open in Blender. No inter-process communication. |
| Parallel operation | Single-threaded. One instance at a time per data folder; concurrent instances may overwrite each other's CSV files and are not supported. |
| Audit functions | Every blocked action, failed file operation, dropped CSV row, and export result is appended to `gunsmith.log` with a timestamp. No user-level audit trail beyond this. |
| Control functions | The undo and redo stacks hold at most 50 commands each; the oldest undo entry is discarded when the limit is exceeded. The weapon tree always contains the five required parts after Clear. |
| Criticality | Low. Failure loses at most the unsaved edits of the current session. Saved CSV files are rewritten atomically (write to a temporary file, then rename). |
| Safety and security | No network, no authentication, no elevated privileges. Data files are plain text in the application folder, readable and editable by the user. Malformed input files must not crash the application. |
| Language and tooling | C++17, compiled with GCC from MSYS2 UCRT64 or MinGW-w64 by a single `g++` command in `build.bat`. No CMake, no package manager. raylib is linked as a static library; raygui is a single header. |
| Data structures | The N-ary tree, AVL tree, dual stacks, doubly linked list, and sorting routines are written by hand. `std::map`, `std::set`, `std::unordered_map`, `std::stack`, `std::list`, and `std::sort` are not used in the core logic. `std::string` and `std::vector` are permitted for buffers and text. |
| Persistence | CSV only. No SQLite, no JSON, no binary save format. |

### 2.5 Assumptions and Dependencies

Assumptions:

1. The target machine is a Windows 10 or 11 desktop with an OpenGL 3.3 driver.
2. Users run the application from its own folder so relative paths to `data/` and `exports/` resolve.
3. A rifle has exactly ten component slots as listed in FR-01; the set is fixed for this release.
4. All geometry is parametric. No external mesh files are loaded.
5. Model units are millimetres; exported files use metres as glTF requires (scale factor 0.001 applied at export).
6. Weapon performance statistics are out of scope for this release (BR-05, NFR-14).

Dependencies:

| Dependency | Version | Role |
|---|---|---|
| raylib | 5.x, static library in `libs/raylib` | Window, input, 3D rendering, model drawing |
| raymath | bundled with raylib | Matrix and vector math for socket transforms |
| raygui | 4.x single header in `libs/raygui` | Buttons, text boxes, list views, color picker |
| GCC | MSYS2 UCRT64, C++17 | Compiler |
| Blender | 3.x or later | Verification of exported files only; not required at runtime |

If raylib's static library is unavailable the presentation layer cannot build; the core and the console harness still build and run.

---

## 3. Specific Requirements

### 3.1 Priority Scheme

MoSCoW tags appear in square brackets after every requirement identifier.

| Tag | Meaning |
|---|---|
| [M] Must | Required for the semester release. The release is not accepted without it. |
| [S] Should | Expected in the release; may be deferred only with instructor agreement. |
| [C] Could | Desirable; implemented if time permits. |
| [W] Won't | Explicitly excluded from this release. |

### 3.2 Business Requirements

| ID | Priority | Requirement |
|---|---|---|
| BR-01 | [M] | Provide a custom offline rifle and part generation and customization workbench for a game studio rather than a full shooter game. |
| BR-02 | [M] | Generate custom guns and parts from a fixed or random seed so that components fit and adapt to one another reliably. |
| BR-03 | [M] | Allow studio users to preview weapons, save or delete parts or whole guns, and export models as `.glb` files for external tools such as Blender. |
| BR-04 | [M] | Keep the codebase straightforward and maintainable using core data structures and algorithms (linked lists, trees, stacks, sorting, and traversal) without heavy engine or networking bloat. |
| BR-05 | [S] | Scope the semester release clearly while separating future and out-of-scope ideas (weapon stats, combat, ballistics, multiplayer, advanced extensions). |
| BR-06 | [M] | Support SRE documentation and traceability across requirements, UML diagrams, MoSCoW priorities, the RTM, and verification tests. |

### 3.3 System Requirements

| ID | Priority | Requirement |
|---|---|---|
| SR-01 | [M] | Run as a standalone offline desktop application on standard desktop hardware without requiring network access. |
| SR-02 | [M] | Separate core data-structure and engine logic, CSV persistence, and 3D/UI presentation into distinct modules so that the core runs independently of the GUI. |
| SR-03 | [M] | Provide a console (headless) test harness that verifies the data structures, constraints, history limits, and CSV read and write behaviour without opening a window. |
| SR-04 | [M] | Read and write weapon builds, part definitions, and configuration records using plain CSV files on local storage. |
| SR-05 | [M] | Render an interactive single-window desktop workspace with 3D model viewing, inspection controls, and UI controls. |
| SR-06 | [M] | Export assembled weapon models or individual components to `.glb` files on the local file system. |
| SR-07 | [M] | Build cleanly with C++17 and the project's `g++` build script alongside the graphics and export code. |
| SR-08 | [S] | Allow studio developers and maintainers to define or update part catalogue entries (dimension ranges) and component compatibility and attachment rules through configuration CSV files read at startup. |

### 3.4 Functional Requirements

Each functional requirement states the requirement, its priority, its source, and acceptance criteria that the test cases in Appendix E exercise.

#### FR-01 [M] Ten rifle components

**Requirement.** The system shall support exactly ten component types: Muzzle device, Barrel, Handguard, Optic, Receiver, Stock, Foregrip, Magazine, Trigger, and Grip. Each type occupies one slot in the weapon tree.

**Source.** Prototype `gun.h`, `rifle_parts_side_view.png`.

**Acceptance criteria.**
- AC-01.1 The weapon tree exposes ten named slots and no others.
- AC-01.2 Receiver, Barrel, Magazine, Trigger, and Grip are marked required; Stock, Muzzle, Optic, Handguard, and Foregrip are marked optional (Appendix B).
- AC-01.3 A generated full rifle populates all ten slots.

#### FR-02 [M] Seeded generation of weapons and parts

**Requirement.** The system shall allow the user to generate a complete weapon, or a single part of a chosen type, from a seed. The seed is any text string. An empty seed shall be replaced by a random seed that is displayed to the user. The seed text shall be hashed with 64-bit FNV-1a and the result shall initialise an xorshift64\* generator from which all dimension and color rolls are drawn.

**Source.** R7, BR-02.

**Acceptance criteria.**
- AC-02.1 Generating twice with the same seed text produces byte-identical part dimension lists and colors (NFR-03).
- AC-02.2 Two different seed texts produce different rifles in at least one dimension.
- AC-02.3 Generating a single part replaces only that slot; all other slots keep their parts, then the fit pass runs (FR-09).
- AC-02.4 An empty seed field yields a non-empty seed string shown in the seed field after generation.

#### FR-03 [M] Build from saved parts

**Requirement.** The system shall allow the user to assemble a weapon from parts already in the saved-part catalogue, re-equipping any saved part into its slot on the current weapon.

**Source.** R1.

**Acceptance criteria.**
- AC-03.1 Any saved part of type T can be equipped into slot T when FR-06 allows it.
- AC-03.2 The equipped part's connectors are resized by the fit pass; its saved record in the catalogue is unchanged.
- AC-03.3 A weapon can be built entirely from saved parts without generating any new part.

#### FR-04 [M] Browse, equip, swap, remove

**Requirement.** The system shall present the base configuration, consisting of the five required parts, and allow the user to equip a part into an empty optional slot, swap the part in any slot, or remove the part in any optional slot.

**Source.** R1, prototype `gun.h` comments.

**Acceptance criteria.**
- AC-04.1 Removing a required part is refused with a message (NFR-11).
- AC-04.2 Removing Handguard also removes Foregrip and reconnects Barrel directly to Receiver.
- AC-04.3 Removing Barrel is refused; removing Muzzle is permitted.
- AC-04.4 Each equip, swap, or remove pushes one EditCommand (FR-12).

#### FR-05 [M] Filter compatible parts per slot

**Requirement.** When a slot is selected, the system shall display only saved parts whose type matches that slot, retrieved by in-order traversal of the AVL catalogue and filtered by type.

**Source.** PDF FR-02.

**Acceptance criteria.**
- AC-05.1 The drawer for slot T lists every saved part of type T and no part of any other type.
- AC-05.2 The list is in ascending part ID order by default.
- AC-05.3 The query completes in under 50 ms for a catalogue of 1,000 parts (NFR-01).

#### FR-06 [M] Block equipping when prerequisites are missing

**Requirement.** The system shall refuse to equip a component whose mount part is absent, according to the rules in Appendix B, and shall report the missing prerequisite.

**Source.** R8.

**Acceptance criteria.**
- AC-06.1 Equipping Foregrip with no Handguard is refused and the message names Handguard.
- AC-06.2 Equipping Muzzle with no Barrel is refused.
- AC-06.3 A refused equip pushes nothing onto the undo stack and leaves the weapon tree unchanged.
- AC-06.4 Rules loaded from `rules.csv` override the compiled defaults (SR-08).

#### FR-07 [S] Sort and search saved items

**Requirement.** The system shall allow the user to sort the lists of saved parts and saved guns by name, by component type, or by part ID, and to filter them by a search string matched case-insensitively against the name.

**Source.** BR-04.

**Acceptance criteria.**
- AC-07.1 Sort by ID is the AVL in-order traversal; sort by name and by type use the hand-written insertion sort and are stable.
- AC-07.2 Searching "stock" lists only items whose name contains "stock" in any case.
- AC-07.3 Sorting 1,000 items completes in under 50 ms.

#### FR-08 [S] Recolor individual components

**Requirement.** The system shall allow the user to change the color of the selected component with a color picker. The color is stored on the part, shown in the viewport, saved to CSV, and written to exported materials.

**Source.** R6.

**Acceptance criteria.**
- AC-08.1 Changing one part's color leaves every other part's color unchanged.
- AC-08.2 A color change pushes one EditCommand and is undoable.
- AC-08.3 The exported GLB material `baseColorFactor` equals the part color.

#### FR-09 [M] Fit and position components

**Requirement.** After any change to the weapon tree, the system shall run the fit pass: walk the spine from Receiver outward and set each part's rear connector equal to its mount's front connector, then bound each hanger by its host, and position every part at its mount socket. Constraints are listed in Appendix C.

**Source.** BR-02, user answer: geometric fit.

**Acceptance criteria.**
- AC-09.1 After the fit pass every joint follows Appendix C.2: Stock and Handguard connectors equal the Receiver, the Barrel fits inside its mount, and the Muzzle is larger than the Barrel.
- AC-09.2 Magazine, Trigger, and Grip lengths sum to at most Receiver length minus 10; they are scaled proportionally when they would exceed it.
- AC-09.3 No two parts overlap in the assembled layout, verified by bounding-box intersection in the harness.
- AC-09.4 The fit pass completes in under 50 ms.

#### FR-10 [M] Orbit, zoom, camera reset

**Requirement.** The system shall rotate and yaw the camera around the weapon when the user drags with the left mouse button, zoom when the scroll wheel moves, pan when the user drags with the middle button, and return to the default view when Reset Camera is pressed.

**Source.** R11, PDF.

**Acceptance criteria.**
- AC-10.1 Dragging horizontally changes yaw; dragging vertically changes pitch, clamped to avoid flipping.
- AC-10.2 Scrolling changes distance within fixed minimum and maximum bounds.
- AC-10.3 Reset Camera restores the default position, target, and distance.
- AC-10.4 Orbit works in both assembled and exploded layouts.

#### FR-11 [M] Explode toggle

**Requirement.** The system shall provide an Explode toggle. When on, every component is translated away from its mount along its mount axis by a fixed gap so that all components are visible separately, as in the exploded-view sketch (IMG 1). When off, components return to the assembled layout. Orbit, zoom, and selection remain available in both states.

**Source.** R3, user answer: explode and non-explode modes, no inspect button.

**Acceptance criteria.**
- AC-11.1 With Explode on, no two part bounding boxes intersect and every part is at least the gap distance from its mount.
- AC-11.2 Toggling Explode off restores the exact assembled transforms.
- AC-11.3 Explode is a view state only; it pushes nothing onto the undo stack and does not affect saving or export.

#### FR-12 [M] Undo and redo, dual stacks, 50 steps

**Requirement.** The system shall record every equip, swap, remove, clear, and color change as an EditCommand on the undo stack and clear the redo stack. Undo shall pop the undo stack, reverse the command, and push it onto the redo stack. Redo shall do the inverse. Each stack holds at most 50 commands; when a push would exceed 50 on the undo stack the oldest command is discarded and the user is informed.

**Source.** R10.

**Acceptance criteria.**
- AC-12.1 Fifty-one edits followed by fifty undos restore the state after the first edit, and the fifty-first undo is refused with a message.
- AC-12.2 Undo then a new edit empties the redo stack.
- AC-12.3 Undo and redo each run in O(1) plus one fit pass.
- AC-12.4 Clear All is a single command that undo reverses in one step.

#### FR-13 [M] Save whole guns and individual components

**Requirement.** The system shall save the current weapon under a user-entered name as a record in `guns.csv` and `gun_parts.csv`, and shall save the selected component as a new catalogue record in `parts.csv` with a new part ID. A saved component is inserted into the AVL catalogue; a saved gun is appended to the doubly linked list of guns.

**Source.** R2.

**Acceptance criteria.**
- AC-13.1 After Save Gun, `guns.csv` has one new row and `gun_parts.csv` has one row per populated slot.
- AC-13.2 After Save Part, `parts.csv` has one new row and the AVL search for the new ID returns it.
- AC-13.3 Saving a gun whose parts were never individually saved saves those parts first, so every `gun_parts.csv` row references an existing part ID.
- AC-13.4 Files are written atomically (temporary file then rename).

#### FR-14 [M] View, load, compare, delete saved items

**Requirement.** The system shall list saved parts and saved guns, load a saved gun into the workbench or a saved part into its slot, delete a saved part or gun, and show two saved guns side by side in two viewports for visual comparison.

**Source.** R5, PDF loadout manager, user answer: compare models, not stats.

**Acceptance criteria.**
- AC-14.1 Loading a saved gun rebuilds the weapon tree from `gun_parts.csv` by AVL lookup of each part ID and runs the fit pass.
- AC-14.2 Deleting a part removes it from the AVL (with rebalancing) and from `parts.csv`; a saved gun that referenced it loads with that slot empty, or with the default required part if the slot is required, and a warning is logged. The ID of a deleted part is not given to another part while a saved gun still refers to it.
- AC-14.3 Deleting a gun unlinks its node from the doubly linked list and removes its rows from both gun CSV files.
- AC-14.4 Compare shows two guns in two viewports with independent orbit and lists the part name in each of the ten slots for both.
- AC-14.5 Next and Previous buttons cycle through saved guns in list order.

#### FR-15 [M] Export as GLB

**Requirement.** The system shall export the assembled weapon, or the selected component, as a glTF 2.0 binary file conforming to Appendix D.1, with one node and one mesh per part and one material per part carrying the part color.

**Source.** R4.

**Acceptance criteria.**
- AC-15.1 The file opens in Blender with every part present as a separate object at its assembled position.
- AC-15.2 The file passes the Khronos glTF validator with no errors.
- AC-15.3 Single-part export produces a file with exactly one node.
- AC-15.4 Success or failure is reported in the UI and logged (NFR-11).

#### FR-16 [S] Custom export file name and folder

**Requirement.** The system shall provide a text box in which the user types the export path, absolute or relative to the application folder. The default is `exports/<gun name or seed>.glb`. Missing folders in the path shall be created.

**Source.** Team list.

**Acceptance criteria.**
- AC-16.1 Typing `out/test.glb` writes to `out/test.glb` and creates `out/` if absent.
- AC-16.2 An unwritable path yields an error message and no partial file.

#### FR-17 [M] Build models with fallback

**Requirement.** The system shall build every component's geometry from its dimensions, whether the dimensions came from the generator or from a CSV row. If a CSV row is missing, malformed, or out of range, the system shall substitute a placeholder box of the type's default dimensions, log a warning, and continue.

**Source.** PDF NFR-05, user answer: built from CSV or seed.

**Acceptance criteria.**
- AC-17.1 Loading a gun whose part row has a non-numeric length shows a placeholder for that part and a warning; the application does not crash.
- AC-17.2 No file other than CSV is read to produce geometry.

#### FR-18 [S] Reset or clear configuration

**Requirement.** The system shall provide Clear All, which removes every optional part and restores the five required parts to their default dimensions and default color, as one undoable command.

**Source.** PDF, team list.

**Acceptance criteria.**
- AC-18.1 After Clear All the weapon tree holds exactly Receiver, Barrel, Magazine, Trigger, Grip with the defaults in Appendix C.
- AC-18.2 A single Undo restores the configuration before Clear All.

#### FR-19 [M] Validate CSV on load and save

**Requirement.** The system shall validate every CSV file on load: the header must match the schema in Appendix A; a row with the wrong column count, a non-numeric value in a numeric column, or an unknown part type is skipped and logged; an empty or missing file is treated as an empty table. On save the system shall write the header, quote fields containing commas, quotes, or newlines, and escape embedded quotes by doubling them.

**Source.** R9, team list.

**Acceptance criteria.**
- AC-19.1 A `parts.csv` with three good rows and two bad rows loads three parts and logs two warnings.
- AC-19.2 A missing `guns.csv` starts the application with no saved guns and no error.
- AC-19.3 A part named `Long, heavy "bull" barrel` round-trips through save and load unchanged.

#### FR-20 [S] Export as OBJ with MTL

**Requirement.** The system shall export the assembled weapon, or the selected component, as a Wavefront OBJ file with an accompanying MTL file, one object group per part and one material per part carrying the part color, conforming to Appendix D.2.

**Source.** R4 ("or any other model file"), user answer: GLB plus OBJ.

**Acceptance criteria.**
- AC-20.1 The OBJ opens in Blender with one object per part and the MTL colors applied.
- AC-20.2 The OBJ and MTL are written to the same folder as the GLB with the same base name.

#### FR-21 [S] Text field keyboard shortcuts

**Requirement.** The system shall support select all, copy, cut, and paste keyboard shortcuts in every editable text field: seed, gun name, export path, slot part search, library part search, and library gun search. The shortcuts are Ctrl+A, Ctrl+C, Ctrl+X, and Ctrl+V; macOS builds also accept Cmd in place of Ctrl. Selection covers the whole field. Selecting part of the text, and undo or redo of typing, are not included.

**Source.** Stakeholder request, December 2026.

**Acceptance criteria.**
- AC-21.1 Select all highlights the whole text of the field being edited.
- AC-21.2 With the text selected, typing or pasting replaces it, and Backspace or Delete clears it.
- AC-21.3 Copy places the selected text on the system clipboard and leaves the field unchanged; cut also clears the field. With nothing selected, both do nothing.
- AC-21.4 With nothing selected, paste inserts at the cursor. Control characters, including line breaks, are removed.
- AC-21.5 Pasted text that exceeds the field limit is cut off at the limit: 255 bytes for the export path, 63 bytes for every other field. A multi-byte character is never split.
- AC-21.6 A left or right arrow key, Home, End, Enter, or a mouse click removes the selection without changing the text.
- AC-21.7 While a text field is being edited, Ctrl+Z and Ctrl+Y do not undo or redo weapon edits (FR-12).

#### FR-22 [S] Unselect a component

**Requirement.** The system shall unselect the selected component when the user clicks empty space in the workbench 3D viewport, or presses Escape. Empty space is any point of the viewport that is not on a component, a callout, or a viewport control.

**Source.** Stakeholder request, December 2026.

**Acceptance criteria.**
- AC-22.1 With a component selected, a left click on empty space in the viewport leaves no component selected, and the right panel shows its empty state.
- AC-22.2 Clicking another component or its callout selects that component instead.
- AC-22.3 Orbit, pan, and zoom keep the selection. A left press that moves more than 4 pixels before release is a drag, not a click.
- AC-22.4 Clicking the right panel, top bar, bottom bar, or a viewport control does not count as a click on empty space.
- AC-22.5 Unselecting is a view state only; it changes no part and pushes nothing onto the undo stack.

### 3.5 External Interface Requirements

#### 3.5.1 User interface

One raylib window, 1200 by 600 pixels, dark theme from a single `Theme` struct applied to custom widgets and to raygui through `GuiSetStyle`. A screen state machine selects one of three screens.

**Workbench screen**

| Region | Controls |
|---|---|
| Centre | 3D viewport. Left-drag orbit, wheel zoom, middle-drag pan. Click a part or its callout to select it; click empty space to unselect (FR-22). Callouts: a label per populated slot, projected from the socket position with `GetWorldToScreen`, drawn after `EndMode3D`. |
| Top bar | Seed text box, Generate Weapon, Generate Part (type dropdown), Explode toggle, Reset Camera, Undo, Redo, Clear All, Library. |
| Right panel (selected part) | Type, name, dimensions, color picker, Remove, Swap (opens drawer), Save Part. |
| Drawer (slides over right panel) | Saved parts filtered by the selected slot, sorted by ID, with name search. Click to equip. |
| Bottom bar | Gun name text box, Save Gun, Export path text box, Export GLB, Export OBJ, status message line. |

**Library screen**

| Region | Controls |
|---|---|
| Left | Saved parts list with sort buttons (Name, Type, ID) and search box. Load into slot, Delete. |
| Right | Saved guns list with sort buttons (Name, ID), search box, Previous, Next, Load, Delete, Compare (select two), Back. |

**Compare screen**

Two viewports side by side, one per selected gun, each with independent orbit. Below each viewport a ten-row table of slot and part name. Back button.

**Text fields.** Every text field supports the shortcuts of FR-21 and highlights its text while selected.

**Feedback.** Every refused or failed action writes a one-line message to the status line and to `gunsmith.log`. Messages name the cause: the missing prerequisite part, the 50-step limit, the invalid CSV file and row number, or the export path error.

#### 3.5.2 Hardware interfaces

Mouse: left button orbit, select, and unselect, middle button pan, wheel zoom. Keyboard: text entry in text boxes, Ctrl+Z undo, Ctrl+Y redo, Escape deselect. In text fields: Ctrl+A select all, Ctrl+C copy, Ctrl+X cut, Ctrl+V paste (FR-21). macOS builds also accept Cmd in place of Ctrl. No other hardware.

#### 3.5.3 Software interfaces

| Software | Interface |
|---|---|
| raylib 5.x | `InitWindow`, `BeginMode3D`, `DrawMesh`, `UploadMesh`, `GetWorldToScreen`, `LoadFontEx`, input functions. Used only in the presentation layer. |
| raygui | `GuiButton`, `GuiTextBox`, `GuiToggle`, `GuiListView`, `GuiColorPicker`, `GuiDropdownBox`, `GuiSetStyle`. Presentation layer only. |
| Operating system | Standard C++ file streams for CSV and export files; directory creation through `<filesystem>`. |
| Blender and glTF viewers | Consume exported files. No API coupling. |

#### 3.5.4 File interfaces

| File | Direction | Schema |
|---|---|---|
| `data/parts.csv` | Read at startup, rewritten on save and delete | Appendix A.1 |
| `data/guns.csv` | Read at startup, rewritten on save and delete | Appendix A.2 |
| `data/gun_parts.csv` | Read at startup, rewritten on save and delete | Appendix A.3 |
| `data/part_types.csv` | Read at startup | Appendix A.4 |
| `data/rules.csv` | Read at startup | Appendix A.5 |
| `<path>.glb` | Written on export | Appendix D.1 |
| `<path>.obj`, `<path>.mtl` | Written on export | Appendix D.2 |
| `gunsmith.log` | Appended | Timestamp, level, message |

### 3.6 Performance Requirements

| ID | Priority | Requirement |
|---|---|---|
| NFR-01 | [M] | UI interactions, catalogue queries, sorting, the fit pass, and 3D updates shall each complete in under 50 ms for a catalogue of up to 1,000 parts, and the application shall sustain 60 frames per second on the target hardware. |
| NFR-03 | [M] | Generation from the same seed text shall produce identical output on every run and on every machine, independent of platform `rand()` implementations. |
| NFR-01a | [M] | Startup, including loading all CSV files with up to 1,000 parts and 200 guns, shall complete in under 2 seconds. |
| NFR-01b | [S] | Exporting a ten-part rifle as GLB and OBJ shall complete in under 500 ms. |

### 3.7 Design Constraints

| ID | Priority | Requirement |
|---|---|---|
| NFR-02 | [M] | Persisted data shall be stored in valid, human-readable plain CSV that survives application restarts and system reboots. |
| NFR-09 | [M] | The application shall locate `data/` and `exports/` relative to its own folder so the project runs from any location without reconfiguration. |
| NFR-12 | [S] | CSV records shall use a comma delimiter, a header row, RFC 4180 quoting, and UTF-8 encoding, so external tools and scripts can parse them. |
| DC-01 | [M] | The core engine shall include no raylib, raygui, or operating-system header. It shall compile as part of the console harness without the presentation layer. |
| DC-02 | [M] | The N-ary weapon tree, AVL catalogue, dual stacks, doubly linked list, and sort routines shall be hand-written. Standard containers are not used for these roles. |
| DC-03 | [M] | The whole project shall build with one `g++` invocation per target (`CustomX Build`, `CustomX Tests`; `.exe` on Windows) from `build.bat`, or `build.sh` on macOS, with flags `-std=c++17 -O2 -Wall -Wextra`. |
| DC-04 | [M] | Exported GLB files shall conform to glTF 2.0 and use metres (model units multiplied by 0.001). |

### 3.8 Attributes

| ID | Priority | Attribute | Requirement |
|---|---|---|---|
| NFR-04 | [M] | Integrity | Missing-part rules, compatibility checks, and the 50-step undo and redo cap shall be enforced without corrupting the weapon tree; a refused operation leaves the tree and both stacks unchanged. |
| NFR-05 | [M] | Fault tolerance | Missing or corrupt data rows, invalid paths, and failed file operations shall produce a warning and a fallback (placeholder geometry, empty table, no file written) rather than a crash. |
| NFR-06 | [M] | Offline autonomy | All features shall function with no network interface present. |
| NFR-07 | [S] | Usability | The UI shall use one theme, consistent control placement across screens, and labelled buttons for every action, so a new user completes generate, explode, save, and export without documentation. |
| NFR-08 | [S] | Maintainability | Modules shall be loosely coupled: the CSV store, an exporter, or the viewport can be replaced without editing core data structures. Each source file shall stay under 1,000 lines. |
| NFR-11 | [M] | Transparency | Every blocked or failed action shall produce visible feedback in the status line and a log entry naming the cause. |
| NFR-13 | [S] | Resource hygiene | On exit the application shall close all files, unload every GPU mesh and font, and free every dynamically allocated tree, list, and stack node. The harness shall confirm zero leaks with a node allocation counter. |
| A-01 | [M] | Security | No network access, no credentials, no elevated privileges. Files are read and written only inside the application folder and the user-typed export path. |
| A-02 | [M] | Availability | The application is available whenever the host machine runs; there is no server component. |
| A-03 | [S] | Transferability | The application shall run from a copied folder on another Windows machine with no installation. Porting to Linux or macOS requires only relinking raylib, since the core and storage layers use standard C++ only. |

### 3.9 Other Requirements

| ID | Priority | Requirement |
|---|---|---|
| NFR-10 | [M] | Every requirement in this document shall appear in the RTM (Section 4) with a MoSCoW priority, at least one design artifact, and at least one test case. |
| NFR-14 | [M] | The following are out of scope for this release and shall not be implemented: weapon combat statistics or ballistics, playable FPS combat, physics or AI bots, multiplayer or networking, online accounts, external 3D model import, and SQLite or any database. Future candidates (graph-based compatibility rules, cosmetic skins, JSON import and export, additional weapon classes) are recorded here and nowhere else. |
| OR-01 | [M] | Logging: `gunsmith.log` shall be opened in append mode at startup; each entry is `YYYY-MM-DD HH:MM:SS LEVEL message`. Levels: INFO, WARN, ERROR. |
| OR-02 | [M] | Console harness: `CustomX Tests` shall run every test case in Appendix E tagged Harness, print one line per test with PASS or FAIL, and exit with a non-zero code if any test fails. |

---

## 4. Requirements Traceability Matrix

Design artifacts refer to Section 5 diagrams. Test cases refer to Appendix E.

| Req ID | Requirement summary | MoSCoW | Related UML / design artifact | Verification / test case |
|---|---|---|---|---|
| BR-01 | Offline studio gun and part tool, not a shooter game | Must | Block Diagram (2.1), Use Case Diagram (5.1) | TC-01 scope review and offline run |
| BR-02 | Seed-driven generation with fitting and adapting parts | Must | Use Case (5.1), Activity (5.4), Sequence (5.3) | TC-05, TC-06, TC-12 |
| BR-03 | Preview, save and delete parts or guns, export `.glb` | Must | Use Case (5.1), Activity (5.4), Block Diagram | TC-24 end-to-end build, save, export |
| BR-04 | Simple DSA-based design (lists, trees, stacks, sorting) | Must | Class Diagram (5.2), Block Diagram | TC-02 architecture review, TC-03 harness run |
| BR-05 | Clear semester MVP versus out-of-scope split | Should | Use Case Diagram, SRS Scope (1.2) | TC-04 scope and MoSCoW sign-off |
| BR-06 | Full SRE traceability across SRS, UML, RTM, tests | Must | RTM (4), all diagrams (5) | TC-30 RTM completeness audit |
| SR-01 | Standalone offline desktop execution | Must | Deployment Diagram (5.7) | TC-01 run with network disconnected |
| SR-02 | Decoupled core, CSV persistence, UI and 3D layers | Must | Block Diagram, Class Diagram | TC-02 compile core and CSV tests without UI |
| SR-03 | Headless console test harness | Must | Class Diagram | TC-03 execute harness, TC-34, TC-35 |
| SR-04 | Read and write weapons and parts via plain CSV | Must | Block Diagram, Class Diagram | TC-19 CSV round trip |
| SR-05 | Single window with 3D viewport and UI | Must | Block Diagram, Activity Diagram | TC-25 launch and navigate screens |
| SR-06 | Export assembled weapon or part to `.glb` | Must | Block Diagram, Sequence (5.3) | TC-21 export and load in Blender |
| SR-07 | Build with C++17 and the g++ build script | Must | Block Diagram | TC-26 clean build from scratch |
| SR-08 | Developer control over catalogue ranges and rules via CSV | Should | Class Diagram, Block Diagram | TC-09 edit `rules.csv`, verify runtime load |
| FR-01 | Support all 10 rifle components | Must | 10-Part Layout (5.6), Class Diagram | TC-05 all ten slots populated |
| FR-02 | Generate weapons and parts from random or fixed seed | Must | Use Case, Activity, Sequence | TC-06 same seed same build, TC-07 single part |
| FR-03 | Build weapon from saved parts | Must | Use Case, Activity | TC-08 manual assembly from catalogue |
| FR-04 | Browse, equip, swap, remove components | Must | Use Case, Sequence | TC-10 equip, swap, remove |
| FR-05 | Filter compatible parts for selected slot | Must | Activity, Sequence | TC-11 filter per slot |
| FR-06 | Block equipping when prerequisite parts are missing | Must | Activity, Sequence, State (5.5) | TC-09 blocked equip |
| FR-07 | Sort and search saved parts and guns | Should | Activity, Class Diagram | TC-13 sort order and search match |
| FR-08 | Change colors of individual components | Should | Use Case, Class Diagram | TC-14 recolor one part |
| FR-09 | Adapt and align components to fit | Must | Class, Sequence, 10-Part Layout | TC-12 connector equality and no overlap |
| FR-10 | Click-drag orbit, zoom, camera reset | Must | Use Case, State Diagram | TC-15 viewport controls |
| FR-11 | Explode toggle with separated parts | Must | Use Case, State, 10-Part Layout | TC-16 explode and reassemble |
| FR-12 | Dual-stack undo and redo up to 50 steps | Must | Sequence, State, Class Diagram | TC-17 undo and redo sequence, TC-18 50-step cap |
| FR-13 | Save whole guns and individual components | Must | Use Case, Activity | TC-19 save gun and part to CSV |
| FR-14 | View, load, compare, delete saved guns and parts | Must | Use Case, Activity | TC-20 load, compare, delete, TC-35 list order, TC-36 deleted part ID |
| FR-15 | Export weapon model as `.glb` | Must | Use Case, Sequence | TC-21 export and inspect in Blender, TC-22 validator |
| FR-16 | Custom file name or export path | Should | Use Case, Activity | TC-23 export to custom path |
| FR-17 | Build models from CSV or seed with fallback | Must | Block, Sequence, State | TC-27 malformed row yields placeholder |
| FR-18 | Reset or clear current configuration | Should | Use Case, State | TC-28 clear restores baseline |
| FR-19 | Validate CSV structure and rows on load and save | Must | Class, Activity | TC-27 malformed and empty CSV handling |
| FR-20 | Export weapon model as `.obj` with `.mtl` | Should | Use Case, Sequence | TC-21 OBJ opens in Blender with colors |
| FR-21 | Select all, copy, cut, paste shortcuts in text fields | Should | Use Case (5.1), Class Diagram (5.2) | TC-32 text field shortcuts |
| FR-22 | Unselect a component by clicking empty space or Escape | Should | Use Case (5.1), Class Diagram (5.2) | TC-33 unselect component |
| NFR-01 | Fast UI, query, fit and 3D updates (< 50 ms), 60 FPS | Must | Block Diagram | TC-29 timing and frame rate |
| NFR-02 | Durable persistence in valid CSV across restarts | Must | Block, Class Diagram | TC-19 restart and confirm data intact |
| NFR-03 | Deterministic output for identical seed | Must | Sequence, Class Diagram | TC-06 repeat seed twice |
| NFR-04 | Safe enforcement of rules and 50-step bound | Must | State, Sequence | TC-09, TC-18 boundary checks |
| NFR-05 | Graceful handling of missing or corrupt data and I/O errors | Must | State, Sequence | TC-27, TC-23 bad path |
| NFR-06 | 100 percent offline functionality | Must | Deployment Diagram | TC-01 full workflow with network off |
| NFR-07 | Clean, consistent UI layout | Should | Activity Diagram | TC-25 UI walkthrough |
| NFR-08 | Loosely coupled modular code | Should | Block, Class Diagram | TC-02 replace storage helper without core edits |
| NFR-09 | Portable build and run with relative paths | Must | Deployment Diagram | TC-26 run from copied folder |
| NFR-10 | Full traceability across SRS, UML, RTM, tests | Must | RTM | TC-30 cross-check every ID |
| NFR-11 | Clear user and log feedback on blocks or errors | Must | Sequence, State | TC-09, TC-18, TC-23, TC-27 message checks |
| NFR-12 | Clean, consistent CSV formatting | Should | Class Diagram | TC-19 inspect raw CSV, quoting round trip |
| NFR-13 | Clean resource cleanup on exit | Should | Class, Sequence | TC-31 node counter zero at exit |
| NFR-14 | Explicit out-of-scope boundaries documented | Must | SRS Scope (1.2), 3.9 | TC-04 review exclusions with team |
| NFR-01a | Startup under 2 seconds with 1,000 parts and 200 guns | Must | Block Diagram, Activity (5.4) | TC-29 startup timing |
| NFR-01b | GLB and OBJ export under 500 ms | Should | Sequence (5.3) | TC-29 export timing |
| DC-01 | Core engine includes no raylib, raygui, or OS header | Must | Block Diagram, Class Diagram | TC-02 header grep and harness build |
| DC-02 | Tree, AVL, stacks, list, and sort hand-written | Must | Class Diagram | TC-02 code review, TC-34, TC-35 |
| DC-03 | One g++ invocation per target from `build.bat` | Must | Deployment Diagram (5.7) | TC-26 clean build |
| DC-04 | GLB conforms to glTF 2.0 in metres | Must | Export structure (D.1) | TC-22 validator |
| A-01 | No network, credentials, or privileges; files only in app folder and export path | Must | Deployment Diagram | TC-01, TC-23 |
| A-02 | Available whenever the host runs; no server | Must | Deployment Diagram | TC-01 |
| A-03 | Runs from a copied folder; core portable to other OS | Should | Block Diagram, Deployment Diagram | TC-26 run from copy |
| OR-01 | Append-mode log with timestamp and level | Must | Block Diagram | TC-09, TC-23, TC-27 log entries |
| OR-02 | Harness runs every Harness test, non-zero exit on failure | Must | Class Diagram | TC-03 |

---

## 5. UML and Design Diagrams

All diagrams are Mermaid source and render in any Markdown viewer with Mermaid support.

### 5.1 Use Case Diagram

```mermaid
flowchart LR
    Artist(["Studio artist / developer"])
    Maintainer(["Content maintainer"])
    Blender(["Blender (external)"])

    subgraph Gunsmith
        UC1([Generate weapon from seed])
        UC2([Generate single part])
        UC3(["Equip / swap / remove part"])
        UC4([Filter compatible parts])
        UC5([Recolor part])
        UC6([Orbit, zoom, reset camera])
        UC7([Toggle explode])
        UC8(["Undo / Redo"])
        UC9([Clear All])
        UC10(["Save gun / Save part"])
        UC11([Browse, sort, search library])
        UC12(["Load saved gun / part"])
        UC13([Compare two guns])
        UC14([Delete saved item])
        UC15(["Export GLB / OBJ"])
        UC16(["Edit part_types.csv and rules.csv"])
        UC17([Use text field shortcuts])
        UC18(["Select / unselect component"])
    end

    Artist --> UC1
    Artist --> UC2
    Artist --> UC3
    Artist --> UC5
    Artist --> UC6
    Artist --> UC7
    Artist --> UC8
    Artist --> UC9
    Artist --> UC10
    Artist --> UC11
    Artist --> UC12
    Artist --> UC13
    Artist --> UC14
    Artist --> UC15
    Artist --> UC17
    Artist --> UC18
    Maintainer --> UC16
    UC3 -. include .-> UC4
    UC3 -. include .-> FIT([Run fit pass])
    UC1 -. include .-> FIT
    UC2 -. include .-> FIT
    UC12 -. include .-> FIT
    UC3 -. include .-> RULE([Check prerequisite rules])
    UC15 --> Blender
```

### 5.2 Class Diagram

```mermaid
classDiagram
    direction TB

    class Gun_Part {
        +int part_id
        +PartType type
        +string name
        +float length
        +float height
        +float width
        +Color color
        +Gun_Part* Part_Front
        +Gun_Part* Part_Back
        +Gun_Part* Part_Top
        +Gun_Part* Part_Bottom[3]
    }

    class WeaponTree {
        -Gun_Part* receiver
        +Gun_Part* find(PartType)
        +bool insert(Gun_Part*)
        +Gun_Part* remove(PartType)
        +void preorder(Visitor)
        +bool hasRequiredParts()
        +int count()
    }

    class AvlNode {
        +Gun_Part data
        +int height
        +AvlNode* left
        +AvlNode* right
    }

    class AttachmentAVL {
        -AvlNode* root
        +void insert(Gun_Part)
        +bool remove(int id)
        +Gun_Part* search(int id)
        +void inorder(Visitor)
        -AvlNode* rotateLL(AvlNode*)
        -AvlNode* rotateRR(AvlNode*)
        -AvlNode* rotateLR(AvlNode*)
        -AvlNode* rotateRL(AvlNode*)
        -int balance(AvlNode*)
    }

    class EditCommand {
        +PartType slot
        +Gun_Part oldPart
        +Gun_Part newPart
        +Color oldColor
        +Color newColor
        +CommandKind kind
    }

    class CommandStack {
        -EditCommand items[50]
        -int top
        +bool push(EditCommand)
        +bool pop(EditCommand&)
        +void clear()
        +bool isFull()
        +bool isEmpty()
    }

    class HistoryStacks {
        -CommandStack undoStack
        -CommandStack redoStack
        +void record(EditCommand)
        +bool undo(WeaponTree&)
        +bool redo(WeaponTree&)
    }

    class GunNode {
        +int gun_id
        +string name
        +int partIds[10]
        +GunNode* prev
        +GunNode* next
    }

    class LoadoutList {
        -GunNode* head
        -GunNode* tail
        +GunNode* append(GunRecord)
        +bool remove(int gun_id)
        +GunNode* findByName(string)
        +GunNode* next(GunNode*)
        +GunNode* prev(GunNode*)
    }

    class Rng {
        -uint64 state
        +Rng(string seedText)
        +uint64 next()
        +float range(float lo, float hi)
        +static uint64 fnv1a(string)
    }

    class PartTypeTable {
        +DimensionRange ranges[10]
        +bool required[10]
        +load(CsvTable)
    }

    class RuleTable {
        +Rule rules[]
        +bool canEquip(WeaponTree&, PartType, string& reason)
        +load(CsvTable)
    }

    class Generator {
        +Gun_Part rollPart(PartType, Rng&, PartTypeTable&)
        +void generateWeapon(WeaponTree&, Rng&)
    }

    class FitPass {
        +void run(WeaponTree&)
        -void matchConnector(Gun_Part* mount, Gun_Part* part)
        -void boundHangers(Gun_Part* host)
    }

    class Layout {
        +Transform assembled(WeaponTree&, PartType)
        +Transform exploded(WeaponTree&, PartType, float gap)
    }

    class Geometry {
        +MeshData build(Gun_Part&)
    }

    class Sort {
        +void insertionSort(Gun_Part*[], int n, Comparator)
    }

    class Workbench {
        -WeaponTree tree
        -AttachmentAVL catalogue
        -HistoryStacks history
        -LoadoutList guns
        -PartTypeTable types
        -RuleTable rules
        -bool exploded
        +generate(string seed)
        +generatePart(PartType, string seed)
        +bool equip(int partId, string& reason)
        +bool strip(PartType, string& reason)
        +recolor(PartType, Color)
        +clearAll()
        +undo()
        +redo()
        +toggleExplode()
        +saveGun(string name)
        +savePart(PartType)
        +loadGun(int id)
        +deletePart(int id)
        +deleteGun(int id)
    }

    class CsvStore {
        +CsvTable read(path, Schema, Log&)
        +bool write(path, CsvTable)
        -string quote(string)
    }

    class GlbWriter {
        +bool write(path, WeaponTree&, Layout&, Geometry&)
    }

    class ObjWriter {
        +bool write(path, WeaponTree&, Layout&, Geometry&)
    }

    class Viewport3D {
        -Camera3D camera
        +orbit(dx, dy)
        +zoom(delta)
        +reset()
        +draw(Workbench&)
    }

    class TextShortcuts {
        +char* selected
        +update(words, size, cursor)
        +insert(words, size, cursor, text)
        +commandDown() bool
    }
    class ScreenStateMachine {
        +update(Workbench&)
        +drawUI(Workbench&)
    }

    WeaponTree o-- Gun_Part
    AttachmentAVL o-- AvlNode
    AvlNode o-- Gun_Part
    HistoryStacks *-- CommandStack
    CommandStack o-- EditCommand
    LoadoutList o-- GunNode
    Workbench *-- WeaponTree
    Workbench *-- AttachmentAVL
    Workbench *-- HistoryStacks
    Workbench *-- LoadoutList
    Workbench *-- PartTypeTable
    Workbench *-- RuleTable
    Workbench ..> Generator
    Workbench ..> FitPass
    Workbench ..> Sort
    Workbench ..> CsvStore
    Workbench ..> GlbWriter
    Workbench ..> ObjWriter
    Generator ..> Rng
    GlbWriter ..> Geometry
    ObjWriter ..> Geometry
    GlbWriter ..> Layout
    Viewport3D ..> Workbench
    Viewport3D ..> Geometry
    Viewport3D ..> Layout
    ScreenStateMachine ..> Workbench
    ScreenStateMachine *-- Viewport3D
    ScreenStateMachine ..> TextShortcuts : through Theme.textBox
```

### 5.3 Sequence Diagram: equip a saved part

```mermaid
sequenceDiagram
    actor U as User
    participant S as Workbench screen
    participant W as Workbench (core)
    participant R as RuleTable
    participant A as AttachmentAVL
    participant T as WeaponTree
    participant F as FitPass
    participant H as HistoryStacks
    participant V as Viewport3D

    U->>S: click Foregrip callout
    S->>W: selectSlot(Foregrip)
    S->>A: inorder(filter type == Foregrip)
    A-->>S: sorted list of saved foregrips
    S-->>U: drawer shows list
    U->>S: click part #42
    S->>W: equip(42)
    W->>R: canEquip(tree, Foregrip, reason)
    alt Handguard missing
        R-->>W: false, "requires Handguard"
        W-->>S: refused, reason
        S-->>U: status line "Cannot equip Foregrip: requires Handguard"
    else Handguard present
        R-->>W: true
        W->>A: search(42)
        A-->>W: Gun_Part copy
        W->>T: find(Foregrip) old part
        W->>T: insert(new part at Handguard.Part_Bottom[0])
        W->>F: run(tree)
        F-->>W: connectors matched
        W->>H: record(EditCommand{Foregrip, old, new})
        H-->>W: redo stack cleared
        W-->>S: ok
        S->>V: next frame draws from tree
        V-->>U: foregrip visible on handguard
    end
```

### 5.4 Activity Diagram: customization workflow

```mermaid
flowchart TD
    Start([Start]) --> Load["Load CSV files: types, rules, parts, guns"]
    Load --> Validate{All rows valid?}
    Validate -- no --> Warn[Skip bad rows, log warnings] --> Base
    Validate -- yes --> Base["Build base configuration: 5 required parts"]
    Base --> Idle{User action}

    Idle -- Generate weapon --> Seed[Read seed text, blank = random]
    Seed --> Hash["FNV-1a hash, init xorshift64*"]
    Hash --> Roll[Roll dimensions and colors for 10 parts]
    Roll --> Fit[Run fit pass]
    Fit --> Record[Record EditCommand]
    Record --> Idle

    Idle -- Generate part --> Seed2[Read seed and type] --> Roll2[Roll one part] --> Fit
    Idle -- Equip / swap --> Rules{Prerequisites present?}
    Rules -- no --> Msg["Status + log: missing part"] --> Idle
    Rules -- yes --> Place[Insert into tree] --> Fit
    Idle -- Remove --> Req{Required part?}
    Req -- yes --> Msg2["Status + log: cannot remove"] --> Idle
    Req -- no --> Detach[Remove node and dependents] --> Fit
    Idle -- Recolor --> Color[Set color] --> Record
    Idle -- Undo / Redo --> Hist{Stack empty?}
    Hist -- yes --> Msg3["Status: nothing to undo"] --> Idle
    Hist -- no --> Apply[Pop, reverse, push opposite] --> Fit
    Idle -- Clear All --> Clear[Reset to 5 defaults] --> Record
    Idle -- Explode --> Toggle[Flip exploded flag] --> Idle
    Idle -- Save gun / part --> Write["Assign IDs, insert AVL / list, rewrite CSV"] --> Idle
    Idle -- Export --> Path{Path writable?}
    Path -- no --> Msg4["Status + log: export failed"] --> Idle
    Path -- yes --> Glb["Write GLB and OBJ/MTL"] --> Idle
    Idle -- Quit --> Free[Free nodes, unload meshes, close log] --> Done([End])
```

### 5.5 State Diagrams

**History state**

```mermaid
stateDiagram-v2
    [*] --> Empty
    Empty --> UndoOnly : edit
    UndoOnly --> UndoOnly : edit (push undo, clear redo)
    UndoOnly --> Both : undo
    Both --> Both : undo (undo not empty)
    Both --> RedoOnly : undo (undo becomes empty)
    Both --> UndoOnly : redo (redo becomes empty)
    Both --> UndoOnly : edit (clear redo)
    RedoOnly --> Both : redo
    RedoOnly --> UndoOnly : edit (clear redo)
    UndoOnly --> Empty : undo (last)
    UndoOnly --> Full : 50th edit
    Full --> Full : edit (drop oldest, warn)
    Full --> Both : undo
    note right of Full : undo stack holds 50
```

**Viewport state**

```mermaid
stateDiagram-v2
    [*] --> Assembled
    Assembled --> Exploded : Explode on
    Exploded --> Assembled : Explode off
    state Assembled {
        [*] --> IdleA
        IdleA --> OrbitA : left drag
        OrbitA --> IdleA : release
        IdleA --> IdleA : wheel zoom / reset
    }
    state Exploded {
        [*] --> IdleE
        IdleE --> OrbitE : left drag
        OrbitE --> IdleE : release
        IdleE --> IdleE : wheel zoom / reset
    }
```

**Equip request state**

```mermaid
stateDiagram-v2
    [*] --> Requested
    Requested --> Checking : rules.canEquip
    Checking --> Blocked : prerequisite missing
    Checking --> Fitting : prerequisites present
    Blocked --> [*] : status + log, tree unchanged
    Fitting --> Recorded : fit pass ok
    Recorded --> [*] : EditCommand pushed
```

### 5.6 10-Part Layout

Weapon tree structure: spine along the bore axis, hangers on top and bottom. Solid arrows are tree links; the dashed arrow is the alternative link when Handguard is absent.

```mermaid
flowchart LR
    Muzzle["Muzzle device<br/>optional"]
    Barrel["Barrel<br/>required"]
    Handguard["Handguard<br/>optional"]
    Receiver["Receiver<br/>required (root)"]
    Stock["Stock<br/>optional"]
    Optic["Optic<br/>optional"]
    Foregrip["Foregrip<br/>optional, needs Handguard"]
    Magazine["Magazine<br/>required"]
    Trigger["Trigger<br/>required"]
    Grip["Grip<br/>required"]

    Muzzle -- "Part_Back" --> Barrel
    Barrel -- "Part_Front" --> Muzzle
    Barrel -- "Part_Back" --> Handguard
    Handguard -- "Part_Front" --> Barrel
    Handguard -- "Part_Back" --> Receiver
    Receiver -- "Part_Front" --> Handguard
    Receiver -. "Part_Front if no Handguard" .-> Barrel
    Receiver -- "Part_Back" --> Stock
    Stock -- "Part_Front" --> Receiver
    Receiver -- "Part_Top" --> Optic
    Receiver -- "Part_Bottom[0]" --> Magazine
    Receiver -- "Part_Bottom[1]" --> Trigger
    Receiver -- "Part_Bottom[2]" --> Grip
    Handguard -- "Part_Bottom[0]" --> Foregrip
```

### 5.7 Deployment Diagram

```mermaid
flowchart TB
    subgraph PC["Studio workstation (Windows 10/11, OpenGL 3.3)"]
        subgraph Folder["Gunsmith folder"]
            EXE["CustomX Build.exe<br/>(raylib static, raygui, core, storage)"]
            TEST["CustomX Tests.exe<br/>(core, storage)"]
            DATA["data/<br/>parts.csv, guns.csv, gun_parts.csv,<br/>part_types.csv, rules.csv"]
            EXPORTS["exports/<br/>*.glb, *.obj, *.mtl"]
            LOG["gunsmith.log"]
        end
        BLENDER["Blender (optional, separate install)"]
    end
    EXE <--> DATA
    EXE --> EXPORTS
    EXE --> LOG
    TEST <--> DATA
    TEST --> LOG
    BLENDER -. opens .-> EXPORTS
```

---

## 6. Appendices

### Appendix A: CSV Schemas

All files: UTF-8, comma delimiter, header row required, RFC 4180 quoting (fields containing `,`, `"`, or a newline are wrapped in double quotes; embedded `"` is doubled). Numeric columns are decimal with `.` separator. Colors are 8 hex digits `RRGGBBAA`. Timestamps are ISO 8601 `YYYY-MM-DDTHH:MM:SS`.

#### A.1 `data/parts.csv` (saved part catalogue)

| Column | Type | Constraint | Description |
|---|---|---|---|
| part_id | int | unique, > 0, AVL key | Assigned at save: max existing + 1 |
| type | text | one of the ten type names | Slot the part occupies |
| name | text | non-empty | User-visible name |
| length | float | within type range (Appendix C) | Extent along the bore axis, units |
| height | float | within type range | Vertical extent, units |
| width | float | within type range | Lateral extent, units |
| color | hex8 | | Part color |
| seed | text | may be empty | Seed text that produced the part, for reproducibility |
| created | timestamp | | Save time |

Example:

```csv
part_id,type,name,length,height,width,color,seed,created
1,Receiver,Default receiver,160,40,30,4A4A4AFF,,2026-12-13T10:00:00
2,Barrel,"Long, heavy ""bull"" barrel",118,10,10,2E2E2EFF,alpha-7,2026-12-13T10:02:11
3,Foregrip,Stub grip,20,45,22,1F1F1FFF,alpha-7,2026-12-13T10:02:40
```

#### A.2 `data/guns.csv` (saved guns)

| Column | Type | Constraint | Description |
|---|---|---|---|
| gun_id | int | unique, > 0 | Assigned at save |
| name | text | non-empty | User-entered name |
| seed | text | may be empty | Seed used for the last full generation |
| created | timestamp | | Save time |

#### A.3 `data/gun_parts.csv` (slot assignments)

| Column | Type | Constraint | Description |
|---|---|---|---|
| gun_id | int | must exist in guns.csv | Owning gun |
| slot | text | one of the ten type names | Slot |
| part_id | int | must exist in parts.csv | Part in that slot |

One row per populated slot. Required slots always present. On load, a `part_id` not found in the AVL is logged and treated as described in AC-14.2.

#### A.4 `data/part_types.csv` (developer configuration: dimension ranges)

| Column | Type | Description |
|---|---|---|
| type | text | One of the ten type names |
| required | int | 1 required, 0 optional |
| min_length, max_length | float | Generation range |
| min_height, max_height | float | Generation range |
| min_width, max_width | float | Generation range |
| default_length, default_height, default_width | float | Used by Clear All and placeholders |

Defaults are in Appendix C. If the file is missing, compiled defaults are used and an INFO entry is logged.

#### A.5 `data/rules.csv` (developer configuration: compatibility rules)

| Column | Type | Description |
|---|---|---|
| part | text | Type being equipped |
| requires | text | Type that must be present |
| mount | text | Link on the mount: `Front`, `Back`, `Top`, `Bottom0`, `Bottom1`, `Bottom2` |
| message | text | Shown when blocked |

Defaults are in Appendix B. If the file is missing, compiled defaults are used.

### Appendix B: Part Dependency Rules

Derived from the prototype `gun.h` link table and comments.

| Part | Required | Mounts on | Link | Rule when mount absent |
|---|---|---|---|---|
| Receiver | Yes | none (root) | | Always present |
| Barrel | Yes | Handguard if present, else Receiver | Front | Always present; re-linked when Handguard is added or removed |
| Magazine | Yes | Receiver | Bottom0 | Always present |
| Trigger | Yes | Receiver | Bottom1 | Always present |
| Grip | Yes | Receiver | Bottom2 | Always present |
| Stock | No | Receiver | Back | Never blocked (Receiver always exists) |
| Muzzle device | No | Barrel | Front | Blocked if Barrel absent (cannot occur after Clear; guards manual tree edits) |
| Optic | No | Receiver | Top | Never blocked |
| Handguard | No | Receiver | Front | Never blocked; inserting it moves Barrel to Handguard.Front |
| Foregrip | No | Handguard | Bottom0 | Blocked: "Foregrip requires Handguard" |

Removal rules:

- A required part cannot be removed.
- Removing Handguard removes Foregrip and re-links Barrel to Receiver.Front.
- Removing Barrel is refused (required); Muzzle is removed with nothing else.

Each slot holds at most one part. Equipping into an occupied slot is a swap.

### Appendix C: Dimension Ranges and Fit Constraints

#### C.1 Default dimension ranges (units; 1 unit = 1 mm)

Defaults come from the prototype's part sizes. Ranges are the default plus or minus 30 percent, rounded, except where a connector constraint narrows them. Values are the initial content of `part_types.csv`.

| Type | Required | Length default (min–max) | Height default (min–max) | Width default (min–max) |
|---|---|---|---|---|
| Receiver | 1 | 160 (120–210) | 40 (30–52) | 30 (24–38) |
| Barrel | 1 | 90 (60–120) | 10 (8–14) | 10 (8–14) |
| Magazine | 1 | 45 (32–58) | 60 (42–78) | 22 (18–28) |
| Trigger | 1 | 5 (4–7) | 15 (12–20) | 8 (6–10) |
| Grip | 1 | 45 (32–58) | 50 (36–64) | 26 (22–32) |
| Stock | 0 | 120 (85–155) | 55 (40–70) | 30 (24–38) |
| Muzzle device | 0 | 30 (20–40) | 18 (12–24) | 18 (12–24) |
| Optic | 0 | 80 (56–104) | 22 (16–30) | 26 (20–34) |
| Handguard | 0 | 140 (100–180) | 30 (22–40) | 30 (24–38) |
| Foregrip | 0 | 20 (14–26) | 45 (32–58) | 22 (18–28) |

#### C.2 Fit constraints applied by the fit pass

Order of application: spine first (Receiver outward in both directions), then hangers.

| # | Constraint | Adjustment |
|---|---|---|
| F1 | Stock.rear connector height and width equal Receiver height and width | Stock height and width set to Receiver's |
| F2 | Handguard height and width equal Receiver height and width | Handguard height and width set to Receiver's |
| F3 | Barrel height and width at most Handguard bore (Handguard height minus 8, width minus 8) when Handguard present; at most Receiver height when absent | Barrel clamped |
| F4 | Muzzle height and width at least Barrel height and width plus 4 | Muzzle raised to the minimum |
| F5 | Magazine.length + Trigger.length + Grip.length at most Receiver.length minus 10 | All three scaled by the same factor |
| F6 | Optic.length at most Receiver.length | Optic clamped |
| F7 | Foregrip.length at most Handguard.length divided by 4 | Foregrip clamped |
| F8 | Hanger width at most host width | Hanger clamped |
| F9 | After clamping, every value stays within its type's min and max | Value clamped to range; if the range cannot satisfy the constraint, the mount wins and a WARN is logged |

#### C.3 Socket positions (assembled layout)

Positions are relative to the mount's local origin at its rear-bottom-centre. X is the bore axis pointing forward.

| Part | Socket on mount |
|---|---|
| Stock | Receiver rear face, x = 0, extends backward |
| Handguard | Receiver front face, x = Receiver.length |
| Barrel | Handguard front face if present, else Receiver front face |
| Muzzle | Barrel front face |
| Optic | Receiver top face, centred along length |
| Magazine | Receiver bottom face, x from 5 |
| Trigger | Receiver bottom face, after Magazine |
| Grip | Receiver bottom face, after Trigger |
| Foregrip | Handguard bottom face, centred |

#### C.4 Exploded layout

Each part is translated from its assembled position along its mount axis by a gap of 40 units: spine parts along the bore axis away from Receiver (cumulative), top hangers upward, bottom hangers downward. Receiver stays fixed. The result places no two bounding boxes in contact.

### Appendix D: Export File Structure

#### D.1 GLB (glTF 2.0 binary)

Written by `GlbWriter`. Scale 0.001 converts units to metres. Y is up, X is forward, right-handed, as glTF requires; the writer swaps axes from the model frame.

```text
Offset  Size  Content
0       12    Header: magic "glTF" (0x46546C67), version 2, total length
12      8     JSON chunk header: length, type "JSON" (0x4E4F534A)
20      n     JSON text, padded with spaces to a multiple of 4
20+n    8     BIN chunk header: length, type "BIN\0" (0x004E4942)
28+n    m     Binary buffer, padded with zeros to a multiple of 4
```

JSON document contents:

| Property | Content |
|---|---|
| `asset` | `{"version":"2.0","generator":"Gunsmith"}` |
| `scene`, `scenes` | One scene listing every part node |
| `nodes` | One per part: `name` (type and part name), `mesh` index, `translation` from the assembled layout times 0.001 |
| `meshes` | One per part, one primitive, mode 4 (TRIANGLES), attributes POSITION and NORMAL, `indices`, `material` |
| `materials` | One per part: `pbrMetallicRoughness.baseColorFactor` = part color as four floats, `metallicFactor` 0.2, `roughnessFactor` 0.7 |
| `accessors` | Per mesh: positions (VEC3 FLOAT with min and max), normals (VEC3 FLOAT), indices (SCALAR UNSIGNED_SHORT) |
| `bufferViews` | Per accessor, byteOffset 4-byte aligned, target 34962 for vertex data and 34963 for indices |
| `buffers` | One, `byteLength` = m, no `uri` (the BIN chunk) |

Single-part export writes one node, one mesh, one material, with translation zero.

#### D.2 OBJ and MTL

Written by `ObjWriter` next to the GLB with the same base name. Units are metres (scale 0.001), Y up.

`name.obj`:

```text
# Gunsmith export
mtllib name.mtl
o Receiver_Default_receiver
usemtl mat_Receiver
v x y z            (8 or more vertices, assembled positions)
vn x y z           (face normals)
f v1//n1 v2//n2 v3//n3   (triangles, 1-based, cumulative indices across objects)
o Barrel_...
usemtl mat_Barrel
...
```

`name.mtl`:

```text
newmtl mat_Receiver
Kd r g b           (part color as 0..1 floats)
Ka 0 0 0
Ks 0.1 0.1 0.1
Ns 20
d 1.0              (alpha from color)
```

One `newmtl` per part. Single-part export writes one object and one material.

### Appendix E: Test Cases

Column "Where": Harness tests run in `CustomX Tests` with no window; Manual tests are performed in the application; Review tests are document or code inspections.

| ID | Title | Where | Steps | Expected result | Covers |
|---|---|---|---|---|---|
| TC-01 | Offline full workflow | Manual | Disable all network adapters. Generate, explode, recolor, save, export. | Every action succeeds; no error about connectivity. | BR-01, SR-01, NFR-06 |
| TC-02 | Layer separation | Review + build | Grep core sources for `raylib.h`, `raygui.h`. Build harness without raylib library. | No matches; harness links and runs. | BR-04, SR-02, NFR-08 |
| TC-03 | Harness run | Harness | Run `CustomX Tests`. | All Harness tests print PASS; exit code 0. | SR-03, BR-04 |
| TC-04 | Scope sign-off | Review | Team reads 1.2 and 3.9 against the implementation. | No excluded feature present; every Must present. | BR-05, NFR-14 |
| TC-05 | Ten slots populated | Harness | Generate with seed "tc05". | Tree count is 10; each of the ten types found once; `hasRequiredParts()` true. | FR-01 |
| TC-06 | Deterministic seed | Harness | Generate with seed "alpha" twice into two trees; generate with "beta". | First two trees equal field by field; third differs in at least one dimension. | FR-02, BR-02, NFR-03 |
| TC-07 | Single-part generation | Harness | Generate "tc07"; record all parts; generate part Optic with "x". | Only Optic changed; fit constraints still hold. | FR-02 |
| TC-08 | Assemble from catalogue | Harness | Load a catalogue of 10 saved parts; equip each by ID into a cleared tree. | All equips succeed; rolled dimensions equal the saved ones, fitted dimensions follow Appendix C.2, and the saved records are unchanged. | FR-03 |
| TC-09 | Blocked equip and rule override | Harness | Clear tree; equip Foregrip. Then write `rules.csv` with Foregrip requiring Stock; reload; equip Foregrip with Handguard present but no Stock. | Both refused; reason names the missing part; undo stack unchanged; log has WARN. | FR-06, SR-08, NFR-04, NFR-11 |
| TC-10 | Equip, swap, remove | Harness | Equip Handguard, equip Foregrip, swap Foregrip, remove Handguard, attempt remove Barrel. | Foregrip gone with Handguard; Barrel linked to Receiver; Barrel removal refused; four commands recorded. | FR-04 |
| TC-11 | Filter per slot | Harness | Catalogue with 3 Optics, 2 Stocks, 1 Foregrip; query each slot. | Each query returns only matching type, ascending ID; query time under 50 ms with 1,000 parts. | FR-05, NFR-01 |
| TC-12 | Fit and no overlap | Harness | Generate 1,000 seeds; repeat each without the Handguard; fit one gun of oversized parts. | In every case F1 to F8 hold and no bounding boxes intersect; for every seed a part outside its range is logged (F9). | FR-09, BR-02 |
| TC-13 | Sort and search | Harness | 50 parts with mixed names; sort by name, type, ID; search "grip". | Orders correct and stable; search returns only names containing "grip" in any case. | FR-07 |
| TC-14 | Recolor one part | Manual | Select Stock, set red. | Stock red; others unchanged; Undo restores; export material matches. | FR-08 |
| TC-15 | Viewport controls | Manual | Drag, scroll, Reset Camera. | Yaw and pitch change; zoom clamps; reset restores default. | FR-10 |
| TC-16 | Explode toggle | Manual + Harness | Toggle on, orbit, toggle off. Harness: compute exploded transforms. | Parts separated with no contact; orbit works; transforms restored exactly; undo stack unchanged. | FR-11 |
| TC-17 | Undo and redo sequence | Harness | Equip A, equip B, recolor, undo three times, redo twice, new edit. | States match after each step; redo stack empty after new edit. | FR-12 |
| TC-18 | 50-step cap | Harness | Perform 51 edits; undo 51 times. | 50 undos succeed; 51st refused with message; state equals post-first-edit state. | FR-12, NFR-04, NFR-11 |
| TC-19 | CSV round trip and quoting | Harness | Save part named `Long, heavy "bull" barrel`; save gun; restart (re-read files). | Rows present, names identical, header correct, quoting per RFC 4180. | FR-13, SR-04, NFR-02, NFR-12 |
| TC-20 | Load, compare, delete | Manual | Save two guns; Compare; delete one part used by gun 1; load gun 1; delete gun 2. | Compare shows both with slot table; gun 1 loads with warning and default in that slot; gun 2 gone from list and files. | FR-14 |
| TC-21 | Export opens in Blender | Manual | Export full gun and one part as GLB and OBJ; open all four in Blender. | One object per part at assembled positions; colors applied; single-part files contain one object. | FR-15, FR-20, SR-06 |
| TC-22 | glTF validator | Manual | Run the Khronos validator on the exported GLB. | Zero errors. | FR-15 |
| TC-23 | Custom and bad export path | Manual | Export to `out/a.glb`; export to `Z:\nope\a.glb`. | First creates `out/` and file; second shows error, writes nothing, logs ERROR. | FR-16, NFR-05, NFR-11 |
| TC-24 | End-to-end | Manual | Generate, equip saved optic, recolor, save gun, export, restart, load, export again. | Both exports byte-identical. | BR-03 |
| TC-25 | Screen navigation | Manual | Visit Workbench, Library, Compare, back. | Every screen draws; same theme; all labelled controls respond. | SR-05, NFR-07 |
| TC-26 | Clean build and portability | Manual | Delete executables; run `build.bat`; copy folder elsewhere; run. | Build succeeds with no warnings as errors; application runs from the copy and finds `data/`. | SR-07, NFR-09 |
| TC-27 | Malformed and empty CSV | Harness | `parts.csv` with 3 good rows, 1 short row, 1 non-numeric row. Run 1: no `guns.csv`. Run 2: a saved gun that uses the non-numeric row. Run 3: empty `parts.csv`. | Run 1: 3 parts loaded, 2 WARN entries, no guns, no error. Run 2: the bad part loads as a placeholder with a WARN. Run 3: no parts, no crash. | FR-17, FR-19, NFR-05 |
| TC-28 | Clear All | Harness | Generate; Clear All; Undo. | After clear: exactly five defaults; after undo: previous tree restored. | FR-18 |
| TC-29 | Timing and frame rate | Manual + Harness | Harness times fit, query, sort on 1,000 parts; app shows FPS counter. | Each under 50 ms; 60 FPS sustained in assembled and exploded views. | NFR-01 |
| TC-30 | RTM audit | Review | For every ID in Section 3, find its RTM row, artifact, and test. | No ID missing; every test ID exists in Appendix E. | BR-06, NFR-10 |
| TC-31 | Resource cleanup | Harness + Manual | Harness: allocation counter after full scenario and teardown. App: open, use every screen, quit. | Counter zero; application exits with code 0 and no raylib leak warnings. | NFR-13 |
| TC-32 | Text field shortcuts | Manual | In each of the six text fields: type text, select all, copy, type over it, cut, paste. In a 63-byte field paste 100 characters, then paste text with a line break. Press Ctrl+Z while editing. On macOS repeat with Cmd. | Text is highlighted, replaced, cut, and pasted as in FR-21; 63 characters kept; line break removed; weapon unchanged by Ctrl+Z while editing. | FR-21 |
| TC-33 | Unselect component | Manual | Select Grip; click empty space. Select Grip again; drag to orbit, zoom, and click the right panel; click the Barrel callout; press Escape. | First click unselects Grip. Orbit, zoom, and the panel click keep Grip selected; the callout click selects Barrel; Escape unselects it. Undo stack unchanged. | FR-22 |
| TC-34 | AVL balance | Harness | Insert 1,000 parts, half in ID order and half scattered; remove every third ID. | Every node stays balanced after each insert and removal; in-order traversal is ascending; search finds only the remaining IDs. | DC-02, SR-03 |
| TC-35 | Linked list | Harness | Append five guns; walk with Next and Previous; delete a middle, the first, and the last gun. | Both directions visit every remaining gun in order and wrap around. | FR-14, DC-02, SR-03 |
| TC-36 | Deleted part ID is not reused | Harness | Save a gun; delete its newest part; restart; save a new part of the same type; load the gun. | The new part has a different ID; the gun loads with the default part or an empty slot, and a WARN is logged. | FR-14 |

---

## 7. Index

| Term | Sections |
|---|---|
| Acceptance criteria | 3.4 |
| Assembled layout | 1.3, C.3, FR-11 |
| AVL tree | 1.3, 2.1, FR-05, FR-07, FR-13, FR-14, 5.2, TC-34 |
| Barrel | FR-01, Appendix B, C |
| Block diagram | 2.1 |
| Blender | 1.2, 2.1, 2.4, FR-15, FR-20, TC-21 |
| Build script | 2.4, DC-03, TC-26 |
| Callout | 3.5.1 |
| Catalogue | 1.3, FR-03, FR-05, A.1 |
| Clear All | FR-18, FR-12, TC-28 |
| Clipboard | FR-21, TC-32 |
| Color | FR-08, A.1, D.1, D.2 |
| Compare | FR-14, 3.5.1, TC-20 |
| Connector | 1.3, FR-09, C.2 |
| Console harness | SR-03, OR-02, Appendix E |
| CSV | 1.3, SR-04, FR-13, FR-19, NFR-02, NFR-12, Appendix A |
| Deployment diagram | 5.7 |
| Dimension ranges | SR-08, A.4, C.1 |
| Dual stacks | 1.3, FR-12, 5.5 |
| EditCommand | 1.3, FR-12, 5.2 |
| Explode | FR-11, C.4, 5.5, TC-16 |
| Export path | FR-16, TC-23 |
| Fit pass | 1.3, FR-09, C.2, 5.3 |
| FNV-1a | 1.3, FR-02 |
| Foregrip | Appendix B, FR-06 |
| GLB | 1.3, FR-15, D.1, TC-21, TC-22 |
| Handguard | Appendix B, FR-04 |
| Logging | 2.4, OR-01, NFR-11 |
| MoSCoW | 3.1, Section 4 |
| MTL | FR-20, D.2 |
| N-ary tree | 1.3, 5.2, 5.6 |
| OBJ | FR-20, D.2 |
| Offline | SR-01, NFR-06, TC-01 |
| Orbit | FR-10, 5.5, TC-15 |
| Out of scope | 1.2, BR-05, NFR-14 |
| Part ID | 1.3, A.1, FR-05, TC-36 |
| Placeholder | FR-17, TC-27 |
| PRNG, xorshift64\* | 1.3, FR-02 |
| raygui | 1.3, 2.5, 3.5.3 |
| raylib | 1.3, 2.5, 3.5.3, DC-01 |
| Required parts | 1.3, FR-01, FR-04, Appendix B |
| RTM | Section 4, NFR-10, TC-30 |
| Rules | FR-06, SR-08, A.5, Appendix B |
| Seed | 1.3, FR-02, NFR-03, TC-06 |
| Selection | FR-22, 3.5.1, 3.5.2, TC-33 |
| Shortcuts, keyboard | FR-21, 3.5.2, TC-32 |
| Slot | 1.3, FR-01, FR-05 |
| Sorting | FR-07, TC-13 |
| Spine | 1.3, 5.6, C.2 |
| Test cases | Appendix E |
| Undo, Redo | FR-12, 5.5, TC-17, TC-18 |
| Use case diagram | 5.1 |
| Viewport | 3.5.1, FR-10, FR-11 |
| Workbench | 1.3, 3.5.1, 5.2 |
