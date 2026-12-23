# Maintaining Noctalia customizations

## Ownership and integration points

- **Plugin settings sections:** `src/shell/settings/plugin_settings_sections.h` reads optional plugin translation keys `settings.section.<first_setting_key>` in manifest order. Each translated title starts a native collapsible card through the next marker. Put markers in `translations/en.json` for locale fallback. Place dependent fields immediately after their parent in depth-first order. Consecutive children share an indented column and a vertical separator; each deeper level adds a guide. The branch badge counts direct `visible_when` dependents across sections, including currently hidden controls but excluding advanced controls unless Advanced is enabled. `settings_control_factory.cpp` accepts an optional title accessory for this badge. Cross-section dependencies do not indent the other card. Grouped fields also hide when a preceding parent is hidden. Empty sections are skipped. `settings_content_plugins.cpp` routes controls into cards; `settings_window_popups.cpp` supplies per-plugin expansion state across rebuilds. No manifest changes; unmarked plugins and stock shells keep flat lists.

- **Button middle-click:** `lib/ui/controls/button.{h,cpp}` opts in to `BTN_MIDDLE` only for registered callbacks. `src/scripting/ui/ui_tree_reconciler.cpp` wires and clears `ui.button` callbacks across keyed updates. `src/scripting/luau_host.cpp` exposes `noctalia.layer.supportsButtonMiddleClick` so plugins can omit the unsupported property on older hosts.

- **Layer keyboard capture:** `src/shell/plugin_layer/plugin_layer_keyboard.cpp` owns chord matching, repeats and releases. Register the file in `meson.build`. Keep held keys per `PluginLayer`, never global. `src/scripting/plugin_layer_config.{h,cpp}` parses `capture_keys`. `plugin_layer.cpp` offers events to capture before normal dispatch and clears held keys on keyboard disable, reload and teardown. `src/app/application_ui.cpp` forwards focus loss through `plugin_layer_host.cpp` to the affected surface. Preserve ordinary typing, composition, undeclared keys and panel Escape behavior.
- **Layer wheel fallback:** `src/shell/plugin_layer/plugin_layer.cpp` dispatches axes to controls first. Only scripts declaring `onScroll(axis, steps, startsGesture)` get unconsumed whole steps, matching the bar widget callback. Keep accumulation per layer, clear on leave, input masking and reload, and leave scripts without a handler unchanged.
- **Layer context menus:** `src/shell/plugin_layer/plugin_layer_menu.cpp` owns the native `ContextMenuPopup` per output. `layer.openContextMenu(request)` shares the panel parser in `src/scripting/plugin_bindings.cpp`. Call it synchronously in a `ui.button` or `ui.dragSource` `onRightClick`; it returns false without a live press serial. Use a named `onActivate(id, context)` callback and a scalar context. Check `layer.openContextMenu` before calling on stock builds. `plugin_layer.cpp` stamps requests and invalidates them on newer right-clicks, permission changes, reload and teardown. `plugin_layer_host.cpp` routes popup pointer input first; native keyboard dispatch is shared. Keep coordinates and press serials host-only.
- **Layer menu badges:** `noctalia.layer.supportsContextMenuBadges` advertises optional `badge = { text = "DP1", fill = "#2159A5" }` on `layer.openContextMenu` actions. The layer binding validates 1–32 bytes of text and an opaque RGB fill; `plugin_layer_menu.cpp` forwards it to `lib/ui/controls/context_menu.cpp`. Badges share the trailing shortcut slot, with contrasting text independent of row highlight. Panel bindings and rows without badges retain their existing behavior. Older hosts ignore unknown fields, so keep destination names in the label unless the flag is set.
- **Layer tooltips:** `src/shell/plugin_layer/plugin_layer.cpp` forwards dispatcher hover changes to `TooltipManager` with the layer parent and output. Disconnect hover and destroy popups for that parent before teardown, not globally. No plugin API changes.
- **Layer drag and drop:** `src/shell/plugin_layer/plugin_layer.cpp` enables `ui.dragSource` and `ui.dropZone` on each surface’s reconciler. Its scene root hosts the preview outside the content Flex. `lib/ui/drag_drop_controller.cpp` owns hit testing, highlighting and lifecycle order. The reconciler wires optional `ui.dragSource` handlers: `onDragStart(payload)` at threshold, then `onDrop(payload, value)` only for accepted drops, then `onDragEnd(payload)` on release or live cancellation. Keep the keyed source and its ancestors mounted when revealing zones. Use a named end handler when a render can remove the source (closures belong to their render). Cancel silently before script replacement, cancel normally on click-through and detach before scene destruction. No cross-surface or system drag and drop.
- **Drag-source middle-click:** `lib/ui/controls/drag_source.{h,cpp}` accepts middle clicks only for opted-in sources, without arming a drag. The reconciler shares callback wiring with buttons. `noctalia.layer.supportsDragSourceMiddleClick` lets the dock replace its grip without losing New Window.
- **Whole-card input:** `lib/ui/controls/drag_source.cpp` owns the hit area. `src/scripting/ui/ui_tree_reconciler.cpp` wires optional `onRightClick()`, `onHover(state, key)` (state is `"true"` or `"false"`) and `focusable = true` with `onClick()`. Use a named hover handler and a stable key across renders. Keep card content non-interactive to avoid extra tab stops. Close hover before drag start and restore it only after the dispatcher hit-tests again. Ordinary grips stay left-only and outside the tab order.
- **Deployment:** `justfile` imports `custom.just`. Keep the custom cache and `/opt/noctalia-custom` prefix separate from upstream recipes. See [DEPLOY.md](../../DEPLOY.md) for usage.

