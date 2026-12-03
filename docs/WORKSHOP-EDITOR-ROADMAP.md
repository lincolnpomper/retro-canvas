# Workshop editor: shared core and visual editing roadmap

Status: future work and proposed architecture, not an implemented feature set.

## Progress and next candidates

The macOS editor now has compact stable names, name-only list rows, a fixed
230-point list with count-free tabs, vertical X/Y controls, and a fixed game
header with editing actions. Duplicate components are blocked across the whole
layout. Decorative PNGs are selected by filename from `images/decorations/`;
component artwork is organized separately in `images/components/`.
These changes do not imply that the Windows editor has feature parity.

Remaining practical candidates, recorded for future work only:

1. **Optional canvas grid:** help inspect pixel spacing and alignment without
   changing saved layout data or runtime rendering.
2. **Keyboard movement:** move the selected item by one pixel with arrow keys
   and a documented larger step with Shift+arrows. Respect locked axes and
   container coordinates; never intercept keys while editing a text or number.
3. **Component catalog search:** filter available components by name as catalogs
   grow, preserving duplicate prevention.

User-resizable columns, click-to-select on the canvas, and dragging remain
explicitly deferred. Undo/redo is also future work, preferably built on the
shared C++ editing core rather than duplicated in platform-specific models.
None of these candidates is approved for implementation by this note.

## Goal

Make creating layouts approachable for layout designers and pixel artists:
choose supported game data, add text and artwork, arrange elements directly on
the rendered Workshop screen, and check the result without hand-editing JSON.

Keep the editor practical, modern and minimal. Prioritize text, images,
coordinates and useful composition tools rather than component inheritance,
arbitrary styling parameters or a general-purpose UI framework.

macOS and Windows must share editing behavior, not merely look similar.
Implement document rules once in C++, with native presentation on each platform.
Windows already uses C++; macOS uses Swift and would need an interoperability
boundary to the shared core.

## Preserve existing product decisions

- Keep the game title above the Workshop card, without repeating it inside.
- Keep Game tools available while editing: designers can save, run the game and
  inspect the real result.
- Keep automatic integer zoom and its current-scale indicator. Do not replace
  it with a manual zoom selector.
- Use compact, stable item names. Text content and image paths belong in the
  inspector, not as long list labels.
- Keep existing layout files compatible. Editor metadata must not change game
  bindings, rendering IDs, drawing order or source locators.
- Canvas selection and dragging are future work, not part of the current
  compact-label improvement.

## Architecture and ownership

The shared core is a small Workshop document engine, not a cross-platform
widget toolkit. Reuse existing C++ layout expansion, preview and validation
code rather than introducing a second interpretation of layout.json.

| Area | Shared C++ core | Native macOS / Windows UI |
|---|---|---|
| Document | Parse, preserve and serialize layout data | Open/save dialogs and file access integration |
| Editing | Add, remove, rename editor metadata, edit content and positions | Lists, text fields, steppers and buttons |
| Catalog | Available items, stable identifiers and display-name policy | Searchable catalog and add popover |
| Inspector | Editable properties, ranges and alignment restrictions | Controls, focus and error presentation |
| Session | Selection identity, document revision and saved-state comparison | Selection highlighting and unsaved indicator |
| History | Transactions, snapshots, undo/redo and grouping | Buttons and platform-standard shortcuts |
| Geometry | Hit testing, coordinate conversion and movement rules | Pointer/keyboard events and pointer capture |
| Preview | Resolved scene, bounds, diagnostics and revision association | Native drawing and overlays |
| Saving | Accepted-revision and external-change rules | Atomic filesystem write adapter and confirmation dialogs |

Use explicit inputs and results with structured errors. Do not pass native UI
objects into the core. Keep renderer output separate from editor decorations.
The exact library layout and Swift bridge are implementation decisions to
validate in a small integration prototype; do not assume Swift can consume
arbitrary C++ types without an adapter.

### Cross-platform maintenance contract

- Use the same operation names, property meanings, defaults and error codes.
- Organize native adapters and feature files with corresponding responsibilities
  so maintainers can find the equivalent surface quickly.
