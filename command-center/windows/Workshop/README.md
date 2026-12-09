# Windows Workshop editor

This directory contains the early structure for the inline Windows Workshop
editor. **Edit Layout** opens an inline surface for the selected game. Unsaved
position changes require confirmation before discarding them.
The original Workshop window and Game tools remain available. The editor has
an integer-scaled preview rendered separately from Canvas, using the same resolved
render-list contract as the Mac editor. Position and existing fixed-text changes
refresh the preview from a temporary draft and can be saved after successful
preview. The component catalog supports adding unused components; fixed texts and
decorative PNGs can be added and edited; selected items can be removed or reordered.

## Responsibilities

The current macOS editor in `command-center/macos/Sources/Workshop` is the
functional reference. Use native WinUI controls and Windows conventions while
preserving the same document behavior and user-visible capabilities.

| Windows location | Corresponding macOS area | Responsibility |
| --- | --- | --- |
| `Editor/workshop_editor_host.hpp` | `WorkshopEditorHost.swift` | Own the optional inline editing session. |
| `Editor/workshop_editor_controller.*` | `WorkshopEditorModel.swift`, `WorkshopPreviewWorker.swift` | Coordinate editing, selection, saving and asynchronous preview for the session. |
| `Editor/workshop_editor_model.hpp` | `WorkshopEditorModel.swift`, `WorkshopTab.swift` | Native session state, selection and draft data. |
| `Editor/workshop_editor_view.hpp` | `WorkshopEditorView.swift` | Compose the editor and its toolbar in the game view. |
| `Editor/workshop_layout_list.hpp` | `WorkshopLayoutList.swift` | Tabs, item list, selection, add and reorder controls. |
| `Editor/workshop_inspector.hpp` | `WorkshopInspector.swift`, `PixelStepperField.swift` | Content, position and remove controls. |
| `Editor/workshop_canvas_panel.hpp` | `WorkshopCanvasPanel.swift`, `WorkshopSelectionFrame.swift` | Preview presentation and selection overlay. |
| `Preview/workshop_preview.hpp` | `Preview/`, `WorkshopPreviewWorker.swift` | Coordinate preview requests and revision-aware results. |
| `src/workshop/editor/editor_types.hpp` | `Layout/`, preview source locators | Platform-neutral session inputs and source locator types. |
| `src/workshop/editor/layout_document.*` | `LayoutJSON.swift`, `LayoutJSONParser.swift` | Read-only JSON document with ordered keys, original number literals and source bytes. |
| `src/workshop/editor/layout_draft.*` | `LayoutDraft.swift`, `LayoutJSONWriter.swift` | In-memory edits and ordered serialization; position edits are connected to the UI. |
| `Editor/workshop_save.*` | `WorkshopEditorModel.save()` | Detect external changes and replace the layout using a same-directory temporary file. |

The document core lives under `src/workshop/editor/` and will grow as behavior
is implemented. It must use the existing C++ layout, preview and validation
semantics. Do not copy Swift document rules into WinUI event handlers. Existing
macOS code is the reference for extraction, not a claim that extraction or a
Swift bridge has already been implemented. A source locator is only valid for
the document revision it came from; stable identities need a separate design.

## Implementation checklist

- [x] Map responsibilities, create the directory structure and record the plan.
- [x] Inventory the Mac editor's current behavior and shared fixtures, including
      root and container entries, legacy files and unknown JSON fields.
- [x] Create a shared read-only document foundation that preserves ordering and
      unknown fields; verify opening does not rewrite an existing layout.
- [x] Add the inline editor shell and its open/close lifecycle in WinUI; retain
      the separate Workshop preview and Game tools.
- [x] Render the simulated-data preview asynchronously with adaptive integer
      scaling; discard stale results when the editor or draft changes.
- [x] Show Components, Texts and Images, synchronize selection with the
      read-only inspector and highlight visible items in the preview.
- [x] Add the component catalog and component insertion; reject duplicates
      throughout the layout, including containers.
- [x] Complete fixed text support: existing fixed texts can be edited using
      the shared input rules; add creation with stable names.
- [x] Add decorative image discovery, refresh, selection, insertion and editing.
- [x] Implement removal of the selected item, including container entries;
      update selection and make a removed component available for reuse.
- [x] Implement reordering within the original root or container list.
- [x] Implement X/Y editing with schema limits and alignment-locked axes.
- [x] Add safe saving, dirty state, preview-before-save checks, external-change
      detection, errors and unsaved-close confirmation.
- [ ] Verify accessibility, themes, window sizes, shared fixtures and behavior
      against representative Mac workflows; record remaining differences.

Implement and validate these stages separately. The order can change when a
stage's prerequisites make a smaller vertical slice more useful. Undo/redo,
resizable columns, canvas click selection and dragging are future work in the
[shared roadmap](../../../docs/WORKSHOP-EDITOR-ROADMAP.md), not implied by this
initial parity checklist.

## Current Mac behavior to preserve

- Entries are identified by list, index and optional container. Lists show root
  entries first, then container entries in file order. Reordering stays within
  the entry's original list; display names are not source identities.
- Legacy unnamed texts and images get display-only fallback names. New entries
  receive available stable names. Component keys are displayed compactly but
  remain unchanged in the file; components cannot be duplicated anywhere.
- Text, image and position edits change a draft. Coordinates are restricted to
  the Mac editor's 320×240 schema ranges; image alignment can lock an axis.
  Decorative PNG selection is limited to the game's decorations directory.
- The Mac parser rejects malformed JSON, duplicate keys and deep nesting while
  preserving key order and number literals. The original bytes are retained on
  opening. The C++ draft mutates an in-memory copy and serializes it for the
  preview and, after validation, for saving the layout.
- Saving requires a successfully previewed current draft, detects changes on
  disk and reports failures. Closing a dirty draft requests confirmation; a
  failed or stale preview must not replace the last valid one.

The Mac fixtures in `command-center/macos/tests/Workshop/LayoutDraftTests.swift`
cover the existing rules. `tests/workshop_editor_document_tests.cpp` verifies
the shared reader against the indexed game layouts and malformed, ordered,
unknown-field, numeric-literal and Unicode examples.