For future layer interactions, reuse the upstream reconciler and keep transient state local to the surface. Follow the panel's setup and teardown order rather than copying its implementation. A new switcher view should reuse candidate selection and focus handling; keep its layout separate from existing styles.

## Per-output layer input

`output` controls where surfaces exist. The runtime-only `interactiveOutput` selector limits which of those surfaces can use the entry’s configured keyboard and pointer permissions. For persistent views, declare `output = "all"` and configure before showing the layer:

```luau
if noctalia.layer.supportsInteractiveOutput then
    noctalia.layer.configure("launcher", { interactiveOutput = connector or "" })
    noctalia.layer.show("launcher")
end
```

- Use a connector name, `""` to disable input everywhere, or `"all"` to restore entry-wide behavior (default). Omitting the key on later calls retains the selector. A disconnected target does not redirect input. Changing only this key preserves instances; hiding still destroys them.
- `src/scripting/luau_host.cpp` exposes the flag and parses the selector. `src/scripting/plugin_layer_config.{h,cpp}` derives each instance’s effective settings without changing entry defaults. `src/shell/plugin_layer/plugin_layer_host.cpp` masks input before mapping, including hotplug, and disables the previous owner before enabling the next. `plugin_layer.cpp` releases keys, cancels drags and rejects queued input after handoff.
- Keyboard eligibility does not guarantee focus. The dashboard also needs Umbriel’s opt-in `focus_on_enable` rule. Retain the previous path on unsupported hosts or compositors and switch clients back to it before removing either feature.
- Regression checks: `plugin_manifest` covers masking, switching, empty and reset. In an isolated session, verify typing on both outputs without remounts, held-key release, click-through, removal/reconnection, drag cancellation and unselected mode. 2026-12-16: debug build and four targeted suites passed. Virtual outputs verified transfers, held Down, Escape, terminal input, third-output hotplug and pointer routing before and after disconnect. Active drag during handoff and physical monitors were not tested.

## Sync checklist

Start on `custom` with a clean tree and committed changes. `upstream/main` is the upstream source, not `origin/custom`. After approval, preview both sides:

```sh
git status -sb
git fetch upstream
git log --oneline HEAD..upstream/main
git diff --stat HEAD...upstream/main
git diff --stat upstream/main...HEAD
git merge-tree --write-tree HEAD upstream/main
```