- Keep business rules out of Swift views and Windows event handlers.
- Share fixtures and behavioral tests. Native tests verify wiring, focus,
  shortcuts and presentation rather than reimplementing core tests.
- Document platform differences explicitly; native conventions are acceptable,
  divergent document behavior is not.
- Introduce shared capabilities in both apps before declaring a phase complete,
  or clearly mark an unavailable capability rather than silently approximating it.

## Document editing foundation

Extract the editing behavior currently represented by the macOS LayoutDraft
and editor model into the core incrementally:

- Preserve unknown fields, key order and unmodified document content; do not
  force a metadata migration when opening an older layout.
- Keep stable editor names distinct from component keys and rendered IDs.
- Generate available names for new text/image items and validate explicit names.
- Expose the same catalog and editable-property descriptions to both apps.
- Respect container-relative coordinates and axes fixed by image alignment.
- Track a monotonic revision for edits and preview requests. An older asynchronous
  preview must never replace a newer scene or incorrectly enable Save.
- Determine unsaved changes by document content relative to the saved state,
  not solely by a history index.
- Retain external-file-change protection and a clearly reported save failure.

List indices can change after deletion. Define session-stable item handles and
their mapping to current source locators before adding history or canvas
interaction. Do not use display names as unique identities or persist new IDs
without an explicit schema decision.

## Direct manipulation on the rendered Workshop screen

Use the existing Workshop preview as the editing surface, not a separate
approximation with different layout rules.

### Selection

- Click an element to select it; synchronize the list, inspector and outline.
- Use resolved draw order to select the topmost eligible element. Provide a
  predictable way to choose an obscured element, such as repeated-click cycling
  or the item list.
- Define background, transparent padding and invisible-state hit-test behavior
  explicitly. Start with resolved rectangular bounds unless pixel-alpha testing
  proves necessary.
- Show selection outlines and handles as editor overlays only. Never include
  them in saved artwork, runtime rendering or output screenshots.

### Movement

- Drag the selection to change X/Y in whole layout pixels.
- Convert pointer coordinates through the actual canvas origin, letterboxing,
  integer zoom and display scaling. Do not confuse logical display pixels with
  Retina or Windows backing pixels.
- For container children, convert absolute pointer movement back to local
  coordinates. Respect alignment-locked axes.
- Use one shared position policy for dragging, steppers and keyboard movement.
  Distinguish schema-valid coordinates from an element extending outside the
  canvas; show existing validation diagnostics rather than silently changing
  established geometry rules.
- Preview movement continuously, commit one history transaction on release,
  and restore the starting state on Escape or cancelled pointer capture.
- Arrow keys move one pixel when the canvas owns keyboard focus; Shift+arrows
  use a documented shared larger increment. Never intercept text editing,
  stepper input or native undo shortcuts.

### Composition aids

Add these progressively, without cluttering the default view:

- Optional pixel grid that remains legible at the current integer scale.
- Clear canvas boundary, selection bounds and position feedback.
- Optional snapping and alignment guides, with an explicit bypass gesture.
- Later: multi-selection, align/distribute and duplication, after single-item
  movement and history are reliable.

Snapping, alignment and distribution calculations belong in the core; overlay
drawing and pointer gestures remain native. Grid/snap settings are editor
preferences, not runtime layout properties.

## Workspace layout and discoverability

Optimize usable canvas space on compact displays while keeping controls easy
to reach:

- User-resizable columns are deferred by product decision. Keep the item list
  compact and fixed-width for now, with count-free tabs; revisit draggable
  dividers only after explicit approval.
- Predictable overflow on small windows; never compress fields or controls
  until they become unusable.
- Independent panel scrolling, with primary actions and add controls reachable.
- Compact X/Y controls side by side where space permits.
- A searchable + Add catalog organized around supported components, fixed text
  and decorative images. Show concise names with useful descriptions on demand.
- Keep the actual text or image path in the selected item's inspector.
- Give validation errors actionable item/field context without repeatedly
  displacing the canvas.

