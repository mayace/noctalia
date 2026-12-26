# Noctalia — custom branch

Read [Custom maintenance](docs/design/custom-maintenance.md) before changing custom features or syncing upstream. See [DEPLOY.md](DEPLOY.md) for local builds and deployment.

## Keep changes easy to integrate

- Work on `custom`, not `main`. Ask before switching branches, integrating upstream, installing a build or restarting the shell.
- Keep each feature independently reviewable and removable. Put its behavior beside the owning subsystem in a dedicated file. Limit shared edits to registration, configuration and lifecycle hooks. Prefer existing extension points over a new framework.
- Reuse upstream input, rendering and lifecycle code. Preserve default behavior for callers that do not opt in. Do not bundle unrelated fixes or refactors with a feature.
- Keep custom deployment recipes in `custom.just`. Keep development notes in the maintenance document, not upstream guides or examples. Update ownership and checks when adding a feature.

## Verify changes

On `custom`, use `just custom-build`, `just custom-test [test names...]` and `just custom-dev` instead of the upstream `just build`, `just test` and `just run`. All three use the same debug build in `build-custom/` as `just custom-install`. For isolated probes that support it, set `BUILD_DIR=build-custom`.

Run the relevant [regression checks](docs/design/custom-maintenance.md#regression-checks) after changes or upstream integration. Report skipped checks. A clean merge does not establish runtime compatibility.