Review changes to shared hooks and their callers even without textual conflicts. Check whether upstream now provides a custom capability before reconnecting it. Prefer the upstream implementation when it satisfies the same contract. Once approved, merge `upstream/main` into `custom`, not the reverse.

## Regression checks

- **Plugin settings sections:** build `noctalia`, run `plugin_manifest` and lint the dashboard. Open Empty Workspace Dashboard settings, expand Overview and toggle highlighting. Verify the branch count stays at 2 when toggling group highlighting and that window layout shows 1 only with Advanced enabled. Check that border width and padding share a guide, manual opacity nests when Follow bar opacity is off and new sections reset indentation. Verify nested controls and whole window sections hide when their parent is disabled, values survive re-enabling, expanded groups survive control changes and a plugin without markers stays flat. Check the Advanced toggle and the shell’s initial expand-all preference.

- **Drag-source middle-click:** run `ui_tree_reconciler`, `input_area` and `input_dispatcher`. Verify middle motion stays idle, removing the callback preserves right-click context, and whole-icon dragging in the dashboard does not launch the app.
- **Button middle-click:** run `ui_tree_reconciler`, `input_area` and `input_dispatcher`. Verify middle-click dispatch, callback removal and preservation of right-click pointer context. In the dashboard dock, check left-click focus, right-click menu and middle-click New Window with a multi-window application.

- **Layer changes:** run `just build` and `meson test -C build-debug --print-errorlogs plugin_manifest`. Test a focused layer with declared arrows and Escape: hold, release, type in a field, then change focus while holding a key. Verify no stuck repeats after hide/show, reload or output removal. Check a layer without capture and a panel with Escape dismissal.
- **Layer wheel:** run `input_area` and `input_dispatcher`. With `cesar/workspace-navigator`, check wheel up/down, hover leave, Deck and Spread clicks and plugin disable. Verify a scrollable child takes priority before relying on the fallback for mixed controls.
- **Layer context menus:** run `plugin_bindings`, `ui_tree_reconciler`, `context_menu_control` and `context_menu_popup` alongside the layer checks. Verify badges on two outputs, including a highlighted action, and plain rows on single-output setups. On an isolated layer, right-click a button and a draggable card. Check pointer and keyboard activation, callback context, Escape, outside click, reload, input handoff and disable while open. Verify the parent resumes accepting clicks.
- **Layer tooltips:** hover a control with `tooltip`, move off it, then drag a source with a tooltip. Verify delayed display, dismissal on leave and no tooltip during drag. Reload and hide with a visible popup; check for stale text or Wayland errors.
- **Layer drag and drop:** run `meson test -C build-debug --print-errorlogs ui_tree_reconciler`. Check click versus drag, preview and highlighting, dynamic targets, repeated drops, misses and source removal. Expect exactly one end per live drag and no drop on a miss, reload or hide. Verify that disabling or reloading mid-drag does not notify a replacement script. Confirm normal input still works.
  - 2026-12-16: Debug build, `plugin_manifest`, `ui_tree_reconciler`, `input_area` and `input_dispatcher` passed. The isolated layer probe verified click, Down, dynamic target highlighting, preview, two ordered drops, miss, source removal, reload and disable. Panel/bar behavior was checked through shared tests only. Full keyboard/focus checks were not repeated.
  - 2026-12-16 whole cards: `just build`, `plugin_manifest`, `ui_tree_reconciler`, `input_area` and `input_dispatcher` passed. The isolated `temp/layer-dnd/run.sh` probe verified left/right clicks, Tab focus outline, Enter/Space, captured Down, hover leave before drag, preview, highlighting, repeated ordered drops, miss, removal, reload and disable. Shared tests covered forward/reverse focus traversal, hover restoration, cancellation, callback removal, legacy grips and bar-style drags. Interactive panel/bar, full keyboard capture, click-through and multi-output checks not repeated.
- **Recipe changes:** run `just --list` and `just --dry-run custom-install custom-run custom-uninstall`. Confirm the default recipe and custom prefix. Test actual install, incremental update and removal only in an isolated environment or with approval.
- **After a sync:** run `just test` and the affected feature checks. Report build, automated test and interactive results separately.