Column sizes, scrolling, popovers and control rendering remain platform-native.
Both apps follow the same information hierarchy and operation vocabulary.

## Undo and redo

Proposed initial implementation: two bounded stacks of document snapshots in
the shared core. Prefer snapshots over inverse commands for this small JSON
document until measurements justify a more complex approach.

- A committed edit pushes the previous state to undo and clears redo.
- Undo/redo restores document content and an appropriate valid selection.
- Group a drag, a continuous stepper interaction or a text-editing session into
  a meaningful transaction rather than one entry per event.
- Cancelled edits do not create history entries; no-op edits do not dirty the
  document or clear redo.
- Save updates the saved baseline without clearing history. Undoing back to the
  saved content clears the unsaved indicator.
- Keep history in memory for the editor session; closing discards it.
- Proposed starting limit: 100 transactions, with a memory budget evaluated
  against representative layouts. The final cap and grouping rules need approval.
- Use native shortcuts: Command+Z / Shift+Command+Z on macOS and the chosen
  Windows-native undo/redo convention. Native text controls retain their expected
  local editing behavior; define how it hands off to document history.

## Performance and reliability

- Do not launch a CLI subprocess or reparse every PNG on each pointer event.
  Prototype a reusable in-process preview path using the existing C++ semantics.
- Cache immutable assets with explicit invalidation when source files change.
- Coalesce pointer updates to display cadence; run expensive validation away
  from the interaction path and tag its results with the document revision.
- Keep immediate local geometry feedback responsive while a full preview is
  pending. Never present stale validation as current.
- Separate transient interaction state from committed document snapshots.
- Avoid premature optimization: measure edit latency, history memory, preview
  work and asset reloads on representative layouts and lower-end Windows hardware.
  Establish explicit acceptance budgets from those measurements.
- Errors preserve the last valid scene and remain visible; do not silently
  accept invalid edits, failed saves or missing resources.

## Incremental delivery

1. **Shared editing foundation:** map existing behavior, add shared fixtures,
   implement the document/session API, and integrate both native adapters without
   changing established rendering or save behavior.
2. **Practical workspace:** improve column sizing, inspector density and catalog
   access in both apps. Keep this independent of pointer manipulation.
3. **History:** implement shared transactions and snapshots, then wire native
   actions and focus-aware shortcuts.
4. **Canvas selection:** add shared hit testing and synchronize selection across
   canvas, list and inspector.
5. **Movement:** introduce keyboard nudging and integer-pixel dragging with
   cancellation, grouped history and coordinate-transform coverage.
6. **Creative aids:** optional grid, snapping and guides; evaluate duplication,
   multi-selection and alignment tools separately.

Do not block small native presentation improvements on a large core rewrite.
Do not add another platform-specific implementation of document rules while
the extraction is in progress.

## Acceptance criteria

- Identical input plus identical editing operations produce equivalent saved
  layouts and diagnostics on macOS and Windows.
- Legacy layouts open without an automatic rewrite or changed rendering.
- Adding, removing and editing root/container items preserves unrelated data.
- Undo/redo covers content changes, movement, addition, deletion, save baselines
  and selection recovery.
- Dragging is correct at every supported automatic integer scale, on Retina and
  Windows display scaling, with letterboxing and container offsets.
- Click selection is deterministic for overlapping elements.
- Escape cancels a drag; one completed drag is one undo step.
- Text-entry focus prevents canvas keyboard movement.
- Rapid edits cannot display an older preview as current or save a revision
  whose required validation has not completed.
- Missing assets, invalid documents, external file changes and write failures
  are actionable and do not destroy the user's draft.
- Compact-display checks include the Mac mini scenario and lower-end Windows
  hardware; Game tools and current-scale feedback remain available.
- Existing runtime renderer and CLI regression tests continue to pass. Document
  the required Windows execution before claiming cross-platform completion.

## Related documentation

- [Current Workshop behavior](WORKSHOP.md)
- [Component and layout guide](../assets/COMPONENTS.md)
- [Shared Command Center contracts](../command-center/shared/CONTRACTS.md)
