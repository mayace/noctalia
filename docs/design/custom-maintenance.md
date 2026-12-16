# Maintaining Noctalia customizations

## Ownership and integration points

- **Layer keyboard capture:** `src/shell/plugin_layer/plugin_layer_keyboard.cpp` owns chord matching, repeats and releases. Register the file in `meson.build`. Keep held keys per `PluginLayer`, never global. `src/scripting/plugin_layer_config.{h,cpp}` parses `capture_keys`. `plugin_layer.cpp` offers events to capture before normal dispatch and clears held keys on keyboard disable, reload and teardown. `src/app/application_ui.cpp` forwards focus loss through `plugin_layer_host.cpp` to the affected surface. Preserve ordinary typing, composition, undeclared keys and panel Escape behavior.
- **Deployment:** `justfile` imports `custom.just`. Keep the custom cache and `/opt/noctalia-custom` prefix separate from upstream recipes. See [DEPLOY.md](../../DEPLOY.md) for usage.

For future layer interactions, reuse the upstream reconciler and keep transient state local to the surface. Follow the panel's setup and teardown order rather than copying its implementation. A new switcher view should reuse candidate selection and focus handling; keep its layout separate from existing styles.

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

- **Layer changes:** run `just build` and `meson test -C build-debug --print-errorlogs plugin_manifest`. Test a focused layer with declared arrows and Escape: hold, release, type in a field, then change focus while holding a key. Verify no stuck repeats after hide/show, reload or output removal. Check a layer without capture and a panel with Escape dismissal.
- **Recipe changes:** run `just --list` and `just --dry-run custom-install custom-run custom-uninstall`. Confirm the default recipe and custom prefix. Test actual install, incremental update and removal only in an isolated environment or with approval.
- **After a sync:** run `just test` and the affected feature checks. Report build, automated test and interactive results separately.
